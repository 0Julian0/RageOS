#!/bin/bash

# Exit immediately if a command exits with a non-zero status
set -e

# Define paths
PROJEKT_DIR="/opt/limine-projekt/RageOS"
ISO_DIR="${PROJEKT_DIR}/iso_root"
ISO_OUT="${PROJEKT_DIR}/output/RageOS.iso"
BUILD_DIR="${PROJEKT_DIR}/build"

echo "=== Starting ISO Creation ==="

# Check if dependencies (xorriso) is installed
if ! command -v xorriso &> /dev/null; then
    echo "ERROR: xorriso is not installed! Please install it first."
    exit 1
fi

# 2. Clean temporary ISO directory
rm -rf "${ISO_DIR}"
mkdir -p "${ISO_DIR}/boot"

# =========================================================
# - RUN MAKE ONLY FOR KERNEL.ELF
# =========================================================
echo "=== Compiling Kernel via Makefile ==="
cd "${PROJEKT_DIR}"

# remove old .o files to bypass potential loops in the Makefile
rm -f "${BUILD_DIR}"/*.o "${BUILD_DIR}"/lib/*.o "${BUILD_DIR}"/memory/*.o "${BUILD_DIR}"/drivers/*.o "${BUILD_DIR}"/kernel.elf || true
mkdir -p "${BUILD_DIR}/lib" "${BUILD_DIR}/memory"

# If the Makefile gets stuck here, we fall back to alternatives or continue.
make build/kernel.elf || make kernel.elf || make || true

# stop immediately as soon as the file exists.
if [ ! -f "${BUILD_DIR}/kernel.elf" ]; then
    echo "ERROR: kernel.elf was not found in the build/ directory!"
    exit 1
fi

echo "=== Kernel built successfully! Proceeding with ISO creation ==="

# Copy critical files into the ISO directory
echo "Creating limine.conf for version 12.5.0..."
#printf "timeout: 5\ninterface_resolution: 1280x720\n\n/RageOS\n    protocol: limine\n    kernel_path: boot():/boot/kernel.elf\n    resolution: 1280x720x32\n" > "${ISO_DIR}/boot/limine.conf"

printf "timeout: 5\ninterface_resolution: 1920x1080\n\n/RageOS\n    protocol: limine\n    kernel_path: boot():/boot/kernel.elf\n    resolution: 1920x1080x32\n" > "${ISO_DIR}/boot/limine.conf"

# Copy backup config
cp "${ISO_DIR}/boot/limine.conf" "${PROJEKT_DIR}/limine.conf"

# Copy the freshly built kernel from the build/ directory
cp "${BUILD_DIR}/kernel.elf" "${ISO_DIR}/boot/"

# Copy Limine bootloader files required for the ISO
cp "${PROJEKT_DIR}/Limine/limine-bios-cd.bin" "${ISO_DIR}/boot/" 2>/dev/null || true
cp "${PROJEKT_DIR}/Limine/limine-bios.sys" "${ISO_DIR}/boot/" 2>/dev/null || true
cp "${PROJEKT_DIR}/Limine/BOOTX64.EFI" "${ISO_DIR}/boot/" 2>/dev/null || true

# Create ISO with xorriso

echo "Create ISO file with xorriso..."
cd "${ISO_DIR}"
xorriso -as mkisofs -b boot/limine-bios-cd.bin \
        -no-emul-boot -boot-load-size 4 -boot-info-table \
        --efi-boot boot/BOOTX64.EFI \
        -efi-boot-part --efi-boot-image --protective-msdos-label \
        . -o "${ISO_OUT}"

# Deploy Limine (anchoring)
echo "Embed the Limine bootloader in the ISO..."
"${PROJEKT_DIR}/Limine/limine" bios-install "${ISO_OUT}"

# Adjust permissions for the group
chown :RageOS "${ISO_OUT}" || true
chmod 770 "${ISO_OUT}" || true

echo "--------------------------------------------------"
echo "ISO SUCCESSFULLY CREATED: ${ISO_OUT}"
echo "--------------------------------------------------"

# 7. Closing old Quemu instance
echo "Closing old QEMU instance"
pkill -TERM -x qemu-kvm || true
pkill -TERM -x qemu-system-x86 || true

# Kurz warten, bis QEMU die Disk-Caches fertig geschrieben hat
while pgrep -x qemu-kvm > /dev/null || pgrep -x qemu-system-x86 > /dev/null; do
    sleep 0.2
done



#creating virutal harddrive
DISK_IMG="/opt/limine-projekt/RageOS/rageos_disk.qcow2"

if [ ! -f "$DISK_IMG" ]; then
    echo "Erstelle neue virtuelle Festplatte für RageOS..."
    
    # 1. 512MB empty file
    dd if=/dev/zero of=/home/julian/opt/limine-projekt/RageOS/rageos_disk.img bs=1M count=512

    # 2. Partition Table (MBR) and FAT32-Partition 
    echo "Partitioniere Festplatte..."
    # n -> p -> 1 -> default start (2048) -> default end
    printf "o\nn\np\n1\n2048\n\nt\nc\nw\n" | fdisk /home/julian/opt/limine-projekt/RageOS/rageos_disk.img

    # 3. Das FAT32-Filesystem at in the first sector (at Sector 2048 * 512 Bytes = 1048576 Bytes Offset)
    echo "Formatierte Partition 1 mit FAT32..."
    mkfs.vfat -F 32 --offset=2048 /home/julian/opt/limine-projekt/RageOS/rageos_disk.img

    # 4. convert into QEMU 
    qemu-img convert -f raw -O qcow2 /home/julian/opt/limine-projekt/RageOS/rageos_disk.img "$DISK_IMG"
    
    rm /home/julian/opt/limine-projekt/RageOS/rageos_disk.img
    echo "Festplatte erfolgreich mit partitioniertem FAT32-Dateisystem erstellt!"
else
    echo "Virtuelle Festplatte existiert bereits. Daten bleiben erhalten."
fi

# 8. Start OS in Background
echo "Starte RageOS in QEMU..."
/usr/libexec/qemu-kvm \
  -machine q35 \
  -cpu host \
  -smp 2 \
  -cdrom "${ISO_OUT}" \
  -drive file=/home/julian/opt/limine-projekt/RageOS/rageos_disk.qcow2,format=qcow2,if=ide,cache=writeback \
  -boot d \
  -m 1000M \
  -rtc base=localtime \
  -enable-kvm \
  -vnc 0.0.0.0:1 \
  -k de \
  -usb -device usb-tablet \
  -chardev file,id=charserial0,path=/opt/limine-projekt/RageOS/logs/qemu_kernel.log \
  -device isa-serial,chardev=charserial0,id=serial0 \
  -device bochs-display,vgamem=64M \
  -daemonize
  
echo "--> Ready! Connect to port 5901 using your VNC viewer now!"
