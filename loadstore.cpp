#include <iostream>
#include <string>
#include "partA.h"
using namespace std;

int data_access = 0;

bool exec_load_store()
{
    if (ins_name == "ldr_imm" || ins_name == "ldr_reg" || ins_name == "ldr_sp" || ins_name == "ldr_lit") {
        unsigned int addr;
        if (ins_name == "ldr_imm")
            addr = reg[rn] + imm;
        else if (ins_name == "ldr_reg")
            addr = reg[rn] + reg[rm];
        else if (ins_name == "ldr_sp")
            addr = reg[13] + imm;
        else
            addr = ((ins_addr + 4) & 0xfffffffc) + imm;
        if (addr % 4 != 0)
            fault("UNALIGNED", ins_addr);
        reg[rt] = read_word(addr);
        data_access++;
        return true;
    }

    if (ins_name == "str_imm" || ins_name == "str_reg" || ins_name == "str_sp") {
        unsigned int addr;
        if (ins_name == "str_imm")
            addr = reg[rn] + imm;
        else if (ins_name == "str_reg")
            addr = reg[rn] + reg[rm];
        else
            addr = reg[13] + imm;
        if (addr % 4 != 0)
            fault("UNALIGNED", ins_addr);
        write_word(addr, reg[rt]);
        data_access++;
        return true;
    }

    if (ins_name == "push") {
        int count = 0;
        for (int i = 0; i < 16; i++) {
            if ((reglist >> i) & 1)
                count++;
        }
        unsigned int addr = reg[13] - 4 * count;
        if (addr % 4 != 0)
            fault("UNALIGNED", ins_addr);
        unsigned int a = addr;
        for (int i = 0; i < 16; i++) {
            if ((reglist >> i) & 1) {
                write_word(a, reg[i]);
                data_access++;
                a = a + 4;
            }
        }
        reg[13] = addr;
        return true;
    }

    if (ins_name == "pop") {
        unsigned int vals[16];
        unsigned int addr = reg[13];
        if (addr % 4 != 0)
            fault("UNALIGNED", ins_addr);
        unsigned int a = addr;
        for (int i = 0; i < 16; i++) {
            if ((reglist >> i) & 1) {
                vals[i] = read_word(a);
                data_access++;
                a = a + 4;
            }
        }
        if ((reglist >> 15) & 1) {
            if ((vals[15] & 1) == 0)
                fault("INVSTATE", ins_addr);
        }
        for (int i = 0; i < 8; i++) {
            if ((reglist >> i) & 1)
                reg[i] = vals[i];
        }
        reg[13] = a;
        if ((reglist >> 15) & 1) {
            reg[15] = vals[15] & 0xfffffffe;
            pc_changed = true;
        }
        return true;
    }

    return false;
}
