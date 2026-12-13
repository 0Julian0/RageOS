#ifndef FAT32_H
#define FAT32_H

#include <stdint.h>
#include "drivers/ahci.h"

extern uint32_t fat32_partition_start_lba; // Stores the partition offset (typically 2048)
extern uint32_t fat32_sectors_per_cluster;
extern uint32_t fat32_first_data_sector;
extern uint32_t fat32_fat_start_sector;
extern uint32_t fat32_root_cluster;
extern uint32_t current_dir_cluster;
extern char current_path[256];

// standard FAT32 attributes (for attr) 
#define FAT_ATTR_READ_ONLY 0x01

// File-Open-Mode for file_descriptor_t
#define FAT_O_RDONLY       0x01
#define FAT_O_WRONLY       0x02
#define FAT_O_RDWR         (FAT_O_RDONLY | FAT_O_WRONLY)

// RageOS Permissions
// Bits 0-1: Read (0 = RAGEGOD, 1 = RAGEMASTER, 2 = RAGEBAITER)
#define PERM_READ_GOD      (0 << 0)
#define PERM_READ_MASTER   (1 << 0)
#define PERM_READ_BAITER   (2 << 0)
#define PERM_READ_MASK     0x03

// Bits 2-3: Min group for writing
#define PERM_WRITE_GOD     (0 << 2)
#define PERM_WRITE_MASTER  (1 << 2)
#define PERM_WRITE_BAITER  (2 << 2)
#define PERM_WRITE_MASK    0x0C

#define PERM_DEFAULT_USER  (PERM_READ_BAITER | PERM_WRITE_BAITER) // Reading and Writing for everyone 
#define PERM_SYSTEM_FILE   (PERM_READ_BAITER | PERM_WRITE_GOD)    // Everyone Reading, only GOD writing
#define PERM_SECRET_FILE   (PERM_READ_GOD    | PERM_WRITE_GOD)    // Only GOD is allowed to read and write

#define FAT32_MAKE_PERMS(read_grp, write_grp) \
    (((uint8_t)(read_grp) & PERM_READ_MASK) | (((uint8_t)(write_grp) << 2) & PERM_WRITE_MASK))
    
typedef struct {
    uint8_t  bootjmp[3];            // Assembly jump instruction (typically 0xEB 0x3C 0x90)
    char     oem_name[8];           // OEM identifier string (e.g., "MSWIN4.1")
    uint16_t bytes_per_sector;      // Bytes per logical sector (almost always 512)
    uint8_t  sectors_per_cluster;   // Cluster allocation size in sectors (power of 2)
    uint16_t reserved_sector_count; // Sectors reserved before the first FAT table (often 32)
    uint8_t  table_count;           // Total number of FAT allocation tables (almost always 2)
    uint16_t root_entry_count;      // Maximum root entries. Must be 0 for FAT32
    uint16_t total_sectors_16;      // Legacy field. Must be 0 for FAT32
    uint8_t  media_type;            // Media descriptor byte (0xF8 for fixed hard disks)
    uint16_t sectors_per_fat_16;    // Legacy field. Must be 0 for FAT32
    uint16_t sectors_per_track;     // Geometry metadata for legacy CHS addressing
    uint16_t head_count;            // Geometry metadata for legacy CHS addressing
    uint32_t hidden_sectors;        // Number of preceding sectors before the partition start
    uint32_t total_sectors_32;      // Total sector count if total_sectors_16 is 0

    /* FAT32 Extended Boot Record Fields */
    uint32_t sectors_per_fat_32;    // Size of a single FAT table in sectors
    uint16_t extended_flags;        // FAT mirroring/active flags
    uint16_t fs_version;            // File system version (High byte: major, Low byte: minor)
    uint32_t root_cluster;          // Cluster number of the root directory start (usually 2)
    uint16_t fs_info;               // Sector number containing the FSINFO structure (usually 1)
    uint16_t backup_boot_sector;    // Sector number of the backup boot sector copy (usually 6)
    uint8_t  reserved[12];          // Reserved for future expansion / OS usage
    uint8_t  drive_number;          // BIOS INT 13h drive number identifier
    uint8_t  reserved1;             // Reserved byte (used for NT flags)
    uint8_t  boot_signature;        // Extended boot signature (must be 0x28 or 0x29)
    uint32_t volume_id;             // Unique volume serial number identifier
    char     volume_label[11];      // Volume partition label string padded with spaces
    char     file_system_type[8];   // Informational type string (e.g., "FAT32   ")
    
    uint8_t  boot_code[420];        // Bootloader executable bootstrap code
    uint16_t boot_sector_signature; // Valid boot sector signature marker (must be 0xAA55)
} __attribute__((packed)) fat32_bpb_t;


typedef struct {
    char     name[11];              // 8-character filename + 3-character extension
    uint8_t  attr;                  // File attributes (Read-only, Hidden, System, Volume ID, Directory, Archive)
    uint8_t  nt_res;                // Reserved for Windows NT use (case information flags)
    uint8_t  crt_time_tenth;        // File creation time millisecond fraction
    uint16_t crt_time;              // File creation time (Hour, Minute, Second)
    uint16_t crt_date;              // File creation date (Year, Month, Day)
    uint16_t lst_acc_date;          // Last accessed date (Year, Month, Day)
    uint16_t first_cluster_high;    // Upper 16 bits of the file's starting data cluster
    uint16_t wrt_time;              // Last modification/write time
    uint16_t wrt_date;              // Last modification/write date
    uint16_t first_cluster_low;     // Lower 16 bits of the file's starting data cluster
    uint32_t file_size;             // Exact size of the file in bytes (0 for directories)
} __attribute__((packed)) fat32_dir_entry_t;

/* File System API Function Prototypes */
int fat32_init(void);
void fat32_list_root(void);

typedef struct {
    char     filename[11];      // FAT32 8.3 formatted name
    uint32_t start_cluster;     // First cluster assigned to the file
    uint32_t current_cluster;   // Cached cluster where the cursor is currently pointing
    uint32_t file_size;         // Total size of the file in bytes
    uint64_t cursor;            // Current read/write byte offset pointer
    uint8_t  flags;             // Read/Write access modes
} file_descriptor_t;

typedef struct {
    uint32_t cluster_number; // The actual cluster in the chain containing the byte
    uint64_t sector_lba;     // The absolute LBA address for ahci_read/write
    uint32_t byte_offset;    // The byte index inside that 512-byte sector
} fat32_pos_t;

//Open Root Directory (Saves where the files are stored)
void fat32_list_root(void);


//Cluster Operations (Cluster = "smallest storage Unit"
int fat32_read_cluster(uint32_t cluster, uint8_t* buf);
uint32_t fat32_allocate_cluster(void);
uint32_t fat32_get_next_cluster(uint32_t current_cluster);
int fat32_set_next_cluster(uint32_t cluster, uint32_t next_value);


void fat32_to_83_name(const char *input, char *output);
int fat32_create_dir(const char *dirname);
int fat32_change_dir(const char *dirname);
int fat32_delete_dir(uint32_t directory_cluster, const char *dirname);
int fat32_is_dir_empty(uint32_t dir_cluster);
int fat32_update_directory_entry(uint32_t directory_cluster, const char* filename, uint32_t new_size, uint32_t new_start_cluster);
int fat32_entry_exists(uint32_t dir_cluster, const char *name);

//File Operations
int fat32_create_file(const char* filename);
int fat32_open_file(uint32_t directory_cluster, const char* filename, file_descriptor_t* out_handle, uint8_t mode);
uint32_t fat32_read_file(file_descriptor_t* file, void* buffer, uint32_t size);
uint32_t fat32_write_file(file_descriptor_t* file, const void* buffer, uint32_t size);
int fat32_delete_file(uint32_t directory_cluster, const char *filename);

//Perms
int fat32_check_dir_access(uint32_t dir_cluster, int write_requested);
int fat32_set_permissions(uint32_t directory_cluster, const char *name, uint8_t custom_perms, int read_only);
int fat32_check_permissions(const char *filename, int write_requested);

#endif

