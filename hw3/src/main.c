/*
Operating Systems - Homework 3
University of Utah

Julia Duffy
3/19/2026
*/

#include "console.h"
#include "types.h"
#include "mmu.h"

static void halt(void);
static void write_cr3(uint64 val);

int main(void)
{
    static __attribute__((__aligned__(PGSIZE))) pml4e_t pml4[NPML4ENTRIES];
    static __attribute__((__aligned__(PGSIZE))) pdpte_t pdpt[NPDENTRIES];  
    static __attribute__((__aligned__(PGSIZE))) pde_t pd[NPDENTRIES];  
    static __attribute__((__aligned__(PGSIZE))) pte_t pte_0[NPTENTRIES];   
    static __attribute__((__aligned__(PGSIZE))) pte_t pte_1[NPTENTRIES];   
    static __attribute__((__aligned__(PGSIZE))) pte_t pte_2[NPTENTRIES];   
    static __attribute__((__aligned__(PGSIZE))) pte_t pte_3[NPTENTRIES];   

    pml4 [0] = (uint64)pdpt | PTE_P | PTE_W;
    pdpt [0] = (uint64)pd | PTE_P | PTE_W;
    pd[0] = (uint64)pte_0 | PTE_P | PTE_W;
    pd[1] = (uint64)pte_1 | PTE_P | PTE_W;
    pd[2] = (uint64)pte_2 | PTE_P | PTE_W;
    pd[3] = (uint64)pte_3 | PTE_P | PTE_W;

    uint64 base = 0;
    for (int j = 0; j < NPTENTRIES; j++) {
        pte_0[j] = base | PTE_P | PTE_W;
        base += PGSIZE;
    }
    for (int j = 0; j < NPTENTRIES; j++) {
        pte_1[j] = base | PTE_P | PTE_W;
        base += PGSIZE;
    }
    for (int j = 0; j < NPTENTRIES; j++) {
        pte_2[j] = base | PTE_P | PTE_W;
        base += PGSIZE;
    }
    for (int j = 0; j < NPTENTRIES; j++) {
        pte_3[j] = base | PTE_P | PTE_W;
        base += PGSIZE;
    }

    write_cr3((uint64)pml4);
    
    // Initialize the console
    uartinit(); 
    printk("Hello from C\n");

    volatile int sum = 0;
    for (int i = 0; i < 64; i++) {
        uint64 addr = (uint64)i * 4096ULL * 32ULL;
        volatile int *p = (volatile int *)addr;
        sum += *p;
    }

    halt(); 
    return sum; 
}

static inline void halt(void)
{
    asm volatile("hlt" : : );
}

static inline void write_cr3(uint64 val)
{
    asm volatile("movq %0,%%cr3" : : "r" (val));
}

