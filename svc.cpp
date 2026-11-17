#include <cstdio>
#include <string>
#include "partA.h"
#include "partC.h"
using namespace std;

int pushed[8];
int npushed = 0;

int in_get()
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

bool is_space(int c)
{
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f')
        return true;
    return false;
}

void do_svc(int n)
{
    if (n == 0x00) {
        exit_now = true;
        exit_status = reg[0] & 0xff;
    } else if (n == 0x10) {
        putchar(reg[0] & 0xff);
    } else if (n == 0x11) {
        unsigned int a = reg[0];
        while (true) {
            if (!mapped(a))
                fault("BUS", ins_addr);
            if (get_byte(a) == 0)
                break;
            a++;
        }
        a = reg[0];
        while (get_byte(a) != 0) {
            putchar(get_byte(a));
            a++;
        }
    } else if (n == 0x12) {
        printf("%d", (int)reg[0]);
    } else if (n == 0x13) {
        printf("0x%08X", reg[0]);
    } else if (n == 0x14) {
        int c = in_get();
        if (c == EOF)
            reg[0] = 0xffffffff;
        else
            reg[0] = c & 0xff;
    } else if (n == 0x15) {
        int c = in_get();
        while (is_space(c))
            c = in_get();
        int sign = 0;
        if (c == '-' || c == '+') {
            sign = c;
            c = in_get();
        }
        if (c < '0' || c > '9') {
            in_unget(c);
            if (sign != 0)
                in_unget(sign);
            reg[0] = 0;
        } else {
            unsigned int v = 0;
            while (c >= '0' && c <= '9') {
                v = v * 10 + (c - '0');
                c = in_get();
            }
            in_unget(c);
            if (sign == '-')
                v = 0 - v;
            reg[0] = v;
        }
    } else if (n == 0x22) {
        unsigned int fd = reg[0];
        unsigned int buf = reg[1];
        unsigned int count = reg[2];
        if (fd != 0) {
            reg[0] = 0xfffffff7;
        } else {
            unsigned int got = 0;
            while (got < count) {
                int c = in_get();
                if (c == EOF)
                    break;
                if (!mapped(buf + got) || is_rom(buf + got))
                    fault("BUS", ins_addr);
                set_byte(buf + got, c);
                got++;
            }
            reg[0] = got;
        }
    } else if (n == 0x23) {
        unsigned int fd = reg[0];
        unsigned int buf = reg[1];
        unsigned int count = reg[2];
        if (fd != 1 && fd != 2) {
            reg[0] = 0xfffffff7;
        } else {
            for (unsigned int i = 0; i < count; i++) {
                if (!mapped(buf + i))
                    fault("BUS", ins_addr);
            }
            for (unsigned int i = 0; i < count; i++) {
                if (fd == 1)
                    fputc(get_byte(buf + i), stdout);
                else
                    fputc(get_byte(buf + i), stderr);
            }
            reg[0] = count;
        }
    } else if (n == 0x30) {
        unsigned long long v = instret + 1;
        reg[0] = v & 0xffffffff;
        reg[1] = v >> 32;
    } else if (n == 0x31) {
        unsigned long long v = cycles + 1;
        reg[0] = v & 0xffffffff;
        reg[1] = v >> 32;
    } else if (n == 0x32) {
        unsigned int x = rand_state;
        x = x ^ (x << 13);
        x = x ^ (x >> 17);
        x = x ^ (x << 5);
        rand_state = x;
        reg[0] = x;
    } else if (n == 0x40) {
        fflush(stdout);
        for (int i = 0; i <= 12; i++)
            fprintf(stderr, "r%d=%08x ", i, reg[i]);
        fprintf(stderr, "sp=%08x lr=%08x pc=%08x NZCV=%d%d%d%d\n", reg[13], reg[14], ins_addr, flagN, flagZ, flagC, flagV);
    } else if (n == 0x41) {
        unsigned int a = reg[0];
        unsigned int count = reg[1];
        for (unsigned int i = 0; i < count; i++) {
            if (!mapped(a + i))
                fault("BUS", ins_addr);
        }
        fflush(stdout);
        for (unsigned int i = 0; i < count; i++) {
            if (i % 16 == 0) {
                if (i != 0)
                    fprintf(stderr, "\n");
                fprintf(stderr, "%08x:", a + i);
            }
            fprintf(stderr, " %02x", get_byte(a + i));
        }
        if (count > 0)
            fprintf(stderr, "\n");
    } else if (n == 0x42) {
        trace_on = true;
    } else if (n == 0x43) {
        trace_on = false;
    } else {
        fault("UNDEFINED", ins_addr);
    }
}
