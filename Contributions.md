# Contributions

## Member 1: Emma
Thumb program for Q1 in HW 3 assignment  
Uploaded its .dump  

Decoder for all 43 instructions  
Core of disassembler 

Implemented all load and store execution
Implemented PUSH and POP execution

Tests:
Checked passing of public tests (first time around)
Test 5 — LDM with Base Register in Register List
Test 6 — Function Pointer Call using BLX
Test 7 — UNALIGNED Memory Fault
Test 8 — BUS Memory Fault


## Member 2: Malk
Thumb program for Q2 in HW 3 assignment  
Uploaded its .dump  

Implemented all arithmetic execution  
Implemented logic execution
Implemented all shift execution
Implemented flag behavior for instructions that update flags  

Implemented unconditional branching, BL and BX   
Implemented CMP with high registers  

Implemented tracing (with the exclusion of memory write)

Tests:
Checked passing of public tests (second time around after fixes)
Test 9 — INVSTATE Fault on Branch
Test 10 — INVSTATE Fault on Reset Vector
Test 11 — UNDEFINED Fault on Unsupported Instruction
Test 12 — UNDEFINED Fault on Invalid SVC Number

## Member 3: Omar
Thumb program from HW 3 assignment  
Uploaded its .dump  

Implemented command line interface for trace, disasm, max instruction, and seed

Implemented all system execution (console/SVC services & nop)
Implemented all extend and reverse execution
Implemented MVN execution
Implemented BLX execution
Implemented LDM and STM execution

Implemented memory write part of tracing

Tests:
Test 1 — Unsigned Overflow and Carry (0xFFFFFFFF + 1)
Test 2 — Signed Overflow (ADDS and SUBS)
Test 3 — Register Logical Shifts (LSLS and LSRS)
Test 4 — Register Arithmetic Shifts and Rotate (ASRS and RORS)
