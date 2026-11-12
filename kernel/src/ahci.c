#include "ahci.h"
#include "pci.h"
#include "terminal.h"
#include "pmm.h"
#include "vmm.h"
#include "string.h"

#define SATA_SIG_ATA    0x00000101  // SATA drive
#define SATA_SIG_ATAPI  0xEB140101  // SATAPI drive
#define SATA_SIG_SEMB   0xC33C0101  // Enclosure management bridge
#define SATA_SIG_PM     0x96690101  // Port multiplier

#define AHCI_DEV_NULL   0
#define AHCI_DEV_SATA   1
#define AHCI_DEV_SATAPI 2
#define AHCI_DEV_SEMB   3
#define AHCI_DEV_PM     4

#define HBA_PORT_IPM_ACTIVE 1
#define HBA_PORT_DET_PRESENT 3

static hba_mem_t* abar;
static uint64_t vmm_hhdm_offset;
static int active_sata_port = -1;

int ahci_get_active_port(void) {
    return active_sata_port;
}

// Check device type
static int check_type(hba_port_t *port) {
    uint32_t ssts = port->ssts;
    
    uint8_t ipm = (ssts >> 8) & 0x0F;
    uint8_t det = ssts & 0x0F;
    
    if (det != HBA_PORT_DET_PRESENT) return AHCI_DEV_NULL;
    if (ipm != HBA_PORT_IPM_ACTIVE) return AHCI_DEV_NULL;
    
    switch (port->sig) {
        case SATA_SIG_ATAPI: return AHCI_DEV_SATAPI;
        case SATA_SIG_SEMB: return AHCI_DEV_SEMB;
        case SATA_SIG_PM: return AHCI_DEV_PM;
        default: return AHCI_DEV_SATA;
    }
}

static void port_stop_cmd(hba_port_t *port) {
    // Clear ST (bit 0)
    port->cmd &= ~1;
    // Clear FRE (bit 4)
    port->cmd &= ~(1 << 4);
    
    // Wait until FR (bit 14), CR (bit 15) are cleared
    while(1) {
        if (port->cmd & (1 << 14)) continue;
        if (port->cmd & (1 << 15)) continue;
        break;
    }
}

static void port_start_cmd(hba_port_t *port) {
    // Wait until CR (bit 15) is cleared
    while (port->cmd & (1 << 15));
    // Set FRE (bit 4) and ST (bit 0)
    port->cmd |= (1 << 4);
    port->cmd |= 1;
}

static void port_rebase(hba_port_t *port, int portno) {
    (void)portno; // Mark as unused to prevent warning
    port_stop_cmd(port);
    
    // Command list offset: 1K-byte
    void* clb_phys = pmm_alloc_page();
    __builtin_memset((void*)((uint64_t)clb_phys + vmm_hhdm_offset), 0, 4096);
    port->clb = (uint32_t)(uint64_t)clb_phys;
    port->clbu = (uint32_t)((uint64_t)clb_phys >> 32);
    
    // FIS offset: 256-bytes
    void* fb_phys = pmm_alloc_page(); 
    __builtin_memset((void*)((uint64_t)fb_phys + vmm_hhdm_offset), 0, 4096);
    port->fb = (uint32_t)(uint64_t)fb_phys;
    port->fbu = (uint32_t)((uint64_t)fb_phys >> 32);
    
    // Command table offset
    hba_cmd_header_t *cmdheader = (hba_cmd_header_t*)((uint64_t)clb_phys + vmm_hhdm_offset);
    for (int i=0; i<32; i++) {
        cmdheader[i].prdtl = 8; // 8 prdt entries per command table
        void* ctba_phys = pmm_alloc_page(); 
        __builtin_memset((void*)((uint64_t)ctba_phys + vmm_hhdm_offset), 0, 4096);
        cmdheader[i].ctba = (uint32_t)(uint64_t)ctba_phys;
        cmdheader[i].ctbau = (uint32_t)((uint64_t)ctba_phys >> 32);
    }
    
    port_start_cmd(port);
}

static int find_cmdslot(hba_port_t *port) {
    // If not set in SACT and CI, the slot is free
    uint32_t slots = (port->sact | port->ci);
    for (int i=0; i<32; i++) {
        if ((slots & (1<<i)) == 0) return i;
    }
    return -1;
}

int ahci_read_sectors(uint32_t port_no, uint64_t starth, uint32_t startl, uint32_t count, void *buf) {
    if (active_sata_port == -1 || port_no != (uint32_t)active_sata_port) return 0;
    
    if (count == 0) return 0;
    
    hba_port_t *port = &abar->ports[port_no];
    
    port->is = (uint32_t)-1; // Clear pending interrupt bits
    int slot = find_cmdslot(port);
    if (slot == -1) return 0;
    
    uint64_t clb = port->clb;
    clb |= ((uint64_t)port->clbu) << 32;
    clb += vmm_hhdm_offset;
    hba_cmd_header_t *cmdheader = (hba_cmd_header_t*)clb;
    cmdheader += slot;
    cmdheader->cfl = sizeof(fis_reg_h2d_t)/sizeof(uint32_t); // Command FIS size
    cmdheader->w = 0; // Read from device
    cmdheader->prdtl = (uint16_t)((count - 1)>>3) + 1; // 8 sectors (4KB) per PRDT
    
    uint64_t ctba = cmdheader->ctba;
    ctba |= ((uint64_t)cmdheader->ctbau) << 32;
    ctba += vmm_hhdm_offset;
    hba_cmd_tbl_t *cmdtbl = (hba_cmd_tbl_t*)ctba;
    
    // Clear command table to prevent garbage FIS
    __builtin_memset(cmdtbl, 0, sizeof(hba_cmd_tbl_t) + (cmdheader->prdtl - 1) * sizeof(hba_prdt_entry_t));
    
    uint64_t buf_phys = (uint64_t)buf;
    if (buf_phys >= vmm_hhdm_offset) buf_phys -= vmm_hhdm_offset;
    
    // 4K bytes (8 sectors) per PRDT
    int i = 0;
    int sectors_left = count;
    while (sectors_left > 0) {
        cmdtbl->prdt_entry[i].dba = (uint32_t)buf_phys;
        cmdtbl->prdt_entry[i].dbau = (uint32_t)(buf_phys >> 32);
        int chunk_sectors = (sectors_left > 8) ? 8 : sectors_left;
        cmdtbl->prdt_entry[i].dbc = (chunk_sectors * 512) - 1; // Byte count - 1
        cmdtbl->prdt_entry[i].i = (sectors_left <= 8) ? 1 : 0; // Interrupt on last
        buf_phys += chunk_sectors * 512;
        sectors_left -= chunk_sectors;
        i++;
    }
    
    // Setup command
    fis_reg_h2d_t *cmdfis = (fis_reg_h2d_t*)(&cmdtbl->cfis);
    cmdfis->fis_type = FIS_TYPE_REG_H2D;
    cmdfis->c = 1; // Command
    cmdfis->command = 0xC8; // READ DMA (LBA28 fallback)
    cmdfis->lba0 = (uint8_t)startl;
    cmdfis->lba1 = (uint8_t)(startl >> 8);
    cmdfis->lba2 = (uint8_t)(startl >> 16);
    cmdfis->device = (1<<6) | ((startl >> 24) & 0x0F); // LBA mode + upper 4 bits of LBA28
    cmdfis->lba3 = 0; // Not used in LBA28
    cmdfis->lba4 = (uint8_t)starth;
    cmdfis->lba5 = (uint8_t)(starth >> 8);
    cmdfis->countl = count & 0xFF;
    cmdfis->counth = (count >> 8) & 0xFF;
    
    // Wait until port is no longer busy or DRQ
    int spin = 0;
    while ((port->tfd & (0x80 | 0x08)) && spin < 50000000) {
        spin++;
    }
    if (spin == 50000000) {
        terminal_print("[AHCI] Port is hung (BSY/DRQ) before command!\n");
        return 0;
    }
    
    // Clear pending error status (W1C - Write 1 to clear)
    port->is = (uint32_t)-1;
    port->serr = (uint32_t)-1;
    
    // Flush PCIe writes to ensure the device actually cleared the bits 
    // before we start polling for new errors!
    int flush_spin = 0;
    while ((port->is || port->serr) && flush_spin < 10000) {
        port->is = (uint32_t)-1;
        port->serr = (uint32_t)-1;
        flush_spin++;
    }
    
    // Issue command
    port->ci = 1 << slot;
    
    // Wait for completion
    int timeout = 0;
    while (1) {
        if ((port->ci & (1 << slot)) == 0) break;
        if (port->is & ((1U<<30) | (1U<<29) | (1U<<28) | (1U<<27))) {
            terminal_print("[AHCI] Read Error! port->is: ");
            char buf[16];
            uint32_t is_val = port->is;
            int idx = 0;
            for(int k=7; k>=0; k--) {
                int nib = (is_val >> (k*4)) & 0xF;
                buf[idx++] = nib < 10 ? '0'+nib : 'A'+nib-10;
            }
            buf[idx++] = '\n';
            buf[idx] = 0;
            terminal_print(buf);
            
            // Print TFD (Task File Data) to see ATA Error
            terminal_print("[AHCI] ATA Task File Data (TFD): ");
            uint32_t tfd_val = port->tfd;
            idx = 0;
            for(int k=7; k>=0; k--) {
                int nib = (tfd_val >> (k*4)) & 0xF;
                buf[idx++] = nib < 10 ? '0'+nib : 'A'+nib-10;
            }
            buf[idx++] = '\n';
            buf[idx] = 0;
            terminal_print(buf);
            return 0;
        }
        timeout++;
        if (timeout > 500000000) {
            terminal_print("[AHCI] Timeout hanging! CI bit never cleared.\n");
            return 0;
        }
    }
    return 1;
}

void ahci_init(uint64_t hhdm_offset) {
    vmm_hhdm_offset = hhdm_offset;
    uint32_t ahci_phys = 0;
    
    // Find AHCI controller
    for (uint16_t bus = 0; bus < 256; bus++) {
        for (uint16_t slot = 0; slot < 32; slot++) {
            for (uint16_t func = 0; func < 8; func++) {
                uint16_t vendor = pci_read_word(bus, slot, func, 0x00);
                if (vendor == 0xFFFF) continue;
                
                uint16_t class_word = pci_read_word(bus, slot, func, 0x0A);
                uint8_t class_code = (class_word >> 8) & 0xFF;
                uint8_t subclass = class_word & 0xFF;
                
                if (class_code == 0x01 && subclass == 0x06) {
                    // Read BAR5 (offset 0x24)
                    uint16_t bar5_low = pci_read_word(bus, slot, func, 0x24);
                    uint16_t bar5_high = pci_read_word(bus, slot, func, 0x26);
                    ahci_phys = (bar5_high << 16) | bar5_low;
                    break;
                }
            }
            if (ahci_phys) break;
        }
        if (ahci_phys) break;
    }
    
    if (ahci_phys == 0) {
        terminal_print("[AHCI] No AHCI controller found.\n");
        return;
    }
    
    terminal_print("[AHCI] Controller found. Initializing...\n");
    
    abar = (hba_mem_t*)(uint64_t)(ahci_phys + hhdm_offset);
    vmm_map_page(vmm_get_current_pml4(), (uint64_t)abar, ahci_phys, PAGE_FLAG_PRESENT | PAGE_FLAG_WRITE | (1ULL<<4));
    
    // Ensure AHCI Enable (AE) bit is set
    abar->ghc |= (1 << 31);
    
    // Find an active SATA drive
    uint32_t pi = abar->pi;
    for (int i=0; i<32; i++) {
        if (pi & 1) {
            int dt = check_type(&abar->ports[i]);
            if (dt == AHCI_DEV_SATA) {
                terminal_print("[AHCI] Found SATA drive on port ");
                // print port number
                char buf[3] = {0};
                buf[0] = '0' + (i/10);
                buf[1] = '0' + (i%10);
                terminal_print(buf);
                terminal_print("\n");
                active_sata_port = i;
                port_rebase(&abar->ports[i], i);
                break;
            }
        }
        pi >>= 1;
    }
    
    if (active_sata_port == -1) {
        terminal_print("[AHCI] No SATA drives connected.\n");
    }
}
