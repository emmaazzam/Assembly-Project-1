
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

movs r1, 0x20000001
movs r2, 0x3
str r1, r2
ldr r0, r1
svc #0x13

strh r1, r2
ldrh r0, r1
svc #0x13

svc #0x00

