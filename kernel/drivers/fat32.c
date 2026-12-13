#include "fat32.h"
#include "/opt/limine-projekt/RageOS/kernel/drivers/ahci.h"
#include "lib/users.h"

uint32_t fat32_partition_start_lba = 0;
uint32_t fat32_sectors_per_cluster = 0;
uint32_t fat32_first_data_sector = 0;
uint32_t fat32_fat_start_sector = 0;
uint32_t fat32_root_cluster = 0;
char current_path[256] = "/";

uint32_t current_dir_cluster = 0;

/* MBR Partition Entry Structure */
typedef struct
{
    uint8_t boot_indicator;
    uint8_t starting_head;
    uint8_t starting_sector;
    uint8_t starting_cylinder;
    uint8_t partition_type; // 0x0C or 0x0B represents FAT32
    uint8_t ending_head;
    uint8_t ending_sector;
    uint8_t ending_cylinder;
    uint32_t starting_lba; // Absolute starting sector address on the drive
    uint32_t total_sectors;
} __attribute__((packed)) mbr_partition_t;

static int fat32_can_access(uint8_t fat_attr, uint8_t nt_res, user *usr, int write_requested);

int fat32_init(void)
{
    // Check if the storage driver is ready
    if (global_ahci_port == NULL)
        return 0;

    //  Allocate a DMA-aligned buffer for sector 0 (Master Boot Record)
    uint8_t *sector0 = (uint8_t *)dma_alloc(512, 16);
    if (!sector0)
        return 0;

    // Read the physical drive's absolute sector 0 into memory
    if (!ahci_read(global_ahci_port, global_ahci_port_no, 0, 1, sector0))
    {
        debug_printf("FAT32 Error: Failed to read Master Boot Record (MBR).\n");
        dma_free(sector0);
        return 0;
    }

    // Check if sector 0 is already a FAT32 VBR (partitionless / superfloppy image)
    if (sector0[82] == 'F' && sector0[83] == 'A' && sector0[84] == 'T' && sector0[85] == '3' && sector0[86] == '2')
    {
        fat32_partition_start_lba = 0;
        debug_printf("FAT32: Partitionless volume detected at LBA 0\n");
    }
    else
    {
        // The first primary partition table structure resides at byte offset 446 (0x1BE)
        mbr_partition_t *part1 = (mbr_partition_t *)&sector0[446];

        if (part1->partition_type == 0x0C || part1->partition_type == 0x0B)
        {
            fat32_partition_start_lba = part1->starting_lba; // Usually resolves to 2048
            debug_printf("MBR: FAT32 Partition detected at LBA %d\n", fat32_partition_start_lba);
        }
        else
        {
            debug_printf("MBR Warning: Type 0x%x is not recognized standard FAT32. Falling back to LBA 2048...\n", part1->partition_type);
            fat32_partition_start_lba = 2048; // Safe fallback for standard fdisk layout configurations
        }
    }

    dma_free(sector0); // Free MBR buffer

    //  Retrieve the FAT32 BIOS Parameter Block (BPB) relative to partition start
    fat32_bpb_t *bpb = (fat32_bpb_t *)dma_alloc(512, 16);
    if (!bpb)
        return 0;

    if (!ahci_read(global_ahci_port, global_ahci_port_no, fat32_partition_start_lba, 1, (uint8_t *)bpb))
    {
        debug_printf("FAT32 Error: Failed to read BPB structure at LBA %d.\n", fat32_partition_start_lba);
        dma_free(bpb);
        return 0;
    }

    // Validate the standard boot sector
    if (bpb->boot_sector_signature != 0xAA55)
    {
        debug_printf("FAT32 Error: Invalid BPB boot sector validation mark (0x%x).\n", bpb->boot_sector_signature);
        dma_free(bpb);
        return 0;
    }

    //  Calculate regional offsets
    fat32_sectors_per_cluster = bpb->sectors_per_cluster;
    fat32_root_cluster = bpb->root_cluster;
    current_dir_cluster = fat32_root_cluster; // Initialize working directory to root

    // The first FAT structure follows right after the partition's internal reserved sectors
    fat32_fat_start_sector = fat32_partition_start_lba + bpb->reserved_sector_count;

    // The actual raw data cluster storage region begins past all active allocation tables
    fat32_first_data_sector = fat32_partition_start_lba +
                              bpb->reserved_sector_count +
                              (bpb->table_count * bpb->sectors_per_fat_32);

    dma_free(bpb); // Free BPB buffer
    return 1;
}

fat32_pos_t fat32_get_position(uint32_t start_cluster, uint64_t byte_offset)
{
    fat32_pos_t pos;
    uint32_t bytes_per_cluster = fat32_sectors_per_cluster * 512;

    // Calculate how many clusters we need to jump forward in the chain
    uint32_t cluster_index_in_chain = byte_offset / bytes_per_cluster;
    uint32_t remainder_bytes = byte_offset % bytes_per_cluster;

    // Traverse the cluster chain to find the target cluster
    uint32_t current_cluster = start_cluster;
    for (uint32_t i = 0; i < cluster_index_in_chain; i++)
    {
        uint32_t next = fat32_get_next_cluster(current_cluster);

        // Check for End of Cluster Chain (EOC is typically >= 0x0FFFFFF8)
        if (next >= 0x0FFFFFF8 || next == 0)
        {
            // File needs to grow! Trigger fat32_allocate_cluster() here
            break;
        }
        current_cluster = next;
    }

    pos.cluster_number = current_cluster;

    // Determine the specific 512-byte sector inside the cluster
    uint32_t sector_in_cluster = remainder_bytes / 512;
    pos.byte_offset = remainder_bytes % 512;

    // Calculate the absolute logical block address (LBA) for the driver
    pos.sector_lba = fat32_first_data_sector +
                     ((uint64_t)(current_cluster - 2) * fat32_sectors_per_cluster) +
                     sector_in_cluster;

    return pos;
}

// Converts a normal filename/dirname (e.g. "rage.txt" into 11-byte FAT32
void fat32_to_83_name(const char *input, char *output)
{
    // Fill all 11 bytes with spaces first
    for (int i = 0; i < 11; i++)
        output[i] = ' ';

    // Special cases for "." and ".." directory entries
    if (input[0] == '.' && input[1] == '\0')
    {
        output[0] = '.';
        return;
    }
    if (input[0] == '.' && input[1] == '.' && input[2] == '\0')
    {
        output[0] = '.';
        output[1] = '.';
        return;
    }

    int i = 0; // Index for input string
    int j = 0; // Index for 11-byte output buffer

    // Copy the base name (up to 8 characters, stop at '.' or '\0')
    while (input[i] != '\0' && input[i] != '.')
    {
        if (j < 8)
        {
            char c = input[i];
            if (c >= 'a' && c <= 'z')
                c -= 32; // Convert to uppercase
            output[j++] = c;
        }
        i++;
    }

    // If there is a dot, skip it and copy the extension (up to 3 characters)
    if (input[i] == '.')
    {
        i++;   // Skip the '.'
        j = 8; // Jump to the extension section (bytes 8..10)
        while (input[i] != '\0' && j < 11)
        {
            char c = input[i];
            if (c >= 'a' && c <= 'z')
                c -= 32; // Convert to uppercase
            output[j++] = c;
            i++;
        }
    }
}

uint32_t fat32_read_file(file_descriptor_t *file, void *buffer, uint32_t size)
{
    if (!file || !buffer || size == 0)
        return 0;
    if (!(file->flags & FAT_O_RDONLY))
        return 0;

    // Do not allow reading past the end of the file
    if (file->cursor >= file->file_size)
        return 0;
    if (file->cursor + size > file->file_size)
    {
        size = file->file_size - file->cursor;
    }

    uint8_t *out_ptr = (uint8_t *)buffer;
    uint32_t bytes_read = 0;

    // Allocate a temporary 512-byte bounce buffer for sector-aligned reads
    uint8_t *sector_buf = (uint8_t *)dma_alloc(512, 16);
    if (!sector_buf)
        return 0;

    while (bytes_read < size)
    {
        // Translate the current file cursor position to hard drive coordinates
        fat32_pos_t pos = fat32_get_position(file->start_cluster, file->cursor);

        // Read the target sector from the disk
        if (!ahci_read(global_ahci_port, global_ahci_port_no, pos.sector_lba, 1, sector_buf))
        {
            break; // Disk read error occurred
        }
        __asm__ volatile("mfence" ::: "memory");

        // Calculate how many bytes we can extract from the current sector
        uint32_t sector_space = 512 - pos.byte_offset;
        uint32_t chunk = size - bytes_read;
        if (chunk > sector_space)
        {
            chunk = sector_space;
        }

        // Copy the data from the bounce buffer to the user destination buffer
        for (uint32_t i = 0; i < chunk; i++)
        {
            out_ptr[bytes_read + i] = sector_buf[pos.byte_offset + i];
        }

        // Advance both the overall progress tracking and the file handle state
        bytes_read += chunk;
        file->cursor += chunk;
    }

    dma_free(sector_buf);
    return bytes_read;
}

int fat32_read_cluster(uint32_t cluster, uint8_t *buf)
{
    if (cluster < 2)
        return 0; // Cluster 0 und 1 doesnt exists in FAT32

    // Start + (Cluster - 2) * Sektors_pro_Cluster
    uint64_t lba = fat32_first_data_sector + ((uint64_t)(cluster - 2) * fat32_sectors_per_cluster);

    // Using ahci_read-Command
    return ahci_read(global_ahci_port, global_ahci_port_no, lba, fat32_sectors_per_cluster, buf);
}

void fat32_list_root(void)
{
    if (fat32_root_cluster == 0)
    {
        debug_printf("FAT32: System nicht initialisiert!\n");
        return;
    }

    // calculates the amount of bytes from a cluster
    uint32_t cluster_size = fat32_sectors_per_cluster * 512;

    // allocate memory for the whole cluster
    uint8_t *buf = (uint8_t *)dma_alloc(cluster_size, 16);
    if (!buf)
        return;

    // reading Root-Cluster 
    if (!fat32_read_cluster(fat32_root_cluster, buf))
    {
        debug_printf("FAT32: Fehler beim Lesen des Root-Clusters.\n");
        dma_free(buf);
        return;
    }

    debug_printf("\n--- FAT32 DATEIEN IM STAMMVERZEICHNIS ---\n");

    fat32_dir_entry_t *entries = (fat32_dir_entry_t *)buf;
    uint32_t max_entries = cluster_size / sizeof(fat32_dir_entry_t);

    for (uint32_t i = 0; i < max_entries; i++)
    {
        // name starting with 0x00 -> No more files in the directory
        if (entries[i].name[0] == 0x00)
            break;

        // name starting with 0xE5 -> file was deletet / ignored
        if ((uint8_t)entries[i].name[0] == 0xE5)
            continue;

        // LFN (Long File Name) or Volume ID ignored (0x0F / 0x08)
        if (entries[i].attr == 0x0F || entries[i].attr == 0x08)
            continue;

        // formatting name
        char name[9] = {0};
        char ext[4] = {0};

        //first 8 Bytes are the name
        for (int j = 0; j < 8; j++)
        {
            if (entries[i].name[j] == ' ')
                break;
            name[j] = entries[i].name[j];
        }
        // next 3 Bytes the type of the file (txt for example)
        for (int j = 0; j < 3; j++)
        {
            if (entries[i].name[8 + j] == ' ')
                break;
            ext[j] = entries[i].name[8 + j];
        }

        // Building Cluster Number (High 16-Bit + Low 16-Bit)
        uint32_t file_cluster = ((uint32_t)entries[i].first_cluster_high << 16) | entries[i].first_cluster_low;

        if (entries[i].attr & 0x10)
        {
            // It`s a (Directory)
            debug_printf("  [DIR]  %s\n", name);
        }
        else
        {
            // It`s a File
            debug_printf("  [FILE] %s.%s  (Groesse: %d Bytes, Start-Cluster: %d)\n",
                         name, ext, entries[i].file_size, file_cluster);
        }
    }

    dma_free(buf);
}

// Checks if a file or directory with the given name already exists in the directory
int fat32_entry_exists(uint32_t dir_cluster, const char *name)
{
    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint8_t *buf = (uint8_t *)dma_alloc(cluster_size, 16);
    if (!buf)
        return 0;

    if (!fat32_read_cluster(dir_cluster, buf))
    {
        dma_free(buf);
        return 0;
    }

    char target_83[11];
    fat32_to_83_name(name, target_83);

    fat32_dir_entry_t *entries = (fat32_dir_entry_t *)buf;
    uint32_t max_entries = cluster_size / sizeof(fat32_dir_entry_t);

    for (uint32_t i = 0; i < max_entries; i++)
    {
        // End of directory reached
        if (entries[i].name[0] == 0x00)
            break;

        // Skip deleted entries and Long File Name (LFN) entries
        if ((uint8_t)entries[i].name[0] == 0xE5 || entries[i].attr == 0x0F)
            continue;

        // Compare all 11 bytes of the 8.3 name
        int match = 1;
        for (int j = 0; j < 11; j++)
        {
            if (entries[i].name[j] != target_83[j])
            {
                match = 0;
                break;
            }
        }

        if (match)
        {
            dma_free(buf);
            return 1; // Entry already exists!
        }
    }

    dma_free(buf);
    return 0; // Not found
}

uint32_t fat32_write_file(file_descriptor_t *file, const void *buffer, uint32_t size)
{
    if (!file || !buffer || size == 0)
        return 0;

    const uint8_t *in_ptr = (const uint8_t *)buffer;
    uint32_t bytes_written = 0;

    uint8_t *sector_buf = (uint8_t *)dma_alloc(512, 16);
    if (!sector_buf)
        return 0;

    uint32_t bytes_per_cluster = fat32_sectors_per_cluster * 512;

    while (bytes_written < size)
    {
        if (file->start_cluster == 0 || (file->cursor > 0 && (file->cursor % bytes_per_cluster == 0)))
        {
            uint32_t new_cluster = fat32_allocate_cluster();
            if (new_cluster == 0)
                break; //Harddrive full!

            if (file->start_cluster == 0)
            {
                file->start_cluster = new_cluster;
                file->current_cluster = new_cluster;
            }
            else
            {
                // append old and new cluster together
                if (!fat32_set_next_cluster(file->current_cluster, new_cluster))
                    break;
                file->current_cluster = new_cluster;
            }
        }

        fat32_pos_t pos = fat32_get_position(file->start_cluster, file->cursor);

        if (pos.byte_offset > 0 || (size - bytes_written) < 512)
        {
            if (!ahci_read(global_ahci_port, global_ahci_port_no, pos.sector_lba, 1, sector_buf))
                break;
            __asm__ volatile("mfence" ::: "memory");
        }

        uint32_t sector_space = 512 - pos.byte_offset;
        uint32_t chunk = size - bytes_written;
        if (chunk > sector_space)
        {
            chunk = sector_space;
        }

        for (uint32_t i = 0; i < chunk; i++)
        {
            sector_buf[pos.byte_offset + i] = in_ptr[bytes_written + i];
        }

        if (!ahci_write(global_ahci_port, global_ahci_port_no, pos.sector_lba, 1, sector_buf))
        {
            break;
        }

        bytes_written += chunk;
        file->cursor += chunk;

        if (file->cursor > file->file_size)
        {
            file->file_size = file->cursor;
        }
    }

    dma_free(sector_buf);
    return bytes_written;
}

// Find and allocate a free cluster in the FAT table
uint32_t fat32_allocate_cluster(void)
{
    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint32_t *fat_buf = (uint32_t *)dma_alloc(512, 16); // Read one FAT sector at a time
    if (!fat_buf)
        return 0;

    // Calculate where the FAT table starts (usually right after reserved sectors)
    // For MBR layouts, add your partition offset here if applicable
    uint64_t fat_start_lba = fat32_fat_start_sector; // Example: Partition LBA (2048) + Reserved Sectors (32)

    // Total number of clusters in FAT32 can be huge, we scan the first few sectors
    // Adjust loop limits based on your actual disk size (e.g., sectors_per_fat)
    for (uint32_t sector = 0; sector < 128; sector++)
    {
        if (!ahci_read(global_ahci_port, global_ahci_port_no, fat_start_lba + sector, 1, (uint8_t *)fat_buf))
        {
            dma_free(fat_buf);
            return 0;
        }

        // Each FAT sector contains 128 entries (512 bytes / 4 bytes per entry)
        for (int i = 0; i < 128; i++)
        {
            // 0x00000000 means the cluster is completely free
            if (fat_buf[i] == 0x00000000)
            {
                uint32_t free_cluster = (sector * 128) + i;

                if (free_cluster < 2)
                    continue; // Skip reserved entries (0 and 1)

                // Mark as EOC (End of Cluster Chain) -> 0x0FFFFFFF
                fat_buf[i] = 0x0FFFFFFF;

                // Write the updated FAT sector back to the disk
                ahci_write(global_ahci_port, global_ahci_port_no, fat_start_lba + sector, 1, (uint8_t *)fat_buf);

                dma_free(fat_buf);
                return free_cluster; // Return the allocated cluster number
            }
        }
    }

    dma_free(fat_buf);
    return 0; // No free cluster found (Disk full)
}

int fat32_create_file(const char *filename)
{
    if (fat32_entry_exists(current_dir_cluster, filename))
    {
        debug_printf("FAT32 Error: '%s' already exists!\n", filename);
        return 0;
    }

    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint8_t *buf = (uint8_t *)dma_alloc(cluster_size, 16);
    if (!buf)
    {
        debug_printf("DEBUG: dma_alloc in create_file fehlgeschlagen (NULL)!\n");
        return 0;
    }

    if (!fat32_read_cluster(current_dir_cluster, buf))
    {
        debug_printf("DEBUG: read_cluster in create_file fehlgeschlagen!\n");
        dma_free(buf);
        return 0;
    }

    debug_printf("DEBUG: Slot 0 in Cluster %d ist 0x%x\n", current_dir_cluster, buf[0]);

    fat32_dir_entry_t *entries = (fat32_dir_entry_t *)buf;
    uint32_t max_entries = cluster_size / sizeof(fat32_dir_entry_t);

    for (uint32_t i = 0; i < max_entries; i++)
    {
        if (entries[i].name[0] == 0x00 || (uint8_t)entries[i].name[0] == 0xE5)
        {
            uint32_t new_cluster = fat32_allocate_cluster();
            if (new_cluster == 0)
                break;

            for (int k = 0; k < 32; k++)
                ((uint8_t *)&entries[i])[k] = 0;

            fat32_to_83_name(filename, entries[i].name);

            entries[i].attr = 0x20;
            entries[i].nt_res = PERM_DEFAULT_USER;
            entries[i].first_cluster_high = (uint16_t)(new_cluster >> 16);
            entries[i].first_cluster_low = (uint16_t)(new_cluster & 0xFFFF);
            entries[i].file_size = 0;

            uint64_t lba = fat32_first_data_sector + ((uint64_t)(current_dir_cluster - 2) * fat32_sectors_per_cluster);
            if (!ahci_write(global_ahci_port, global_ahci_port_no, lba, fat32_sectors_per_cluster, buf))
            {
                dma_free(buf);
                return 0;
            }
            dma_free(buf);
            return 1;
        }
    }
    dma_free(buf);
    return 0;
}

void fat32_format_dir_name(const char *input, char *output)
{
    for (int i = 0; i < 11; i++)
        output[i] = ' ';

    // Special cases for "." and ".."
    if (input[0] == '.' && input[1] == '\0')
    {
        output[0] = '.';
        return;
    }
    if (input[0] == '.' && input[1] == '.' && input[2] == '\0')
    {
        output[0] = '.';
        output[1] = '.';
        return;
    }

    // Copy up to 8 characters and convert lowercase to uppercase
    for (int i = 0; i < 8 && input[i] != '\0'; i++)
    {
        char c = input[i];
        if (c >= 'a' && c <= 'z')
            c -= 32;
        output[i] = c;
    }
}

int fat32_create_dir(const char *dirname)
{
    if (!fat32_check_dir_access(current_dir_cluster, 1))
    {
        debug_printf("FAT32 Error: Keine Schreibrechte im aktuellen Verzeichnis!\n");
        return 0;
    }

    if (fat32_entry_exists(current_dir_cluster, dirname))
    {
        debug_printf("FAT32 Error: '%s' already exists!\n", dirname);
        return 0;
    }

    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint8_t *buf = (uint8_t *)dma_alloc(cluster_size, 16);
    if (!buf)
        return 0;

    // Read Current Directory
    if (!fat32_read_cluster(current_dir_cluster, buf))
    {
        dma_free(buf);
        return 0;
    }

    fat32_dir_entry_t *entries = (fat32_dir_entry_t *)buf;
    uint32_t max_entries = cluster_size / sizeof(fat32_dir_entry_t);

    for (uint32_t i = 0; i < max_entries; i++)
    {
        // Find an empty slot (0x00 = never used, 0xE5 = deleted)
        if (entries[i].name[0] == 0x00 || (uint8_t)entries[i].name[0] == 0xE5)
        {

            // Allocate a fresh data cluster for this new file
            uint32_t new_cluster = fat32_allocate_cluster();
            if (new_cluster == 0)
                break; // Disk Full

            // Clear and populate the 32-byte directory entry
            for (int k = 0; k < 32; k++)
                ((uint8_t *)&entries[i])[k] = 0;

            fat32_format_dir_name(dirname, entries[i].name);

            entries[i].attr = 0x10; // Directory attribute
            entries[i].nt_res = PERM_DEFAULT_USER;
            entries[i].first_cluster_high = (uint16_t)(new_cluster >> 16);
            entries[i].first_cluster_low = (uint16_t)(new_cluster & 0xFFFF);
            entries[i].file_size = 0; // Directories always have size 0

            // Write updated parent directory back to disk
            uint64_t lba = fat32_first_data_sector + ((uint64_t)(current_dir_cluster - 2) * fat32_sectors_per_cluster);
            ahci_write(global_ahci_port, global_ahci_port_no, lba, fat32_sectors_per_cluster, buf);

            // Zero out the buffer to initialize the new directory's cluster
            for (uint32_t k = 0; k < cluster_size; k++)
                buf[k] = 0;

            fat32_dir_entry_t *new_entries = (fat32_dir_entry_t *)buf;

            // Create "." entry (points to the new directory itself)
            for (int j = 0; j < 11; j++)
                new_entries[0].name[j] = ' ';
            new_entries[0].name[0] = '.';
            new_entries[0].attr = 0x10;
            new_entries[0].nt_res = PERM_DEFAULT_USER;
            new_entries[0].first_cluster_high = (uint16_t)(new_cluster >> 16);
            new_entries[0].first_cluster_low = (uint16_t)(new_cluster & 0xFFFF);

            // Create ".." entry (points to the parent directory; 0 if parent is root)
            uint32_t parent_cluster = (current_dir_cluster == fat32_root_cluster) ? 0 : current_dir_cluster;
            for (int j = 0; j < 11; j++)
                new_entries[1].name[j] = ' ';
            new_entries[1].name[0] = '.';
            new_entries[1].name[1] = '.';
            new_entries[1].attr = 0x10;
            new_entries[1].first_cluster_high = (uint16_t)(parent_cluster >> 16);
            new_entries[1].first_cluster_low = (uint16_t)(parent_cluster & 0xFFFF);

            // Write the initialized directory cluster to disk
            uint64_t new_lba = fat32_first_data_sector + ((uint64_t)(new_cluster - 2) * fat32_sectors_per_cluster);
            ahci_write(global_ahci_port, global_ahci_port_no, new_lba, fat32_sectors_per_cluster, buf);

            dma_free(buf);
            return 1; // Directory successfully created
        }
    }

    dma_free(buf);
    return 0; // Directory full
}
int fat32_change_dir(const char *dirname)
{
    debug_printf("Pfadname: %s \n", dirname);

    // Handle "/" to jump straight back to root
    if (dirname[0] == '/' && dirname[1] == '\0')
    {
        current_dir_cluster = fat32_root_cluster;
        current_path[0] = '/';
        current_path[1] = '\0';
        return 1;
    }

    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint8_t *buf = (uint8_t *)dma_alloc(cluster_size, 16);
    if (!buf)
        return 0;

    if (!fat32_read_cluster(current_dir_cluster, buf))
    {
        dma_free(buf);
        return 0;
    }

    char target_name[11];
    fat32_format_dir_name(dirname, target_name);

    fat32_dir_entry_t *entries = (fat32_dir_entry_t *)buf;
    uint32_t max_entries = cluster_size / sizeof(fat32_dir_entry_t);

    for (uint32_t i = 0; i < max_entries; i++)
    {
        if (entries[i].name[0] == 0x00)
            break;

        if ((uint8_t)entries[i].name[0] == 0xE5)
            continue;

        if (entries[i].attr & 0x10)
        {
            int match = 1;
            for (int j = 0; j < 11; j++)
            {
                if (entries[i].name[j] != target_name[j])
                {
                    match = 0;
                    break;
                }
            }

            if (match)
            {
                if (!fat32_can_access(entries[i].attr, entries[i].nt_res, active_user, 0))
                {
                    debug_printf("FAT32: Zugriff auf Verzeichnis '%s' verweigert!\n", dirname);
                    dma_free(buf);
                    return 0;
                }

                uint32_t target_cluster = ((uint32_t)entries[i].first_cluster_high << 16) | entries[i].first_cluster_low;
                if (target_cluster == 0)
                    target_cluster = fat32_root_cluster;

                current_dir_cluster = target_cluster;

                // Update current_path string
                if (dirname[0] == '.' && dirname[1] == '\0')
                {
                    // Stay in current directory (".")
                }
                else if (dirname[0] == '.' && dirname[1] == '.' && dirname[2] == '\0')
                {
                    // Go one directory up (".."): trim back to the last '/'
                    int len = 0;
                    while (current_path[len] != '\0')
                        len++;

                    while (len > 1 && current_path[len - 1] != '/')
                    {
                        len--;
                    }
                    if (len > 1)
                    {
                        len--; // Remove trailing '/' for subdirectories
                    }
                    current_path[len] = '\0';
                }
                else
                {
                    // Append "/DIRNAME" to current_path
                    int len = 0;
                    while (current_path[len] != '\0')
                        len++;

                    if (len > 1 && len < 254)
                    {
                        current_path[len++] = '/';
                    }

                    int k = 0;
                    while (dirname[k] != '\0' && len < 255)
                    {
                        char c = dirname[k++];
                        if (c >= 'a' && c <= 'z')
                            c -= 32; // Uppercase
                        current_path[len++] = c;
                    }
                    current_path[len] = '\0';
                }

                dma_free(buf);
                return 1;
            }
        }
    }

    dma_free(buf);
    return 0;
}

uint32_t fat32_get_next_cluster(uint32_t current_cluster)
{
    // Each FAT32 entry is 4 bytes. A 512-byte sector contains 128 entries.
    uint32_t fat_offset = current_cluster * 4;
    uint32_t fat_sector = fat32_fat_start_sector + (fat_offset / 512);
    uint32_t entry_offset = fat_offset % 512;

    // Allocate a temporary 512-byte DMA buffer for the FAT sector
    uint32_t *fat_buf = (uint32_t *)dma_alloc(512, 16);
    if (!fat_buf)
        return 0x0FFFFFFF; // Out of memory, treat as EOC

    // Read the specific FAT sector from the hard drive
    if (!ahci_read(global_ahci_port, global_ahci_port_no, fat_sector, 1, (uint8_t *)fat_buf))
    {
        dma_free(fat_buf);
        return 0x0FFFFFFF; // Disk read error, treat as EOC
    }

    // Force CPU to sync cache with physical RAM
    __asm__ volatile("mfence" ::: "memory");

    // Extract the entry (FAT32 ignores the high 4 bits of the 32-bit entry)
    uint32_t next_cluster = fat_buf[entry_offset / 4] & 0x0FFFFFFF;

    dma_free(fat_buf);
    return next_cluster;
}

int fat32_update_directory_entry(uint32_t directory_cluster, const char *filename, uint32_t new_size, uint32_t new_start_cluster)
{
    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint8_t *buf = (uint8_t *)dma_alloc(cluster_size, 16);
    if (!buf)
        return 0;

    // Read the current directory cluster
    if (!fat32_read_cluster(directory_cluster, buf))
    {
        dma_free(buf);
        return 0;
    }
    __asm__ volatile("mfence" ::: "memory");

    fat32_dir_entry_t *entries = (fat32_dir_entry_t *)buf;
    uint32_t max_entries = cluster_size / sizeof(fat32_dir_entry_t);

    for (uint32_t i = 0; i < max_entries; i++)
    {
        if (entries[i].name[0] == 0x00)
            break; // End of directory
        if ((uint8_t)entries[i].name[0] == 0xE5)
            continue; // Deleted entry

        char target[11];
        fat32_to_83_name(filename, target);
        // Compare the 8.3 filename (simplified layout comparison)
        if (memcmp(entries[i].name, target, 11) == 0)
        {
            // Update metadata
            entries[i].file_size = new_size;
            entries[i].first_cluster_high = (uint16_t)(new_start_cluster >> 16);
            entries[i].first_cluster_low = (uint16_t)(new_start_cluster & 0xFFFF);

            // Write the modified directory cluster back to disk
            uint64_t lba = fat32_first_data_sector + ((uint64_t)(directory_cluster - 2) * fat32_sectors_per_cluster);
            if (!ahci_write(global_ahci_port, global_ahci_port_no, lba, fat32_sectors_per_cluster, buf))
            {
                dma_free(buf);
                return 0;
            }

            dma_free(buf);
            return 1; // Successfully updated
        }
    }

    dma_free(buf);
    return 0; // File not found in directory
}

static int fat32_can_access(uint8_t fat_attr, uint8_t nt_res, user *usr, int write_requested)
{
    if (!usr)
        return 0; // no user currently logged in

    if (usr->group == RAGEGOD)
        return 1;

    if (write_requested && (fat_attr & FAT_ATTR_READ_ONLY))
        return 0;

    user_group required = write_requested
                              ? (user_group)((nt_res & PERM_WRITE_MASK) >> 2)
                              : (user_group)(nt_res & PERM_READ_MASK);

    return (usr->group <= required);
}

int fat32_check_dir_access(uint32_t dir_cluster, int write_requested)
{
    if (!active_user)
        return 0;
    if (active_user->group == RAGEGOD)
        return 1;
    if (dir_cluster == fat32_root_cluster)
        return 1; // standard is root directory

    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint8_t *buf = (uint8_t *)dma_alloc(cluster_size, 16);
    if (!buf)
        return 0;

    if (!fat32_read_cluster(dir_cluster, buf))
    {
        dma_free(buf);
        return 0;
    }

    // First Index (Index 0) in every directory is "." and holds the metadata
    fat32_dir_entry_t *entries = (fat32_dir_entry_t *)buf;
    int allowed = 0;

    if (entries[0].name[0] == '.' && entries[0].name[1] == ' ')
    {
        allowed = fat32_can_access(entries[0].attr, entries[0].nt_res, active_user, write_requested);
    }

    dma_free(buf);
    return allowed;
}

int fat32_open_file(uint32_t directory_cluster, const char *filename, file_descriptor_t *out_handle, uint8_t mode)
{
    if (!out_handle || mode == 0)
        return 0;

    char target[11];
    fat32_to_83_name(filename, target);

    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint8_t *buf = (uint8_t *)dma_alloc(cluster_size, 16);
    if (!buf)
        return 0;

    if (!fat32_read_cluster(directory_cluster, buf))
    {
        dma_free(buf);
        return 0;
    }
    __asm__ volatile("mfence" ::: "memory");

    fat32_dir_entry_t *entries = (fat32_dir_entry_t *)buf;
    uint32_t max_entries = cluster_size / sizeof(fat32_dir_entry_t);

    for (uint32_t i = 0; i < max_entries; i++)
    {
        if (entries[i].name[0] == 0x00)
            break;
        if ((uint8_t)entries[i].name[0] == 0xE5)
            continue;
        if (entries[i].attr == 0x0F || entries[i].attr == 0x08)
            continue;

        if (memcmp(entries[i].name, target, 11) == 0)
        {
            // Reading- and Writing permissions
            if ((mode & FAT_O_RDONLY) && !fat32_can_access(entries[i].attr, entries[i].nt_res, active_user, 0))
            {
                debug_printf("FAT32: Leserecht verweigert fuer '%s'!\n", filename);
                dma_free(buf);
                return 0;
            }
            if ((mode & FAT_O_WRONLY) && !fat32_can_access(entries[i].attr, entries[i].nt_res, active_user, 1))
            {
                debug_printf("FAT32: Schreibrecht verweigert fuer '%s'!\n", filename);
                dma_free(buf);
                return 0;
            }

            memcpy(out_handle->filename, entries[i].name, 11);
            out_handle->start_cluster = ((uint32_t)entries[i].first_cluster_high << 16) | entries[i].first_cluster_low;
            out_handle->current_cluster = out_handle->start_cluster;
            out_handle->file_size = entries[i].file_size;
            out_handle->cursor = 0;
            out_handle->flags = mode; // Saving current file mode

            dma_free(buf);
            return 1;
        }
    }

    dma_free(buf);
    return 0;
}

int fat32_delete_file(uint32_t directory_cluster, const char *filename)
{
    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint8_t *buf = (uint8_t *)dma_alloc(cluster_size, 16);
    if (!buf)
        return 0;

    if (!fat32_read_cluster(directory_cluster, buf))
    {
        dma_free(buf);
        return 0;
    }
    __asm__ volatile("mfence" ::: "memory");

    char target[11];
    fat32_to_83_name(filename, target);

    fat32_dir_entry_t *entries = (fat32_dir_entry_t *)buf;
    uint32_t max_entries = cluster_size / sizeof(fat32_dir_entry_t);
    int deleted_any = 0;

    for (uint32_t i = 0; i < max_entries; i++)
    {
        if (entries[i].name[0] == 0x00)
            break;

        if ((uint8_t)entries[i].name[0] == 0xE5 || entries[i].attr == 0x0F)
            continue;

        if (memcmp(entries[i].name, target, 11) == 0)
        {
            if (entries[i].attr & 0x10)
            {
                debug_printf("FAT32 Error: Cannot delete directory '%s' with delete_file.\n", filename);
                continue;
            }

            if (!fat32_can_access(entries[i].attr, entries[i].nt_res, active_user, 1))
            {
                debug_printf("FAT32 Error: Permission denied to delete '%s'.\n", filename);
                continue;
            }

            uint32_t target_cluster = ((uint32_t)entries[i].first_cluster_high << 16) | entries[i].first_cluster_low;

            // Cluster-Kette in der FAT freigeben
            while (target_cluster < 0x0FFFFFF8 && target_cluster >= 2)
            {
                uint32_t next = fat32_get_next_cluster(target_cluster) & 0x0FFFFFFF;
                fat32_set_next_cluster(target_cluster, 0x00000000);
                target_cluster = next;
            }

            // marking current entry as deleted
            entries[i].name[0] = (char)0xE5;
            deleted_any = 1;
        }
    }

    if (deleted_any)
    {
        uint64_t lba = fat32_first_data_sector + ((uint64_t)(directory_cluster - 2) * fat32_sectors_per_cluster);
        if (!ahci_write(global_ahci_port, global_ahci_port_no, lba, fat32_sectors_per_cluster, buf))
        {
            dma_free(buf);
            return 0;
        }
    }

    dma_free(buf);
    return deleted_any;
}

int fat32_is_dir_empty(uint32_t dir_cluster)
{
    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint8_t *buf = (uint8_t *)dma_alloc(cluster_size, 16);
    if (!buf)
        return 0;

    if (!fat32_read_cluster(dir_cluster, buf))
    {
        dma_free(buf);
        return 0;
    }

    fat32_dir_entry_t *entries = (fat32_dir_entry_t *)buf;
    uint32_t max_entries = cluster_size / sizeof(fat32_dir_entry_t);

    for (uint32_t i = 0; i < max_entries; i++)
    {
        // End of directory reached -> no active entries found
        if (entries[i].name[0] == 0x00)
            break;
        if ((uint8_t)entries[i].name[0] == 0xE5 || entries[i].attr == 0x0F)
            continue;

        // Allow "." and ".." entries
        if (memcmp(entries[i].name, ".          ", 11) == 0 ||
            memcmp(entries[i].name, "..         ", 11) == 0)
        {
            continue;
        }

        // Any other entry means the directory is not empty
        dma_free(buf);
        return 0;
    }

    dma_free(buf);
    return 1; // Directory is empty
}

// Deletes an empty directory from directory_cluster
int fat32_delete_dir(uint32_t directory_cluster, const char *dirname)
{
    if (!fat32_check_dir_access(directory_cluster, 1))
    {
        debug_printf("FAT32 Error: Keine Schreibrechte im Elternverzeichnis!\n");
        return 0;
    }
    // Never allow deleting "." or ".."
    if ((dirname[0] == '.' && dirname[1] == '\0') ||
        (dirname[0] == '.' && dirname[1] == '.' && dirname[2] == '\0'))
    {
        return 0;
    }

    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint8_t *buf = (uint8_t *)dma_alloc(cluster_size, 16);
    if (!buf)
        return 0;

    if (!fat32_read_cluster(directory_cluster, buf))
    {
        dma_free(buf);
        return 0;
    }

    char target[11];
    fat32_to_83_name(dirname, target);

    fat32_dir_entry_t *entries = (fat32_dir_entry_t *)buf;
    uint32_t max_entries = cluster_size / sizeof(fat32_dir_entry_t);

    for (uint32_t i = 0; i < max_entries; i++)
    {
        if (entries[i].name[0] == 0x00)
            break;

        if ((uint8_t)entries[i].name[0] == 0xE5 || entries[i].attr == 0x0F)
            continue;

        if (memcmp(entries[i].name, target, 11) == 0)
        {
            // Ensure the target is actually a directory
            if (!(entries[i].attr & 0x10))
            {
                debug_printf("FAT32 Error: '%s' is not a directory.\n", dirname);
                dma_free(buf);
                return 0;
            }

            if (!fat32_can_access(entries[i].attr, entries[i].nt_res, active_user, 1))
            {
                debug_printf("FAT32 Error: Permission denied to delete '%s'.\n", dirname);
                dma_free(buf);
                return 0;
            }

            uint32_t target_cluster = ((uint32_t)entries[i].first_cluster_high << 16) | entries[i].first_cluster_low;

            // Prevent deleting the directory we are currently standing inside!
            if (target_cluster == current_dir_cluster)
            {
                debug_printf("FAT32 Error: Cannot delete current working directory.\n");
                dma_free(buf);
                return 0;
            }

            // Check if the directory is completely empty before deleting
            if (!fat32_is_dir_empty(target_cluster))
            {
                debug_printf("FAT32 Error: Directory '%s' is not empty.\n", dirname);
                dma_free(buf);
                return 0;
            }

            // Free the directory's cluster chain in the FAT
            while (target_cluster < 0x0FFFFFF8 && target_cluster >= 2)
            {
                uint32_t next = fat32_get_next_cluster(target_cluster) & 0x0FFFFFFF;
                fat32_set_next_cluster(target_cluster, 0x00000000);
                target_cluster = next;
            }

            // Mark directory entry as deleted
            entries[i].name[0] = (char)0xE5;

            // Write modified parent directory back to disk
            uint64_t lba = fat32_first_data_sector + ((uint64_t)(directory_cluster - 2) * fat32_sectors_per_cluster);
            ahci_write(global_ahci_port, global_ahci_port_no, lba, fat32_sectors_per_cluster, buf);

            dma_free(buf);
            return 1;
        }
    }

    dma_free(buf);
    return 0;
}

int fat32_set_next_cluster(uint32_t cluster, uint32_t next_value)
{
    // Each FAT32 entry is 4 bytes. A 512-byte sector contains 128 entries.
    uint32_t fat_offset = cluster * 4;
    uint32_t fat_sector = fat32_fat_start_sector + (fat_offset / 512);
    uint32_t entry_offset = fat_offset % 512;

    // Allocate a temporary 512-byte DMA buffer for the FAT sector
    uint32_t *fat_buf = (uint32_t *)dma_alloc(512, 16);
    if (!fat_buf)
        return 0;

    // Read the existing FAT sector from the hard drive first (Read-Modify-Write)
    if (!ahci_read(global_ahci_port, global_ahci_port_no, fat_sector, 1, (uint8_t *)fat_buf))
    {
        dma_free(fat_buf);
        return 0;
    }
    __asm__ volatile("mfence" ::: "memory");

    // Update the specific entry, keeping the high 4 reserved bits intact
    uint32_t current_entry = fat_buf[entry_offset / 4];
    uint32_t reserved_bits = current_entry & 0xF0000000;

    fat_buf[entry_offset / 4] = reserved_bits | (next_value & 0x0FFFFFFF);

    // Write the modified FAT sector back to the disk
    if (!ahci_write(global_ahci_port, global_ahci_port_no, fat_sector, 1, (uint8_t *)fat_buf))
    {
        dma_free(fat_buf);
        return 0;
    }

    // Flush the CPU cache line to ensure data consistency
    uintptr_t addr = (uintptr_t)fat_buf;
    for (size_t i = 0; i < 512; i += 64)
    {
        __asm__ volatile("clflush (%0)" ::"r"(addr + i) : "memory");
    }
    __asm__ volatile("mfence" ::: "memory");

    dma_free(fat_buf);
    return 1;
}

int fat32_set_permissions(uint32_t directory_cluster, const char *name, uint8_t custom_perms, int read_only)
{
    if (!active_user || active_user->group != RAGEGOD)
        return 0;

    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint8_t *buf = (uint8_t *)dma_alloc(cluster_size, 16);
    if (!buf)
        return 0;

    if (!fat32_read_cluster(directory_cluster, buf))
    {
        dma_free(buf);
        return 0;
    }

    char target[11];
    fat32_to_83_name(name, target);

    fat32_dir_entry_t *entries = (fat32_dir_entry_t *)buf;
    uint32_t max_entries = cluster_size / sizeof(fat32_dir_entry_t);

    for (uint32_t i = 0; i < max_entries; i++)
    {
        if (entries[i].name[0] == 0x00)
            break;
        if ((uint8_t)entries[i].name[0] == 0xE5 || entries[i].attr == 0x0F)
            continue;

        if (memcmp(entries[i].name, target, 11) == 0)
        {
            entries[i].nt_res = custom_perms;

            if (read_only)
                entries[i].attr |= FAT_ATTR_READ_ONLY;
            else
                entries[i].attr &= ~FAT_ATTR_READ_ONLY;

            uint64_t lba = fat32_first_data_sector + ((uint64_t)(directory_cluster - 2) * fat32_sectors_per_cluster);
            ahci_write(global_ahci_port, global_ahci_port_no, lba, fat32_sectors_per_cluster, buf);

            //ii it is a directory also updating "."
            if (entries[i].attr & 0x10)
            {
                uint32_t sub_cluster = ((uint32_t)entries[i].first_cluster_high << 16) | entries[i].first_cluster_low;
                if (sub_cluster >= 2 && fat32_read_cluster(sub_cluster, buf))
                {
                    fat32_dir_entry_t *sub_entries = (fat32_dir_entry_t *)buf;
                    if (sub_entries[0].name[0] == '.' && sub_entries[0].name[1] == ' ')
                    {
                        sub_entries[0].nt_res = custom_perms;
                        sub_entries[0].attr = entries[i].attr;
                        uint64_t sub_lba = fat32_first_data_sector + ((uint64_t)(sub_cluster - 2) * fat32_sectors_per_cluster);
                        ahci_write(global_ahci_port, global_ahci_port_no, sub_lba, fat32_sectors_per_cluster, buf);
                    }
                }
            }

            dma_free(buf);
            return 1;
        }
    }

    dma_free(buf);
    return 0;
}

// return 1 = allowed, 0 = no permissions, -1 = not found
int fat32_check_permissions(const char *filename, int write_requested)
{
    if (!filename || !active_user)
        return 0;
        
    if ((filename[0] == '.' && filename[1] == '\0') ||
        (filename[0] == '.' && filename[1] == '.' && filename[2] == '\0'))
    {
        return 1;
    }

    uint32_t cluster_size = fat32_sectors_per_cluster * 512;
    uint8_t *buf = (uint8_t *)dma_alloc(cluster_size, 16);
    if (!buf)
        return 0;

    if (!fat32_read_cluster(current_dir_cluster, buf))
    {
        dma_free(buf);
        return 0;
    }
    __asm__ volatile("mfence" ::: "memory");

    char target[11];
    fat32_to_83_name(filename, target);

    fat32_dir_entry_t *entries = (fat32_dir_entry_t *)buf;
    uint32_t max_entries = cluster_size / sizeof(fat32_dir_entry_t);
    int result = -1; // Standard: Nicht gefunden

    for (uint32_t i = 0; i < max_entries; i++)
    {
        if (entries[i].name[0] == 0x00)
            break;

        if ((uint8_t)entries[i].name[0] == 0xE5 || entries[i].attr == 0x0F || entries[i].attr == 0x08)
            continue;

        if (memcmp(entries[i].name, target, 11) == 0)
        {
            result = fat32_can_access(entries[i].attr, entries[i].nt_res, active_user, write_requested) ? 1 : 0;
            break;
        }
    }

    dma_free(buf);
    return result;
}
