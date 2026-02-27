// elf_explain.c has two initialized and one uninitialized global 
// variables; therefore, the ELF file contains a .data section of 8 
// bytes for the initialized variables, and a .bss section of 8 bytes, 
// of which 4 bytes are used by the uninitialized variable and the 
// remaining space is added due to alignment and linker padding.
int b = 3, c = 4, d;

int quadruple(int a) {
    return a * c + b * d;
}

int magic() {
    return 14 * b;
}