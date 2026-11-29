#include <iostream>
#include <string>
#include <cstdio>
#include "partA.h"
using namespace std;

string ins_name;
int rd, rn, rm, rt;
unsigned int imm;
int reglist;
int cond;
int ins_size;
unsigned int target;
unsigned short half1, half2;
unsigned int ins_addr;

unsigned int pool[100000];
int npool = 0;

void decode(unsigned short h1, unsigned short h2, unsigned int addr)
{
    half1 = h1;
    half2 = h2;
    ins_addr = addr;
    ins_name = "undefined";
    rd = 0;
    rn = 0;
    rm = 0;
    rt = 0;
    imm = 0;
    reglist = 0;
    cond = 0;
    ins_size = 2;
    target = 0;

    int top5 = h1 >> 11;
    if (top5 == 29 || top5 == 30 || top5 == 31) {
        ins_size = 4;
        if (top5 == 30 && (h2 & 0xd000) == 0xd000) {
            int s = (h1 >> 10) & 1;
            int j1 = (h2 >> 13) & 1;
            int j2 = (h2 >> 11) & 1;
            int i1 = 1 - (j1 ^ s);
            int i2 = 1 - (j2 ^ s);
            unsigned int off = (s << 24) | (i1 << 23) | (i2 << 22) | ((h1 & 0x3ff) << 12) | ((h2 & 0x7ff) << 1);
            if (s == 1)
                off = off | 0xfe000000;
            ins_name = "bl";
            imm = off;
            target = addr + 4 + off;
        }
        return;
    }

    if ((h1 >> 13) == 0) {
        int op = (h1 >> 11) & 3;
        if (op == 0) {
            ins_name = "lsl_imm";
            imm = (h1 >> 6) & 31;
            rm = (h1 >> 3) & 7;
            rd = h1 & 7;
        } else if (op == 1) {
            ins_name = "lsr_imm";
            imm = (h1 >> 6) & 31;
            if (imm == 0)
                imm = 32;
            rm = (h1 >> 3) & 7;
            rd = h1 & 7;
        } else if (op == 2) {
            ins_name = "asr_imm";
            imm = (h1 >> 6) & 31;
            if (imm == 0)
                imm = 32;
            rm = (h1 >> 3) & 7;
            rd = h1 & 7;
        } else {
            int op2 = (h1 >> 9) & 3;
            rn = (h1 >> 3) & 7;
            rd = h1 & 7;
            if (op2 == 0) {
                ins_name = "add_reg";
                rm = (h1 >> 6) & 7;
            } else if (op2 == 1) {
                ins_name = "sub_reg";
                rm = (h1 >> 6) & 7;
            } else if (op2 == 2) {
                ins_name = "add_imm3";
                imm = (h1 >> 6) & 7;
            } else {
                ins_name = "sub_imm3";
                imm = (h1 >> 6) & 7;
            }
        }
    } else if ((h1 >> 13) == 1) {
        int op = (h1 >> 11) & 3;
        rd = (h1 >> 8) & 7;
        rn = rd;
        imm = h1 & 255;
        if (op == 0)
            ins_name = "mov_imm";
        else if (op == 1)
            ins_name = "cmp_imm";
        else if (op == 2)
            ins_name = "add_imm8";
        else
            ins_name = "sub_imm8";
    } else if ((h1 >> 10) == 16) {
        int op = (h1 >> 6) & 15;
        rm = (h1 >> 3) & 7;
        rd = h1 & 7;
        rn = rd;
        if (op == 0) ins_name = "and";
        if (op == 1) ins_name = "eor";
        if (op == 2) ins_name = "lsl_reg";
        if (op == 3) ins_name = "lsr_reg";
        if (op == 4) ins_name = "asr_reg";
        if (op == 5) ins_name = "adc";
        if (op == 6) ins_name = "sbc";
        if (op == 7) ins_name = "ror";
        if (op == 8) ins_name = "tst";
        if (op == 9) ins_name = "rsb";
        if (op == 10) ins_name = "cmp_reg";
        if (op == 11) ins_name = "cmn";
        if (op == 12) ins_name = "orr";
        if (op == 13) ins_name = "mul";
        if (op == 14) ins_name = "bic";
        if (op == 15) ins_name = "mvn";
    } else if ((h1 >> 10) == 17) {
        int op = (h1 >> 8) & 3;
        if (op == 0) {
            ins_name = "add_hi";
            rd = (((h1 >> 7) & 1) << 3) | (h1 & 7);
            rn = rd;
            rm = (h1 >> 3) & 15;
        } else if (op == 1) {
            ins_name = "cmp_hi";
            rn = (((h1 >> 7) & 1) << 3) | (h1 & 7);
            rd = rn;
            rm = (h1 >> 3) & 15;
        } else if (op == 2) {
            ins_name = "mov_hi";
            rd = (((h1 >> 7) & 1) << 3) | (h1 & 7);
            rm = (h1 >> 3) & 15;
        } else {
            rm = (h1 >> 3) & 15;
            if (((h1 >> 7) & 1) == 0)
                ins_name = "bx";
            else
                ins_name = "blx";
        }
    } else if ((h1 >> 11) == 9) {
        ins_name = "ldr_lit";
        rt = (h1 >> 8) & 7;
        rn = 15;
        imm = (h1 & 255) * 4;
        target = ((addr + 4) & 0xfffffffc) + imm;
    } else if ((h1 >> 12) == 5) {
        int op = (h1 >> 9) & 7;
        rm = (h1 >> 6) & 7;
        rn = (h1 >> 3) & 7;
        rt = h1 & 7;
        if (op == 0) ins_name = "str_reg";
        if (op == 1) ins_name = "strh_reg";
        if (op == 2) ins_name = "strb_reg";
        if (op == 3) ins_name = "ldrsb";
        if (op == 4) ins_name = "ldr_reg";
        if (op == 5) ins_name = "ldrh_reg";
        if (op == 6) ins_name = "ldrb_reg";
        if (op == 7) ins_name = "ldrsh";
    } else if ((h1 >> 13) == 3) {
        int b = (h1 >> 12) & 1;
        int l = (h1 >> 11) & 1;
        imm = (h1 >> 6) & 31;
        rn = (h1 >> 3) & 7;
        rt = h1 & 7;
        if (b == 0) {
            imm = imm * 4;
            if (l == 0)
                ins_name = "str_imm";
            else
                ins_name = "ldr_imm";
        } else {
            if (l == 0)
                ins_name = "strb_imm";
            else
                ins_name = "ldrb_imm";
        }
    } else if ((h1 >> 12) == 8) {
        imm = ((h1 >> 6) & 31) * 2;
        rn = (h1 >> 3) & 7;
        rt = h1 & 7;
        if (((h1 >> 11) & 1) == 0)
            ins_name = "strh_imm";
        else
            ins_name = "ldrh_imm";
    } else if ((h1 >> 12) == 9) {
        rt = (h1 >> 8) & 7;
        rn = 13;
        imm = (h1 & 255) * 4;
        if (((h1 >> 11) & 1) == 0)
            ins_name = "str_sp";
        else
            ins_name = "ldr_sp";
    } else if ((h1 >> 12) == 10) {
        rd = (h1 >> 8) & 7;
        imm = (h1 & 255) * 4;
        if (((h1 >> 11) & 1) == 0) {
            ins_name = "adr";
            rn = 15;
            target = ((addr + 4) & 0xfffffffc) + imm;
        } else {
            ins_name = "add_sp_imm";
            rn = 13;
        }
    } else if ((h1 >> 12) == 11) {
        if ((h1 >> 8) == 0xb0) {
            rd = 13;
            rn = 13;
            imm = (h1 & 127) * 4;
            if (((h1 >> 7) & 1) == 0)
                ins_name = "add_sp";
            else
                ins_name = "sub_sp";
        } else if ((h1 >> 8) == 0xb2) {
            int op = (h1 >> 6) & 3;
            rm = (h1 >> 3) & 7;
            rd = h1 & 7;
            if (op == 0) ins_name = "sxth";
            if (op == 1) ins_name = "sxtb";
            if (op == 2) ins_name = "uxth";
            if (op == 3) ins_name = "uxtb";
        } else if ((h1 >> 9) == 0x5a) {
            ins_name = "push";
            reglist = h1 & 255;
            if (((h1 >> 8) & 1) == 1)
                reglist = reglist | (1 << 14);
        } else if ((h1 >> 9) == 0x5e) {
            ins_name = "pop";
            reglist = h1 & 255;
            if (((h1 >> 8) & 1) == 1)
                reglist = reglist | (1 << 15);
        } else if ((h1 >> 6) == 0x2e8) {
            ins_name = "rev";
            rm = (h1 >> 3) & 7;
            rd = h1 & 7;
        } else if (h1 == 0xbf00) {
            ins_name = "nop";
        }
    } else if ((h1 >> 12) == 12) {
        rn = (h1 >> 8) & 7;
        reglist = h1 & 255;
        if (((h1 >> 11) & 1) == 0)
            ins_name = "stm";
        else
            ins_name = "ldm";
    } else if ((h1 >> 12) == 13) {
        int c = (h1 >> 8) & 15;
        if (c == 15) {
            ins_name = "svc";
            imm = h1 & 255;
        } else if (c == 14) {
            ins_name = "undefined";
        } else {
            ins_name = "b_cond";
            cond = c;
            unsigned int off = (h1 & 255) << 1;
            if ((off & 0x100) != 0)
                off = off | 0xfffffe00;
            imm = off;
            target = addr + 4 + off;
        }
    } else if ((h1 >> 11) == 28) {
        ins_name = "b";
        unsigned int off = (h1 & 0x7ff) << 1;
        if ((off & 0x800) != 0)
            off = off | 0xfffff000;
        imm = off;
        target = addr + 4 + off;
    }
}

string rname(int r)
{
    if (r == 13)
        return "sp";
    if (r == 14)
        return "lr";
    if (r == 15)
        return "pc";
    if (r == 12)
        return "ip";
    if (r == 11)
        return "fp";
    if (r == 10)
        return "sl";
    return "r" + to_string(r);
}

string hexs(unsigned int x)
{
    char buf[20];
    sprintf(buf, "%x", x);
    return buf;
}

string listtext()
{
    string s = "{";
    bool first = true;
    for (int i = 0; i < 16; i++) {
        if ((reglist >> i) & 1) {
            if (!first)
                s = s + ", ";
            s = s + rname(i);
            first = false;
        }
    }
    s = s + "}";
    return s;
}

string disasm()
{
    string n = ins_name;
    string D = rname(rd);
    string N = rname(rn);
    string M = rname(rm);
    string T = rname(rt);
    string I = "#" + to_string(imm);

    if (n == "lsl_imm") {
        if (imm == 0)
            return "movs " + D + ", " + M;
        return "lsls " + D + ", " + M + ", " + I;
    }
    if (n == "lsr_imm") return "lsrs " + D + ", " + M + ", " + I;
    if (n == "asr_imm") return "asrs " + D + ", " + M + ", " + I;
    if (n == "add_reg") return "adds " + D + ", " + N + ", " + M;
    if (n == "sub_reg") return "subs " + D + ", " + N + ", " + M;
    if (n == "add_imm3") return "adds " + D + ", " + N + ", " + I;
    if (n == "sub_imm3") return "subs " + D + ", " + N + ", " + I;
    if (n == "mov_imm") return "movs " + D + ", " + I;
    if (n == "cmp_imm") return "cmp " + N + ", " + I;
    if (n == "add_imm8") return "adds " + D + ", " + I;
    if (n == "sub_imm8") return "subs " + D + ", " + I;
    if (n == "and") return "ands " + D + ", " + M;
    if (n == "eor") return "eors " + D + ", " + M;
    if (n == "lsl_reg") return "lsls " + D + ", " + M;
    if (n == "lsr_reg") return "lsrs " + D + ", " + M;
    if (n == "asr_reg") return "asrs " + D + ", " + M;
    if (n == "adc") return "adcs " + D + ", " + M;
    if (n == "sbc") return "sbcs " + D + ", " + M;
    if (n == "ror") return "rors " + D + ", " + M;
    if (n == "tst") return "tst " + N + ", " + M;
    if (n == "rsb") return "negs " + D + ", " + M;
    if (n == "cmp_reg") return "cmp " + N + ", " + M;
    if (n == "cmn") return "cmn " + N + ", " + M;
    if (n == "orr") return "orrs " + D + ", " + M;
    if (n == "mul") return "muls " + D + ", " + M;
    if (n == "bic") return "bics " + D + ", " + M;
    if (n == "mvn") return "mvns " + D + ", " + M;
    if (n == "add_hi") return "add " + D + ", " + M;
    if (n == "cmp_hi") return "cmp " + N + ", " + M;
    if (n == "mov_hi") {
        if (half1 == 0x46c0)
            return "nop";
        return "mov " + D + ", " + M;
    }
    if (n == "bx") return "bx " + M;
    if (n == "blx") return "blx " + M;
    if (n == "ldr_lit") return "ldr " + T + ", [pc, " + I + "]";
    if (n == "str_reg") return "str " + T + ", [" + N + ", " + M + "]";
    if (n == "strh_reg") return "strh " + T + ", [" + N + ", " + M + "]";
    if (n == "strb_reg") return "strb " + T + ", [" + N + ", " + M + "]";
    if (n == "ldrsb") return "ldrsb " + T + ", [" + N + ", " + M + "]";
    if (n == "ldr_reg") return "ldr " + T + ", [" + N + ", " + M + "]";
    if (n == "ldrh_reg") return "ldrh " + T + ", [" + N + ", " + M + "]";
    if (n == "ldrb_reg") return "ldrb " + T + ", [" + N + ", " + M + "]";
    if (n == "ldrsh") return "ldrsh " + T + ", [" + N + ", " + M + "]";
    if (n == "str_imm") return "str " + T + ", [" + N + ", " + I + "]";
    if (n == "ldr_imm") return "ldr " + T + ", [" + N + ", " + I + "]";
    if (n == "strb_imm") return "strb " + T + ", [" + N + ", " + I + "]";
    if (n == "ldrb_imm") return "ldrb " + T + ", [" + N + ", " + I + "]";
    if (n == "strh_imm") return "strh " + T + ", [" + N + ", " + I + "]";
    if (n == "ldrh_imm") return "ldrh " + T + ", [" + N + ", " + I + "]";
    if (n == "str_sp") return "str " + T + ", [sp, " + I + "]";
    if (n == "ldr_sp") return "ldr " + T + ", [sp, " + I + "]";
    if (n == "adr") return "add " + D + ", pc, " + I;
    if (n == "add_sp_imm") return "add " + D + ", sp, " + I;
    if (n == "add_sp") return "add sp, " + I;
    if (n == "sub_sp") return "sub sp, " + I;
    if (n == "sxth") return "sxth " + D + ", " + M;
    if (n == "sxtb") return "sxtb " + D + ", " + M;
    if (n == "uxth") return "uxth " + D + ", " + M;
    if (n == "uxtb") return "uxtb " + D + ", " + M;
    if (n == "rev") return "rev " + D + ", " + M;
    if (n == "push") return "push " + listtext();
    if (n == "pop") return "pop " + listtext();
    if (n == "nop") return "nop";
    if (n == "stm") return "stmia " + N + "!, " + listtext();
    if (n == "ldm") {
        if ((reglist >> rn) & 1)
            return "ldmia " + N + ", " + listtext();
        return "ldmia " + N + "!, " + listtext();
    }
    if (n == "svc") return "svc " + to_string(imm);
    if (n == "b_cond") {
        string c[14] = {"eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le"};
        return "b" + c[cond] + " " + hexs(target);
    }
    if (n == "b") return "b " + hexs(target);
    if (n == "bl") return "bl " + hexs(target);
    return "undefined";
}

void print_disasm(unsigned int start, unsigned int end)
{
    unsigned int a = start;
    while (a < end) {
        bool isdata = false;
        for (int i = 0; i < npool; i++) {
            if (pool[i] == a)
                isdata = true;
        }
        if (isdata) {
            unsigned int w = get_byte(a) | (get_byte(a + 1) << 8) | (get_byte(a + 2) << 16) | (get_byte(a + 3) << 24);
            printf("%08x: %08x .word 0x%08x\n", a, w, w);
            a = a + 4;
            continue;
        }
        unsigned short h1 = get_byte(a) | (get_byte(a + 1) << 8);
        unsigned short h2 = get_byte(a + 2) | (get_byte(a + 3) << 8);
        decode(h1, h2, a);
        if (ins_size == 4)
            printf("%08x: %04x%04x %s\n", a, h1, h2, disasm().c_str());
        else
            printf("%08x: %04x %s\n", a, h1, disasm().c_str());
        if (ins_name == "ldr_lit" && npool < 100000) {
            pool[npool] = target;
            npool++;
        }
        a = a + ins_size;
    }
}
