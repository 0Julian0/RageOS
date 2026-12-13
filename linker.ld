OUTPUT_FORMAT(elf64-x86-64)
OUTPUT_ARCH(i386:x86-64)

ENTRY(_start)

PHDRS
{
    text PT_LOAD FLAGS(5);          /* Read + Execute */
    rodata PT_LOAD FLAGS(4);        /* Read Only */
    data PT_LOAD FLAGS(6);          /* Read + Write */
}

SECTIONS
{
    /* Higher Half Adresse */
    . = 0xffffffff80000000;

    .text : {
        *(.text .text.*)
    } : text

    . = ALIGN(0x1000);

    .rodata : {
        *(.rodata .rodata.*)
    } : rodata

    . = ALIGN(0x1000);

    .data : {
        *(.data .data.*)
    } : data


    /* Limine Requests */
    .limine_requests ALIGN(16) :
    {
        KEEP(*(.limine_requests_start))
        KEEP(*(.limine_requests))
        KEEP(*(.limine_requests_end))
    } : data


    .bss : {
        *(.bss .bss.*)
        *(COMMON)
    } : data
}