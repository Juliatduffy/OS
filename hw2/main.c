// Homework 2 - ELF Loader
// Julia Duffy
//
// This program:
//   1) Reads an ELF file from disc
//   2) Allocates memory in memory for the file
//   3) Copies segments into memory
//   4) Jumps to the entry point of the code
//   5) Handles relocation (if we are dynamically linking)
//
// Useful materials:
// - https://refspecs.linuxfoundation.org/elf/elf.pdf
// - https://sourceware.org/git/?p=elfutils.git;a=blob;f=libelf/elf.h
//
// Further readings:
// - https://maskray.me/blog/2024-01-14-exploring-object-file-formats

#ifndef __x86_64__
// This loader only works on x86-64.
#error This code requires x86-64 support
#endif

#include <stdbool.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stddef.h>

// These structs hold imporant metadata from the ELF file being loaded.
// Instead of using elf.h in this file we have a simplified version

// ## Definitions
//
// Simplified from <elf.h> so things are easier to grok:

#ifndef Elf64_Ehdr

// This will hold the base address where we mmap the binary.
// Everything we load will live relative to this pointer.
void *load_base;

typedef struct {
    uint64_t r_offset;
    uint64_t r_info;
    int64_t  r_addend;
} Elf64_Rela;

// ### ELF Header
// ELF header
typedef struct {
    uint8_t  e_ident[16];   // magic bytes + format info
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;       // virtual address of entry point
    uint64_t e_phoff;       // file offset of program header table
    uint64_t e_shoff;       // file offset of section header table
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;   // size of one program header
    uint16_t e_phnum;       // number of program headers
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} Elf64_Ehdr;

// ### Program Header
// Program header
// This table describes the segments that the loader will load into memory
typedef struct {
    uint32_t p_type;     // PT_LOAD means load into memory
    uint32_t p_flags;
    uint64_t p_offset;   // file offset
    uint64_t p_vaddr;    // expected virtual address
    uint64_t p_paddr;
    uint64_t p_filesz;   // bytes in file
    uint64_t p_memsz;    // bytes in memory (can be different from file bc of alignment)
    uint64_t p_align;
} Elf64_Phdr;

#define PT_LOAD 1

// ### Section Header
typedef struct {
    uint32_t sh_name;
    uint32_t sh_type;
    uint64_t sh_flags;
    uint64_t sh_addr;
    uint64_t sh_offset;
    uint64_t sh_size;
    uint32_t sh_link;
    uint32_t sh_info;
    uint64_t sh_addralign;
    uint64_t sh_entsize;
} Elf64_Shdr;

#define SHT_SYMTAB  2
#define SHT_STRTAB  3
#define SHT_RELA    4
#define SHT_REL     9

// ### Relocation Entry
typedef struct {
    uint64_t r_offset;
    uint64_t r_info;
} Elf64_Rel;

#define ELF64_R_TYPE(val) ((val) & 0xffffffff)
#define ELF64_R_SYM(val)  ((val) >> 32)
#define R_X86_64_RELATIVE 8

// ### Symbol
typedef struct {
    uint32_t st_name;
    uint8_t  st_info;
    uint8_t  st_other;
    uint16_t st_shndx;
    uint64_t st_value;
    uint64_t st_size;
} Elf64_Sym;

#endif

#define PAGE_SIZE 4096

// Helper for printing debug messages
void LOG(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
}

// Print error message and crash
void ABORT(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    abort();
}

// Align size to page boundary. mmap allocates memory in page-sized chunks.
static size_t page_align(size_t v) {
    return (v + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
}

// This function is used to load an array of entries from the file into
// loader memory. It is used to access our program headers and section headers
void *load_multiple(FILE *f, size_t offset, size_t size,
                    size_t entry_size, size_t *num_ptr) {
    if (size % entry_size) {
        ABORT("Size not a multiple of entries\n");
    }

    void *entries = malloc(size);
    if (!entries) {
        ABORT("malloc failed\n");
    }

    size_t num = size / entry_size;
    fseek(f, offset, SEEK_SET);
    if (fread(entries, entry_size, num, f) != num) {
        ABORT("short read\n");
    }

    if (num_ptr) {
        *num_ptr = num;
    }
    return entries;
}

void *get_sm(Elf64_Sym *syms, char *strtab,
             int num_syms, const char *name,
             uint64_t min_vaddr) {
    for (int i = 0; i < num_syms; ++i) {
        if (strcmp(&strtab[syms[i].st_name], name) == 0) {
            return (uint8_t *)load_base +
                   (syms[i].st_value - min_vaddr);
        }
    }
    return NULL;
}

static const char *default_func_for_file(const char *filename) {
    if (strcmp(filename, "elf") == 0) {
        return "add";
    }
    if (strcmp(filename, "elf1") == 0) {
        return "linear_transform";
    }
    if (strcmp(filename, "elf_extra_credit") == 0) {
        return "linear_transform";
    }
    if (strcmp(filename, "ml_main") == 0) {
        return "ml_func";
    }
    return NULL;
}

int main(int argc, char* argv[]) {
    const char *filename = NULL;
    const char *funcname = NULL;

    // parse input
    if (argc < 2 || argc > 3) {
        ABORT("Usage: %s <elf file name> [function name]\n", argv[0]);
    }

    filename = argv[1];
    funcname = (argc == 3) ? argv[2] : default_func_for_file(filename);
    if (!funcname) {
        ABORT("No default function for '%s'. Pass a function name explicitly.\n", filename);
    }

    Elf64_Ehdr elf;
    int (*add)(int a, int b);  // elf.c
    int (*linear_transform)(int a); //elf1.c
    int ret, items;

    // filename + funcname are set above for flexible invocation.

    size_t max_vaddr = 0;
    size_t min_vaddr = UINT64_MAX;

    // Open the ELF file and read the raw bytes from disk
    FILE* f = fopen(filename, "rb");  // CHANGED: open in binary mode
    if (!f) {
        ABORT("open failed\n");
    }

    // Read the ELF header
    fread(&elf, sizeof(Elf64_Ehdr), 1, f);

    // Make sure program header size is correct
    if (elf.e_phentsize != sizeof(Elf64_Phdr)) {
        ABORT("Unexpected PHDR size\n");
    }

    // Load all program headers
    Elf64_Phdr *phs =
        load_multiple(f, elf.e_phoff,
                      elf.e_phnum * sizeof(Elf64_Phdr),
                      sizeof(Elf64_Phdr), NULL);

    // We now need to figure out how large of a memory block we must allocate to hold all PT_LOAD segments
    // Loop over program headers to find smallest and largest VA.
    // We only care about PT_LOAD entries
    for (int i = 0; i < elf.e_phnum; ++i) {
        if (phs[i].p_type != PT_LOAD) continue;

        // store smallest virtual address.
        if (phs[i].p_vaddr < min_vaddr){
            min_vaddr = phs[i].p_vaddr;
        }

        // store highest end address
        if (phs[i].p_vaddr + phs[i].p_memsz > max_vaddr){
            max_vaddr = phs[i].p_vaddr + phs[i].p_memsz;
        }
    }

    // Allocate a chunk of virtual memory for our program
    load_base = mmap(NULL, page_align(max_vaddr - min_vaddr),
                 PROT_READ | PROT_WRITE | PROT_EXEC,
                 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

    if (load_base == MAP_FAILED) ABORT("mmap failed\n");

    // Now copy each loadable segment into memory.
    for (int i = 0; i < elf.e_phnum; i++) {
        if (phs[i].p_type != PT_LOAD) continue;

        // Compute where this segment should go in our mmap.
        void *seg = (uint8_t *)load_base + (phs[i].p_vaddr - min_vaddr);

        // Seek to file offset and copy raw bytes.
        fseek(f, phs[i].p_offset, SEEK_SET);
        fread(seg, 1, phs[i].p_filesz, f);

        // If memory size > file size, zero the extra bytes
        if (phs[i].p_memsz > phs[i].p_filesz) {
            memset((seg+ phs[i].p_filesz), 0 , phs[i].p_memsz - phs[i].p_filesz);
        }
    }
    free(phs);

    if (elf.e_shentsize != sizeof(Elf64_Shdr)) {
        ABORT("Unexpected SHDR size\n");
    }

    Elf64_Shdr *shs =
        load_multiple(f, elf.e_shoff, elf.e_shnum * sizeof(Elf64_Shdr), sizeof(Elf64_Shdr), NULL);

    // INITIALIZE VARIABLES FOR RELOCATION:

    // counters for rels, relas, syms we need these for do malloc/load_multiple
    // where we are givem a pointer to an array, and we need to know how far to loop
    size_t relnum = 0, num_syms = 0, relanum = 0;

    // rels and relas are both pointers to an array of relocation entries from SHT_REL and SHT_RELA
    // relas entries have an with an explicit addend (r_addend) and is most common in xv6. rels do not have this.
    Elf64_Rela *relas = NULL;
    Elf64_Rel *rels = NULL;

    // Pointer to the symbol table SHT_SYMTAB. In some relocations we will be given an index into
    // this table to relocate however R_X86_64_RELATIVE usually does not need symbols
    Elf64_Sym *syms = NULL;

    // Pointer to the string table that matches the symbol table
    // usually a symbol name is read as: &strtab[syms[i].st_name]
    char *strtab = NULL;

    // ELF files can contain multiple SHT_STRTAB sections. This flag is used to track whether
    // we already found the string table we want, so we don’t accidentally overwrite it
    bool string_table = false;

    // Loads the ELF section headers and extracts relocation, symbol table, and string table sections
    // This is important for the linker to be able to do relocation.
    for (int i = 0; i < elf.e_shnum; i++) {
        Elf64_Shdr *sh = shs + i;
        switch (sh->sh_type) {
            case SHT_REL:
                rels =load_multiple(f, sh->sh_offset, sh->sh_size, sizeof(Elf64_Rel), &relnum);
                break;
            case SHT_RELA:
                relas =load_multiple(f, sh->sh_offset, sh->sh_size, sizeof(Elf64_Rela), &relanum);
                break;
            case SHT_SYMTAB:
                syms = load_multiple(f, sh->sh_offset, sh->sh_size, sizeof(Elf64_Sym), &num_syms);
                break;
            case SHT_STRTAB:
                strtab = load_multiple(f, sh->sh_offset, sh->sh_size, sizeof(char), NULL);
        }
    }
    free(shs);

    uint64_t delta = (uint64_t)load_base - min_vaddr;

    if (relas) {
        for (size_t j = 0; j < relanum; ++j) {
            // r_info packs: (sym_index << 32) | type
            uint32_t type = ELF64_R_TYPE(relas[j].r_info);

            if (type != R_X86_64_RELATIVE) {
                continue;
            }

            // r_offset is the ELF virtual address of the 8-byte slot that contains
            // the absolute address we need to relocate
            uint64_t *location = (uint64_t *)((uint8_t *)load_base + (relas[j].r_offset - min_vaddr));

            // r_addend is the original ELF virtual address that was written at r_offset. Here
            // we need to convert it to the correct runtime address based on load_base
            uint64_t value = (uint64_t)load_base + (relas[j].r_addend - min_vaddr);

            *location = value;
        }
        free(relas);
    }

    uint8_t *entry_addr = (uint8_t*)load_base + (elf.e_entry - min_vaddr);

    if (strcmp(funcname, "add") == 0) {
        add = (int(*)(int,int))entry_addr;
        ret = add(1,2);
        printf("add:%d\n", ret); 
    } else if (strcmp(funcname, "linear_transform") == 0) {
        linear_transform = (int(*)(int))entry_addr;
        ret = linear_transform(5); 
        printf("linear_transform'd to :%d\n", ret);
    }

    fclose(f);
    return 0;
}