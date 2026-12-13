#ifndef AHCI_H
#define AHCI_H

#include <stdint.h>

#include "/opt/limine-projekt/RageOS/kernel/memory/memory.h"
#include "/opt/limine-projekt/RageOS/kernel/lib/io.h"
#include "/opt/limine-projekt/RageOS/kernel/lib/serial.h"

#define HIGH_HALF_KERNEL 0xFFFFFFFF80000000

// AHCI PORT REGISTER OFFSETS (Padding from Start of Port Block)
#define AHCI_PORT_FB_OFFSET    0x08    // FIS Base Address (Low 32-Bit)
#define AHCI_PORT_FBU_OFFSET   0x0C    // FIS Base Address (High 32-Bit)

// BITMASKS for transfer and status
#define AHCI_FIS_TYPE_REG_H2D  0x27    // FIS-Typ: Register FIS (Host to Device)
#define AHCI_FIS_CMD_FLAG      0x80    // Bit 7: Markiert das Paket als echten Befehl
#define AHCI_LBA_MODE_FLAG     0x40    // Bit 6 in Device-Register: Aktiviert LBA-Modus

#define AHCI_CMD_WRITE         0x35    // SATA-Befehl: WRITE SECTORS EXT (LBA48)
#define AHCI_CMD_READ          0x25    // SATA-Befehl: READ SECTORS EXT (LBA48)

#define AHCI_TFD_BSY           0x80    // Bit 7 in TFD: Laufwerk beschäftigt (Busy)
#define AHCI_TFD_DRQ           0x08    // Bit 3 in TFD: Datenanforderung (Data Request)

#define DMA_POOL_SIZE   32768 //65536
#define DMA_BLOCK_SIZE  4096
#define DMA_NUM_BLOCKS  (DMA_POOL_SIZE / DMA_BLOCK_SIZE) // 8 independent 4KB slots


static uint8_t ahci_dma_pool[DMA_POOL_SIZE] __attribute__((aligned(4096)));
static uint8_t dma_block_used[DMA_NUM_BLOCKS] = {0};


extern int global_ahci_port_no;

void* dma_alloc(uint64_t size, uint64_t alignment);
void dma_free(void* ptr);

typedef struct {
    uint32_t clb; uint32_t clbu; uint32_t fb; uint32_t fbu;
    uint32_t is;  uint32_t ie;   uint32_t cmd; uint32_t reserved0;
    uint32_t tfd; uint32_t sig;  uint32_t ssts; uint32_t sctl;
    uint32_t serr; uint32_t sact; uint32_t ci;  uint32_t sntf;
    uint32_t fbs; uint32_t reserved1[11]; uint32_t vendor[4];
} __attribute__((packed)) ahci_port_t;

typedef struct {
    uint32_t cap; uint32_t ghc; uint32_t is; uint32_t pi;
    uint32_t vs;  uint32_t ccc_ctl; uint32_t ccc_pts; uint32_t em_loc;
    uint32_t em_ctl; uint32_t cap2; uint32_t bohc;
    uint8_t  reserved[0xA0 - 0x2C]; uint8_t  vendor[0x100 - 0xA0];
    ahci_port_t ports[32]; // AHCI 32 Ports
} __attribute__((packed)) ahci_hba_mem_t;

typedef struct {
    uint32_t dba; uint32_t dbau; uint32_t reserved0;
    uint32_t dbc:22; uint32_t reserved1:9; uint32_t i:1;
} __attribute__((packed)) ahci_prdt_entry_t;

typedef struct {
    uint8_t  cfis[64];
    uint8_t  acmd[16];
    uint8_t  reserved[48];
    ahci_prdt_entry_t prdt_entry[8]; // Array für bis zu 8x 4KB Pages (32 KB)
} __attribute__((packed)) ahci_command_table_t;

typedef struct {
    uint8_t  cfl:5; uint8_t  a:1; uint8_t  w:1; uint8_t  p:1;
    uint8_t  b:1;   uint8_t  c:1; uint8_t  reserved0:1; uint8_t  pmp:4;
    uint16_t prdtl; uint32_t prdbc;
    uint32_t ctba;  uint32_t ctbau; uint32_t reserved1[4];
} __attribute__((packed)) ahci_command_header_t;

// Initalising AHCI on PCI-Address
int ahci_init(uint32_t mmio_base);

//READ & WRITE

int ahci_read(volatile ahci_port_t* port, int port_no, uint64_t lba, uint32_t count, uint8_t* buf);
int ahci_write(volatile ahci_port_t* port, int port_no, uint64_t lba, uint32_t count, uint8_t* buf);

extern volatile ahci_port_t* global_ahci_port;
extern int global_ahci_port_no;



#endif
