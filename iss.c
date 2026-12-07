/* iss.c -- CSCE 2303 Cortex-M0 simulator skeleton.
   Build: gcc -O2 -Wall -o iss iss.c      Run: ./iss prog.dump */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define ROM_BASE  0x00000000u
#define ROM_SIZE  (1u << 20)              /* 1 MB   */
#define RAM_BASE  0x20000000u
#define RAM_SIZE  (256u << 10)            /* 256 KB */

uint8_t  rom[ROM_SIZE], ram[RAM_SIZE];
uint32_t r[16];                    /* r[13] = sp, r[14] = lr, r[15] = pc */
int      N, Z, C, V;               /* the APSR flags */
uint64_t instret;
// MY PART: the instruction limit. The program stops after this many instructions (--max-instr can change it).
uint64_t max_instr = 100000000;
// MY PART: which timing CYCLES uses. 0 = m0 (default), 1 = m0plus (--cpu can change it).
int cpu_m0plus = 0;

uint64_t cycles;
uint32_t rand_state = 2463534242u;
int trace_on = 0;
FILE *trace_file = NULL;



uint32_t text_start = 0;    //Where the text section (instructions) begin
uint32_t text_end = 0;   //Where the text section (instructions) end

int exit_requested = 0; //Variables in order to add exit to trace
int exit_status = 0;


// MY PART: a box that remembers one memory write (address, value, size) so the trace can print it.
typedef struct {    //Struct in order to store memory writes so that we can include them in trace
    uint32_t address;
    uint32_t value;
    int size;
} MemWrite;

// room for up to 32 memory writes in one instruction
MemWrite mem_writes[32];
// how many memory writes are saved so far
int mem_write_count = 0;
int suppress_mem_trace = 0;




void fault(const char *kind)
{
    fprintf(stderr, "FAULT %s at pc=0x%08x\n", kind, r[15]);
    exit(255);
}

/* Pointer to the byte at addr, or NULL if addr is unmapped. */
uint8_t *mem_ptr(uint32_t addr)
{
    if (addr - ROM_BASE < ROM_SIZE) return &rom[addr - ROM_BASE];
    if (addr - RAM_BASE < RAM_SIZE) return &ram[addr - RAM_BASE];
    return NULL;
}

uint32_t read_mem(uint32_t addr, int size)       /* size = 1, 2 or 4 */
{
    if (addr % size) fault("UNALIGNED");
    uint8_t *p = mem_ptr(addr);
    if (!p) fault("BUS");
    uint32_t v = 0;
    for (int i = size - 1; i >= 0; i--)                  /* little-endian */
        v = (v << 8) | p[i];
    return v;
}

void write_mem(uint32_t addr, uint32_t v, int size)
{
    if (addr % size) fault("UNALIGNED");
    if (addr - RAM_BASE >= RAM_SIZE) fault("BUS");       /* only RAM is writable */
    for (int i = 0; i < size; i++)
        ram[addr - RAM_BASE + i] = (uint8_t)(v >> (8 * i));



    // MY PART: save this memory write so the trace can show it later (only when tracing, and not for READ)
    if (trace_on && trace_file != NULL &&       //Store memory write info in struct to use later in trace
        !suppress_mem_trace &&
        mem_write_count < 32) {

        // save the address, the value and the size in the next free box
        mem_writes[mem_write_count].address = addr;
        mem_writes[mem_write_count].value = v;
        mem_writes[mem_write_count].size = size;

        // move to the next free box
        mem_write_count++;
    }


}

/* Load a `readelf -x` dump. A data line looks like
     "  0x00000100 094811df 0a2000f0 03f812df 002000df .H... ......"
   The 35 characters after the address hold up to 16 bytes; the rest is ASCII. */
void load_dump(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); exit(253); }
    char line[256];

    int in_text = 0;       //Check to see if we're at the start of the text section


    while (fgets(line, sizeof line, f)) {
        char *s = line;
        while (*s == ' ') s++;
        if (strstr(line, "Hex dump of section '.text':")) { //Check if we are beginning of text section
            in_text = 1;
            continue;
        }
        if (strstr(line, "Hex dump of section '")) {
            in_text = 0;
            continue;
        }
        
        if (strncmp(s, "0x", 2) != 0) continue;          /* headers, blank lines */
       
        uint32_t addr = (uint32_t)strtoul(s, &s, 16);

        if (in_text) {                      //Assign text_start address (only once)
            if (text_start == 0) {
                text_start = addr;
            }
        }

        s++;                                             /* the space after the address */
        for (int i = 0; i + 1 < 35 && s[i] && s[i] != '\n'; ) {
            if (s[i] == ' ') { i++; continue; }
            unsigned byte;
            if (sscanf(s + i, "%2x", &byte) != 1) break;
            uint8_t *p = mem_ptr(addr++);
            if (!p) { fprintf(stderr, "load error\n"); exit(253); }
            *p = (uint8_t)byte;
            i += 2;
        }

        if (in_text) {                  //Get last address of .text section
            text_end = addr;
        }
    }
    fclose(f);
}

void reset(void)
{
    r[13] = read_mem(0, 4) & ~3u;               /* initial sp with bits 1 and 0 cleared  */
    uint32_t pc = read_mem(4, 4);            /* reset vector */
    r[15] = pc;                            /* diagnostic uses the reset vector */
    if (!(pc & 1)) fault("INVSTATE");
    r[15] = pc & ~1u;
    r[14] = 0xFFFFFFFFu;
}

void set_nz(uint32_t x) { N = x >> 31; Z = (x == 0); }




int pushed[8];
int npushed = 0;

int in_get(void)
{
    if (npushed > 0) {
        npushed--;
        return pushed[npushed];
    }
    return getchar();
}

void in_unget(int c)
{
    if (c != EOF && npushed < 8) {
        pushed[npushed] = c;
        npushed++;
    }
}

int is_space(int c)
{
    return c == ' ' || c == '\t' || c == '\n' ||
           c == '\r' || c == '\v' || c == '\f';
}






void svc(int n)
{
    switch (n) {
    case 0x00:                                                      /* EXIT    */
        exit_requested = 1;
        exit_status = r[0] & 0xFF;
        break;                                   
    case 0x10: putchar(r[0] & 0xFF); break;                          /* PUTCHAR */
    case 0x11: for (uint32_t a = r[0]; read_mem(a, 1); a++)          /* PUTS    */
                   putchar(read_mem(a, 1));
               break;
    case 0x12: printf("%d", (int32_t)r[0]); break;                   /* PUTINT  */
   
   
    /* TODO: the other services in section 5 of the handout */
   
    case 0x13:                                                      /* PUTHEX */
        printf("0x%08X", r[0]);
        break;

    case 0x14: {                                                    /* GETCHAR */
        int c = in_get();

        if (c == EOF)
            r[0] = 0xFFFFFFFFu;
        else
            r[0] = c & 0xFF;

        break;
    }

    // MY PART: GETINT - read a number that the user types, answer goes in r0
    case 0x15: {                                                        /* GETINT */
        int c = in_get();

        // skip the spaces
        while (is_space(c))
            c = in_get();

        int sign = 0;

        // remember a + or - sign
        if (c == '-' || c == '+') {
            sign = c;
            c = in_get();
        }

        // no digits: put the characters back and return 0
        if (c < '0' || c > '9') {
            in_unget(c);

            if (sign != 0)
                in_unget(sign);

            r[0] = 0;
        }
        else {
            // digits: build the number one digit at a time
            uint32_t v = 0;

            while (c >= '0' && c <= '9') {
                v = v * 10 + (c - '0');
                c = in_get();
            }

            // put back the first character that is not a digit
            in_unget(c);

            // a minus sign makes the number negative
            if (sign == '-')
                v = 0 - v;

            // the answer goes in r0
            r[0] = v;
        }

        break;
    }

    case 0x22: {                                                               /* READ */
        uint32_t fd = r[0];
        uint32_t buf = r[1];
        uint32_t count = r[2];

        if (fd != 0) {
            r[0] = 0xFFFFFFF7u;  /* -9 */
        }
        else {
            uint32_t got = 0;

              suppress_mem_trace = 1;   //This is memory write with a service call so sop recording memory write cuz we dont to include this in trace

            while (got < count) {
                int c = in_get();

                if (c == EOF)
                    break;

                write_mem(buf + got, c, 1);
                got++;
            }

                suppress_mem_trace = 0;  // Resume recording memory writes from here on because maybe the next instruction writes ot memory and ist a service call
            r[0] = got;
        }

        break;
    }

    case 0x23: {                                                                /* WRITE */
        uint32_t fd = r[0];
        uint32_t buf = r[1];
        uint32_t count = r[2];

        if (fd != 1 && fd != 2) {
            r[0] = 0xFFFFFFF7u;  /* -9 */
        }
        else {
            
            for (uint32_t i = 0; i < count; i++) {
                if (mem_ptr(buf + i) == NULL)
                    fault("BUS");
            }

            for (uint32_t i = 0; i < count; i++) {
                if (fd == 1)
                    fputc(read_mem(buf + i, 1), stdout);
                else
                    fputc(read_mem(buf + i, 1), stderr);
            }

            r[0] = count;
        }

        break;
    }

    case 0x30: {                                                            /* INSTRET */
        uint64_t v = instret + 1;

        r[0] = (uint32_t)v;
        r[1] = (uint32_t)(v >> 32);
        break;
    }

    case 0x31: {                                                            /* CYCLES */
        uint64_t v = cycles + 1;

        r[0] = (uint32_t)v;
        r[1] = (uint32_t)(v >> 32);
        break;
    }

    case 0x32: {                                                            /* RAND */
        uint32_t x = rand_state;

        x = x ^ (x << 13);
        x = x ^ (x >> 17);
        x = x ^ (x << 5);

        rand_state = x;
        r[0] = x;
        break;
    }

    // MY PART: DUMP_REGS - print all the registers and the flags (for debugging)
    case 0x40:                                                           /* DUMP_REGS */
        // print the normal output first so everything comes out in the right order
        fflush(stdout);

        // print r0 to r12
        for (int i = 0; i <= 12; i++)
            fprintf(stderr, "r%d=%08x ", i, r[i]);

        // print sp, lr, pc and the flags NZCV
        fprintf(stderr,
                "sp=%08x lr=%08x pc=%08x NZCV=%d%d%d%d\n",
                r[13], r[14], r[15], N, Z, C, V);
        break;

    case 0x41: {                                                        /* DUMP_MEM */
        uint32_t a = r[0];
        uint32_t count = r[1];

        
        for (uint32_t i = 0; i < count; i++) {
            if (mem_ptr(a + i) == NULL)
                fault("BUS");
        }

        fflush(stdout);

        for (uint32_t i = 0; i < count; i++) {
            if (i % 16 == 0) {
                if (i != 0)
                    fprintf(stderr, "\n");

                fprintf(stderr, "%08x:", a + i);
            }

            fprintf(stderr, " %02x", read_mem(a + i, 1));
        }

        if (count > 0)
            fprintf(stderr, "\n");

        break;
    }

    case 0x42:                                                          /* TRACE_ON */
       trace_on = (trace_file != NULL);     //Only if simulator ran with --trace
        break;

    case 0x43:                                                          /* TRACE_OFF */
        trace_on = 0;
        break;
   
   
   
   
   
   
    default:   fault("UNDEFINED");
    }
}


static const char *rname(int i)          /* register name the way objdump prints it */
{
    static const char *n[16] = {"r0","r1","r2","r3","r4","r5","r6","r7",
                                "r8","r9","r10","r11","r12","sp","lr","pc"};
    return n[i & 15];
}

//disassembler: 

void disasm(uint32_t pc, uint32_t hw, uint32_t hw2, char *out){
//    if ((hw& 0xF800)==0x2000){//mov & imm
//        int rd = (hw>>8)&7;
//        int imm = hw & 0xFF;
//        sprintf(out, "movs r%d, #%d", rd, imm);
//    }

//MOV
 if ((hw& 0xFFC0)==0x43C0){//MVN
    int rd = hw &7;
    int rm = (hw>>3) & 7;
    sprintf(out, "mvns r%d, r%d", rd, rm);
}
else if ((hw & 0xF800) == 0x2000) {//MOVS imm
    sprintf(out, "movs r%d, #%d", (hw >> 8) & 7, hw & 0xFF);
}
else if ((hw & 0xF800) == 0x0000 &&
         ((hw >> 6) & 31) == 0) {
    int rd = hw & 7;
    int rm = (hw >> 3) & 7;
    sprintf(out, "movs r%d, r%d", rd, rm);
}
    //    else if ((hw& 0xFFC0)==0x0000){//MOVS
    //       int rd = hw &7;
    //       int rm = (hw>>3) & 7;
    //       sprintf(out, "movs r%d, r%d, #0", rd, rm);
    //   }
else if ((hw & 0xFF00) == 0x4600) {//MOV(high registers)
    int rd = (hw & 7) | ((hw >> 4) & 8);
    int rm = (hw >> 3) & 0xF;

    sprintf(out, "mov r%d, r%d", rd, rm);
}

//ARITHMETIC
//else if ((hw &0xF800)==0x3000){ //ADD imm
//    int rd = (hw>>8)&7;
//    int imm = hw& 0xFF;
//    sprintf(out, "adds r%d, #%d", rd, imm);
//}
//else if ((hw&0xFE00)==0x1800){ //ADD
//    int rd = hw &7;
//    int rn = (hw>>3)&7;
//    int rm = (hw>>6)&7;
//    sprintf(out, "add r%d, r%d, r%d", rd, rn, rm);
//}
//else if ((hw & 0xFE00) == 0x1A00) {//SUB
//    sprintf(out, "subs r%d, r%d, r%d", hw & 7, (hw >> 3) & 7, (hw >> 6) & 7);
//}
//else if ((hw & 0xF800) == 0x3800) {//SUB imm
//    sprintf(out, "subs r%d, #%d", (hw >> 8) & 7, hw & 0xFF);
//}
    
else if ((hw & 0xF800) == 0x1800) {//allows all variations
    
    int rd = hw & 7;
    int rn = (hw >> 3) & 7;
    int operand = (hw >> 6) & 7;
    
    int immediate = (hw >> 10) & 1;
    int subtract = (hw >> 9) & 1;
    
    if (immediate && subtract){
        sprintf(out, "subs r%d, r%d, #%d", rd, rn, operand);}
    
    else if (!immediate && subtract){
        sprintf(out, "subs r%d, r%d, r%d", rd, rn, operand);}
        
        else if (immediate && !subtract){
            sprintf(out, "adds r%d, r%d, #%d", rd, rn, operand);}
    
    
    else{
        sprintf(out, "adds r%d, r%d, r%d", rd, rn, operand);
    }}
    
else if ((hw & 0xF800) == 0x3000) {
    sprintf(out, "adds r%d, #%d", (hw >> 8) & 7, hw & 0xFF);
}
else if ((hw & 0xF800) == 0x3800) {
    sprintf(out, "subs r%d, #%d", (hw >> 8) & 7, hw & 0xFF);
}

else if ((hw & 0xFFC0) == 0x4140) { //ADC
    sprintf(out, "adcs r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
else if ((hw & 0xF800) == 0xA000) {//ADR
    sprintf(out, "add r%d, pc, #%d", (hw >> 8) & 7, (hw & 0xFF) * 4);
    }
else if ((hw & 0xFF00) == 0x4400) { //ADD(high registers)
    int rd = (hw & 7) | ((hw >> 4) & 8);
    int rm = (hw >> 3) & 0xF;
    sprintf(out, "add %s, %s", rname(rd), rname(rm));
}

else if ((hw & 0xF800) == 0xA800) { //ADD rd, sp, imm
    int rd = (hw>>8)&7;
    int im = (hw&0xFF)*4;
    sprintf(out, "add r%d, sp, #%d", rd, im);
}
else if ((hw&0xFF80 )==0xB000){// ADD sp, imm
    int im = (hw&0xFF)*4;
    sprintf(out, "add sp, #%d", im);
}

else if ((hw & 0xFF80) == 0xB080) { //SUB sp, imm
    sprintf(out, "sub sp, #%d", (hw & 0x7F) * 4);
}

else if ((hw & 0xFFC0) == 0x4180) { //SBC
    sprintf(out, "sbcs r%d, r%d", hw & 7, (hw >> 3) & 7);
}
else if ((hw & 0xFFC0) == 0x4240) { //NEG/RSB
    sprintf(out, "negs r%d, r%d", hw & 7, (hw >> 3) & 7);
}
else if ((hw & 0xFFC0) == 0x4340) { //MUL
sprintf(out, "muls r%d, r%d", hw & 7, (hw >> 3) & 7);
}

//LOGIC & SHIFTS
    else if ((hw & 0xFFC0) == 0x4000) { //AND
        sprintf(out, "ands r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
    else if ((hw & 0xFFC0) == 0x4300) { //ORR
        sprintf(out, "orrs r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
    else if ((hw & 0xFFC0) == 0x4040) { //EOR
        sprintf(out, "eors r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
    else if ((hw & 0xFFC0) == 0x4380) { //BIC
        sprintf(out, "bics r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
    else if ((hw & 0xFFC0) == 0x4200) { //TST
        sprintf(out, "tst r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
    else if ((hw & 0xFFC0) == 0x4080) { //LSL
        sprintf(out, "lsls r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
    else if ((hw & 0xFFC0) == 0x40C0) { //LSR
        sprintf(out, "lsrs r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
    else if ((hw & 0xFFC0) == 0x4100) { //ASR
        sprintf(out, "asrs r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
    
    else if ((hw & 0xF800) == 0x0000) {//LSL
        sprintf(out, "lsls r%d, r%d, #%d", hw & 7, (hw >> 3) & 7, (hw >> 6) & 0x1F);
    }
    else if ((hw & 0xF800) == 0x0800) {//LSR
        int imm = (hw >> 6) & 0x1F;
        sprintf(out, "lsrs r%d, r%d, #%d", hw & 7, (hw >> 3) & 7, imm ? imm : 32);
    }
    else if ((hw & 0xF800) == 0x1000) {//ASR
        int imm = (hw >> 6) & 0x1F;
        sprintf(out, "asrs r%d, r%d, #%d", hw & 7, (hw >> 3) & 7, imm ? imm : 32);
    }
    else if ((hw & 0xFFC0) == 0x41C0) {//ROR
        sprintf(out, "rors r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
  

//COMPARE
    else if ((hw & 0xFFC0) == 0x4280) { //CMP
        sprintf(out, "cmp r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
    else if ((hw & 0xF800) == 0x2800) {//CMP corrected?
        int rn = (hw >> 8) & 7;
        int imm = hw & 0xFF;
        sprintf(out, "cmp r%d, #%d", rn, imm);
    }
    else if ((hw & 0xFFC0) == 0x42C0) { //CMN
        sprintf(out, "cmn r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
    else if ((hw & 0xFF00) == 0x4500) { //CMP(high registers)
        int rn = (hw & 7) | ((hw >> 4) & 8);
        int rm = (hw >> 3) & 0xF;
        sprintf(out, "cmp %s, %s", rname(rn), rname(rm));
    }


//EXTEND & REVERSE
else if ((hw & 0xFFC0) == 0xB240) {//SXTB
    sprintf(out, "sxtb r%d, r%d", hw & 7, (hw >> 3) & 7);
}
else if ((hw & 0xFFC0) == 0xB200) {//SXTH
        sprintf(out, "sxth r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
else if ((hw & 0xFFC0) == 0xB2C0) {//UXTB
        sprintf(out, "uxtb r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
else if ((hw & 0xFFC0) == 0xB280) {//UXTH
        sprintf(out, "uxth r%d, r%d", hw & 7, (hw >> 3) & 7);
    }
else if ((hw & 0xFFC0) == 0xBA00) {//REV
    sprintf(out, "rev r%d, r%d", hw & 7, (hw >> 3) & 7);
    }


//LOAD & STORE
    
else if ((hw & 0xF800) == 0x4800) {
    int rt = (hw >> 8) & 7;
    int imm = (hw & 0xFF) * 4;

    sprintf(out, "ldr r%d, [pc, #%d]", rt, imm);
}
else if ((hw & 0xF800) == 0x6800) { //LDR
    int rt = hw & 7;
    int rn = (hw >> 3) & 7;
    int imm = ((hw >> 6) & 0x1F) * 4;
    sprintf(out, "ldr r%d, [r%d, #%d]", rt, rn, imm);
}
else if ((hw & 0xFE00) == 0x5800) {//LDR
    sprintf(out, "ldr r%d, [r%d, r%d]", hw & 7, (hw >> 3) & 7, (hw >> 6) & 7);
}
else if ((hw & 0xFE00) == 0x5C00) {//LDRB
    sprintf(out, "ldrb r%d, [r%d, r%d]", hw & 7, (hw >> 3) & 7, (hw >> 6) & 7);
}
else if ((hw & 0xFE00) == 0x5A00) {//LDRH
    sprintf(out, "ldrh r%d, [r%d, r%d]", hw & 7, (hw >> 3) & 7, (hw >> 6) & 7);
}
else if ((hw & 0xFE00) == 0x5600) {//LDRSB
    sprintf(out, "ldrsb r%d, [r%d, r%d]", hw & 7, (hw >> 3) & 7, (hw >> 6) & 7);
}
else if ((hw & 0xFE00) == 0x5E00) {//LDRSH
    sprintf(out, "ldrsh r%d, [r%d, r%d]", hw & 7, (hw >> 3) & 7, (hw >> 6) & 7);
}
else if ((hw & 0xFE00) == 0x5000) {//STR
        sprintf(out, "str r%d, [r%d, r%d]", hw & 7, (hw >> 3) & 7, (hw >> 6) & 7);
    }
else if ((hw & 0xFE00) == 0x5200) {//STRH
        sprintf(out, "strh r%d, [r%d, r%d]", hw & 7, (hw >> 3) & 7, (hw >> 6) & 7);
    }
else if ((hw & 0xF800) == 0x7000) {//STRB
        sprintf(out, "strb r%d, [r%d, #%d]", hw & 7, (hw >> 3) & 7, (hw >> 6) & 0x1F);
    }
         else if ((hw & 0xFE00) == 0x5400) {//STRB
             sprintf(out, "strb r%d, [r%d, r%d]", hw & 7, (hw >> 3) & 7, (hw >> 6) & 7);
         }
else if ((hw & 0xF800) == 0x6000) { // STR
    sprintf(out, "str r%d, [r%d, #%d]", hw & 7, (hw >> 3) & 7, ((hw>>6) & 0x1F) * 4);
}




/* LDR SP-relative */
else if ((hw & 0xF800) == 0x9800) {
    int rt = (hw >> 8) & 7;
    int imm = (hw & 0xFF) * 4;
    sprintf(out, "ldr r%d, [sp, #%d]", rt, imm);
}

/* STR SP-relative */
else if ((hw & 0xF800) == 0x9000) {
    int rt = (hw >> 8) & 7;
    int imm = (hw & 0xFF) * 4;
    sprintf(out, "str r%d, [sp, #%d]", rt, imm);
}

/* LDRB immediate-offset */
else if ((hw & 0xF800) == 0x7800) {
    int rt = hw & 7;
    int rn = (hw >> 3) & 7;
    int imm = (hw >> 6) & 0x1F;
    sprintf(out, "ldrb r%d, [r%d, #%d]", rt, rn, imm);
}

/* LDRH immediate-offset */
else if ((hw & 0xF800) == 0x8800) {
    int rt = hw & 7;
    int rn = (hw >> 3) & 7;
    int imm = ((hw >> 6) & 0x1F) * 2;
    sprintf(out, "ldrh r%d, [r%d, #%d]", rt, rn, imm);
}

/* STRH immediate-offset */
else if ((hw & 0xF800) == 0x8000) {
    int rt = hw & 7;
    int rn = (hw >> 3) & 7;
    int imm = ((hw >> 6) & 0x1F) * 2;
    sprintf(out, "strh r%d, [r%d, #%d]", rt, rn, imm);
}



/* STM: Store Multiple */
else if ((hw & 0xF800) == 0xC000) {
    int rn = (hw >> 8) & 7;
    int list = hw & 0xFF;

    char regs[80] = "";
    int first = 1;

    for (int i = 0; i < 8; i++) {
        if (list & (1 << i)) {
            char temp[10];
            sprintf(temp, "%sr%d", first ? "" : ", ", i);
            strcat(regs, temp);
            first = 0;
        }
    }

    sprintf(out, "stmia r%d!, {%s}", rn, regs);
}

/* LDM: Load Multiple */
else if ((hw & 0xF800) == 0xC800) {
    int rn = (hw >> 8) & 7;
    int list = hw & 0xFF;

    char regs[80] = "";
    int first = 1;

    for (int i = 0; i < 8; i++) {
        if (list & (1 << i)) {
            char temp[10];
            sprintf(temp, "%sr%d", first ? "" : ", ", i);
            strcat(regs, temp);
            first = 0;
        }
    }

        sprintf(out, "ldmia r%d%s, {%s}", rn, (list & (1 << rn)) ? "" : "!", regs);
}





//MULTIPLE
//else if ((hw & 0xFE00)==0xB400 || (hw & 0xFE00)==0xBC00){ //POP
//    int is_pop= (hw>>11)& 1;
//}
    
else if ((hw & 0xFE00) == 0xB400 ||
         (hw & 0xFE00) == 0xBC00) {

    int is_pop = (hw & 0x0800) != 0;
    int list = hw & 0xFF;
    int extra = (hw >> 8) & 1;

    char regs[80] = "";
    int first = 1;

    for (int i = 0; i < 8; i++) {
        if (list & (1 << i)) {
            char temp[10];
            sprintf(temp, "%sr%d", first ? "" : ", ", i);
            strcat(regs, temp);
            first = 0;
        }
    }

    if (extra) {
        char temp[10];
        sprintf(temp, "%s%s", first ? "" : ", ",
                is_pop ? "pc" : "lr");
        strcat(regs, temp);
    }

    sprintf(out, "%s {%s}", is_pop ? "pop" : "push", regs);
}

//CONTROL
    else if ((hw & 0xF000) == 0xD000 && ((hw >> 8) & 0xF) < 14) {//decodes branches
    int cond = (hw >> 8) & 0xF;
    int32_t off = hw & 0xFF;

    if (off & 0x80)
        off -= 0x100; //-=?

    const char *names[] = {"eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le"};
    sprintf(out, "b%s %x", names[cond], pc + 4 + off * 2);          /* EDIT 8: %x instead of 0x%08x */
}
else if ((hw & 0xF800) == 0xE000) {//B
    int32_t off = hw & 0x7FF;
    if (off & 0x400) off -= 0x800; //-=?
    sprintf(out, "b %x", pc + 4 + off * 2);                         /* EDIT 8 */
}
else if ((hw & 0xFF87)==0x4780){//BLX
    sprintf(out, "blx %s", rname((hw>>3)&0xF));                     /* EDIT 9: rname() */
}
else if ((hw & 0xFF87) == 0x4700) {//BX
    int rm = (hw >> 3) & 0xF;

    sprintf(out, "bx %s", rname(rm));                               /* EDIT 9: one line replaces the if/else chain */
}



else if ((hw & 0xF800) == 0xF000 &&
         (hw2 & 0xD000) == 0xD000) {  /* BL */

    uint32_t s = (hw >> 10) & 1;
    uint32_t imm10 = hw & 0x3FF;

    uint32_t j1 = (hw2 >> 13) & 1;
    uint32_t j2 = (hw2 >> 11) & 1;
    uint32_t imm11 = hw2 & 0x7FF;

    uint32_t i1 = !(j1 ^ s);
    uint32_t i2 = !(j2 ^ s);

    uint32_t encoded =
        (s << 24) |
        (i1 << 23) |
        (i2 << 22) |
        (imm10 << 12) |
        (imm11 << 1);

    int32_t offset = (int32_t)encoded;

    if (s)
        offset -= 0x02000000;

    sprintf(out, "bl %x", pc + 4 + offset);                         /* EDIT 8 */
}

    
//SYSTEM
else if ((hw & 0xFF00) == 0xDF00) { //SVC
    sprintf(out, "svc %d", hw & 0xFF);
}
else if (hw == 0xBF00) { //NOP
    sprintf(out, "nop");
}
else {
    sprintf(out, ".short 0x%04x", hw); // default
}
//return 2;
}








void disassemble_program(void)
{
    uint32_t pc = text_start;

    while (pc < text_end) {

        uint32_t hw = read_mem(pc, 2);
        uint32_t hw2 = 0;
        int is_32bit = 0;

        // Determine whether this instruction is 16 or 32 bits
        if ((hw >> 11) >= 0x1D) {
            is_32bit = 1;

            // Make sure the second halfword is inside .text
            if (pc + 4 > text_end) {
                fprintf(stderr, "Incomplete 32-bit instruction at %08x\n", pc);
                break;
            }

            hw2 = read_mem(pc + 2, 2);
        }

        // Ask Person A's function to decode the instruction
        char out[256];
        disasm(pc, hw, hw2, out);

        // Print address, encoding, and decoded instruction
        if (is_32bit) {
            printf("%08x: %04x%04x    %s\n", pc, hw, hw2, out);
        }
        else {
            printf("%08x: %04x         %s\n", pc, hw, out);
        }

        // Move to the next instruction
        pc += is_32bit ? 4 : 2;
    }
}

/* Execute one instruction. r[15] holds the address of the current
   instruction; an instruction that reads pc must see r[15] + 4. */
void step(void)
{
    uint32_t pc = r[15];
    uint32_t hw = read_mem(pc, 2);
    uint32_t next = pc + 2;
    uint32_t hw2 = 0;
    int is_32bit = 0;

    //For tracing
    uint32_t old_r[16];
    for (int i = 0; i < 16; i++) {
        old_r[i] = r[i];
    }

    mem_write_count = 0; //For tracing - to see whether instruction writes to memory or not



    if ((hw >> 11) >= 0x1D) {             /* 32-bit instruction */
        r[15] = pc + 2;
        hw2 = read_mem(pc + 2, 2);
        r[15] = pc;

        is_32bit = 1;
        next = pc + 4;

    if ((hw & 0xF800) == 0xF000 &&
        (hw2 & 0xD000) == 0xD000) {   /* BL */

        uint32_t s    = (hw >> 10) & 1;
        uint32_t imm10 = hw & 0x3FF;

        uint32_t j1 = (hw2 >> 13) & 1;
        uint32_t j2 = (hw2 >> 11) & 1;
        uint32_t imm11 = hw2 & 0x7FF;

        uint32_t i1 = !(j1 ^ s);
        uint32_t i2 = !(j2 ^ s);

        uint32_t encoded =
            (s << 24) |
            (i1 << 23) |
            (i2 << 22) |
            (imm10 << 12) |
            (imm11 << 1);

        int32_t offset = (int32_t)(encoded & 0x01FFFFFF);

        if (s)
            offset -= 0x02000000;

        r[14] = (pc + 4) | 1u;       /* Save return address */
        next = pc + 4 + offset;      /* Branch to target */
    }
    else {
        fault("UNDEFINED");
    }
}



    else if ((hw & 0xF800) == 0x4800) {  /* LDR (literal) */
        int rt = (hw >> 8) & 7;
        uint32_t imm = (hw & 0xFF) << 2;

        uint32_t address = (pc + 4) & ~3u;
        address += imm;

        r[rt] = read_mem(address, 4);
    }
    else if ((hw & 0xF800) == 0x7800) {//LDRB immediate-offset
        int rt = hw & 7;
        int rn = (hw >> 3) & 7;
        int imm = (hw >> 6) & 0x1F;
        uint32_t address = r[rn] +imm;
        r[rt]= read_mem(address, 1);
        }
    else if ((hw & 0xFE00) == 0x5C00) {//LDRB register-offset
        int rt = hw & 7;
        int rn = (hw >> 3) & 7;
        int rm = (hw >> 6) & 7;
        uint32_t address = r[rn] +r[rm];
        r[rt]= read_mem(address, 1);
        }
/* LDRH immediate-offset */
else if ((hw & 0xF800) == 0x8800) {
    int rt = hw & 7;
    int rn = (hw >> 3) & 7;
    int imm = ((hw >> 6) & 0x1F) * 2;
    uint32_t address = r[rn] +imm;
    r[rt]= read_mem(address, 2);
}
else if ((hw & 0xFE00) == 0x5A00){//LDRH register-offset
    int rt = hw & 7;
    int rn = (hw >> 3) & 7;
    int rm = (hw >> 6) & 7;
    uint32_t address = r[rn] +r[rm];
    r[rt]= read_mem(address, 2);
}
else if ((hw & 0xFE00) == 0x5600){//LDRSB register-offset
    int rt = hw & 7;
    int rn = (hw >> 3) & 7;
    int rm = (hw >> 6) & 7;
    uint32_t address = r[rn] +r[rm];
    int8_t result8= read_mem(address, 1);
    int32_t result32=result8;
    r[rt]= result32; //or r[rt] = (int32_t)(int8_t)read_mem(address, 1);
    
}
else if ((hw & 0xFE00) == 0x5E00){//LDRSH register-offset
    int rt = hw & 7;
    int rn = (hw >> 3) & 7;
    int rm = (hw >> 6) & 7;
    uint32_t address = r[rn] +r[rm];
    int16_t result16= read_mem(address, 2);
    int32_t result32=result16;
    r[rt]= result32;
}
else if ((hw & 0xFE00) == 0x5400) {//STRB register-offset
    int rt =hw & 7;
    int rn=(hw >> 3) & 7;
    int rm=(hw >> 6) & 7;
    uint32_t address = r[rn] +r[rm];
    write_mem(address,r[rt], 1);
    }
else if ((hw & 0xF800) == 0x7000) {//STRB immediate-offset
int rt =hw & 7;
int rn=(hw >> 3) & 7;
int imm=(hw >> 6) & 0x1F;
uint32_t address = r[rn] +imm;
write_mem(address,r[rt], 1);
}
/* STRH immediate-offset */
else if ((hw & 0xF800) == 0x8000) {
    int rt = hw & 7;
    int rn = (hw >> 3) & 7;
    int imm = ((hw >> 6) & 0x1F) * 2;
    uint32_t address = r[rn] +imm;
    write_mem(address,r[rt], 2);
    
}

else if ((hw & 0xFE00) == 0x5200){//STRH register-offset
    int rt = hw & 7;
    int rn = (hw >> 3) & 7;
    int rm = (hw >> 6) &7;
    uint32_t address = r[rn] +r[rm];
    write_mem(address,r[rt],2);
              }

    else if ((hw & 0xF800) == 0x2000) {           /* MOVS Rd, #imm8 */
        int rd = (hw >> 8) & 7;
        r[rd] = hw & 0xFF;
        set_nz(r[rd]);
    }


    else if ((hw & 0xF800) == 0x0000) {            // LSLS (immediate) (MOVS Registers)
 
    int rd = hw & 7;
    int rm = (hw >> 3) & 7;
    int amount = (hw >> 6) & 0x1F;

    uint32_t value = r[rm];

    if (amount == 0) {
        r[rd] = value;
    } else {
        C = (value >> (32 - amount)) & 1;       
        r[rd] = value << amount;
    }

    set_nz(r[rd]);
}




else if ((hw & 0xF800) == 0x0800) {       /* LSRS (immediate) */
    int rd = hw & 7;
    int rm = (hw >> 3) & 7;
    int amount = (hw >> 6) & 0x1F;

    uint32_t value = r[rm];

    if (amount == 0) {              //Immediate = 0 actually means shift by 32
        C = (value >> 31) & 1;      //So C = the left most bit
        r[rd] = 0;                  //Result = 0 so destination = 0
    }
    else {
        C = (value >> (amount - 1)) & 1;    //Amount - 1 because bit numbering starts at 0. 
        r[rd] = value >> amount;
    }

    set_nz(r[rd]);
}



else if ((hw & 0xF800) == 0x1000) {       /* ASRS (immediate) */
    int rd = hw & 7;
    int rm = (hw >> 3) & 7;
    int amount = (hw >> 6) & 0x1F;

    uint32_t value = r[rm];
    uint32_t result;

    if (amount == 0) {
        C = (value >> 31) & 1;

        if (value & 0x80000000u) {
            result = 0xFFFFFFFFu;
        }
        else {
            result = 0;
        }
    }
    else {
        C = (value >> (amount - 1)) & 1;
        result = value >> amount;

        if (value & 0x80000000u) {
            uint32_t mask = 0xFFFFFFFFu << (32 - amount);
            result = result | mask;
        }
    }

    r[rd] = result;
    set_nz(result);
}






    else if ((hw & 0xF800) == 0x2800) {  /* CMP (immediate) */
        int rn = (hw >> 8) & 7;
        uint32_t a = r[rn];
        uint32_t b = hw & 0xFF;
        uint32_t result = a - b;

        N = result >> 31;
        Z = (result == 0);
        C = (a >= b);
        V = (((a ^ b) & (a ^ result)) >> 31) & 1;
    }



    else if ((hw & 0xFF00) == 0x4500) {       /* CMP (high registers) */
    int rd = (hw & 0x07) | ((hw >> 4) & 0x08);
    int rm = (hw >> 3) & 0x0F;

    uint32_t a = r[rd];
    uint32_t b = r[rm];
    uint32_t result = a - b;

    set_nz(result);
    C = (a >= b);

    V = (((a ^ b) & (a ^ result)) >> 31) & 1;
}






        else if ((hw & 0xF800) == 0x1800) {           /* ADDS/SUBS register or immediate */
        int rd = hw & 7;
        int rn = (hw >> 3) & 7;
        int operand = (hw >> 6) & 7;
        int immediate = (hw >> 10) & 1;
        int subtract = (hw >> 9) & 1;

        uint32_t a = r[rn];
        uint32_t b = immediate ? operand : r[operand];
        uint32_t result;

        if (subtract) {
            result = a - b;
            C = (a >= b);
            V = (((a ^ b) & (a ^ result)) >> 31) & 1;
        }
        else {
            uint64_t sum = (uint64_t)a + b;
            result = (uint32_t)sum;
            C = (sum >> 32) & 1;
            V = ((~(a ^ b) & (a ^ result)) >> 31) & 1;
        }

        r[rd] = result;
        set_nz(result);
    }

//ADDDDDDDDD Encodings

    else if ((hw & 0xF800) == 0x3000) {         /* ADD (immediate, 8-bit): ADD Rd, #imm8 */
        int rd = (hw >> 8) & 7;
        uint32_t a = r[rd];
        uint32_t b = hw & 0xFF;

        uint64_t sum = (uint64_t)a + b; 
        uint32_t result = (uint32_t)sum;

        r[rd] = result;

        N = result >> 31;
        Z = (result == 0);
        C = (sum >> 32) & 1;
        V = ((~(a ^ b) & (a ^ result)) >> 31) & 1;
    }


    else if ((hw & 0xFC00) == 0x4400 && ((hw >> 8) & 3) == 0) {     /* ADD (high register): ADD Rd, Rd, Rm */
        int rd = (hw & 7) | ((hw >> 4) & 8);
        int rm = (hw >> 3) & 0xF;

        uint32_t a = (rd == 15) ? pc + 4 : r[rd];
        uint32_t b = (rm == 15) ? pc + 4 : r[rm];
        uint32_t result = a + b;

        if (rd == 15)
            next = result & ~1u;
        else
            r[rd] = result;
            if (rd == 13) r[13] &= ~3u;  /* sp is always a multiple of 4 */
    }

    else if ((hw & 0xF800) == 0xA000) {       /* ADR Rd, label */
        int rd = (hw >> 8) & 7;
        uint32_t imm = (hw & 0xFF) << 2;
        uint32_t base = (pc + 4) & ~3u;

        r[rd] = base + imm;
    }



    else if ((hw & 0xF800) == 0xA800) {                /* ADD (SP plus immediate): ADD Rd, SP, #imm8 */
        int rd = (hw >> 8) & 7;
        uint32_t imm = (hw & 0xFF) << 2;

        r[rd] = r[13] + imm;
    }


    else if ((hw & 0xFF80) == 0xB000) {                 /* ADD SP, SP, #imm7 */
        uint32_t imm = (hw & 0x7F) << 2;

        r[13] = r[13] + imm;
    }



//////////////////////////////////////////////////////////


    else if ((hw & 0xF800) == 0x3800) {             /* Sub (immediate, 8-bit): Sub Rd, #imm8 */
        int rd = (hw >> 8) & 7;
        uint32_t a = r[rd];
        uint32_t b = hw & 0xFF;

        uint32_t result = a - b;

        r[rd] = result;

        N = result >> 31;
        Z = (result == 0);
        C = (a >= b);
        V = (((a ^ b) & (a ^ result)) >> 31) & 1;
}


    else if ((hw & 0xFF80) == 0xB080) {            /* Sub SP, SP, #imm7 */ 
        uint32_t imm = (hw & 0x7F) << 2;

        r[13] = r[13] - imm;
    }



    else if ((hw & 0xFE00) == 0xB400) {             /* PUSH */
        uint32_t list = hw & 0xFF;
        int include_lr = (hw >> 8) & 1;

        int count = include_lr;
        for (int i = 0; i < 8; i++) {
            if (list & (1u << i))
                count++;
        }

        uint32_t address = r[13] - (count * 4);

        for (int i = 0; i < 8; i++) {
            if (list & (1u << i)) {
                write_mem(address, r[i], 4);
                address += 4;
            }
        }

        if (include_lr) {
            write_mem(address, r[14], 4);
        }

        r[13] -= count * 4;
    }





    else if ((hw & 0xFE00) == 0xBC00) {                     /* POP */
        uint32_t list = hw & 0xFF;
        int include_pc = (hw >> 8) & 1;

        uint32_t address = r[13];

        for (int i = 0; i < 8; i++) {
            if (list & (1u << i)) {
                r[i] = read_mem(address, 4);
                address += 4;
            }
        }

        if (include_pc) {
            uint32_t value = read_mem(address, 4);

            if (!(value & 1))
                fault("INVSTATE");

            next = value & ~1u;
            address += 4;
        }

        r[13] = address;
    }


/////////////////////////////////////////////


        else if ((hw & 0xFC00) == 0x4000) {           /* Data-processing register */
        int op = (hw >> 6) & 0xF;
        int rm = (hw >> 3) & 7;
        int rd = hw & 7;

        uint32_t a = r[rd];
        uint32_t b = r[rm];
        uint32_t result;

        switch (op) {
        case 0:                                    /* ANDS */
            result = a & b;
            r[rd] = result;
            set_nz(result);
            break;

        case 1:                                    /* EORS */
            result = a ^ b;
            r[rd] = result;
            set_nz(result);
            break;





        case 2: {                                  /* LSLS (register) */

        uint32_t amount = b & 0xFF;

        if (amount == 0) {
            result = a;
            // C remains unchanged
        }

        else if (amount < 32) {
            C = (a >> (32 - amount)) & 1;
            result = a << amount;
        }

        else if (amount == 32) {
            C = a & 1;
            result = 0;
        }

        else {
            C = 0;
            result = 0;
        }

        r[rd] = result;
        set_nz(result);

        break;
    }


    case 3: {                                  /* LSRS (register) */
        uint32_t amount = b & 0xFF;

        if (amount == 0) {
            result = a;
            // C remains unchanged
        }

        else if (amount < 32) {
            C = (a >> (amount - 1)) & 1;
            result = a >> amount;
        }

        else if (amount == 32) {
            C = (a >> 31) & 1;
            result = 0;
        }

        else {
            C = 0;
            result = 0;
        }

        r[rd] = result;
        set_nz(result);
        break;
}


case 4: {                                  /* ASRS (register) */
    uint32_t amount = b & 0xFF;

    if (amount == 0) {
        result = a;
        // C remains unchanged
    }
    
    else if (amount < 32) {
        C = (a >> (amount - 1)) & 1;
        result = a >> amount;

        if (a & 0x80000000u) {
            uint32_t mask = 0xFFFFFFFFu << (32 - amount);
            result = result | mask;
        }
    }

    else {
        C = (a >> 31) & 1;

        if (a & 0x80000000u) {
            result = 0xFFFFFFFFu;
        }
        else {
            result = 0;
        }
    }

    r[rd] = result;
    set_nz(result);
    break;
}


case 7: {                                  /* RORS (register) */
    uint32_t amount = b & 0xFF;

    if (amount == 0) {
        result = a;
        // C remains unchanged
    }
    else {
        uint32_t rotate = amount % 32;

        if (rotate == 0) {
            result = a;
            C = (a >> 31) & 1;
        }
        else {
            result = (a >> rotate) | (a << (32 - rotate));
            C = (result >> 31) & 1;
        }
    }

    r[rd] = result;
    set_nz(result);
    break;
}



        case 5: {                                  /* ADCS */
            uint32_t carry = C;
            uint64_t sum = (uint64_t)a + b + carry;
            result = (uint32_t)sum;

            r[rd] = result;
            N = result >> 31;
            Z = (result == 0);
            C = (sum >> 32) & 1;

            int64_t signed_sum = (int64_t)(int32_t)a
                               + (int64_t)(int32_t)b + carry;
            V = (signed_sum > INT32_MAX || signed_sum < INT32_MIN);
            break;
        }

        case 6: {                                  /* SBCS */
            uint32_t borrow = 1 - C;
            uint64_t subtrahend = (uint64_t)b + borrow;
            uint32_t result = a - (uint32_t)subtrahend;

            r[rd] = result;
            N = result >> 31;
            Z = (result == 0);
            C = ((uint64_t)a >= subtrahend);
            V = (((a ^ b) & (a ^ result)) >> 31) & 1;

        break;
        }


        case 8:                                 /* TST */
            result = a & b;
            set_nz(result);
            break;

       

        case 10: {                              /* CMP (register) */
            result = a - b;

            N = result >> 31;
            Z = (result == 0);
            C = (a >= b);
            V = (((a ^ b) & (a ^ result)) >> 31) & 1;

            break;
        }




         case 11: {                             /* CMN */
            uint64_t sum = (uint64_t)a + b;
            result = (uint32_t)sum;

            N = result >> 31;
            Z = (result == 0);
            C = (sum >> 32) & 1;
            V = ((~(a ^ b) & (a ^ result)) >> 31) & 1;

            break;
        }
       
       
       
       
       
        case 9: {                                  /* RSBS / NEG */
            uint32_t result = 0 - b;

            r[rd] = result;
            set_nz(result);
            C = (b == 0);
            V = (b == 0x80000000u);

            break;
            }


        case 12:                                   /* ORRS */
            result = a | b;
            r[rd] = result;
            set_nz(result);
            break;


        case 13: {                                 /* MULS */
            uint32_t result = a * b;

            r[rd] = result;
            set_nz(result);

            break;
        }

        case 14:                                   /* BICS */
            result = a & ~b;
            r[rd] = result;
            set_nz(result);
            break;

        // MY PART: MVN - flip all the bits, then set the N and Z flags
        case 15:
            r[rd] = ~r[rm];
            set_nz(r[rd]);
            break;




        default:
            fault("UNDEFINED");
        }
    }

    else if ((hw & 0xF800) == 0xE000) {           /* B label (unconditional) */
        int32_t off = hw & 0x7FF;
        if (off & 0x400) off -= 0x800;            /* sign-extend 11 bits */
        next = pc + 4 + off * 2;
    }

    else if ((hw & 0xF000) == 0xD000 &&
         ((hw >> 8) & 0xF) != 0xF) {    /* Conditional B */
        int cond = (hw >> 8) & 0xF;
        int32_t off = hw & 0xFF;

        if (off & 0x80)
            off -= 0x100;

        int take = 0;

        switch (cond) {
            case 0:  take = Z; break;                 /* BEQ */
            case 1:  take = !Z; break;                /* BNE */
            case 2:  take = C; break;                 /* BCS / BHS */
            case 3:  take = !C; break;                /* BCC / BLO */
            case 4:  take = N; break;                 /* BMI */
            case 5:  take = !N; break;                /* BPL */
            case 6:  take = V; break;                 /* BVS */
            case 7:  take = !V; break;                /* BVC */
            case 8:  take = C && !Z; break;            /* BHI */
            case 9:  take = !C || Z; break;            /* BLS */
            case 10: take = (N == V); break;           /* BGE */
            case 11: take = (N != V); break;           /* BLT */
            case 12: take = !Z && (N == V); break;     /* BGT */
            case 13: take = Z || (N != V); break;      /* BLE */
            default: fault("UNDEFINED");
        }

    if (take)
        next = pc + 4 + off * 2;
    
    }

    else if ((hw & 0xFF87) == 0x4700) {  // BX Rm
    uint32_t rm = (hw >> 3) & 0xF;

    if (rm == 15)
        fault("UNDEFINED");

    if (!(r[rm] & 1))
        fault("INVSTATE");

    next = r[rm] & ~1u;
}

    // MY PART: BLX - call the function whose address is in a register
    else if ((hw & 0xFF87) == 0x4780) {
        int rm = (hw >> 3) & 15;
        // read the target address first
        uint32_t target = r[rm];
        // reading pc gives pc + 4
        if (rm == 15)
            target = pc + 4;
        // the address must be odd (Thumb), otherwise INVSTATE
        if ((target & 1) == 0)
            fault("INVSTATE");
        // save the return address in lr (the next instruction, with bit 0 set)
        r[14] = (pc + 2) | 1;
        // jump to the function
        next = target & ~1u;
    }



    else if ((hw & 0xFF00) == 0xDF00) {           /* SVC #imm8 */
        svc(hw & 0xFF);
    }
    /* TODO: the other instructions in section 4 of the handout */
   



else if ((hw & 0xFF00) == 0x4600) {       /* MOV (high registers) */
    int rd = (hw & 0x07) | ((hw >> 4) & 0x08);
    int rm = (hw >> 3) & 0x0F;

    uint32_t value;

    if (rm == 15) {
        value = pc + 4;
    }
    else {
        value = r[rm];
    }

    if (rd == 15) {
        next = value & ~1u;
    }
    else {
        r[rd] = value;

        if (rd == 13) {
            r[13] &= ~3u;
        }
    }
}
    



    else if ((hw & 0xF800) == 0x6000) {           /* STR Rt, [Rn, #imm5*4] */
        int rt = hw & 7;
        int rn = (hw >> 3) & 7;
        uint32_t imm = ((hw >> 6) & 0x1F) << 2;

        write_mem(r[rn] + imm, r[rt], 4);
    }

    else if ((hw & 0xF800) == 0x6800) {           /* LDR Rt, [Rn, #imm5*4] */
        int rt = hw & 7;
        int rn = (hw >> 3) & 7;
        uint32_t imm = ((hw >> 6) & 0x1F) << 2;

        r[rt] = read_mem(r[rn] + imm, 4);
    }

    else if ((hw & 0xFE00) == 0x5000) {           /* STR Rt, [Rn, Rm] */
        int rt = hw & 7;
        int rn = (hw >> 3) & 7;
        int rm = (hw >> 6) & 7;

        write_mem(r[rn] + r[rm], r[rt], 4);
    }

    else if ((hw & 0xFE00) == 0x5800) {           /* LDR Rt, [Rn, Rm] */
        int rt = hw & 7;
        int rn = (hw >> 3) & 7;
        int rm = (hw >> 6) & 7;

        r[rt] = read_mem(r[rn] + r[rm], 4);
    }

    else if ((hw & 0xF800) == 0x9000) {           /* STR Rt, [SP, #imm8*4] */
        int rt = (hw >> 8) & 7;
        uint32_t imm = (hw & 0xFF) << 2;

        write_mem(r[13] + imm, r[rt], 4);
    }

    else if ((hw & 0xF800) == 0x9800) {           /* LDR Rt, [SP, #imm8*4] */
        int rt = (hw >> 8) & 7;
        uint32_t imm = (hw & 0xFF) << 2;

        r[rt] = read_mem(r[13] + imm, 4);
    }
    
    
    // MY PART: SXTB - keep the low byte and copy its sign bit up
    else if ((hw & 0xFFC0) == 0xB240) {
        // get the two registers: rd = last 3 bits, rm = the next 3 bits
        int rd = hw & 7;
        int rm = (hw >> 3) & 7;
        uint32_t v = r[rm] & 0xFF;
        // if the byte is negative, fill the top with 1s
        if (v & 0x80)
            v = v | 0xFFFFFF00;
        r[rd] = v;
    }
    // MY PART: SXTH - keep the low 16 bits and copy their sign bit up
    else if ((hw & 0xFFC0) == 0xB200) {
        int rd = hw & 7;
        int rm = (hw >> 3) & 7;
        uint32_t v = r[rm] & 0xFFFF;
        if (v & 0x8000)
            v = v | 0xFFFF0000;
        r[rd] = v;
    }
    // MY PART: UXTB - keep the low byte, the top becomes 0
    else if ((hw & 0xFFC0) == 0xB2C0) {
        int rd = hw & 7;
        int rm = (hw >> 3) & 7;
        r[rd] = r[rm] & 0xFF;
    }
    // MY PART: UXTH - keep the low 16 bits, the top becomes 0
    else if ((hw & 0xFFC0) == 0xB280) {
        int rd = hw & 7;
        int rm = (hw >> 3) & 7;
        r[rd] = r[rm] & 0xFFFF;
    }
    // MY PART: REV - reverse the order of the 4 bytes
    else if ((hw & 0xFFC0) == 0xBA00) {
        int rd = hw & 7;
        int rm = (hw >> 3) & 7;
        uint32_t v = r[rm];
        r[rd] = (v >> 24) | ((v >> 8) & 0xFF00) | ((v << 8) & 0xFF0000) | (v << 24);
    }
    // MY PART: NOP - do nothing
    else if (hw == 0xBF00) {
    }
    // MY PART: LDM - load many registers from memory
    else if ((hw & 0xF800) == 0xC800) {
        // the base register (start address) and the list of registers
        int rn = (hw >> 8) & 7;
        int list = hw & 0xFF;
        uint32_t addr = r[rn];
        uint32_t vals[8];
        // first read all the words (a bad address faults here, before any register changes)
        for (int i = 0; i < 8; i++) {
            if (list & (1 << i)) {
                vals[i] = read_mem(addr, 4);
                addr = addr + 4;
            }
        }
        // then put the words into the registers
        for (int i = 0; i < 8; i++) {
            if (list & (1 << i))
                r[i] = vals[i];
        }
        // update the base register, unless the base is in the list
        if ((list & (1 << rn)) == 0)
            r[rn] = addr;
    }
    // MY PART: STM - store many registers to memory
    else if ((hw & 0xF800) == 0xC000) {
        int rn = (hw >> 8) & 7;
        int list = hw & 0xFF;
        uint32_t addr = r[rn];
        // store each register in the list, one word after another
        for (int i = 0; i < 8; i++) {
            if (list & (1 << i)) {
                write_mem(addr, r[i], 4);
                addr = addr + 4;
            }
        }
        // always update the base register
        r[rn] = addr;
    }
    else {
        fault("UNDEFINED");
    }

    r[15] = next;
    instret++;
    cycles++;

    /* TODO: write a trace line here when --trace is given (section 6) */


    if (trace_on && trace_file != NULL) { 


    fprintf(trace_file, "%08x ", pc); //pc value

    if (is_32bit) {
        fprintf(trace_file, "%04x%04x ", hw, hw2);  //encoding for 32 bit instruction
    }
    else {
        fprintf(trace_file, "%04x ", hw);   //encoding for 16 bit instruction
    }

    for (int i = 0; i < 15; i++) {      //printing which registres changed exclusing pc
        if (old_r[i] != r[i]) {

        if (i <= 12) {
            fprintf(trace_file, "r%d=%08x ", i, r[i]);
        }
        else if (i == 13) {
            fprintf(trace_file, "sp=%08x ", r[i]);
        }
        else if (i == 14) {
            fprintf(trace_file, "lr=%08x ", r[i]);
        }
    }

    }

    // MY PART: sort the saved memory writes, smallest address first
    //Sort he writes by address. If there are any that is
    for (int i = 0; i < mem_write_count - 1; i++) {
    for (int j = i + 1; j < mem_write_count; j++) {

        // if the first one has a bigger address, swap them
        if (mem_writes[i].address > mem_writes[j].address) {
            MemWrite temp = mem_writes[i];
            mem_writes[i] = mem_writes[j];
            mem_writes[j] = temp;
        }
    }
}
    // MY PART: print each saved memory write as [address]=value
    //Print them
for (int i = 0; i < mem_write_count; i++) {

    // a word: 8 hex digits
    if (mem_writes[i].size == 4) {
        fprintf(trace_file, "[%08x]=%08x ",
                mem_writes[i].address,
                mem_writes[i].value);
    }
    // a halfword: 4 hex digits
    else if (mem_writes[i].size == 2) {
        fprintf(trace_file, "[%08x]=%04x ",
                mem_writes[i].address,
                mem_writes[i].value & 0xFFFF);
    }
    // a byte: 2 hex digits
    else if (mem_writes[i].size == 1) {
        fprintf(trace_file, "[%08x]=%02x ",
                mem_writes[i].address,
                mem_writes[i].value & 0xFF);
    }
}

    fprintf(trace_file, "NZCV=%d%d%d%d\n", N, Z, C, V); //print the flags
}

    if (exit_requested) {
    if (trace_file != NULL) {
        fclose(trace_file);
    }

    exit(exit_status);
}


}

int main(int argc, char **argv)
{
    /* TODO: parse the options in section 6 */

    const char *program_path = NULL;
    int disasm_mode = 0;

    int i = 1;

// MY PART: read every word the user typed after ./iss
while (i < argc) {

    // --disasm: only print the instructions, do not run them
    if (strcmp(argv[i], "--disasm") == 0) {
        disasm_mode = 1;
        i++;
    }

    // --trace FILE: open the file and turn tracing on
    else if (strcmp(argv[i], "--trace") == 0) {
        if (i + 1 >= argc) {
            fprintf(stderr, "Missing trace filename\n");
            return 2;
        }

        trace_file = fopen(argv[i + 1], "w");

        if (trace_file == NULL) {
            perror("Could not open trace file");
            return 2;
        }

        trace_on = 1;
        i += 2;
    }

    // --max-instr N: change the instruction limit
    else if (strcmp(argv[i], "--max-instr") == 0 && i + 1 < argc) {
        max_instr = strtoull(argv[i + 1], NULL, 10);
        i += 2;
    }

    // --seed N: change where the random numbers start
    else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
        rand_state = (uint32_t)strtoul(argv[i + 1], NULL, 10);
        i += 2;
    }

    // --cpu m0 or --cpu m0plus: choose the timing for CYCLES
    else if (strcmp(argv[i], "--cpu") == 0 && i + 1 < argc) {
        if (strcmp(argv[i + 1], "m0plus") == 0) {
            cpu_m0plus = 1;
        }
        else if (strcmp(argv[i + 1], "m0") == 0) {
            cpu_m0plus = 0;
        }
        else {
            fprintf(stderr, "Unknown cpu %s\n", argv[i + 1]);
            return 2;
        }
        i += 2;
    }

    // anything else is the program file name (only one is allowed)
    else {
        if (program_path != NULL) {
            fprintf(stderr, "Too many program filenames\n");
            return 2;
        }

        program_path = argv[i];
        i++;
    }
}

// no program file was given: print an error
if (program_path == NULL) {
    fprintf(stderr, "Missing program filename\n");
    return 2;
}


    // load the program into memory
    load_dump(program_path);



// --disasm: print the instructions and stop
if (disasm_mode) {
    disassemble_program();

    if (trace_file != NULL) {
        fclose(trace_file);
    }

    return 0;
}

    reset();
    for (;;) {
        // MY PART: stop when the instruction limit is reached (exit 254)
        if (instret >= max_instr) {
            fprintf(stderr, "LIMIT at pc=0x%08x\n", r[15]);
            exit(254);
        }

        // MY PART: CYCLES - look at the instruction before it runs
        uint32_t start_pc = r[15];
        uint32_t hw = read_mem(start_pc, 2);
        uint32_t hw2 = 0;
        int data = 0;      // how many memory reads and writes it does
        int branch = 0;    // 1 if it always jumps
        int is_bl = 0;     // 1 if it is BL
        int is_cond = 0;   // 1 if it is a conditional branch

        if ((hw >> 11) >= 0x1D) {
            r[15] = start_pc + 2;
            hw2 = read_mem(start_pc + 2, 2);
            r[15] = start_pc;

            if ((hw & 0xF800) == 0xF000 && (hw2 & 0xD000) == 0xD000) {
                branch = 1;
                is_bl = 1;
    }
}
        // LDR and STR: one memory access
        else if ((hw & 0xF800) == 0x4800 || (hw & 0xF000) == 0x5000 ||
                 (hw & 0xF000) == 0x6000 || (hw & 0xF000) == 0x7000 ||
                 (hw & 0xF000) == 0x8000 || (hw & 0xF000) == 0x9000) {
            data = 1;
        }
        // PUSH: one access for each register (bit 8 is lr)
        else if ((hw & 0xFE00) == 0xB400) {
            for (int b = 0; b < 9; b++) {
                if (hw & (1 << b))
                    data++;
            }
        }
        // POP: one access for each register (bit 8 is pc, which is a jump)
        else if ((hw & 0xFE00) == 0xBC00) {
            for (int b = 0; b < 9; b++) {
                if (hw & (1 << b))
                    data++;
            }
            if (hw & 0x100)
                branch = 1;
        }
        // LDM and STM: one access for each register
        else if ((hw & 0xF000) == 0xC000) {
            for (int b = 0; b < 8; b++) {
                if (hw & (1 << b))
                    data++;
            }
        }
        // B: always jumps
        else if ((hw & 0xF800) == 0xE000) {
            branch = 1;
        }
        // conditional B: decide after it runs
        else if ((hw & 0xF000) == 0xD000 && ((hw >> 8) & 0xF) < 14) {
            is_cond = 1;
        }
        // BX and BLX: always jump
        else if ((hw & 0xFF07) == 0x4700) {
            branch = 1;
        }
        // ADD or MOV with pc as the destination: a jump
        else if ((hw & 0xFF00) == 0x4400 || (hw & 0xFF00) == 0x4600) {
            int rd = (hw & 7) | ((hw >> 4) & 8);
            if (rd == 15)
                branch = 1;
        }

        step();

        // a conditional branch does not change the flags, so check them now
        if (is_cond) {
            int cond = (hw >> 8) & 0xF;
            if (cond == 0 && Z) branch = 1;
            if (cond == 1 && !Z) branch = 1;
            if (cond == 2 && C) branch = 1;
            if (cond == 3 && !C) branch = 1;
            if (cond == 4 && N) branch = 1;
            if (cond == 5 && !N) branch = 1;
            if (cond == 6 && V) branch = 1;
            if (cond == 7 && !V) branch = 1;
            if (cond == 8 && C && !Z) branch = 1;
            if (cond == 9 && (!C || Z)) branch = 1;
            if (cond == 10 && N == V) branch = 1;
            if (cond == 11 && N != V) branch = 1;
            if (cond == 12 && !Z && N == V) branch = 1;
            if (cond == 13 && (Z || N != V)) branch = 1;
        }

        // step() already added 1 cycle, now add the rest
        cycles = cycles + data;
        if (branch) {
            if (cpu_m0plus)
                cycles = cycles + 1;
            else
                cycles = cycles + 2;
        }
        if (is_bl)
            cycles = cycles + 1;
    }
}
