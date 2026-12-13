.global _start
.extern kernel_main

.section .text
_start:
    /* Disable Interrupts */
    cli

    /* Segmentregister to zero */
    xor %ax, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    mov %ax, %ss

    /*  Stack-Pointer at the nd of the reservated Area */
    mov $stack_top, %rsp

    /*jumping into kernel_main */
    call kernel_main

    /* Safetynet: If C gets stopped cpu to sleep */
hlt_loop:
    hlt
    jmp hlt_loop

.section .bss
.align 16
stack_bottom:
.skip 16384
stack_top:
