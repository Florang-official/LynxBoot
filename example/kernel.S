.intel_syntax noprefix
.section .multiboot, "a"
.align 4
.long 0x1BADB002, 3, -(0x1BADB002 + 3)
.text
.global _start
_start:
    test dword ptr [ebx], 4096     /* framebuffer? */
    jz 3f
    mov edi, [ebx+88]
    mov eax, [ebx+96]
    mul dword ptr [ebx+104]
    mov ecx, eax
    shr ecx, 2
    mov eax, 0x00208040
    cld
    rep stosd
    jmp 2f
3:
    mov esi, offset msg
    mov edi, 0xB8000 + 160*12
    mov ah, 0x2F
1:  lodsb
    test al, al
    jz 2f
    stosw
    jmp 1b
2:  cli
    hlt
    jmp 2b
msg: .asciz "Test kernel is running!"
