#include "ahci.h"
#include "limine.h"

volatile ahci_port_t *global_ahci_port = NULL;
int global_ahci_port_no = -1;

// Requesting kernels physical and virtual base address
static volatile struct limine_executable_address_request exec_address_request = {
    .id = LIMINE_EXECUTABLE_ADDRESS_REQUEST_ID,
    .revision = 0};

// Higher-Half Direct Mapping Request
static volatile struct limine_hhdm_request hhdm_request = {
    .id = LIMINE_HHDM_REQUEST_ID,
    .revision = 0};

// Buffer for Hardware-Tables
static ahci_command_header_t *cmd_list = NULL;
static uint8_t *received_fis = NULL;
static ahci_command_table_t *ahci_cmd_table  = NULL;

// Static Memory Pool (For Malloc like Allocation) (when changed also variable in Header file is required "DMA_POOL_SIZE"  (has to be the same))
__attribute__((aligned(4096))) static uint8_t ahci_dma_pool[32768];
//__attribute__((aligned(4096))) static uint8_t ahci_dma_pool[65536];
static size_t ahci_pool_index = 0;

static size_t ahci_last_alloc_size = 0;

void *dma_alloc(size_t size, size_t alignment)
{
    (void)alignment; // Every 4KB slot aligned up to 4096 bytes

    size_t blocks_needed = (size + DMA_BLOCK_SIZE - 1) / DMA_BLOCK_SIZE;
    if (blocks_needed == 0)
        blocks_needed = 1;
    if (blocks_needed > DMA_NUM_BLOCKS)
        return NULL;

    for (size_t i = 0; i <= DMA_NUM_BLOCKS - blocks_needed; i++)
    {
        int free_found = 1;
        for (size_t j = 0; j < blocks_needed; j++)
        {
            if (dma_block_used[i + j])
            {
                free_found = 0;
                break;
            }
        }

        if (free_found)
        {
            dma_block_used[i] = (uint8_t)blocks_needed;
            for (size_t j = 1; j < blocks_needed; j++)
            {
                dma_block_used[i + j] = 0xFF;
            }
            return &ahci_dma_pool[i * DMA_BLOCK_SIZE];
        }
    }
    debug_printf("ERROR: AHCI DMA-Pool full!\n");
    return NULL;
}

void dma_free(void *ptr)
{
    if (!ptr)
        return;

    size_t ptr_addr = (size_t)ptr;
    size_t pool_start = (size_t)ahci_dma_pool;

    if (ptr_addr >= pool_start && ptr_addr < pool_start + DMA_POOL_SIZE)
    {
        size_t block_idx = (ptr_addr - pool_start) / DMA_BLOCK_SIZE;
        uint8_t count = dma_block_used[block_idx];
        if (count > 0 && count != 0xFF)
        {
            for (size_t j = 0; j < count && (block_idx + j) < DMA_NUM_BLOCKS; j++)
            {
                dma_block_used[block_idx + j] = 0;
            }
        }
    }
}

// Addres-Translation  (virutal adresses to physical ones)
uint64_t virtual_to_physical(void *virtual_addr)
{
    if (exec_address_request.response != NULL)
    {
        uint64_t virt_base = exec_address_request.response->virtual_base;
        uint64_t phys_base = exec_address_request.response->physical_base;

        if ((uintptr_t)virtual_addr >= virt_base)
        {
            return (uint64_t)((uintptr_t)virtual_addr - virt_base + phys_base);
        }
    }

    if (hhdm_request.response != NULL)
    {
        return (uint64_t)((uintptr_t)virtual_addr - hhdm_request.response->offset);
    }

    if ((uintptr_t)virtual_addr >= HIGH_HALF_KERNEL)
    {
        return (uint64_t)((uintptr_t)virtual_addr - HIGH_HALF_KERNEL);
    }
    return (uint64_t)(uintptr_t)virtual_addr;
}

// Finding first free AHCI command slot
int ahci_find_cmdslot(volatile ahci_port_t *port)
{
    uint32_t slots = (port->ci | port->sact);
    for (int i = 0; i < 32; i++)
    {
        if ((slots & (1 << i)) == 0)
            return i;
    }
    return -1;
}

int ahci_dma_transfer(volatile ahci_port_t *port, int port_no, uint64_t lba, uint32_t count, void *buf, int is_write)
{
    port->is = 0xFFFF;
    int slot = 0;

    volatile ahci_command_header_t *cmdhdr = &cmd_list[port_no];
    cmdhdr->cfl = 5;
    cmdhdr->w = is_write ? 1 : 0;

    volatile ahci_command_table_t *cmdtbl = &ahci_cmd_table [port_no];
    uint8_t *byte_ptr = (uint8_t *)cmdtbl;
    for (size_t k = 0; k < sizeof(ahci_command_table_t); k++)
    {
        byte_ptr[k] = 0;
    }

    // Split transfer at 4KB page boundaries to prevent physical memory overwrites
    uint32_t bytes_remaining = count * 512;
    uint8_t *curr_buf = (uint8_t *)buf;
    int prdt_index = 0;
    uint64_t buf_phys = virtual_to_physical(buf);

    while (bytes_remaining > 0)
    {
        if (prdt_index >= 8)
        {
            debug_printf("AHCI ERROR: Transfer exceeds max PRDT entries (8)!\n");
            return 0;
        }

        uint64_t phys = virtual_to_physical(curr_buf);
        uint32_t offset_in_page = (uint32_t)(phys & 0xFFF);
        uint32_t chunk_size = 4096 - offset_in_page;
        if (chunk_size > bytes_remaining)
        {
            chunk_size = bytes_remaining;
        }

        cmdtbl->prdt_entry[prdt_index].dba = (uint32_t)phys;
        cmdtbl->prdt_entry[prdt_index].dbau = (uint32_t)(phys >> 32);
        cmdtbl->prdt_entry[prdt_index].dbc = chunk_size - 1;
        cmdtbl->prdt_entry[prdt_index].i = (bytes_remaining == chunk_size) ? 1 : 0;

        curr_buf += chunk_size;
        bytes_remaining -= chunk_size;
        prdt_index++;
    }

    cmdhdr->prdtl = prdt_index; // Set the actual number of PRDT entries used

    volatile uint8_t *fis = (volatile uint8_t *)cmdtbl->cfis;
    fis[0] = AHCI_FIS_TYPE_REG_H2D;
    fis[1] = AHCI_FIS_CMD_FLAG;
    fis[2] = is_write ? AHCI_CMD_WRITE : AHCI_CMD_READ;

    fis[4] = (uint8_t)lba;
    fis[5] = (uint8_t)(lba >> 8);
    fis[6] = (uint8_t)(lba >> 16);
    fis[7] = AHCI_LBA_MODE_FLAG;

    fis[8] = (uint8_t)(lba >> 24);
    fis[9] = (uint8_t)(lba >> 32);
    fis[10] = (uint8_t)(lba >> 40);

    fis[12] = (uint8_t)count;
    fis[13] = (uint8_t)(count >> 8);

    __asm__ volatile("mfence" ::: "memory");

    // Debugging
    uint64_t check_clb = ((uint64_t)port->clbu << 32) | port->clb;
    uint64_t check_ctba = ((uint64_t)cmdhdr->ctbau << 32) | cmdhdr->ctba;

    debug_printf("AHCI HARDWARE-DEBUG:\n");
    debug_printf("  -> Command List Phys:  0x%llx\n", check_clb);
    debug_printf("  -> Command Table Phys: 0x%llx\n", check_ctba);
    debug_printf("  -> Daten-Puffer Phys:  0x%llx\n", buf_phys);

    volatile uint32_t spin = 0;
    while ((port->tfd & (AHCI_FIS_CMD_FLAG | AHCI_PORT_FB_OFFSET)))
    {
        spin++;
        if (spin > 1000000)
        {
            debug_printf("AHCI ERROR: Harddrive blocked (tfd: 0x%x)\n", port->tfd);
            return 0;
        }
    }

    // Send instruction
    port->ci = (1 << slot);

    spin = 0;
    while (1)
    {
        uint32_t ci_status = port->ci;
        if ((ci_status & (1 << slot)) == 0)
        {
            break;
        }

        if (port->is & (1 << 30))
        {
            debug_printf("AHCI ABBRUCH: DMA-Fehler!\n");
            return 0;
        }

        spin++;
        if (spin > 2000000)
        {
            debug_printf("AHCI TIMEOUT! (ci: 0x%x, tfd: 0x%x)\n", port->ci, port->tfd);
            return 0;
        }
        __asm__ volatile("pause" ::: "memory");
    }

    return 1;
}

void ahci_port_configure(volatile ahci_port_t *port, int port_no)
{
    port->cmd &= ~0x0001; // ST (Start)
    port->cmd &= ~0x0010; // FRE (FIS Receive)
    while (port->cmd & 0x4000 || port->cmd & 0x8000)
        ; // Wait to Idle

    // Clearing Buffer for port
    memset((void *)&cmd_list[port_no], 0, sizeof(ahci_command_header_t));
    memset((void *)(received_fis + (port_no * 256)), 0, 256);
    memset((void *)&ahci_cmd_table [port_no], 0, sizeof(ahci_command_table_t));

    // Physical adress to Hardware
    uint64_t clb_phys = virtual_to_physical(&cmd_list[port_no]);
    port->clb = (uint32_t)clb_phys;
    port->clbu = (uint32_t)(clb_phys >> 32);

    uint64_t fb_phys = virtual_to_physical(received_fis + (port_no * 256));
    port->fb = (uint32_t)fb_phys;
    port->fbu = (uint32_t)(fb_phys >> 32);

    uint64_t ctba_phys = virtual_to_physical(&ahci_cmd_table [port_no]);
    cmd_list[port_no].ctba = (uint32_t)ctba_phys;
    cmd_list[port_no].ctbau = (uint32_t)(ctba_phys >> 32);
    cmd_list[port_no].cfl = 5;
    cmd_list[port_no].prdtl = 1;

    while (port->cmd & 0x8000)
        ;
    port->cmd |= 0x0010; // FRE start
    port->cmd |= 0x0001; // ST start
}

int ahci_init(uint32_t mmio_base)
{
    // Request memory space for command lists from the pool
    if (cmd_list == NULL)
    {
        cmd_list = (ahci_command_header_t *)dma_alloc(sizeof(ahci_command_header_t) * 32, 1024);
        received_fis = (uint8_t *)dma_alloc(256 * 32, 256);
        ahci_cmd_table  = (ahci_command_table_t *)dma_alloc(sizeof(ahci_command_table_t) * 32, 128);
    }

    // Make the MMIO address readable Limine HHDM offset
    uint64_t virtual_mmio = (uint64_t)mmio_base;
    if (hhdm_request.response != NULL)
    {
        virtual_mmio += hhdm_request.response->offset;
    }

    volatile ahci_hba_mem_t *hba = (volatile ahci_hba_mem_t *)(uintptr_t)virtual_mmio;
    debug_printf("AHCI Version: %x.%x\n", hba->vs >> 16, hba->vs & 0xFFFF);

    // Scanning all 32 ports for hard drive
    uint32_t pi = hba->pi;
    for (int i = 0; i < 32; i++)
    {
        if (pi & (1 << i))
        {
            volatile ahci_port_t *port = &hba->ports[i];
            uint8_t det = port->ssts & 0x0F;

            if (det == 3)
            {
                if (port->sig == 0x00000101)
                { // SATA signature
                    debug_printf("SATA-Festplatte an Port %d gefunden!\n", i);
                    ahci_port_configure(port, i);
                    debug_printf("Port %d erfolgreich konfiguriert!\n", i);

                    // Register the drive globally for the FAT32 driver
                    global_ahci_port = (ahci_port_t *)port;
                    global_ahci_port_no = i;

                    return 1; // SUCCESS: Tell kernel_main that the drive is ready
                }
            }
        }
    }

    return 0; // FAILURE: No compatible drive found on any active port
}

int ahci_read(volatile ahci_port_t *port, int port_no, uint64_t lba, uint32_t count, uint8_t *buf)
{
    return ahci_dma_transfer(port, port_no, lba, count, buf, 0);
}

int ahci_write(volatile ahci_port_t *port, int port_no, uint64_t lba, uint32_t count, uint8_t *buf)
{
    return ahci_dma_transfer(port, port_no, lba, count, buf, 1);
}
