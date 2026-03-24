#define PACKER_ASMSTUB
#include "packer.h"
#undef PACKER_ASMSTUB
bits 64

entry_point:
    jmp real_stub

    target_text_addr: dq 0xAAAAAAAAAAAAAAAA
    target_text_len:  dq 0xBBBBBBBBBBBBBBBB
    original_entry:   dq 0xCCCCCCCCCCCCCCCC
    stub_self_vaddr:  dq 0xDDDDDDDDDDDDDDDD

real_stub:
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push rbp ; dummy for alignment

    ; compute ASLR base, keep it in r15
    lea  r15, [rel entry_point]
    mov  rbx, 0xDDDDDDDDDDDDDDDD
    sub  r15, rbx                       ; r15 = base

    ; compute runtime .text address in rdi
    mov  rdi, [rel target_text_addr]    ; PIE offset of .text
    add  rdi, r15                       ; rdi = runtime .text addr

    ; mprotect(page_align(rdi), len + 0x1000, RWX)
    mov  rax, 10
    mov  rsi, [rel target_text_len]
    add  rsi, 0x1000
    and  rdi, ~0xFFF
    mov  rdx, 7
    syscall

    ; XOR decode loop
    mov  rsi, [rel target_text_addr]
    add  rsi, r15                       ; rsi = runtime .text addr
    mov  rcx, [rel target_text_len]
    lea  rdx, [rel xor_key]
    mov  r8,  KEY_SIZE
    xor  rbx, rbx

.decode_loop:
    test rcx, rcx
    jz   .cleanup
    mov  al, [rdx + rbx]
    xor  [rsi], al
    inc  rsi
    inc  rbx
    cmp  rbx, r8
    jne  .no_wrap
    xor  rbx, rbx
.no_wrap:
    dec  rcx
    jnz  .decode_loop

.cleanup:
    ; compute runtime OEP in rdi, jump there
    mov  rax, [rel original_entry]
    add  rax, r15

    pop  rbp
    pop  r15
    pop  r14
    pop  r13
    pop  r12
    pop  r11
    pop  r10
    pop  r9
    pop  r8
    pop  rbp
    pop  rdi
    pop  rsi
    pop  rdx
    pop  rcx
    pop  rbx
    add  rsp, 8

    jmp  rax

xor_key: db KEY, 0
