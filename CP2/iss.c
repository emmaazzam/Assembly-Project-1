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
#define MAX_INSTR 100000000ull

uint8_t  rom[ROM_SIZE], ram[RAM_SIZE];
uint32_t r[16];                    /* r[13] = sp, r[14] = lr, r[15] = pc */
int      N, Z, C, V;               /* the APSR flags */
uint64_t instret;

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
}

/* Load a `readelf -x` dump. A data line looks like
     "  0x00000100 094811df 0a2000f0 03f812df 002000df .H... ......"
   The 35 characters after the address hold up to 16 bytes; the rest is ASCII. */
void load_dump(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); exit(253); }
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char *s = line;
        while (*s == ' ') s++;
        if (strncmp(s, "0x", 2) != 0) continue;          /* headers, blank lines */
        uint32_t addr = (uint32_t)strtoul(s, &s, 16);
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
    }
    fclose(f);
}

void reset(void)
{
    r[13] = read_mem(0, 4);                  /* initial sp   */
    uint32_t pc = read_mem(4, 4);            /* reset vector */
    r[15] = pc;                            /* diagnostic uses the reset vector */
    if (!(pc & 1)) fault("INVSTATE");
    r[15] = pc & ~1u;
    r[14] = 0xFFFFFFFFu;
}

void set_nz(uint32_t x) { N = x >> 31; Z = (x == 0); }

void svc(int n)
{
    switch (n) {
    case 0x00: exit(r[0] & 0xFF);                                    /* EXIT    */
    case 0x10: putchar(r[0] & 0xFF); break;                          /* PUTCHAR */
    case 0x11: for (uint32_t a = r[0]; read_mem(a, 1); a++)          /* PUTS    */
                   putchar(read_mem(a, 1));
               break;
    case 0x12: printf("%d", (int32_t)r[0]); break;                   /* PUTINT  */
    /* TODO: the other services in section 5 of the handout */
    default:   fault("UNDEFINED");
    }
}

/* Execute one instruction. r[15] holds the address of the current
   instruction; an instruction that reads pc must see r[15] + 4. */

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
        uint32_t target = ((pc + 4) & ~3u) + (hw & 0xFF) * 4;
        sprintf(out, "add r%d, pc, #%d; (0x%x)", (hw >> 8) & 7, (hw & 0xFF) * 4, target);
    }
else if ((hw & 0xFF00) == 0x4400) { //ADD(high registers)
    int rd = (hw & 7) | ((hw >> 4) & 8);
    int rm = (hw >> 3) & 0xF;
    sprintf(out, "add r%d, r%d", rd, rm);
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
        sprintf(out, "cmp r%d, r%d", rn, rm);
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
    uint32_t addr = ((pc + 4) & ~3u) + imm;

    sprintf(out, "ldr r%d, [pc, #%d] ; 0x%08x",
            rt, imm, addr);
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
    sprintf(out, "b%s 0x%08x", names[cond], pc + 4 + off * 2);
}
else if ((hw & 0xF800) == 0xE000) {//B
    int32_t off = hw & 0x7FF;
    if (off & 0x400) off -= 0x800; //-=?
    sprintf(out, "b0x%08x", pc + 4 + off * 2);
}
else if ((hw & 0xFF87)==0x4780){//BLX
    sprintf(out, "blx r%d", (hw>>3)&0xF);
}
//else if ((hw & 0xFF87)==0x4700){//BX
//    sprintf(out, "bx r%d", (hw>>3)&0xF);
//}
else if ((hw & 0xFF87) == 0x4700) {//BX
    int rm = (hw >> 3) & 0xF;

    if (rm == 14)
        sprintf(out, "bx lr");
    else if (rm == 15)
        sprintf(out, "bx pc");
    else
        sprintf(out, "bx r%d", rm);
}
else if ((hw & 0xF800) == 0xF000 && (hw2 & 0xF800) == 0xF800) {//BL 32 bit
    int32_t off = ((hw & 0x07FF) << 12) | ((hw2 & 0x07FF) << 1);
    if (hw & 0x0400){
        off |= 0xFF800000;
    }
    sprintf(out, "bl 0x%08x", pc + 4 + off);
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

    
void step(void)
{
    uint32_t pc = r[15];
    uint32_t hw = read_mem(pc, 2);
    uint32_t next = pc + 2;

    if ((hw >> 11) >= 0x1D) {                     /* 11101, 11110, 11111: 32-bit */
        uint32_t hw2 = read_mem(pc + 2, 2);
        (void)hw2;
        next = pc + 4;
        fault("UNDEFINED");                       /* TODO: BL, from hw and hw2 */
    }
    else if ((hw & 0xF800) == 0x2000) {           /* MOVS Rd, #imm8 */
        int rd = (hw >> 8) & 7;
        r[rd] = hw & 0xFF;
        set_nz(r[rd]);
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

        case 12:                                   /* ORRS */
            result = a | b;
            r[rd] = result;
            set_nz(result);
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
    else if((hw & 0xF800)==0x3000){ //ADD instruction
        int rd = (hw>>8)&7;
        uint32_t original = r[rd];
        uint64_t sum = (uint64_t)r[rd] + (hw & 0xFF);
       
        C = (sum > 0xFFFFFFFF);
        r[rd] = (uint32_t)sum;
        set_nz(r[rd]);
        V = ((r[rd] >> 31) & 1) && (((original >> 31) & 1) == 0);
    }
    else if ((hw & 0xFF00) == 0xDF00) {           /* SVC #imm8 */
        svc(hw & 0xFF);
    }
    
    
    
    /* TODO: the other instructions in section 4 of the handout */
    else {
        fault("UNDEFINED");
    }

    r[15] = next;
    instret++;
    /* TODO: write a trace line here when --trace is given (section 6) */
}

int main(int argc, char **argv)
{
    /* TODO: parse the options in section 6 */
    if (argc != 2) { fprintf(stderr, "usage: %s PROGRAM\n", argv[0]); return 2; }
    load_dump(argv[1]);
    reset();
    for (;;) {
        if (instret >= MAX_INSTR) {
            fprintf(stderr, "LIMIT at pc=0x%08x\n", r[15]);
            exit(254);
        }
        step();
    }
}
