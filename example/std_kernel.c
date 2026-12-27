/* Multiboot kernel that prints using the LynxBoot std library */
#include <lynxboot/std/io.h>

__attribute__((section(".multiboot"), used, aligned(4)))
static const uint32_t header[] = { 0x1BADB002, 0, (uint32_t)-0x1BADB002 };

static void vga_putc(char c) {
    static int pos = 160 * 2;
    if (c == '\n') { pos += 160 - pos % 160; return; }
    ((volatile uint16_t *)0xB8000)[pos / 2] = 0x0F00 | (uint8_t)c;
    pos += 2;
}
__attribute__((used)) static void kmain(void) {
    lb_set_output(vga_putc);
    lb_printf("Hello from the LynxBoot std library!\nAnswer: %d (0x%x)\n", 42, 42);
}
static uint8_t stack[4096] __attribute__((used, aligned(16)));
__asm__(".global _start\n_start:\n mov $stack+4096, %esp\n call kmain\n cli\n1: hlt\n jmp 1b\n");
