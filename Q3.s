@ main(void) is not used: this image enters at _start.
        .syntax unified
        .cpu cortex-m0
        .thumb

        .section .vectors, "a"
        .word 0x20040000
        .word _start

        .text
        .thumb_func
        .global _start
_start:
        ldr r0, =msg1
        svc #0x11
        svc #0x15
        mov r4, r0

        ldr r0, =msg2
        svc #0x11
        svc #0x15
        mov r5, r0

        ldr r0, =msg3
        svc #0x11
        svc #0x15
        mov r6, r0

        movs r1, #0
        movs r2, #0
loop:
        cmp r4, r5
        bgt done
        adds r1, r1, #1
        adds r2, r2, r4
        adds r4, r4, r6
        b loop
done:
        ldr r0, =msg4
        svc #0x11
        mov r0, r1
        svc #0x12
        movs r0, #10
        svc #0x10

        ldr r0, =msg5
        svc #0x11
        mov r0, r2
        svc #0x12
        movs r0, #10
        svc #0x10

        movs r0, #0
        svc #0x00

        .section .rodata
msg1:   .asciz "Enter the first value: "
msg2:   .asciz "Enter the last value: "
msg3:   .asciz "Enter the step: "
msg4:   .asciz "Count = "
msg5:   .asciz "Sum = "
