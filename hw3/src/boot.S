#include "asm.h"  
#include "mmu.h"

.extern main      # main() is defined in C; tell the assembler it's external
.global start     # assembler directive that makes the start symbol visible to the linker.
# Note: The linker needs to know the entry point and looks for a symbol named start by convention

.code32           # Tells the assembler to encode all following instructions as 32-bit x86 instructions
.section .text    # place the following code in the executable .text section
start:
    
    # In 32 bit mode we use segmentation but not paging so to switch to 64 we have to set up
    # a simple page table.

    mov $p3_table, %eax        
    or $(PTE_P | PTE_W), %eax  
    mov %eax, p4_table         

    mov $p2_table, %eax        
    or $(PTE_P | PTE_W), %eax  
    mov %eax, p3_table         

    mov $(PTE_P | PTE_W | PTE_PS), %eax  
    mov %eax, p2_table                   

    mov p4_table, %eax  
    mov %eax, %cr3      

    mov %cr4, %eax      
    or $(CR4_PAE), %eax 
    mov %eax, %cr4      

    mov $(EFER_MSR), %ecx   
    rdmsr                   
    or $(EFER_MSR_LME), %eax
    wrmsr                   

    mov %cr0, %eax     
    or $(CR0_PG), %eax  
    mov %eax, %cr0      

    lgdt gdt64desc                  
    ljmp $(SEG_KCODE<<3), $start64  

.code64   # now we can use 64 bit instructions

start64:
    movabs $(stack + 4096), %rsp  # point %rsp to top of the 4KB stack 
    call main                     # call the C kernel entry point

.section .bss   
.p2align 12     # align to 4KB boundary 
p4_table: .skip 4096  # 4KB for the PML4 table (512 x 8-byte entries)
p3_table: .skip 4096  # 4KB for the PDPT table (512 x 8-byte entries)
p2_table: .skip 4096  # 4KB for the Page Directory (512 x 8-byte entries)

.section .data
.comm stack, 4096   # reserve 4KB for the stack
.p2align 3          # align GDT 

gdt64:
  SEG_NULLASM                        
  SEG64_ASM(STA_X|STA_R, SEG64_CODE) 
  SEG64_ASM(STA_W, SEG64_OTHER)      

gdt64desc:
  .word (gdt64desc - gdt64 - 1)  
  .quad gdt64                    
