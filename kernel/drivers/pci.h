#ifndef PCI_H
#define PCI_H

#include <stdint.h>
#include "/opt/limine-projekt/RageOS/kernel/lib/io.h"


// I/O Ports
#define PCI_CONFIG_ADDRESS      0xCF8
#define PCI_CONFIG_DATA         0xCFC

// Register Offsets
#define FIRST_REGISTER          0x00 // Vendor ID & Device ID
#define BASE_REGISTER_5         0x24 // BAR5 (AHCI Base Memory Register)

//  Identification & class values
#define NO_DEVICE               0xFFFF
#define MASS_STORAGE_CONTROLLER 0x01
#define SATA_CONTROLLER         0x06

// Bitmask to clear the lower 4 flag bits from a memory BAR address
#define BAR_ADDRESS_MASK        0xFFFFFFF0

// Scanning PCI bus for AHCI controller and returns its physical MMIO base address (0 if not found)
uint32_t find_ahci_controller(void);

#endif // PCI_H