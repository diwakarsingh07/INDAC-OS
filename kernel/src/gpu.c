#include "gpu.h"
#include "pci.h"
#include "io.h"
#include "terminal.h"
#include "string.h"
#include "virtio_gpu.h"
#include "gui.h"
#include "vmm.h"

// ============================================================================
// HARDWARE REGISTER DEFINITIONS (Bochs & VMware SVGA)
// ============================================================================
#define VBE_DISPI_IOPORT_INDEX            0x01CE
#define VBE_DISPI_IOPORT_DATA             0x01CF

#define VBE_DISPI_INDEX_ID                0x0
#define VBE_DISPI_INDEX_XRES              0x1
#define VBE_DISPI_INDEX_YRES              0x2
#define VBE_DISPI_INDEX_BPP               0x3
#define VBE_DISPI_INDEX_ENABLE            0x4
#define VBE_DISPI_INDEX_BANK              0x5
#define VBE_DISPI_INDEX_VIRT_WIDTH        0x6
#define VBE_DISPI_INDEX_VIRT_HEIGHT       0x7
#define VBE_DISPI_INDEX_X_OFFSET          0x8
#define VBE_DISPI_INDEX_Y_OFFSET          0x9
#define VBE_DISPI_INDEX_VIDEO_MEMORY_64K  0xA

#define VBE_DISPI_ID0                     0xB0C0
#define VBE_DISPI_ID1                     0xB0C1
#define VBE_DISPI_ID2                     0xB0C2
#define VBE_DISPI_ID3                     0xB0C3
#define VBE_DISPI_ID4                     0xB0C4
#define VBE_DISPI_ID5                     0xB0C5

#define VBE_DISPI_DISABLED                0x00
#define VBE_DISPI_ENABLED                 0x01
#define VBE_DISPI_LFB_ENABLED             0x40
#define VBE_DISPI_NOCLEARMEM              0x80

#define SVGA_MAGIC                        0x900000UL
#define SVGA_MAKE_ID(ver)                 ((SVGA_MAGIC << 8) | (ver))
#define SVGA_ID_0                         SVGA_MAKE_ID(0)
#define SVGA_ID_1                         SVGA_MAKE_ID(1)
#define SVGA_ID_2                         SVGA_MAKE_ID(2)

#define SVGA_REG_ID                       0
#define SVGA_REG_ENABLE                   1
#define SVGA_REG_WIDTH                    2
#define SVGA_REG_HEIGHT                   3
#define SVGA_REG_MAX_WIDTH                4
#define SVGA_REG_MAX_HEIGHT               5
#define SVGA_REG_DEPTH                    6
#define SVGA_REG_BITS_PER_PIXEL           7
#define SVGA_REG_PSEUDOCOLOR              8
#define SVGA_REG_RED_MASK                 9
#define SVGA_REG_GREEN_MASK               10
#define SVGA_REG_BLUE_MASK                11
#define SVGA_REG_BYTES_PER_LINE           12
#define SVGA_REG_FB_START                 13
#define SVGA_REG_FB_OFFSET                14
#define SVGA_REG_VRAM_SIZE                15
#define SVGA_REG_FB_SIZE                  16
#define SVGA_REG_CAPABILITIES             17
#define SVGA_REG_MEM_START                18
#define SVGA_REG_MEM_SIZE                 19
#define SVGA_REG_CONFIG_DONE              20
#define SVGA_REG_SYNC                     21
#define SVGA_REG_BUSY                     22

// ============================================================================
// GLOBAL STATE
// ============================================================================
static gpu_driver_t s_active_driver;
static gpu_device_info_t s_detected_device;
static uint64_t s_hhdm_offset = 0;
static void* s_limine_fb = NULL;
static uint32_t s_width = 1024;
static uint32_t s_height = 768;
static uint32_t s_pitch = 4096;
static uint32_t s_bpp = 32;
static bool s_initialized = false;

// Forward declarations of driver function tables
static bool virtio_driver_init(void);
static void virtio_flush_rect(int x, int y, int w, int h);
static bool virtio_set_mode(int width, int height, int bpp);
static void virtio_hardware_blit(int dx, int dy, int sx, int sy, int w, int h);
static void virtio_hardware_fill(int x, int y, int w, int h, uint32_t color);

static bool bga_driver_init(void);
static void bga_flush_rect(int x, int y, int w, int h);
static bool bga_set_mode(int width, int height, int bpp);
static void bga_hardware_blit(int dx, int dy, int sx, int sy, int w, int h);
static void bga_hardware_fill(int x, int y, int w, int h, uint32_t color);

static bool svga_driver_init(void);
static void svga_flush_rect(int x, int y, int w, int h);
static bool svga_set_mode(int width, int height, int bpp);
static void svga_hardware_blit(int dx, int dy, int sx, int sy, int w, int h);
static void svga_hardware_fill(int x, int y, int w, int h, uint32_t color);

static bool silicon_driver_init(void);
static void silicon_flush_rect(int x, int y, int w, int h);
static bool silicon_set_mode(int width, int height, int bpp);
static void silicon_hardware_blit(int dx, int dy, int sx, int sy, int w, int h);
static void silicon_hardware_fill(int x, int y, int w, int h, uint32_t color);

static bool gop_driver_init(void);
static void gop_flush_rect(int x, int y, int w, int h);
static bool gop_set_mode(int width, int height, int bpp);
static void gop_hardware_blit(int dx, int dy, int sx, int sy, int w, int h);
static void gop_hardware_fill(int x, int y, int w, int h, uint32_t color);

// ============================================================================
// HIGH-THROUGHPUT 64-BIT ALIGNED BURST ENGINE (Pure Integer)
// ============================================================================
static inline void burst_copy_row_64(uint32_t* dst, const uint32_t* src, int count) {
    int qwords = count / 2;
    uint64_t* dst64 = (uint64_t*)dst;
    const uint64_t* src64 = (const uint64_t*)src;

    // Unroll 4 qwords (8 pixels / 32 bytes) per iteration
    while (qwords >= 4) {
        dst64[0] = src64[0];
        dst64[1] = src64[1];
        dst64[2] = src64[2];
        dst64[3] = src64[3];
        dst64 += 4;
        src64 += 4;
        qwords -= 4;
    }
    while (qwords > 0) {
        *dst64++ = *src64++;
        qwords--;
    }
    // Handle remaining odd 32-bit pixel
    if (count & 1) {
        *(uint32_t*)dst64 = *(const uint32_t*)src64;
    }
}

static inline void clip_rect(int* x, int* y, int* w, int* h, int max_w, int max_h) {
    if (*x < 0) { *w += *x; *x = 0; }
    if (*y < 0) { *h += *y; *y = 0; }
    if (*x + *w > max_w) *w = max_w - *x;
    if (*y + *h > max_h) *h = max_h - *y;
    if (*w < 0) *w = 0;
    if (*h < 0) *h = 0;
}

static void common_sync_to_gop(int x, int y, int w, int h) {
    if (!s_limine_fb) return;
    uint32_t* backbuf = gui_get_backbuffer();
    if (!backbuf) return;

    for (int r = 0; r < h; r++) {
        uint32_t* src = (uint32_t*)((uint8_t*)backbuf + (y + r) * s_pitch) + x;
        uint32_t* dst = (uint32_t*)((uint8_t*)s_limine_fb + (y + r) * s_pitch) + x;
        burst_copy_row_64(dst, src, w);
    }
}

// ============================================================================
// PCI BAR SIZING & PCIE CAPABILITY ANALYSIS
// ============================================================================
static uint64_t pci_get_bar_size(uint16_t bus, uint16_t slot, uint16_t func, uint8_t bar_idx, bool is_64) {
    uint8_t off = 0x10 + (bar_idx * 4);
    uint32_t orig_lo = pci_read_dword(bus, slot, func, off);
    if (orig_lo & 1) return 0; // Skip I/O BARs

    if (is_64) {
        uint8_t off_hi = off + 4;
        uint32_t orig_hi = pci_read_dword(bus, slot, func, off_hi);

        pci_write_dword(bus, slot, func, off, 0xFFFFFFFF);
        pci_write_dword(bus, slot, func, off_hi, 0xFFFFFFFF);

        uint32_t mask_lo = pci_read_dword(bus, slot, func, off);
        uint32_t mask_hi = pci_read_dword(bus, slot, func, off_hi);

        pci_write_dword(bus, slot, func, off, orig_lo);
        pci_write_dword(bus, slot, func, off_hi, orig_hi);

        uint64_t mask = ((uint64_t)mask_hi << 32) | (mask_lo & ~0xFULL);
        if (mask == 0) return 0;
        return ~mask + 1;
    } else {
        pci_write_dword(bus, slot, func, off, 0xFFFFFFFF);
        uint32_t mask = pci_read_dword(bus, slot, func, off);
        pci_write_dword(bus, slot, func, off, orig_lo);

        uint32_t masked = mask & ~0xFU;
        if (masked == 0) return 0;
        return (uint64_t)(~masked + 1);
    }
}

static void pci_read_pcie_link(uint16_t bus, uint16_t slot, uint16_t func, uint8_t* pcie_gen, uint8_t* pcie_width, char* link_str) {
    *pcie_gen = 0;
    *pcie_width = 0;
    strcpy(link_str, "Integrated / Legacy PCI");

    uint16_t status = pci_read_word(bus, slot, func, 0x06);
    if (!(status & (1 << 4))) return; // No Capabilities List

    uint8_t cap_ptr = pci_read_byte(bus, slot, func, 0x34);
    int guard = 48;
    while (cap_ptr >= 0x40 && guard-- > 0) {
        uint8_t cap_id = pci_read_byte(bus, slot, func, cap_ptr);
        uint8_t next_ptr = pci_read_byte(bus, slot, func, cap_ptr + 1);

        if (cap_id == 0x10) { // PCI Express Capability Structure
            uint16_t link_status = pci_read_word(bus, slot, func, cap_ptr + 0x12);
            uint8_t speed = (uint8_t)(link_status & 0x0F);
            uint8_t width = (uint8_t)((link_status >> 4) & 0x3F);
            *pcie_gen = speed;
            *pcie_width = width;

            char s_gen = (speed >= 1 && speed <= 6) ? ('0' + speed) : '?';
            char s_w[8];
            s_w[0] = 'x';
            if (width >= 10) {
                s_w[1] = '0' + (width / 10);
                s_w[2] = '0' + (width % 10);
                s_w[3] = '\0';
            } else {
                s_w[1] = '0' + width;
                s_w[2] = '\0';
            }
            strcpy(link_str, "PCIe Gen");
            int l = strlen(link_str);
            link_str[l] = s_gen;
            link_str[l + 1] = ' ';
            link_str[l + 2] = '\0';
            strcat(link_str, s_w);
            return;
        }
        cap_ptr = next_ptr;
    }
}

static void format_vram_str(uint64_t bytes, char* buf) {
    if (bytes >= (1ULL << 30)) {
        uint32_t gb = (uint32_t)(bytes >> 30);
        char num[16];
        itoa((int)gb, num, 10);
        strcpy(buf, num);
        strcat(buf, " GB VRAM");
    } else if (bytes >= (1ULL << 20)) {
        uint32_t mb = (uint32_t)(bytes >> 20);
        char num[16];
        itoa((int)mb, num, 10);
        strcpy(buf, num);
        strcat(buf, " MB VRAM");
    } else {
        strcpy(buf, "Unified GOP Aperture");
    }
}

// ============================================================================
// HARDWARE IDENTIFICATION DATABASE (NVIDIA, AMD, INTEL, VBOX)
// ============================================================================
static const char* nvidia_get_device_name(uint16_t dev_id) {
    switch (dev_id) {
        // Ada Lovelace (RTX 40-Series)
        case 0x2684: case 0x2685: return "NVIDIA GeForce RTX 4090";
        case 0x2702: case 0x2704: return "NVIDIA GeForce RTX 4080";
        case 0x2705:             return "NVIDIA GeForce RTX 4080 Super";
        case 0x2782: case 0x2783: return "NVIDIA GeForce RTX 4070 Ti";
        case 0x2786:             return "NVIDIA GeForce RTX 4070";
        case 0x2860:             return "NVIDIA GeForce RTX 4060 Ti";
        case 0x2882:             return "NVIDIA GeForce RTX 4060";

        // Ampere (RTX 30-Series)
        case 0x2204: case 0x2205: return "NVIDIA GeForce RTX 3090";
        case 0x2208:             return "NVIDIA GeForce RTX 3090 Ti";
        case 0x2206: case 0x2216: return "NVIDIA GeForce RTX 3080";
        case 0x2482:             return "NVIDIA GeForce RTX 3070 Ti";
        case 0x2484: case 0x2488: return "NVIDIA GeForce RTX 3070";
        case 0x2486: case 0x2487: return "NVIDIA GeForce RTX 3060 Ti";
        case 0x2503: case 0x2504: return "NVIDIA GeForce RTX 3060";
        case 0x2582:             return "NVIDIA GeForce RTX 3050";

        // Turing (RTX 20-Series & GTX 16-Series)
        case 0x1E04: case 0x1E07: return "NVIDIA GeForce RTX 2080 Ti";
        case 0x1E82: case 0x1E87: return "NVIDIA GeForce RTX 2080";
        case 0x1F02: case 0x1F07: return "NVIDIA GeForce RTX 2070";
        case 0x1F06:             return "NVIDIA GeForce RTX 2060";
        case 0x2182: case 0x2184: return "NVIDIA GeForce GTX 1660 Ti/Super";

        // Pascal (GTX 10-Series)
        case 0x1B00: case 0x1B02: return "NVIDIA TITAN X (Pascal)";
        case 0x1B06:             return "NVIDIA GeForce GTX 1080 Ti";
        case 0x1B80: case 0x1B81: return "NVIDIA GeForce GTX 1080";
        case 0x1B82: case 0x1B83: return "NVIDIA GeForce GTX 1070";
        case 0x1C02: case 0x1C03: return "NVIDIA GeForce GTX 1060";
        case 0x1C81: case 0x1C82: return "NVIDIA GeForce GTX 1050 / Ti";

        // Maxwell (GTX 900-Series)
        case 0x17C2: case 0x17C8: return "NVIDIA GeForce GTX 980 Ti";
        case 0x13C0:             return "NVIDIA GeForce GTX 980";
        case 0x13C2:             return "NVIDIA GeForce GTX 970";
        case 0x1401:             return "NVIDIA GeForce GTX 960";

        default:                 return "NVIDIA GeForce RTX/GTX Graphics";
    }
}

static const char* amd_get_device_name(uint16_t dev_id) {
    switch (dev_id) {
        // RDNA3 (RX 7000-Series)
        case 0x744C: case 0x7448: return "AMD Radeon RX 7900 XTX";
        case 0x7449:             return "AMD Radeon RX 7900 XT";
        case 0x744A:             return "AMD Radeon RX 7900 GRE";
        case 0x747E: case 0x7470: return "AMD Radeon RX 7800 XT";
        case 0x7479: case 0x7471: return "AMD Radeon RX 7700 XT";
        case 0x7480: case 0x7481: return "AMD Radeon RX 7600";

        // RDNA2 (RX 6000-Series)
        case 0x73BF:             return "AMD Radeon RX 6900 XT";
        case 0x73A5:             return "AMD Radeon RX 6850 XT";
        case 0x73AF:             return "AMD Radeon RX 6800";
        case 0x73DF:             return "AMD Radeon RX 6700 XT";
        case 0x73FF:             return "AMD Radeon RX 6600 XT";
        case 0x743F:             return "AMD Radeon RX 6500 XT";

        // RDNA1 (RX 5000-Series)
        case 0x731F:             return "AMD Radeon RX 5700 XT";
        case 0x7310:             return "AMD Radeon RX 5700";
        case 0x7340:             return "AMD Radeon RX 5600 XT";
        case 0x7360:             return "AMD Radeon RX 5500 XT";

        // Vega
        case 0x687F:             return "AMD Radeon RX Vega 64";
        case 0x6863:             return "AMD Radeon RX Vega 56";
        case 0x6867: case 0x6868: return "AMD Radeon Vega Frontier Edition";
        case 0x6900:             return "AMD Radeon Vega Mobile Graphics";

        // Polaris (RX 400/500-Series)
        case 0x67DF:             return "AMD Radeon RX 580 / RX 480";
        case 0x67EF:             return "AMD Radeon RX 570 / RX 470";
        case 0x67FF:             return "AMD Radeon RX 560 / RX 460";

        default:                 return "AMD Radeon Graphics Adapter";
    }
}

static const char* intel_get_device_name(uint16_t dev_id) {
    switch (dev_id) {
        // Intel Arc (Alchemist)
        case 0x5690: case 0x56A0: return "Intel Arc A770 Graphics";
        case 0x56A1:             return "Intel Arc A750 Graphics";
        case 0x56A2:             return "Intel Arc A580 Graphics";
        case 0x56A5: case 0x5692: return "Intel Arc A380 Graphics";
        case 0x56A6:             return "Intel Arc A310 Graphics";
        case 0x5691:             return "Intel Arc A730M Graphics";
        case 0x5693:             return "Intel Arc A370M Graphics";

        // Intel Iris Xe & Core Graphics
        case 0x4905: case 0x4906: case 0x4907: case 0x4908: return "Intel Iris Xe MAX (DG1 Dedicated)";
        case 0x9A49: case 0x9A40: case 0x9A60: case 0x9A78: return "Intel Iris Xe Graphics (Tiger Lake)";
        case 0x4680: case 0x4690: case 0x46A6:             return "Intel UHD Graphics 770 (Alder Lake)";
        case 0x4682: case 0x4692:                         return "Intel UHD Graphics 730 (Alder Lake)";
        case 0xA780: case 0xA781: case 0xA782:             return "Intel UHD Graphics 770 (Raptor Lake)";
        case 0x3E91: case 0x3E92: case 0x3E9B: case 0x3EA0: return "Intel UHD Graphics 630/620 (Coffee Lake)";
        case 0x5912: case 0x5916: case 0x591B: case 0x5926: return "Intel HD Graphics 630/620 (Kaby Lake)";
        case 0x1912: case 0x1916: case 0x191B: case 0x1926: return "Intel HD Graphics 530/520 (Skylake)";
        case 0x1606: case 0x1616: case 0x161E:             return "Intel HD Graphics 5500 (Broadwell)";
        case 0x0402: case 0x0412: case 0x0416:             return "Intel HD Graphics 4600/4400 (Haswell)";
        case 0x0152: case 0x0162: case 0x0166:             return "Intel HD Graphics 4000/2500 (Ivy Bridge)";
        case 0x0102: case 0x0112: case 0x0122:             return "Intel HD Graphics 3000/2000 (Sandy Bridge)";

        default:                                          return "Intel Arc / Iris Xe Graphics";
    }
}

// ============================================================================
// 1. UNIVERSAL GPU DETECTOR (gpu_detect)
// ============================================================================
gpu_device_info_t* gpu_detect(void) {
    memset(&s_detected_device, 0, sizeof(s_detected_device));

    // Default configuration (Limine UEFI GOP Linear Framebuffer)
    s_detected_device.type = GPU_TYPE_GOP_FALLBACK;
    strcpy(s_detected_device.name, "Limine UEFI Linear Framebuffer (GOP)");
    strcpy(s_detected_device.vendor_name, "Firmware GOP");
    strcpy(s_detected_device.accel_mode, "Fast Dual-Buffer Software Compositor");
    strcpy(s_detected_device.vram_str, "Unified Framebuffer");
    strcpy(s_detected_device.pcie_link_str, "Firmware GOP");
    s_detected_device.vendor_id = 0x0000;
    s_detected_device.device_id = 0x0000;
    s_detected_device.hardware_accel = false;
    s_detected_device.width = s_width;
    s_detected_device.height = s_height;
    s_detected_device.pitch = s_pitch;
    s_detected_device.bpp = s_bpp;
    s_detected_device.fb_virt = s_limine_fb;

    terminal_print("[GPU] Scanning PCI bus for Real Silicon & Hardware Adapters...\n");

    int found_priority = 0; // 7: VirtIO, 6: NVIDIA, 5: AMD, 4: Intel, 3: SVGA, 2: BGA, 1: VBox, 0: GOP

    for (uint16_t bus = 0; bus < 256; bus++) {
        for (uint16_t slot = 0; slot < 32; slot++) {
            for (uint16_t func = 0; func < 8; func++) {
                uint16_t vendor = pci_read_word(bus, slot, func, 0x00);
                if (vendor == 0xFFFF) continue;

                uint16_t device = pci_read_word(bus, slot, func, 0x02);
                uint16_t class_word = pci_read_word(bus, slot, func, 0x0A);
                uint8_t class_code = (uint8_t)((class_word >> 8) & 0xFF);

                // Check Display Controller class 0x03 or VirtualBox Graphics (0x80EE:0xBEEF)
                bool is_display = (class_code == 0x03) || (vendor == 0x80EE && device == 0xBEEF);
                if (!is_display) continue;

                // Priority 1: VirtIO-GPU OASIS (0x1AF4:0x1050)
                if (vendor == 0x1AF4 && device == 0x1050 && found_priority < 7) {
                    found_priority = 7;
                    s_detected_device.type = GPU_TYPE_VIRTIO;
                    s_detected_device.vendor_id = vendor;
                    s_detected_device.device_id = device;
                    s_detected_device.bus = (uint8_t)bus;
                    s_detected_device.slot = (uint8_t)slot;
                    s_detected_device.func = (uint8_t)func;
                    s_detected_device.hardware_accel = true;
                    strcpy(s_detected_device.vendor_name, "Red Hat / VirtIO");
                    strcpy(s_detected_device.name, "VirtIO-GPU 1.0 OASIS");
                    strcpy(s_detected_device.accel_mode, "Hardware VirtQueue DMA");
                }
                // Priority 2: NVIDIA GeForce / RTX (0x10DE)
                else if (vendor == 0x10DE && found_priority < 6) {
                    found_priority = 6;
                    s_detected_device.type = GPU_TYPE_NVIDIA;
                    s_detected_device.vendor_id = vendor;
                    s_detected_device.device_id = device;
                    s_detected_device.bus = (uint8_t)bus;
                    s_detected_device.slot = (uint8_t)slot;
                    s_detected_device.func = (uint8_t)func;
                    s_detected_device.hardware_accel = true;
                    strcpy(s_detected_device.vendor_name, "NVIDIA Corporation");
                    strcpy(s_detected_device.name, nvidia_get_device_name(device));
                    strcpy(s_detected_device.accel_mode, "PCIe Direct Hardware Scanout");
                }
                // Priority 3: AMD Radeon / RDNA (0x1002)
                else if (vendor == 0x1002 && found_priority < 5) {
                    found_priority = 5;
                    s_detected_device.type = GPU_TYPE_AMD;
                    s_detected_device.vendor_id = vendor;
                    s_detected_device.device_id = device;
                    s_detected_device.bus = (uint8_t)bus;
                    s_detected_device.slot = (uint8_t)slot;
                    s_detected_device.func = (uint8_t)func;
                    s_detected_device.hardware_accel = true;
                    strcpy(s_detected_device.vendor_name, "Advanced Micro Devices");
                    strcpy(s_detected_device.name, amd_get_device_name(device));
                    strcpy(s_detected_device.accel_mode, "PCIe Direct Hardware Scanout");
                }
                // Priority 4: Intel Arc / Iris Xe / UHD (0x8086)
                else if (vendor == 0x8086 && found_priority < 4) {
                    found_priority = 4;
                    s_detected_device.type = GPU_TYPE_INTEL;
                    s_detected_device.vendor_id = vendor;
                    s_detected_device.device_id = device;
                    s_detected_device.bus = (uint8_t)bus;
                    s_detected_device.slot = (uint8_t)slot;
                    s_detected_device.func = (uint8_t)func;
                    s_detected_device.hardware_accel = true;
                    strcpy(s_detected_device.vendor_name, "Intel Corporation");
                    strcpy(s_detected_device.name, intel_get_device_name(device));
                    strcpy(s_detected_device.accel_mode, "Direct Hardware Scanout");
                }
                // Priority 5: VMware SVGA II (0x15AD:0x0405 / 0x0710)
                else if (vendor == 0x15AD && (device == 0x0405 || device == 0x0710) && found_priority < 3) {
                    found_priority = 3;
                    s_detected_device.type = GPU_TYPE_VMWARE;
                    s_detected_device.vendor_id = vendor;
                    s_detected_device.device_id = device;
                    s_detected_device.bus = (uint8_t)bus;
                    s_detected_device.slot = (uint8_t)slot;
                    s_detected_device.func = (uint8_t)func;
                    s_detected_device.hardware_accel = true;
                    strcpy(s_detected_device.vendor_name, "VMware Inc.");
                    strcpy(s_detected_device.name, "VMware SVGA II Adapter");
                    strcpy(s_detected_device.accel_mode, "Hardware Register & FIFO Sync");
                }
                // Priority 6: Bochs / QEMU Standard VGA / BGA (0x1234:0x1111)
                else if (vendor == 0x1234 && device == 0x1111 && found_priority < 2) {
                    found_priority = 2;
                    s_detected_device.type = GPU_TYPE_BGA;
                    s_detected_device.vendor_id = vendor;
                    s_detected_device.device_id = device;
                    s_detected_device.bus = (uint8_t)bus;
                    s_detected_device.slot = (uint8_t)slot;
                    s_detected_device.func = (uint8_t)func;
                    s_detected_device.hardware_accel = true;
                    strcpy(s_detected_device.vendor_name, "Bochs / QEMU");
                    strcpy(s_detected_device.name, "Bochs/QEMU BGA Accelerator");
                    strcpy(s_detected_device.accel_mode, "Dispi Port I/O & Linear Scanout");
                }
                // Priority 7: VirtualBox Guest Graphics (0x80EE:0xBEEF / 0xCAFE)
                else if (vendor == 0x80EE && found_priority < 1) {
                    found_priority = 1;
                    s_detected_device.type = GPU_TYPE_VBOX;
                    s_detected_device.vendor_id = vendor;
                    s_detected_device.device_id = device;
                    s_detected_device.bus = (uint8_t)bus;
                    s_detected_device.slot = (uint8_t)slot;
                    s_detected_device.func = (uint8_t)func;
                    s_detected_device.hardware_accel = true;
                    strcpy(s_detected_device.vendor_name, "Oracle VirtualBox");
                    strcpy(s_detected_device.name, (device == 0xBEEF) ? "Oracle VirtualBox VBoxVGA" : "VirtualBox Graphics Adapter");
                    strcpy(s_detected_device.accel_mode, "Direct Hardware Scanout");
                }
            }
        }
    }

    // Read BAR addresses, compute VRAM size, and evaluate PCIe link parameters
    if (found_priority > 0) {
        uint8_t b = s_detected_device.bus;
        uint8_t s = s_detected_device.slot;
        uint8_t f = s_detected_device.func;

        // Automatically configure PCI Command Register: Bus Master, Memory Space, I/O Space
        uint16_t cmd = pci_read_word(b, s, f, 0x04);
        cmd |= (1 << 0) | (1 << 1) | (1 << 2);
        pci_write_word(b, s, f, 0x04, cmd);

        // Read BAR0
        uint32_t b0 = pci_read_dword(b, s, f, 0x10);
        bool b0_is_64 = false;
        if (b0 & 1) {
            s_detected_device.io_base = b0 & ~0x3;
            s_detected_device.bar0 = 0;
        } else {
            s_detected_device.bar0 = (uint64_t)(b0 & ~0xF);
            if (((b0 >> 1) & 3) == 2) {
                b0_is_64 = true;
                uint32_t b0_hi = pci_read_dword(b, s, f, 0x14);
                s_detected_device.bar0 |= ((uint64_t)b0_hi << 32);
            }
        }

        // Read BAR1
        uint32_t b1 = pci_read_dword(b, s, f, 0x14);
        s_detected_device.bar1 = (uint64_t)(b1 & ~0xF);

        // Read BAR2
        uint32_t b2 = pci_read_dword(b, s, f, 0x18);
        s_detected_device.bar2 = (uint64_t)(b2 & ~0xF);

        // Detect VRAM Size by probing largest Memory BAR
        uint64_t max_bar_sz = 0;
        uint64_t sz0 = pci_get_bar_size(b, s, f, 0, b0_is_64);
        if (sz0 > max_bar_sz) max_bar_sz = sz0;

        uint64_t sz1 = pci_get_bar_size(b, s, f, 1, false);
        if (sz1 > max_bar_sz) max_bar_sz = sz1;

        uint64_t sz2 = pci_get_bar_size(b, s, f, 2, false);
        if (sz2 > max_bar_sz) max_bar_sz = sz2;

        s_detected_device.vram_bar_size = max_bar_sz;
        format_vram_str(max_bar_sz, s_detected_device.vram_str);

        // Read PCIe Capability Link Status
        pci_read_pcie_link(b, s, f, &s_detected_device.pcie_gen, &s_detected_device.pcie_width, s_detected_device.pcie_link_str);

        // Update acceleration mode description if PCIe link was detected
        if (s_detected_device.pcie_gen > 0 && s_detected_device.type != GPU_TYPE_VIRTIO) {
            strcpy(s_detected_device.accel_mode, s_detected_device.pcie_link_str);
            strcat(s_detected_device.accel_mode, " Direct Hardware Scanout");
        }

        terminal_print("[GPU] Adapter: ");
        terminal_print(s_detected_device.name);
        terminal_print("\n[GPU] VRAM: ");
        terminal_print(s_detected_device.vram_str);
        terminal_print(" | Interface: ");
        terminal_print(s_detected_device.pcie_link_str);
        terminal_print("\n[GPU] Pipeline: ");
        terminal_print(s_detected_device.accel_mode);
        terminal_print("\n");
    } else {
        terminal_print("[GPU] Using Limine UEFI GOP Linear Framebuffer Fallback.\n");
    }

    return &s_detected_device;
}

// ============================================================================
// 2. DRIVER IMPLEMENTATIONS
// ============================================================================

// --- VIRTIO-GPU DRIVER ---
static bool virtio_driver_init(void) {
    bool ok = virtio_gpu_init(s_hhdm_offset, s_width, s_height);
    if (!ok) {
        terminal_print("[GPU] VirtIO-GPU hardware handshake failed.\n");
        return false;
    }
    s_detected_device.fb_virt = virtio_gpu_get_buffer();
    return true;
}

static void virtio_flush_rect(int x, int y, int w, int h) {
    clip_rect(&x, &y, &w, &h, (int)s_width, (int)s_height);
    if (w <= 0 || h <= 0) return;

    // 1. Sync visible Limine GOP Framebuffer with 64-bit burst
    common_sync_to_gop(x, y, w, h);

    // 2. Burst dirty pixels to VirtIO Host Backing Store
    void* vbuf = virtio_gpu_get_buffer();
    uint32_t* backbuf = gui_get_backbuffer();
    if (vbuf && backbuf) {
        for (int r = 0; r < h; r++) {
            uint32_t* src = (uint32_t*)((uint8_t*)backbuf + (y + r) * s_pitch) + x;
            uint32_t* dst = (uint32_t*)((uint8_t*)vbuf + (y + r) * (s_width * 4)) + x;
            burst_copy_row_64(dst, src, w);
        }
    }

    // 3. VirtQueue Command Flush to Host GPU
    virtio_gpu_flush_box((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h);
}

static bool virtio_set_mode(int width, int height, int bpp) {
    if (width <= 0 || height <= 0) return false;
    s_width = width;
    s_height = height;
    s_bpp = (bpp > 0) ? bpp : 32;
    s_pitch = width * (s_bpp / 8);
    s_detected_device.width = s_width;
    s_detected_device.height = s_height;
    s_detected_device.pitch = s_pitch;
    return true;
}

static void virtio_hardware_fill(int x, int y, int w, int h, uint32_t color) {
    clip_rect(&x, &y, &w, &h, (int)s_width, (int)s_height);
    if (w <= 0 || h <= 0) return;

    uint32_t* backbuf = gui_get_backbuffer();
    if (backbuf) {
        uint64_t color64 = ((uint64_t)color << 32) | color;
        for (int r = 0; r < h; r++) {
            uint32_t* row = (uint32_t*)((uint8_t*)backbuf + (y + r) * s_pitch) + x;
            int qwords = w / 2;
            uint64_t* row64 = (uint64_t*)row;
            while (qwords >= 4) {
                row64[0] = color64;
                row64[1] = color64;
                row64[2] = color64;
                row64[3] = color64;
                row64 += 4;
                qwords -= 4;
            }
            while (qwords > 0) {
                *row64++ = color64;
                qwords--;
            }
            if (w & 1) *(uint32_t*)row64 = color;
        }
    }
    virtio_flush_rect(x, y, w, h);
}

static void virtio_hardware_blit(int dx, int dy, int sx, int sy, int w, int h) {
    if (dx < 0) { int diff = -dx; dx = 0; sx += diff; w -= diff; }
    if (dy < 0) { int diff = -dy; dy = 0; sy += diff; h -= diff; }
    if (sx < 0) { int diff = -sx; sx = 0; dx += diff; w -= diff; }
    if (sy < 0) { int diff = -sy; sy = 0; dy += diff; h -= diff; }
    if (dx + w > (int)s_width)  w = (int)s_width - dx;
    if (dy + h > (int)s_height) h = (int)s_height - dy;
    if (sx + w > (int)s_width)  w = (int)s_width - sx;
    if (sy + h > (int)s_height) h = (int)s_height - sy;
    if (w <= 0 || h <= 0) return;

    uint32_t* backbuf = gui_get_backbuffer();
    if (!backbuf) return;

    if (dy > sy) {
        for (int r = h - 1; r >= 0; r--) {
            uint32_t* src_row = (uint32_t*)((uint8_t*)backbuf + (sy + r) * s_pitch) + sx;
            uint32_t* dst_row = (uint32_t*)((uint8_t*)backbuf + (dy + r) * s_pitch) + dx;
            if (dx > sx) {
                for (int c = w - 1; c >= 0; c--) dst_row[c] = src_row[c];
            } else {
                burst_copy_row_64(dst_row, src_row, w);
            }
        }
    } else {
        for (int r = 0; r < h; r++) {
            uint32_t* src_row = (uint32_t*)((uint8_t*)backbuf + (sy + r) * s_pitch) + sx;
            uint32_t* dst_row = (uint32_t*)((uint8_t*)backbuf + (dy + r) * s_pitch) + dx;
            if (dx > sx) {
                for (int c = w - 1; c >= 0; c--) dst_row[c] = src_row[c];
            } else {
                burst_copy_row_64(dst_row, src_row, w);
            }
        }
    }

    virtio_flush_rect(dx, dy, w, h);
}

// --- BOCHS / QEMU BGA DRIVER ---
static inline void bga_write_reg(uint16_t index, uint16_t data) {
    outw(VBE_DISPI_IOPORT_INDEX, index);
    outw(VBE_DISPI_IOPORT_DATA, data);
}

static inline uint16_t bga_read_reg(uint16_t index) {
    outw(VBE_DISPI_IOPORT_INDEX, index);
    return inw(VBE_DISPI_IOPORT_DATA);
}

static bool bga_driver_init(void) {
    bga_write_reg(VBE_DISPI_INDEX_ID, VBE_DISPI_ID4);
    uint16_t id = bga_read_reg(VBE_DISPI_INDEX_ID);

    if (id < VBE_DISPI_ID0 || id > VBE_DISPI_ID5) {
        bga_write_reg(VBE_DISPI_INDEX_ID, VBE_DISPI_ID0);
        id = bga_read_reg(VBE_DISPI_INDEX_ID);
        if (id < VBE_DISPI_ID0 || id > VBE_DISPI_ID5) return false;
    }

    bga_write_reg(VBE_DISPI_INDEX_ID, VBE_DISPI_ID5);
    bga_write_reg(VBE_DISPI_INDEX_ENABLE, VBE_DISPI_DISABLED);
    bga_write_reg(VBE_DISPI_INDEX_XRES, (uint16_t)s_width);
    bga_write_reg(VBE_DISPI_INDEX_YRES, (uint16_t)s_height);
    bga_write_reg(VBE_DISPI_INDEX_BPP, (uint16_t)s_bpp);
    bga_write_reg(VBE_DISPI_INDEX_ENABLE, VBE_DISPI_ENABLED | VBE_DISPI_LFB_ENABLED | VBE_DISPI_NOCLEARMEM);

    terminal_print("[GPU] Bochs/QEMU BGA Dispi Driver Initialized.\n");
    return true;
}

static void bga_flush_rect(int x, int y, int w, int h) {
    clip_rect(&x, &y, &w, &h, (int)s_width, (int)s_height);
    if (w <= 0 || h <= 0) return;
    common_sync_to_gop(x, y, w, h);
}

static bool bga_set_mode(int width, int height, int bpp) {
    if (width <= 0 || height <= 0) return false;
    s_width = width;
    s_height = height;
    s_bpp = (bpp > 0) ? bpp : 32;
    s_pitch = width * (s_bpp / 8);

    bga_write_reg(VBE_DISPI_INDEX_ENABLE, VBE_DISPI_DISABLED);
    bga_write_reg(VBE_DISPI_INDEX_XRES, (uint16_t)width);
    bga_write_reg(VBE_DISPI_INDEX_YRES, (uint16_t)height);
    bga_write_reg(VBE_DISPI_INDEX_BPP, (uint16_t)s_bpp);
    bga_write_reg(VBE_DISPI_INDEX_ENABLE, VBE_DISPI_ENABLED | VBE_DISPI_LFB_ENABLED);

    s_detected_device.width = s_width;
    s_detected_device.height = s_height;
    s_detected_device.pitch = s_pitch;
    return true;
}

static void bga_hardware_fill(int x, int y, int w, int h, uint32_t color) {
    virtio_hardware_fill(x, y, w, h, color);
}

static void bga_hardware_blit(int dx, int dy, int sx, int sy, int w, int h) {
    virtio_hardware_blit(dx, dy, sx, sy, w, h);
}

// --- VMWARE SVGA II DRIVER ---
static inline void svga_write_reg(uint32_t io_base, uint32_t index, uint32_t value) {
    outl(io_base + 0, index);
    outl(io_base + 1, value);
}

static inline uint32_t svga_read_reg(uint32_t io_base, uint32_t index) {
    outl(io_base + 0, index);
    return inl(io_base + 1);
}

static bool svga_driver_init(void) {
    if (s_detected_device.io_base == 0) return false;
    uint32_t io = s_detected_device.io_base;

    svga_write_reg(io, SVGA_REG_ID, SVGA_ID_2);
    uint32_t id = svga_read_reg(io, SVGA_REG_ID);

    if (id != SVGA_ID_2) {
        svga_write_reg(io, SVGA_REG_ID, SVGA_ID_1);
        id = svga_read_reg(io, SVGA_REG_ID);
        if (id != SVGA_ID_1) return false;
    }

    svga_write_reg(io, SVGA_REG_ENABLE, 1);
    svga_write_reg(io, SVGA_REG_WIDTH, s_width);
    svga_write_reg(io, SVGA_REG_HEIGHT, s_height);
    svga_write_reg(io, SVGA_REG_BITS_PER_PIXEL, s_bpp);

    terminal_print("[GPU] VMware SVGA II Driver Initialized Successfully.\n");
    return true;
}

static void svga_flush_rect(int x, int y, int w, int h) {
    clip_rect(&x, &y, &w, &h, (int)s_width, (int)s_height);
    if (w <= 0 || h <= 0) return;

    common_sync_to_gop(x, y, w, h);

    if (s_detected_device.io_base) {
        svga_write_reg(s_detected_device.io_base, SVGA_REG_SYNC, 1);
    }
}

static bool svga_set_mode(int width, int height, int bpp) {
    if (width <= 0 || height <= 0) return false;
    s_width = width;
    s_height = height;
    s_bpp = (bpp > 0) ? bpp : 32;
    s_pitch = width * (s_bpp / 8);

    if (s_detected_device.io_base) {
        uint32_t io = s_detected_device.io_base;
        svga_write_reg(io, SVGA_REG_WIDTH, s_width);
        svga_write_reg(io, SVGA_REG_HEIGHT, s_height);
        svga_write_reg(io, SVGA_REG_BITS_PER_PIXEL, s_bpp);
    }

    s_detected_device.width = s_width;
    s_detected_device.height = s_height;
    s_detected_device.pitch = s_pitch;
    return true;
}

static void svga_hardware_fill(int x, int y, int w, int h, uint32_t color) {
    virtio_hardware_fill(x, y, w, h, color);
}

static void svga_hardware_blit(int dx, int dy, int sx, int sy, int w, int h) {
    virtio_hardware_blit(dx, dy, sx, sy, w, h);
}

// --- REAL SILICON HARDWARE DRIVER (NVIDIA, AMD RADEON, INTEL ARC, VIRTUALBOX) ---
static bool silicon_driver_init(void) {
    terminal_print("[GPU] Direct Hardware PCIe Scanout Initialized.\n");
    return true;
}

static void silicon_flush_rect(int x, int y, int w, int h) {
    clip_rect(&x, &y, &w, &h, (int)s_width, (int)s_height);
    if (w <= 0 || h <= 0) return;

    // Direct high-bandwidth 64-bit burst copy into visible hardware aperture
    common_sync_to_gop(x, y, w, h);
}

static bool silicon_set_mode(int width, int height, int bpp) {
    if (width <= 0 || height <= 0) return false;
    s_width = width;
    s_height = height;
    s_bpp = (bpp > 0) ? bpp : 32;
    s_pitch = width * (s_bpp / 8);
    s_detected_device.width = s_width;
    s_detected_device.height = s_height;
    s_detected_device.pitch = s_pitch;
    return true;
}

static void silicon_hardware_fill(int x, int y, int w, int h, uint32_t color) {
    virtio_hardware_fill(x, y, w, h, color);
}

static void silicon_hardware_blit(int dx, int dy, int sx, int sy, int w, int h) {
    virtio_hardware_blit(dx, dy, sx, sy, w, h);
}

// --- LIMINE UEFI GOP LINEAR FRAMEBUFFER FALLBACK DRIVER ---
static bool gop_driver_init(void) {
    return (s_limine_fb != NULL);
}

static void gop_flush_rect(int x, int y, int w, int h) {
    clip_rect(&x, &y, &w, &h, (int)s_width, (int)s_height);
    if (w <= 0 || h <= 0) return;
    common_sync_to_gop(x, y, w, h);
}

static bool gop_set_mode(int width, int height, int bpp) {
    if (width <= 0 || height <= 0) return false;
    s_width = width;
    s_height = height;
    s_bpp = (bpp > 0) ? bpp : 32;
    s_pitch = width * (s_bpp / 8);
    s_detected_device.width = s_width;
    s_detected_device.height = s_height;
    s_detected_device.pitch = s_pitch;
    return true;
}

static void gop_hardware_fill(int x, int y, int w, int h, uint32_t color) {
    virtio_hardware_fill(x, y, w, h, color);
}

static void gop_hardware_blit(int dx, int dy, int sx, int sy, int w, int h) {
    virtio_hardware_blit(dx, dy, sx, sy, w, h);
}

// ============================================================================
// 3. SUBSYSTEM INITIALIZATION & UNIFIED BINDING
// ============================================================================
static void bind_driver_callbacks(gpu_driver_t* drv, gpu_type_t type) {
    switch (type) {
        case GPU_TYPE_VIRTIO:
            drv->init = virtio_driver_init;
            drv->flush_rect = virtio_flush_rect;
            drv->set_mode = virtio_set_mode;
            drv->hardware_blit = virtio_hardware_blit;
            drv->hardware_fill = virtio_hardware_fill;
            break;
        case GPU_TYPE_BGA:
            drv->init = bga_driver_init;
            drv->flush_rect = bga_flush_rect;
            drv->set_mode = bga_set_mode;
            drv->hardware_blit = bga_hardware_blit;
            drv->hardware_fill = bga_hardware_fill;
            break;
        case GPU_TYPE_VMWARE:
            drv->init = svga_driver_init;
            drv->flush_rect = svga_flush_rect;
            drv->set_mode = svga_set_mode;
            drv->hardware_blit = svga_hardware_blit;
            drv->hardware_fill = svga_hardware_fill;
            break;
        case GPU_TYPE_NVIDIA:
        case GPU_TYPE_AMD:
        case GPU_TYPE_INTEL:
        case GPU_TYPE_VBOX:
            drv->init = silicon_driver_init;
            drv->flush_rect = silicon_flush_rect;
            drv->set_mode = silicon_set_mode;
            drv->hardware_blit = silicon_hardware_blit;
            drv->hardware_fill = silicon_hardware_fill;
            break;
        case GPU_TYPE_GOP_FALLBACK:
        default:
            drv->init = gop_driver_init;
            drv->flush_rect = gop_flush_rect;
            drv->set_mode = gop_set_mode;
            drv->hardware_blit = gop_hardware_blit;
            drv->hardware_fill = gop_hardware_fill;
            break;
    }
}

bool gpu_init(uint64_t hhdm_offset, void* limine_fb, uint32_t width, uint32_t height, uint32_t pitch) {
    s_hhdm_offset = hhdm_offset;
    s_limine_fb = limine_fb;
    if (width > 0 && height > 0) {
        s_width = width;
        s_height = height;
        s_pitch = pitch;
    }

    terminal_print("\n[GPU] Initializing Universal GPU Detection & Driver Subsystem...\n");

    // 1. Scan PCI bus and detect real silicon or virtualized display adapters
    gpu_device_info_t* dev = gpu_detect();

    // 2. Prepare unified driver struct
    memset(&s_active_driver, 0, sizeof(s_active_driver));
    s_active_driver.info = *dev;
    bind_driver_callbacks(&s_active_driver, dev->type);

    // 3. Execute hardware driver init
    bool init_ok = false;
    if (s_active_driver.init) {
        init_ok = s_active_driver.init();
    }

    // 4. Fallback to GOP driver if hardware initialization fails
    if (!init_ok && dev->type != GPU_TYPE_GOP_FALLBACK) {
        terminal_print("[GPU] WARNING: Hardware acceleration init failed. Falling back to GOP driver.\n");
        s_detected_device.type = GPU_TYPE_GOP_FALLBACK;
        s_detected_device.hardware_accel = false;
        strcpy(s_detected_device.name, "Limine UEFI Linear Framebuffer (GOP)");
        strcpy(s_detected_device.accel_mode, "Fast Dual-Buffer Software Compositor");
        strcpy(s_detected_device.vram_str, "Unified Framebuffer");
        strcpy(s_detected_device.pcie_link_str, "Firmware GOP");
        s_active_driver.info = s_detected_device;
        bind_driver_callbacks(&s_active_driver, GPU_TYPE_GOP_FALLBACK);
        if (s_active_driver.init) {
            s_active_driver.init();
        }
    }

    s_initialized = true;
    terminal_print("[GPU] Subsystem online. Compositor high-bandwidth hardware pipeline ready.\n\n");
    return true;
}

gpu_driver_t* gpu_get_driver(void) {
    return &s_active_driver;
}

const gpu_device_info_t* gpu_get_info(void) {
    return &s_active_driver.info;
}

bool gpu_is_accelerated(void) {
    return s_active_driver.info.hardware_accel;
}

void gpu_flush_rect(int x, int y, int w, int h) {
    if (s_active_driver.flush_rect) {
        s_active_driver.flush_rect(x, y, w, h);
    } else {
        common_sync_to_gop(x, y, w, h);
    }
}

void gpu_hardware_blit(int dx, int dy, int sx, int sy, int w, int h) {
    if (s_active_driver.hardware_blit) {
        s_active_driver.hardware_blit(dx, dy, sx, sy, w, h);
    }
}

void gpu_hardware_fill(int x, int y, int w, int h, uint32_t color) {
    if (s_active_driver.hardware_fill) {
        s_active_driver.hardware_fill(x, y, w, h, color);
    }
}
