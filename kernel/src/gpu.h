#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// INDACOS UNIVERSAL GPU ARCHITECTURE & HIGH-BANDWIDTH ACCELERATION
// ============================================================================

// Known Hardware GPU Types (Real Silicon & Virtualized)
typedef enum {
    GPU_TYPE_NONE = 0,
    GPU_TYPE_VIRTIO,        // VirtIO-GPU OASIS (PCI 0x1AF4:0x1050) - VirtQueue DMA
    GPU_TYPE_BGA,           // Bochs / QEMU Standard VGA / BGA (PCI 0x1234:0x1111)
    GPU_TYPE_VMWARE,        // VMware SVGA II (PCI 0x15AD:0x0405) - Hardware FIFO
    GPU_TYPE_NVIDIA,        // NVIDIA GeForce RTX / TITAN / GTX (PCI 0x10DE, Class 0x03)
    GPU_TYPE_AMD,           // AMD Radeon RX / Vega / RDNA (PCI 0x1002, Class 0x03)
    GPU_TYPE_INTEL,         // Intel Arc / Iris Xe / UHD / HD (PCI 0x8086, Class 0x03)
    GPU_TYPE_VBOX,          // Oracle VirtualBox VBoxVGA (PCI 0x80EE:0xBEEF / 0xCAFE)
    GPU_TYPE_GOP_FALLBACK   // Limine UEFI Linear Framebuffer Fallback
} gpu_type_t;

// Universal Hardware GPU Telemetry & State
typedef struct {
    gpu_type_t type;
    char name[64];
    char vendor_name[32];
    char accel_mode[64];
    char vram_str[32];
    char pcie_link_str[32];
    uint16_t vendor_id;
    uint16_t device_id;
    uint8_t bus;
    uint8_t slot;
    uint8_t func;
    uint64_t bar0;
    uint64_t bar1;
    uint64_t bar2;
    uint64_t vram_bar_size;
    uint32_t io_base;
    uint32_t width;
    uint32_t height;
    uint32_t bpp;
    uint32_t pitch;
    uint8_t pcie_gen;
    uint8_t pcie_width;
    void* fb_virt;
    uint64_t fb_phys;
    bool hardware_accel;
} gpu_device_info_t;

// Unified GPU Driver Virtual Table with Hardware Acceleration Function Pointers
typedef struct gpu_driver {
    gpu_device_info_t info;
    bool (*init)(void);
    void (*flush_rect)(int x, int y, int w, int h);
    bool (*set_mode)(int width, int height, int bpp);
    void (*hardware_blit)(int dx, int dy, int sx, int sy, int w, int h);
    void (*hardware_fill)(int x, int y, int w, int h, uint32_t color);
} gpu_driver_t;

// Public Subsystem APIs
bool gpu_init(uint64_t hhdm_offset, void* limine_fb, uint32_t width, uint32_t height, uint32_t pitch);
gpu_device_info_t* gpu_detect(void);
gpu_driver_t* gpu_get_driver(void);
const gpu_device_info_t* gpu_get_info(void);
bool gpu_is_accelerated(void);

// High-Throughput Engine Hooks (64-bit Burst Accelerated)
void gpu_flush_rect(int x, int y, int w, int h);
void gpu_hardware_blit(int dx, int dy, int sx, int sy, int w, int h);
void gpu_hardware_fill(int x, int y, int w, int h, uint32_t color);
