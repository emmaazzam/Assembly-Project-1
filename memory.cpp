#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include "partA.h"
#include "partC.h"
using namespace std;

unsigned char rom[0x100000];
unsigned char ram[0x40000];
unsigned int text_start = 0;
unsigned int text_end = 0;

unsigned int wr_addr[64];
unsigned int wr_val[64];
int wr_size[64];
int wr_count = 0;

void fault(string type, unsigned int pc)
{
    fflush(stdout);
    fprintf(stderr, "FAULT %s at pc=0x%08x\n", type.c_str(), pc);
    exit(255);
}

bool mapped(unsigned int addr)
{
    if (addr < 0x100000)
        return true;
    if (addr >= 0x20000000 && addr < 0x20040000)
        return true;
    return false;
}

bool is_rom(unsigned int addr)
{
    if (addr < 0x100000)
        return true;
    return false;
}

unsigned char get_byte(unsigned int addr)
{
    if (addr < 0x100000)
        return rom[addr];
    if (addr >= 0x20000000 && addr < 0x20040000)
        return ram[addr - 0x20000000];
    return 0;
}

void set_byte(unsigned int addr, unsigned char v)
{
    if (addr < 0x100000)
        rom[addr] = v;
    if (addr >= 0x20000000 && addr < 0x20040000)
        ram[addr - 0x20000000] = v;
}

void log_write(unsigned int addr, unsigned int value, int size)
{
    if (wr_count < 64) {
        wr_addr[wr_count] = addr;
        wr_val[wr_count] = value;
        wr_size[wr_count] = size;
        wr_count++;
    }
}

unsigned short fetch16(unsigned int addr)
{
    if (!mapped(addr) || !mapped(addr + 1))
        fault("BUS", addr);
    return get_byte(addr) | (get_byte(addr + 1) << 8);
}

unsigned int read_word(unsigned int addr)
{
    if (addr % 4 != 0)
        fault("UNALIGNED", ins_addr);
    if (!mapped(addr) || !mapped(addr + 3))
        fault("BUS", ins_addr);
    return get_byte(addr) | (get_byte(addr + 1) << 8) | (get_byte(addr + 2) << 16) | (get_byte(addr + 3) << 24);
}

unsigned int read_half(unsigned int addr)
{
    if (addr % 2 != 0)
        fault("UNALIGNED", ins_addr);
    if (!mapped(addr) || !mapped(addr + 1))
        fault("BUS", ins_addr);
    return get_byte(addr) | (get_byte(addr + 1) << 8);
}

unsigned int read_byte(unsigned int addr)
{
    if (!mapped(addr))
        fault("BUS", ins_addr);
    return get_byte(addr);
}

void write_word(unsigned int addr, unsigned int value)
{
    if (addr % 4 != 0)
        fault("UNALIGNED", ins_addr);
    if (!mapped(addr) || !mapped(addr + 3) || is_rom(addr))
        fault("BUS", ins_addr);
    set_byte(addr, value & 255);
    set_byte(addr + 1, (value >> 8) & 255);
    set_byte(addr + 2, (value >> 16) & 255);
    set_byte(addr + 3, (value >> 24) & 255);
    log_write(addr, value, 4);
}

void write_half(unsigned int addr, unsigned int value)
{
    if (addr % 2 != 0)
        fault("UNALIGNED", ins_addr);
    if (!mapped(addr) || !mapped(addr + 1) || is_rom(addr))
        fault("BUS", ins_addr);
    set_byte(addr, value & 255);
    set_byte(addr + 1, (value >> 8) & 255);
    log_write(addr, value & 0xffff, 2);
}

void write_byte(unsigned int addr, unsigned int value)
{
    if (!mapped(addr) || is_rom(addr))
        fault("BUS", ins_addr);
    set_byte(addr, value & 255);
    log_write(addr, value & 255, 1);
}

int hexval(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

int load_bin(string file)
{
    FILE* f = fopen(file.c_str(), "rb");
    if (f == NULL)
        return 1;
    unsigned int a = 0;
    int c = fgetc(f);
    while (c != EOF) {
        if (!mapped(a)) {
            fclose(f);
            return 1;
        }
        set_byte(a, c);
        a++;
        c = fgetc(f);
    }
    fclose(f);
    text_start = 0;
    text_end = a;
    return 0;
}

int load_program(string file)
{
    if (file.size() > 4 && file.substr(file.size() - 4) == ".bin")
        return load_bin(file);

    ifstream f(file.c_str());
    if (!f)
        return 1;
    string line;
    string section = "";
    bool first_text = true;
    while (getline(f, line)) {
        if (line.find("Hex dump of section '") != string::npos) {
            int p = line.find("'");
            int q = line.find("'", p + 1);
            section = line.substr(p + 1, q - p - 1);
            continue;
        }
        int i = 0;
        while (i < (int)line.size() && (line[i] == ' ' || line[i] == '\t'))
            i++;
        if (i + 1 >= (int)line.size() || line[i] != '0' || line[i + 1] != 'x')
            continue;
        unsigned int addr = 0;
        int j = i + 2;
        while (j < (int)line.size() && hexval(line[j]) >= 0) {
            addr = addr * 16 + hexval(line[j]);
            j++;
        }
        if (j + 1 > (int)line.size())
            continue;
        string data = line.substr(j + 1, 35);
        string digits = "";
        string word = "";
        for (int k = 0; k <= (int)data.size(); k++) {
            if (k == (int)data.size() || data[k] == ' ') {
                bool good = true;
                for (int m = 0; m < (int)word.size(); m++) {
                    if (hexval(word[m]) < 0)
                        good = false;
                }
                if (!good || word.size() % 2 != 0 || word.size() > 8)
                    break;
                digits = digits + word;
                word = "";
            } else {
                word = word + data[k];
            }
        }
        unsigned int a = addr;
        for (int k = 0; k + 1 < (int)digits.size(); k = k + 2) {
            if (!mapped(a))
                return 1;
            set_byte(a, hexval(digits[k]) * 16 + hexval(digits[k + 1]));
            a++;
        }
        if (section == ".text") {
            if (first_text) {
                text_start = addr;
                first_text = false;
            }
            if (a > text_end)
                text_end = a;
        }
    }
    return 0;
}
