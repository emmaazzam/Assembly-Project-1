@ main(void) is not used: this image enters at _start.
@ CSCE 2303 assembly template. Keep the vector table; write your program after _start.
        .syntax unified
        .cpu    cortex-m0
        .thumb

        .section .vectors, "a"
        .word   0x20040000        @ initial sp: top of RAM
        .word   _start            @ reset vector

        .text
        .thumb_func
        .global _start


_start:

        ldr     r0, =msgInput       @Messgae to be printed put in r0
        svc     #0x11               @ PUTS

        movs    r4, #0              @ r4 = uppercase count = 0
        movs    r5, #0              @ r5 = lowercase count = 0
        movs    r6, #0              @ r6 = digit count = 0

read_nextChar:

        svc     #0x14           @ Reads character from stdin and puts it in r0 

        adds    r1, r0, #1      @ Adds 1 to r0, put result in r1, sets Z flag if r0 == -1 
        beq     done            @If so then no more characters to read
        cmp     r0, #10         @Check if we reached a new line character
        beq     done            @If so then no more characters to read

        cmp     r0, #'0'        @Compare char in r0 to '0'
        blt     read_nextChar   @If less than '0' then char cannot be digit, upper, or lower so go to next character
        cmp     r0, #'9'        @Compare char in r0 to '9'
        bgt     check_upper     @If greater than '9' then char might be a letter so check upper next
        adds    r6, r6, #1      @If we get here then we know char is a digit. So increment digit count
        b       read_nextChar   @Go to the next character

check_upper:
        cmp     r0, #'A'       @Compare char in r0 to 'A'
        blt     read_nextChar  @If less than 'A' the wont be a letter so go to next character
        cmp     r0, #'Z'       @Compare char in r0 to 'Z'
        bgt     check_lower    @If greater than 'Z' then char might be lowercase so check lower next
        adds    r4, r4, #1     @If we get here then we know char is an upper case letter. So increment uppercase letter count
        b       read_nextChar  @Go to the next character

check_lower:
        cmp     r0, #'a'        @Compare char in r0 to 'a'
        blt     read_nextChar   @If less than 'a' the wont be a letter so go to next character
        cmp     r0, #'z'        @Compare char in r0 to 'z'
        bgt     read_nextChar   @If less than 'z' the wont be a letter so go to next character
        adds    r5, r5, #1      @If we get here then we know char is a lower case letter. So increment lowercase letter count
        b       read_nextChar   @Go to the next character

done:
        ldr     r0, =msgUpper
        svc     #0x11
        movs    r0, r4
        svc     #0x12
        movs    r0, #10
        svc     #0x10

        ldr     r0, =msgLower
        svc     #0x11
        movs    r0, r5
        svc     #0x12
        movs    r0, #10
        svc     #0x10

        ldr     r0, =msgDigits
        svc     #0x11
        movs    r0, r6
        svc     #0x12
        movs    r0, #10
        svc     #0x10

        movs    r0, #0
        svc     #0x00

.section .rodata
msgInput:  .asciz "\nPlease enter input string: "
msgUpper:  .asciz "\nNumber of upper case characters: "
msgLower:  .asciz "\nNumber of lower case characters: "
msgDigits: .asciz "\nNumber of digits: "
