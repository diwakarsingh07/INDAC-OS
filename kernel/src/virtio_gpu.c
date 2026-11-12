#include "virtio_gpu.h"
#include "pci.h"
#include "terminal.h"
#include "pmm.h"
#include "vmm.h"
#include "string.h"
#include "io.h"

#define VIRTQ_SIZE 64

static bool gpu_active = false;
static uint64_t vmm_hhdm = 0;

// Modern PCI capability mapping pointers
static volatile virtio_pci_common_cfg_t* common_cfg = NULL;
static volatile uint8_t* notify_base = NULL;
static uint32_t notify_multiplier = 0;
static volatile uint16_t* queue_notify_addr = NULL;

// VirtQueue Memory
static virtq_desc_t*  ctrl_desc = NULL;
static virtq_avail_t* ctrl_avail = NULL;
static virtq_used_t*  ctrl_used = NULL;
static uint16_t       last_used_idx = 0;

// Command and response memory (page-aligned physical)
static void* cmd_phys = NULL;
static void* cmd_virt = NULL;
static void* resp_phys = NULL;
static void* resp_virt = NULL;

// Framebuffer backing store
static uint32_t screen_w = 1024;
static uint32_t screen_h = 768;
static void* fb_phys = NULL;
static void* fb_virt = NULL;

bool virtio_gpu_is_active(void) {
    return gpu_active;
}

void* virtio_gpu_get_buffer(void) {
    return fb_virt;
}

uint32_t virtio_gpu_get_width(void) {
    return screen_w;
}

uint32_t virtio_gpu_get_height(void) {
    return screen_h;
}

static bool virtio_gpu_send_command(uint32_t cmd_len, uint32_t resp_len) {
    if (!queue_notify_addr || !ctrl_desc) return false;
    
    // Clear response header
    __builtin_memset(resp_virt, 0, resp_len);

    // Set up Descriptor 0 (Host reads our command)
    ctrl_desc[0].addr = (uint64_t)cmd_phys;
    ctrl_desc[0].len = cmd_len;
    ctrl_desc[0].flags = VRING_DESC_F_NEXT;
    ctrl_desc[0].next = 1;
    
    // Set up Descriptor 1 (Host writes the response)
    ctrl_desc[1].addr = (uint64_t)resp_phys;
    ctrl_desc[1].len = resp_len;
    ctrl_desc[1].flags = VRING_DESC_F_WRITE;
    ctrl_desc[1].next = 0;
    
    // Add to available ring
    uint16_t avail_idx = ctrl_avail->idx;
    ctrl_avail->ring[avail_idx % VIRTQ_SIZE] = 0;
    __sync_synchronize();
    ctrl_avail->idx = avail_idx + 1;
    __sync_synchronize();
    
    // Ring Doorbell (Queue 0) via Modern Notify MMIO
    *queue_notify_addr = 0;
    
    // Spin-wait for host to process descriptor
    uint32_t timeout = 100000;
    while (ctrl_used->idx == last_used_idx && timeout > 0) {
        timeout--;
        io_wait();
    }
    
    if (timeout == 0) {
        terminal_print("[VIRTIO-GPU] Command timeout!\n");
        return false;
    }
    
    last_used_idx = ctrl_used->idx;

    // Verify response
    virtio_gpu_ctrl_hdr_t* resp = (virtio_gpu_ctrl_hdr_t*)resp_virt;
    if (resp->type != VIRTIO_GPU_RESP_OK_NODATA && resp->type != VIRTIO_GPU_RESP_OK_DISPLAY_INFO) {
        terminal_print("[VIRTIO-GPU] Command returned error code!\n");
        return false;
    }
    
    return true;
}

void virtio_gpu_flush_box(uint32_t x, uint32_t y, uint32_t width, uint32_t height) {
    if (!gpu_active) return;

    // Boundary check
    if (x >= screen_w || y >= screen_h) return;
    if (x + width > screen_w) width = screen_w - x;
    if (y + height > screen_h) height = screen_h - y;
    if (width == 0 || height == 0) return;
    
    // 1. Transfer To Host 2D with exact byte offset calculation
    virtio_gpu_transfer_to_host_2d_t* transfer = (virtio_gpu_transfer_to_host_2d_t*)cmd_virt;
    __builtin_memset(transfer, 0, sizeof(*transfer));
    transfer->hdr.type = VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D;
    transfer->resource_id = 1;
    // Accurate row-aligned byte offset inside the 2D surface
    transfer->offset = ((uint64_t)y * screen_w + (uint64_t)x) * 4;
    transfer->r.x = x;
    transfer->r.y = y;
    transfer->r.width = width;
    transfer->r.height = height;
    
    virtio_gpu_send_command(sizeof(*transfer), sizeof(virtio_gpu_ctrl_hdr_t));
    
    // 2. Resource Flush to Screen
    virtio_gpu_resource_flush_t* flush = (virtio_gpu_resource_flush_t*)cmd_virt;
    __builtin_memset(flush, 0, sizeof(*flush));
    flush->hdr.type = VIRTIO_GPU_CMD_RESOURCE_FLUSH;
    flush->resource_id = 1;
    flush->r.x = x;
    flush->r.y = y;
    flush->r.width = width;
    flush->r.height = height;
    
    virtio_gpu_send_command(sizeof(*flush), sizeof(virtio_gpu_ctrl_hdr_t));
}

bool virtio_gpu_init(uint64_t hhdm_offset, uint32_t width, uint32_t height) {
    vmm_hhdm = hhdm_offset;
    if (width > 0 && height > 0) {
        screen_w = width;
        screen_h = height;
    }
    uint16_t found_bus = 0, found_slot = 0, found_func = 0;
    bool found = false;
    
    // Scan PCI bus for VirtIO-GPU device (0x1AF4 : 0x1050)
    for (uint16_t bus = 0; bus < 256; bus++) {
        for (uint16_t slot = 0; slot < 32; slot++) {
            for (uint16_t func = 0; func < 8; func++) {
                uint16_t vendor = pci_read_word(bus, slot, func, 0x00);
                if (vendor == 0xFFFF) continue;
                uint16_t device = pci_read_word(bus, slot, func, 0x02);
                
                if (vendor == VIRTIO_PCI_VENDOR_ID && device == VIRTIO_PCI_GPU_DEVICE_ID) {
                    found_bus = bus;
                    found_slot = slot;
                    found_func = func;
                    found = true;
                    break;
                }
            }
            if (found) break;
        }
        if (found) break;
    }
    
    if (!found) {
        terminal_print("[VIRTIO-GPU] No VirtIO-GPU device detected on PCI bus.\n");
        return false;
    }
    
    terminal_print("[VIRTIO-GPU] Hardware device found! Initializing VirtIO 1.0 GPU...\n");
    
    // Enable PCI Bus Mastering, Memory Space, and I/O Space
    uint16_t pci_cmd = pci_read_word(found_bus, found_slot, found_func, 0x04);
    pci_cmd |= (1 << 0) | (1 << 1) | (1 << 2);
    pci_write_word(found_bus, found_slot, found_func, 0x04, pci_cmd);
    
    // Parse PCI Capabilities list (Offset 0x34)
    uint8_t cap_ptr = (uint8_t)(pci_read_word(found_bus, found_slot, found_func, 0x34) & 0xFF);
    uint8_t common_bar = 0xFF;
    uint32_t common_offset = 0;
    uint8_t notify_bar = 0xFF;
    uint32_t notify_offset = 0;

    while (cap_ptr != 0) {
        uint16_t cap_hdr = pci_read_word(found_bus, found_slot, found_func, cap_ptr);
        uint8_t cap_id = cap_hdr & 0xFF;
        uint8_t cap_next = (cap_hdr >> 8) & 0xFF;

        if (cap_id == 0x09) { // PCI_CAP_ID_VNDR
            uint8_t cfg_type = (uint8_t)((pci_read_word(found_bus, found_slot, found_func, cap_ptr + 2) >> 8) & 0xFF);
            uint8_t bar = (uint8_t)(pci_read_word(found_bus, found_slot, found_func, cap_ptr + 4) & 0xFF);
            uint32_t offset = pci_read_dword(found_bus, found_slot, found_func, cap_ptr + 8);
            
            if (cfg_type == VIRTIO_PCI_CAP_COMMON_CFG) {
                common_bar = bar;
                common_offset = offset;
            } else if (cfg_type == VIRTIO_PCI_CAP_NOTIFY_CFG) {
                notify_bar = bar;
                notify_offset = offset;
                notify_multiplier = pci_read_dword(found_bus, found_slot, found_func, cap_ptr + 16);
            }
        }
        cap_ptr = cap_next;
    }

    if (common_bar == 0xFF || notify_bar == 0xFF) {
        terminal_print("[VIRTIO-GPU] Modern PCI capabilities missing!\n");
        return false;
    }

    // Resolve BAR Base Physical Addresses
    uint32_t c_bar_lo = pci_read_dword(found_bus, found_slot, found_func, 0x10 + (common_bar * 4));
    uint64_t c_bar_phys = c_bar_lo & ~0xF;
    if (((c_bar_lo >> 1) & 3) == 2) { // 64-bit BAR
        uint32_t c_bar_hi = pci_read_dword(found_bus, found_slot, found_func, 0x10 + ((common_bar + 1) * 4));
        c_bar_phys |= ((uint64_t)c_bar_hi << 32);
    }
    
    uint32_t n_bar_lo = pci_read_dword(found_bus, found_slot, found_func, 0x10 + (notify_bar * 4));
    uint64_t n_bar_phys = n_bar_lo & ~0xF;
    if (((n_bar_lo >> 1) & 3) == 2) { // 64-bit BAR
        uint32_t n_bar_hi = pci_read_dword(found_bus, found_slot, found_func, 0x10 + ((notify_bar + 1) * 4));
        n_bar_phys |= ((uint64_t)n_bar_hi << 32);
    }

    // Map common_cfg pages (cover start to start + sizeof(virtio_pci_common_cfg_t))
    uint64_t c_start_page = (c_bar_phys + common_offset) & ~0xFFFULL;
    uint64_t c_end_page = ((c_bar_phys + common_offset + sizeof(virtio_pci_common_cfg_t) + 4095) & ~0xFFFULL);
    for (uint64_t p = c_start_page; p < c_end_page; p += 4096) {
        vmm_map_page(vmm_get_current_pml4(), p + vmm_hhdm, p, PAGE_FLAG_PRESENT | PAGE_FLAG_WRITE | (1ULL << 4));
    }
    common_cfg = (volatile virtio_pci_common_cfg_t*)(c_bar_phys + common_offset + vmm_hhdm);

    // Map notify pages (cover notify_offset and doorbell regions up to 16KB)
    uint64_t n_start_page = (n_bar_phys + notify_offset) & ~0xFFFULL;
    uint64_t n_end_page = ((n_bar_phys + notify_offset + 16384 + 4095) & ~0xFFFULL);
    for (uint64_t p = n_start_page; p < n_end_page; p += 4096) {
        vmm_map_page(vmm_get_current_pml4(), p + vmm_hhdm, p, PAGE_FLAG_PRESENT | PAGE_FLAG_WRITE | (1ULL << 4));
    }
    notify_base = (volatile uint8_t*)(n_bar_phys + notify_offset + vmm_hhdm);

    // 1. Device Reset
    common_cfg->device_status = 0;
    uint32_t reset_timeout = 100000;
    while (common_cfg->device_status != 0 && reset_timeout > 0) {
        reset_timeout--;
        io_wait();
    }

    // 2. Acknowledge & Driver
    common_cfg->device_status = VIRTIO_STATUS_ACKNOWLEDGE;
    common_cfg->device_status |= VIRTIO_STATUS_DRIVER;

    // 3. Negotiate VirtIO 1.0 Version (Bit 32)
    common_cfg->device_feature_select = 1;
    common_cfg->driver_feature_select = 1;
    common_cfg->driver_feature = (1 << 0); // VIRTIO_F_VERSION_1
    common_cfg->device_feature_select = 0;
    common_cfg->driver_feature_select = 0;
    common_cfg->driver_feature = 0;

    common_cfg->device_status |= VIRTIO_STATUS_FEATURES_OK;
    if (!(common_cfg->device_status & VIRTIO_STATUS_FEATURES_OK)) {
        terminal_print("[VIRTIO-GPU] Features negotiation failed!\n");
        return false;
    }

    // 4. Allocate and Configure VirtQueue 0 (Control Queue)
    void* q_phys = pmm_alloc_page();
    if (!q_phys) return false;
    void* q_virt = (void*)((uint64_t)q_phys + vmm_hhdm);
    __builtin_memset(q_virt, 0, 4096);
    
    ctrl_desc = (virtq_desc_t*)q_virt;
    ctrl_avail = (virtq_avail_t*)((uint8_t*)q_virt + (sizeof(virtq_desc_t) * VIRTQ_SIZE));
    uint64_t used_offset = (sizeof(virtq_desc_t) * VIRTQ_SIZE + sizeof(uint16_t) * (3 + VIRTQ_SIZE) + 3) & ~3ULL;
    ctrl_used = (virtq_used_t*)((uint8_t*)q_virt + used_offset);

    common_cfg->queue_select = 0;
    common_cfg->queue_size = VIRTQ_SIZE;
    common_cfg->queue_desc = (uint64_t)q_phys;
    common_cfg->queue_driver = (uint64_t)q_phys + (sizeof(virtq_desc_t) * VIRTQ_SIZE);
    common_cfg->queue_device = (uint64_t)q_phys + used_offset;

    uint16_t queue_notify_off = common_cfg->queue_notify_off;
    queue_notify_addr = (volatile uint16_t*)(notify_base + queue_notify_off * notify_multiplier);

    common_cfg->queue_enable = 1;

    // 5. Set DRIVER_OK
    common_cfg->device_status |= VIRTIO_STATUS_DRIVER_OK;

    // 6. Allocate Command & Response memory
    cmd_phys = pmm_alloc_page();
    resp_phys = pmm_alloc_page();
    if (!cmd_phys || !resp_phys) return false;
    cmd_virt = (void*)((uint64_t)cmd_phys + vmm_hhdm);
    resp_virt = (void*)((uint64_t)resp_phys + vmm_hhdm);

    // 7. Allocate Screen Backing Buffer (Contiguous 768 pages)
    uint64_t fb_pages = (screen_w * screen_h * 4 + 4095) / 4096;
    fb_phys = pmm_alloc_page();
    for (uint64_t p = 1; p < fb_pages; p++) {
        pmm_alloc_page();
    }
    fb_virt = (void*)((uint64_t)fb_phys + vmm_hhdm);
    __builtin_memset(fb_virt, 0, screen_w * screen_h * 4);

    // Command 1: Resource Create 2D
    virtio_gpu_resource_create_2d_t* create_2d = (virtio_gpu_resource_create_2d_t*)cmd_virt;
    __builtin_memset(create_2d, 0, sizeof(*create_2d));
    create_2d->hdr.type = VIRTIO_GPU_CMD_RESOURCE_CREATE_2D;
    create_2d->resource_id = 1;
    create_2d->format = VIRTIO_GPU_FORMAT_B8G8R8A8_UNORM;
    create_2d->width = screen_w;
    create_2d->height = screen_h;
    if (!virtio_gpu_send_command(sizeof(*create_2d), sizeof(virtio_gpu_ctrl_hdr_t))) {
        terminal_print("[VIRTIO-GPU] Command 1 (Resource Create 2D) failed!\n");
        return false;
    }

    // Command 2: Resource Attach Backing
    virtio_gpu_resource_attach_backing_t* attach = (virtio_gpu_resource_attach_backing_t*)cmd_virt;
    __builtin_memset(attach, 0, sizeof(*attach));
    attach->hdr.type = VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING;
    attach->resource_id = 1;
    attach->nr_entries = 1;
    attach->entries[0].addr = (uint64_t)fb_phys;
    attach->entries[0].length = screen_w * screen_h * 4;
    if (!virtio_gpu_send_command(sizeof(*attach), sizeof(virtio_gpu_ctrl_hdr_t))) {
        terminal_print("[VIRTIO-GPU] Command 2 (Resource Attach Backing) failed!\n");
        return false;
    }

    // Command 3: Set Scanout
    virtio_gpu_set_scanout_t* scanout = (virtio_gpu_set_scanout_t*)cmd_virt;
    __builtin_memset(scanout, 0, sizeof(*scanout));
    scanout->hdr.type = VIRTIO_GPU_CMD_SET_SCANOUT;
    scanout->scanout_id = 0;
    scanout->resource_id = 1;
    scanout->r.x = 0;
    scanout->r.y = 0;
    scanout->r.width = screen_w;
    scanout->r.height = screen_h;
    if (!virtio_gpu_send_command(sizeof(*scanout), sizeof(virtio_gpu_ctrl_hdr_t))) {
        terminal_print("[VIRTIO-GPU] Command 3 (Set Scanout) failed!\n");
        return false;
    }

    gpu_active = true;
    terminal_print("[VIRTIO-GPU] 2D Hardware Acceleration Initialized Successfully!\n");
    return true;
}
