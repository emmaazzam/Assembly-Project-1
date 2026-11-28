#include <stdio.h>

#define main iss_main
#include "iss.c"
#undef main

int main(void) {
    char out[100];

    disasm(0x100, 0xB510, 0, out);
    printf("100: %s\n", out);

    disasm(0x102, 0x4802, 0, out);
    printf("102: %s\n", out);

    disasm(0x104, 0xF000, 0xF804, out);
    printf("104: %s\n", out);

    disasm(0x108, 0x2000, 0, out);
    printf("108: %s\n", out);

    disasm(0x10A, 0xBD10, 0, out);
    printf("10A: %s\n", out);

    disasm(0x110, 0xDF11, 0, out);
    printf("110: %s\n", out);

    disasm(0x112, 0x4770, 0, out);
    printf("112: %s\n", out);

    disasm(0x11E, 0x4293, 0, out);
    printf("11E: %s\n", out);

    disasm(0x120, 0xD204, 0, out);
    printf("120: %s\n", out);

    disasm(0x124, 0x7019, 0, out);
    printf("124: %s\n", out);

    disasm(0x126, 0x3301, 0, out);
    printf("126: %s\n", out);

    disasm(0x12A, 0xD1FB, 0, out);
    printf("12A: %s\n", out);
    
    disasm(0x112, 0x0004, 0, out); printf("112: %s\n", out);
    disasm(0x114, 0x2801, 0, out); printf("114: %s\n", out);
    disasm(0x116, 0xDD04, 0, out); printf("116: %s\n", out);
    disasm(0x11A, 0xF7FF, 0xFFF9, out); printf("11A: %s\n", out);
    disasm(0x11E, 0x4360, 0, out); printf("11E: %s\n", out);
    
    // Logic
    disasm(0x200, 0x4008, 0, out); printf("AND: %s\n", out);
    disasm(0x200, 0x4048, 0, out); printf("EOR: %s\n", out);
    disasm(0x200, 0x4308, 0, out); printf("ORR: %s\n", out);
    disasm(0x200, 0x4388, 0, out); printf("BIC: %s\n", out);
    disasm(0x200, 0x43C8, 0, out); printf("MVN: %s\n", out);

    // Shifts
    disasm(0x200, 0x0088, 0, out); printf("LSL: %s\n", out);
    disasm(0x200, 0x0888, 0, out); printf("LSR: %s\n", out);
    disasm(0x200, 0x1088, 0, out); printf("ASR: %s\n", out);
    disasm(0x200, 0x41C8, 0, out); printf("ROR: %s\n", out);

    // Arithmetic
    disasm(0x200, 0x4148, 0, out); printf("ADC: %s\n", out);
    disasm(0x200, 0x4188, 0, out); printf("SBC: %s\n", out);
    disasm(0x200, 0x4248, 0, out); printf("NEG: %s\n", out);
    disasm(0x200, 0x42C8, 0, out); printf("CMN: %s\n", out);

    // Loads/stores
    disasm(0x200, 0x6808, 0, out); printf("LDR: %s\n", out);
    disasm(0x200, 0x5888, 0, out); printf("LDR reg: %s\n", out);
    disasm(0x200, 0x5C88, 0, out); printf("LDRB: %s\n", out);
    disasm(0x200, 0x5A88, 0, out); printf("LDRH: %s\n", out);
    disasm(0x200, 0x5688, 0, out); printf("LDRSB: %s\n", out);
    disasm(0x200, 0x5E88, 0, out); printf("LDRSH: %s\n", out);
    disasm(0x200, 0x5088, 0, out); printf("STR: %s\n", out);
    disasm(0x200, 0x5288, 0, out); printf("STRH: %s\n", out);
    disasm(0x200, 0x5488, 0, out); printf("STRB reg: %s\n", out);
    disasm(0x200, 0x6008, 0, out); printf("STR imm: %s\n", out);
    disasm(0x200, 0x7008, 0, out); printf("STRB imm: %s\n", out);

    // Extensions
    disasm(0x200, 0xB208, 0, out); printf("SXTH: %s\n", out);
    disasm(0x200, 0xB248, 0, out); printf("SXTB: %s\n", out);
    disasm(0x200, 0xB288, 0, out); printf("UXTH: %s\n", out);
    disasm(0x200, 0xB2C8, 0, out); printf("UXTB: %s\n", out);
    disasm(0x200, 0xBA08, 0, out); printf("REV: %s\n", out);

    // Stack
    disasm(0x200, 0xB410, 0, out); printf("PUSH: %s\n", out);
    disasm(0x200, 0xBC10, 0, out); printf("POP: %s\n", out);

    return 0;
}
