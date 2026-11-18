@ main(void) is not used: this image enters at _start.
@ CSCE 2303 assembly template. Keep the vector table; write your program after _start.
       .syntax unified
       .cpu    cortex-m0
       .thumb


       .section .vectors, "a"
       .word   0x20040000        @ initial sp: top of RAM
       .word   _start            @ reset vector
.data
msg1: .asciz "Please enter the first number of the range:\n"


in: .asciz " "


msg2: .asciz "Please enter the last number of the range:\n"


count: .asciz "Count: \n"


msg3: .asciz "Please enter the step:\n"


sum: .asciz "Sum: \n"


       .text
       .thumb_func
       .global _start
_start:


push {r4-r7}


ldr r0, =msg1
svc #0x11
svc #0x15
movs r5, r0 //r5= s0




ldr r0, =msg2
svc #0x11
svc #0x15
movs r6, r0 //r6= s1


ldr r0, =msg3
svc #0x11
svc #0x15
movs r7, r0 //r7= s2


movs r0, #0 // =t0 = count
mov r1, r5 // =t1 = current num
movs r2, #0 // =t2 = sum


Loop:
cmp r1, r6
bgt Exit
adds r2, r2, r1
adds r1, r1, r7
adds r0, #1
b Loop


Exit:
mov r3, r0
ldr r0, =count
svc #0x11
mov r0, r3
svc #0x12


ldr r0, =sum
svc #0x11
mov r0, r2
svc #0x12


pop {r4-r7}


movs r0, #0
svc #0x00

