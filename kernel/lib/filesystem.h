#ifndef FILESYSTEM_H_
#define FILESYSTEM_H_


typedef enum access_type{
    LOCKED,
    READ,
    WRITE,
    READWRITE,
    EXECUTE
} access_type;


typedef struct file {
    char *path, // path + filename
    user *owner, //owner can do everything, other users only with root rights
    access_type standard_access, //access rights for users other than the owner (and root)
    // date of creation
    // date of last modification
    char *type, //system-level files, like dirs and configs or normal user files (txt, ...)
    long long int size, // size in bytes 
    unsigned uint64_t start_address // start address in RAM, NULL if not loaded

} file;

// get volume information from driver, then read root dir-file and append it to the specified path
// on boot, use / as mount path
// directory tree is WiP
int mount(char *mount_path);
int umount(char *umount_path); 

file *get_file(char *path); //search in RAM for file. if not found, search on disk. Later: if not found create new or return NULL?


#endif //FILESYSTEM_H_