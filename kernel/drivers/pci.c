#include "pci.h"

// Reading 32-bit value from the PCI config space
uint32_t pci_read_config(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset)
{
    uint32_t address;
    uint32_t lbus = (uint32_t)bus;
    uint32_t lslot = (uint32_t)slot;
    uint32_t lfunc = (uint32_t)func;

    // Building the 32-bit PCI config address (Enable bit 31 = 1, 4-byte aligned offset)
    address = (uint32_t)((lbus << 16) | (lslot << 11) |
                         (lfunc << 8) | (offset & 0xFC) | ((uint32_t)0x80000000));

    // Writing target address to PCI address port, reading 32-bit result from data port
    outl(PCI_CONFIG_ADDRESS, address);
    return inl(PCI_CONFIG_DATA);
}

// Scanning ALL PCI buses/devices/functions to find an AHCI controller's Memory-Mapped I/O base address
uint32_t find_ahci_controller(void)
{
    for (uint32_t bus = 0; bus < 256; bus++)
    {
        for (uint8_t slot = 0; slot < 32; slot++)
        {
            for (uint8_t func = 0; func < 8; func++)
            {
                // Read Vendor ID & Device ID (offset 0x00) for checking if there is an active device
                uint32_t reg0 = pci_read_config(bus, slot, func, FIRST_REGISTER);

                // 0xFFFF means no device  found --> if function == 0 not interesting anymore (skipping the rest)
                if ((uint16_t)reg0 == NO_DEVICE)
                {
                    if (func == 0) break;
                    continue;
                }

                // Reading class- & Subclass Code (offset 0x08)
                uint32_t reg8 = pci_read_config(bus, slot, func, 0x08);
                uint8_t class_code = (reg8 >> 24) & 0xFF;
                uint8_t subclass = (reg8 >> 16) & 0xFF;

                // Checking if device is Mass Storage (0x01) -> SATA Controller (0x06)
                if (class_code == MASS_STORAGE_CONTROLLER && subclass == SATA_CONTROLLER)
                {
                    // Read AHCI Base Address Register 5 --> mask out the lower 4 flag bits
                    uint32_t bar5 = pci_read_config(bus, slot, func, BASE_REGISTER_5);
                    uint32_t clean_address = bar5 & ~0x0F;
                    
                    if (clean_address == 0) continue; 
                    
                    return clean_address;
                }
            }
        }
    }
    return 0; // No Controller was found
}
