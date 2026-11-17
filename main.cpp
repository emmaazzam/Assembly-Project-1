#include <cstdio>
#include <cstdlib>
#include <string>
#include "partA.h"
#include "partC.h"
using namespace std;

unsigned int reg[16];
bool pc_changed = false;
int flagN = 0;
int flagZ = 0;
int flagC = 0;
int flagV = 0;

unsigned long long instret = 0;
unsigned long long cycles = 0;
unsigned int rand_state = 2463534242u;
bool trace_on = true;
bool exit_now = false;
int exit_status = 0;

FILE* tracef = NULL;
bool m0plus = false;

void print_trace(unsigned int pc, unsigned short h1, unsigned short h2, unsigned int old[16])
{
    if (ins_size == 4)
        fprintf(tracef, "%08x %04x%04x", pc, h1, h2);
    else
        fprintf(tracef, "%08x %04x", pc, h1);

    for (int i = 0; i <= 14; i++) {
        if (reg[i] != old[i]) {
            if (i == 13)
                fprintf(tracef, " sp=%08x", reg[i]);
            else if (i == 14)
                fprintf(tracef, " lr=%08x", reg[i]);
            else
                fprintf(tracef, " r%d=%08x", i, reg[i]);
        }
    }

    for (int i = 0; i < wr_count - 1; i++) {
        for (int j = 0; j < wr_count - 1 - i; j++) {
            if (wr_addr[j] > wr_addr[j + 1]) {
                unsigned int t = wr_addr[j];
                wr_addr[j] = wr_addr[j + 1];
                wr_addr[j + 1] = t;
                t = wr_val[j];
                wr_val[j] = wr_val[j + 1];
                wr_val[j + 1] = t;
                int s = wr_size[j];
                wr_size[j] = wr_size[j + 1];
                wr_size[j + 1] = s;
            }
        }
    }
    for (int i = 0; i < wr_count; i++) {
        if (wr_size[i] == 4)
            fprintf(tracef, " [%08x]=%08x", wr_addr[i], wr_val[i]);
        else if (wr_size[i] == 2)
            fprintf(tracef, " [%08x]=%04x", wr_addr[i], wr_val[i]);
        else
            fprintf(tracef, " [%08x]=%02x", wr_addr[i], wr_val[i]);
    }

    fprintf(tracef, " NZCV=%d%d%d%d ; %s\n", flagN, flagZ, flagC, flagV, disasm().c_str());
}

void finish()
{
    fflush(stdout);
    if (tracef != NULL)
        fclose(tracef);
}

int main(int argc, char* argv[])
{
    bool dis = false;
    string tracefile = "";
    unsigned long long max_instr = 100000000;
    string program = "";

    for (int i = 1; i < argc; i++) {
        string a = argv[i];
        if (a == "--disasm") {
            dis = true;
        } else if (a == "--trace" && i + 1 < argc) {
            tracefile = argv[i + 1];
            i++;
        } else if (a == "--max-instr" && i + 1 < argc) {
            max_instr = strtoull(argv[i + 1], NULL, 0);
            i++;
        } else if (a == "--seed" && i + 1 < argc) {
            rand_state = strtoul(argv[i + 1], NULL, 0);
            i++;
        } else if (a == "--cpu" && i + 1 < argc) {
            if (string(argv[i + 1]) == "m0plus")
                m0plus = true;
            i++;
        } else {
            program = a;
        }
    }

    if (program == "") {
        fprintf(stderr, "usage: iss [--disasm] [--trace FILE] [--max-instr N] [--seed N] [--cpu m0|m0plus] PROGRAM\n");
        return 253;
    }

    if (load_program(program) != 0) {
        fprintf(stderr, "could not load %s\n", program.c_str());
        return 253;
    }

    if (dis) {
        print_disasm(text_start, text_end);
        return 0;
    }

    if (tracefile != "") {
        tracef = fopen(tracefile.c_str(), "w");
        if (tracef == NULL) {
            fprintf(stderr, "could not open %s\n", tracefile.c_str());
            return 253;
        }
    }

    for (int i = 0; i < 16; i++)
        reg[i] = 0;
    reg[14] = 0xffffffff;
    unsigned int sp0 = get_byte(0) | (get_byte(1) << 8) | (get_byte(2) << 16) | (get_byte(3) << 24);
    unsigned int pc0 = get_byte(4) | (get_byte(5) << 8) | (get_byte(6) << 16) | (get_byte(7) << 24);
    reg[13] = sp0 & 0xfffffffc;
    if ((pc0 & 1) == 0) {
        finish();
        fault("INVSTATE", pc0);
    }
    reg[15] = pc0 & 0xfffffffe;

    while (true) {
        if (instret >= max_instr) {
            finish();
            fprintf(stderr, "LIMIT at pc=0x%08x\n", reg[15]);
            return 254;
        }

        unsigned int pc = reg[15];
        ins_addr = pc;
        unsigned short h1 = fetch16(pc);
        unsigned short h2 = 0;
        int top5 = h1 >> 11;
        if (top5 == 29 || top5 == 30 || top5 == 31)
            h2 = fetch16(pc + 2);
        decode(h1, h2, pc);

        unsigned int old[16];
        for (int i = 0; i < 16; i++)
            old[i] = reg[i];
        wr_count = 0;
        int before = data_access;
        pc_changed = false;

        if (ins_name == "undefined") {
            fault("UNDEFINED", pc);
        } else if (ins_name == "svc") {
            do_svc(imm);
        } else if (exec_load_store()) {
        } else if (exec_alu_branch()) {
        } else {
            fault("UNDEFINED", pc);
        }

        instret++;
        cycles = cycles + 1 + (data_access - before);
        if (pc_changed) {
            if (m0plus)
                cycles = cycles + 1;
            else
                cycles = cycles + 2;
        }
        if (ins_name == "bl")
            cycles = cycles + 1;

        if (tracef != NULL && trace_on)
            print_trace(pc, h1, h2, old);

        if (exit_now) {
            finish();
            return exit_status;
        }

        if (!pc_changed)
            reg[15] = pc + ins_size;
    }
    return 0;
}
