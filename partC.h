#include <string>
using namespace std;

extern unsigned char rom[0x100000];
extern unsigned char ram[0x40000];
extern unsigned int text_start;
extern unsigned int text_end;

extern int flagN, flagZ, flagC, flagV;

extern unsigned long long instret;
extern unsigned long long cycles;
extern unsigned int rand_state;
extern bool trace_on;
extern bool exit_now;
extern int exit_status;

extern unsigned int wr_addr[64];
extern unsigned int wr_val[64];
extern int wr_size[64];
extern int wr_count;

bool mapped(unsigned int addr);
bool is_rom(unsigned int addr);
void set_byte(unsigned int addr, unsigned char v);
unsigned short fetch16(unsigned int addr);
unsigned int read_half(unsigned int addr);
unsigned int read_byte(unsigned int addr);
void write_half(unsigned int addr, unsigned int value);
void write_byte(unsigned int addr, unsigned int value);
int load_program(string file);

void do_svc(int n);

bool exec_alu_branch();
