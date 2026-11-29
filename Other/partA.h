#include <string>
using namespace std;

extern string ins_name;
extern int rd, rn, rm, rt;
extern unsigned int imm;
extern int reglist;
extern int cond;
extern int ins_size;
extern unsigned int target;
extern unsigned short half1, half2;
extern unsigned int ins_addr;
extern int data_access;

void decode(unsigned short h1, unsigned short h2, unsigned int addr);
string disasm();
void print_disasm(unsigned int start, unsigned int end);
bool exec_load_store();

extern unsigned int reg[16];
extern bool pc_changed;
unsigned char get_byte(unsigned int addr);
unsigned int read_word(unsigned int addr);
void write_word(unsigned int addr, unsigned int value);
void fault(string type, unsigned int pc);
