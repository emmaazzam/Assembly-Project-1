.syntax unified
.cpu cortex-m0
.thumb
.section .vectors,"a"
.word 0x20040000
.word _start
.text
.global _start
.thumb_func

_start:

ldr r0, =array
ldm r0!, {r0, r1, r2}
svc#0x13  @r0 = 0000000A = 10

mov r0, r1
svc#0x13  @r1 = 00000014 = 20

mov r0, r2
svc#0x13  @r2 = 0000001E = 30

svc#0x00

.data
array:
.word  10, 20, 30



