#include "fat32.h"
#include "ahci.h"
#include "terminal.h"
#include "pmm.h"
#include "vmm.h"
#include "heap.h"
#include "string.h"

static uint32_t active_port = 0;
static uint32_t partition_lba_start = 0;
static fat32_bpb_t bpb;
static int fat32_initialized = 0;

static uint32_t fat_start_lba;
static uint32_t data_start_lba;
static uint32_t root_cluster;
static uint32_t cluster_size_bytes;

static void* dma_buffer_phys;
static void* dma_buffer_virt;

typedef struct {
    uint8_t status;
    uint8_t chs_first[3];
    uint8_t type;
    uint8_t chs_last[3];
    uint32_t lba_start;
    uint32_t sector_count;
} __attribute__((packed)) mbr_partition_t;

static int strncmp_space(const char* str1, const char* str2, int n) {
    for (int i=0; i<n; i++) {
        char c1 = str1[i];
        char c2 = str2[i];
        if (c1 >= 'a' && c1 <= 'z') c1 -= 32; // uppercase
        if (c2 >= 'a' && c2 <= 'z') c2 -= 32;
        if (c1 != c2) return c1 - c2;
    }
    return 0;
}

static void format_fat32_name(const char* in_name, char* out_name) {
    for (int i=0; i<11; i++) out_name[i] = ' ';
    int i = 0, j = 0;
    while (in_name[i] && in_name[i] != '.' && j < 8) {
        char c = in_name[i++];
        if (c >= 'a' && c <= 'z') c -= 32;
        out_name[j++] = c;
    }
    if (in_name[i] == '.') {
        i++;
        j = 8;
        while (in_name[i] && j < 11) {
            char c = in_name[i++];
            if (c >= 'a' && c <= 'z') c -= 32;
            out_name[j++] = c;
        }
    }
}

static void print_hex(uint32_t val) {
    char buf[16];
    buf[0] = '0'; buf[1] = 'x';
    int idx = 2;
    for(int k=7; k>=0; k--) {
        int nib = (val >> (k*4)) & 0xF;
        buf[idx++] = nib < 10 ? '0'+nib : 'A'+nib-10;
    }
    buf[idx++] = '\n';
    buf[idx] = 0;
    terminal_print(buf);
}

static uint64_t vmm_hhdm_offset;

void fat32_init(uint32_t sata_port, uint64_t hhdm_offset) {
    active_port = sata_port;
    vmm_hhdm_offset = hhdm_offset;
    
    // Allocate 1 physical page (4KB) for DMA transfers
    dma_buffer_phys = pmm_alloc_page();
    dma_buffer_virt = (void*)((uint64_t)dma_buffer_phys + hhdm_offset);
    
    // Read LBA 0 (Could be MBR or BPB directly)
    if (!ahci_read_sectors(active_port, 0, 0, 1, dma_buffer_phys)) {
        terminal_print("[FAT32] Failed to read LBA 0.\n");
        return;
    }
    
    uint8_t* sector = (uint8_t*)dma_buffer_virt;
    mbr_partition_t* part = (mbr_partition_t*)(sector + 0x1BE);
    
    terminal_print("[FAT32] MBR Partition Types: ");
    for (int i=0; i<4; i++) {
        print_hex(part[i].type);
    }
    
    // Check if partition 1 is a valid FAT partition
    int found_part = -1;
    for (int i=0; i<4; i++) {
        uint8_t t = part[i].type;
        if (t == 0x0B || t == 0x0C || t == 0x06 || t == 0x0E || t == 0x01 || t == 0x04 || t == 0xEF) {
            found_part = i;
            break;
        }
    }
    
    if (found_part != -1) {
        partition_lba_start = part[found_part].lba_start;
        terminal_print("[FAT32] Found FAT partition at LBA: ");
        print_hex(partition_lba_start);
        if (!ahci_read_sectors(active_port, 0, partition_lba_start, 1, dma_buffer_phys)) {
            terminal_print("[FAT32] Failed to read BPB.\n");
            return;
        }
    } else {
        terminal_print("[FAT32] No partition table found, assuming raw BPB at LBA 0...\n");
        partition_lba_start = 0;
    }
    
    // Copy BPB
    __builtin_memcpy(&bpb, dma_buffer_virt, sizeof(fat32_bpb_t));
    
    fat_start_lba = partition_lba_start + bpb.reserved_sectors;
    uint32_t fat_size = bpb.sectors_per_fat_16;
    if (fat_size == 0) fat_size = bpb.sectors_per_fat_32; // FAT32 fallback
    
    uint32_t root_dir_sectors = (bpb.dir_entries * 32 + bpb.bytes_per_sector - 1) / bpb.bytes_per_sector;
    uint32_t root_dir_lba = fat_start_lba + (bpb.fat_count * fat_size);
    data_start_lba = root_dir_lba + root_dir_sectors;
    
    root_cluster = bpb.root_cluster; // Only valid for FAT32
    cluster_size_bytes = bpb.sectors_per_cluster * bpb.bytes_per_sector;
    
    terminal_print("[FAT32] BPB Parse:\n");
    if (bpb.dir_entries == 0) terminal_print("  Type: FAT32\n");
    else terminal_print("  Type: FAT12/16\n");
    
    terminal_print("[FAT32] Filesystem initialized successfully.\n");
    fat32_initialized = 1;
}

static uint32_t fat_get_next_cluster(uint32_t cluster) {
    uint32_t fat_offset = cluster * (bpb.dir_entries == 0 ? 4 : 2); // FAT32=4 bytes, FAT16=2 bytes
    uint32_t fat_sector = fat_start_lba + (fat_offset / bpb.bytes_per_sector);
    uint32_t ent_offset = fat_offset % bpb.bytes_per_sector;
    
    ahci_read_sectors(active_port, 0, fat_sector, 1, dma_buffer_phys);
    
    if (bpb.dir_entries == 0) {
        // FAT32
        uint32_t next = *(uint32_t*)((uint8_t*)dma_buffer_virt + ent_offset);
        return next & 0x0FFFFFFF;
    } else {
        // FAT16
        uint16_t next = *(uint16_t*)((uint8_t*)dma_buffer_virt + ent_offset);
        return (next == 0xFFFF) ? 0x0FFFFFFF : next;
    }
}

static uint32_t lba_from_cluster(uint32_t cluster) {
    return data_start_lba + ((cluster - 2) * bpb.sectors_per_cluster);
}

void* fat32_read_file(const char* filename, uint32_t* out_size) {
    if (!fat32_initialized) return NULL;
    char formatted_name[11];
    format_fat32_name(filename, formatted_name);
    
    fat32_dir_t* found_dir = NULL;
    fat32_dir_t dir_copy;
    
    if (bpb.dir_entries != 0) {
        // FAT16 Root Directory (Fixed contiguous sectors)
        uint32_t fat_size = bpb.sectors_per_fat_16;
        uint32_t root_dir_lba = fat_start_lba + (bpb.fat_count * fat_size);
        uint32_t root_dir_sectors = (bpb.dir_entries * 32 + bpb.bytes_per_sector - 1) / bpb.bytes_per_sector;
        
        
        for (uint32_t s = 0; s < root_dir_sectors; s++) {
            ahci_read_sectors(active_port, 0, root_dir_lba + s, 1, dma_buffer_phys);
            fat32_dir_t* dirs = (fat32_dir_t*)dma_buffer_virt;
            int entries = bpb.bytes_per_sector / sizeof(fat32_dir_t);
            
            for (int i=0; i<entries; i++) {
                if (dirs[i].name[0] == 0x00) continue; // Don't break, just in case
                if (dirs[i].name[0] == (char)0xE5) continue;
                if (dirs[i].attributes == 0x0F) continue;
                if (dirs[i].attributes & 0x08) continue;
                
                char debug_name[12] = {0};
                __builtin_memcpy(debug_name, dirs[i].name, 11);
                
                if (strncmp_space(dirs[i].name, formatted_name, 11) == 0) {
                    __builtin_memcpy(&dir_copy, &dirs[i], sizeof(fat32_dir_t));
                    found_dir = &dir_copy;
                    goto search_done;
                }
            }
        }
    } else {
        // FAT32 Root Directory (Cluster chain)
        uint32_t current_cluster = root_cluster;
        while (current_cluster < 0x0FFFFFF8) {
            uint32_t lba = lba_from_cluster(current_cluster);
            ahci_read_sectors(active_port, 0, lba, bpb.sectors_per_cluster, dma_buffer_phys);
            
            fat32_dir_t* dirs = (fat32_dir_t*)dma_buffer_virt;
            int entries = cluster_size_bytes / sizeof(fat32_dir_t);
            
            for (int i=0; i<entries; i++) {
                if (dirs[i].name[0] == 0x00) goto search_done;
                if (dirs[i].name[0] == (char)0xE5) continue;
                if (dirs[i].attributes == 0x0F) continue;
                if (dirs[i].attributes & 0x08) continue;
                
                if (strncmp_space(dirs[i].name, formatted_name, 11) == 0) {
                    __builtin_memcpy(&dir_copy, &dirs[i], sizeof(fat32_dir_t));
                    found_dir = &dir_copy;
                    goto search_done;
                }
            }
            current_cluster = fat_get_next_cluster(current_cluster);
        }
    }

search_done:
    if (!found_dir) {
        return NULL;
    }
    
    uint32_t file_cluster = ((uint32_t)found_dir->cluster_high << 16) | found_dir->cluster_low;
    // FAT16 only uses cluster_low
    if (bpb.dir_entries != 0) file_cluster = found_dir->cluster_low;
    
    uint32_t file_size = found_dir->size;
    if (out_size) *out_size = file_size;
    
    void* file_buf = kmalloc(file_size + cluster_size_bytes);
    uint8_t* ptr = (uint8_t*)file_buf;
    uint32_t bytes_read = 0;
    
    while (file_cluster < 0x0FFFFFF8 && bytes_read < file_size) {
        uint32_t lba = lba_from_cluster(file_cluster);
        ahci_read_sectors(active_port, 0, lba, bpb.sectors_per_cluster, dma_buffer_phys);
        
        uint32_t to_copy = cluster_size_bytes;
        if (bytes_read + to_copy > file_size) to_copy = file_size - bytes_read;
        
        __builtin_memcpy(ptr, dma_buffer_virt, to_copy);
        ptr += to_copy;
        bytes_read += to_copy;
        
        file_cluster = fat_get_next_cluster(file_cluster);
    }
    
    return file_buf;
}
