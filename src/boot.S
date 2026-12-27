/* stage: BIOS El Torito (no-emulation) loads the whole binary at 0x7C00 */
.intel_syntax noprefix
.section .text.boot, "ax"
.global _start, bios_call, kernel_jump, long_jump, real_jump, chain_jump
.code16
_start:
    cli
    .byte 0xEA
    .word start0, 0
start0:
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    cld
    mov [boot_drive], dl
    cmp esi, 0x42535548      /* from the MBR (USB/HDD) */
    jne 9f
    mov byte ptr [boot_usb], 1
9:
    in al, 0x92              /* A20 */
    or al, 2
    and al, 0xFE
    out 0x92, al
    lgdt [gdtr]
    mov eax, cr0
    or al, 1
    mov cr0, eax
    .byte 0xEA
    .word pm_start, 0x08
.code32
pm_start:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x7C00
    mov edi, offset __bss_start
    mov ecx, offset __bss_end
    sub ecx, edi
    xor eax, eax
    rep stosb
    mov eax, offset __init_start
    mov ebx, offset __init_end
1:  cmp eax, ebx             /* C++ constructors */
    jae 2f
    push eax
    call dword ptr [eax]
    pop eax
    add eax, 4
    jmp 1b
2:  movzx eax, byte ptr [boot_usb]
    push eax
    movzx eax, byte ptr [boot_drive]
    push eax
    call kmain
3:  hlt
    jmp 3b

/* void bios_call(int n, struct regs *r) */
bios_call:
    push ebp
    push ebx
    push esi
    push edi
    mov al, [esp+20]
    mov [int_op+1], al
    mov esi, [esp+24]
    mov edi, offset rbuf
    mov ecx, 8
    rep movsd
    mov [saved_esp], esp
    .byte 0xEA
    .long pm16
    .word 0x18
.code16
pm16:
    mov ax, 0x20
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov eax, cr0
    and al, 0xFE
    mov cr0, eax
    .byte 0xEA
    .word rm, 0
rm:
    xor ax, ax
    mov ds, ax
    mov ss, ax
    mov eax, [rbuf]
    mov ebx, [rbuf+4]
    mov ecx, [rbuf+8]
    mov edx, [rbuf+12]
    mov esi, [rbuf+16]
    mov edi, [rbuf+20]
    mov es, [rbuf+24]
    mov ds, [rbuf+26]
    sti
int_op:
    .byte 0xCD, 0x00
    cli
    pushf
    push ds
    push eax
    xor ax, ax
    mov ds, ax
    pop dword ptr [rbuf]
    pop word ptr [rbuf+26]
    pop word ptr [rbuf+28]
    mov [rbuf+4], ebx
    mov [rbuf+8], ecx
    mov [rbuf+12], edx
    mov [rbuf+16], esi
    mov [rbuf+20], edi
    mov [rbuf+24], es
    mov [rbuf+30], bp
    cld
    lgdt [gdtr]
    mov eax, cr0
    or al, 1
    mov cr0, eax
    .byte 0xEA
    .word back32, 0x08
.code32
back32:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, [saved_esp]
    mov esi, offset rbuf
    mov edi, [esp+24]
    mov ecx, 8
    rep movsd
    pop edi
    pop esi
    pop ebx
    pop ebp
    ret

/* void kernel_jump(u32 entry, u32 info, u32 magic) */
kernel_jump:
    cli
    mov ecx, [esp+4]
    mov ebx, [esp+8]
    mov eax, [esp+12]
    jmp ecx

/* void long_jump(u32 entry, u32 info, u32 magic), page tables at 0x70000 */
long_jump:
    cli
    mov ebp, [esp+4]
    mov esi, [esp+8]
    mov edi, [esp+12]
    mov eax, cr4
    or eax, 0x20                /* PAE */
    mov cr4, eax
    mov eax, 0x70000
    mov cr3, eax
    mov ecx, 0xC0000080         /* EFER.LME */
    rdmsr
    or eax, 0x100
    wrmsr
    mov eax, cr0
    or eax, 0x80000000
    mov cr0, eax
    .byte 0xEA
    .long lm64
    .word 0x28
.code64
lm64:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov esp, 0x7BF8
    mov ebp, ebp
    mov edi, edi
    mov esi, esi
    jmp rbp
.code32
/* void real_jump(void): start a flat binary at 2000:0000 */
real_jump:
    cli
    .byte 0xEA
    .long pm16r
    .word 0x18
.code16
pm16r:
    mov ax, 0x20
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov eax, cr0
    and al, 0xFE
    mov cr0, eax
    .byte 0xEA
    .word rm2, 0
rm2:
    xor ax, ax
    mov ds, ax
    mov dl, [boot_drive]
    mov ax, 0x5000
    mov ss, ax
    mov sp, 0xFFFE
    mov ax, 0x2000
    mov ds, ax
    mov es, ax
    sti
    .byte 0xEA
    .word 0, 0x2000
.code32

/* void chain_jump(int bios_disk): the sector is already at 0x90000 */
chain_jump:
    cli
    mov al, [esp+4]
    mov [boot_drive], al
    mov esi, offset stub
    mov edi, 0x600
    mov ecx, offset stub_end - stub
    cld
    rep movsb
    .byte 0xEA
    .long pm16c
    .word 0x18
.code16
pm16c:
    mov ax, 0x20
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov dl, [boot_drive]
    mov eax, cr0
    and al, 0xFE
    mov cr0, eax
    .byte 0xEA
    .word 0x600, 0
stub:                       /* runs at 0x600 so it can overwrite 0x7C00 */
    mov ax, 0x9000
    mov ds, ax
    xor ax, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    xor si, si
    mov di, 0x7C00
    mov cx, 256
    cld
    rep movsw
    mov ds, ax
    sti
    .byte 0xEA
    .word 0x7C00, 0
stub_end:
.code32

.align 8
gdt:
    .quad 0
    .quad 0x00CF9A000000FFFF   /* 08 code32 */
    .quad 0x00CF92000000FFFF   /* 10 data32 */
    .quad 0x00009A000000FFFF   /* 18 code16 */
    .quad 0x000092000000FFFF   /* 20 data16 */
    .quad 0x00AF9A000000FFFF   /* 28 code64 */
gdtr:
    .word gdtr - gdt - 1
    .long gdt
boot_drive: .byte 0
boot_usb: .byte 0
.align 4
saved_esp: .long 0
rbuf: .space 32
