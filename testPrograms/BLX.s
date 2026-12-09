.syntax unified
.cpu cortex-m0
.thumb
.section .vectors,"a"
.word 0x20040000
.word 1
.text
.global _start
_start:

adr r3, my_helper @ldr r3, =my_helper
adds r3, #1
blx r3
mov r0, lr
svc #0x13

svc #0x00

.thumb_func
.align 2
my_helper:
bx lr
