.syntax unified
.cpu cortex-m0
.thumb
.section .vectors,"a"
.word 0x20040000
.word _start
.text
.thumb_func
.global _start

_start:

movs r0, 0x80
ldr r1, =0x20000000

strb r0, [r1]
ldrb r2, [r1]  @expected 0x00000080 or 128
ldrsb r3, [r1] @0xFFFFFF80 or -128
mov r0, r2
svc #0x13
mov r0, r3
svc #0x13

ldr r0, =0x8000
strh r0, [r1]
ldrh r4, [r1] @0x00008000
ldrsh r5, [r1] @ 0xFFFF8000
mov r0, r4
svc #0x13
mov r0, r5
svc #0x13

svc #0x00
