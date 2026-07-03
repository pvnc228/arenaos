.set ALIGN,    1<<0             # align loaded modules on page boundaries
.set MEMINFO,  1<<1             # provide memory map
.set FLAGS,    ALIGN | MEMINFO  # this is the Multiboot 'flag' field
.set MAGIC,    0x1BADB002       # 'magic number' lets bootloader find the header
.set CHECKSUM, -(MAGIC + FLAGS) # checksum of above, to prove we are multiboot

.section .multiboot
.align 4
.long MAGIC
.long FLAGS
.long CHECKSUM

.section .bss
.align 16
stack_bottom:
.skip 16384 # 16 KiB
stack_top:

.section .text
.global _start
.type _start, @function
_start:
	/* 
     * The bootloader has loaded us into 32-bit protected mode on a x86 
     * machine. Interrupts are disabled. Paging is disabled. We need to 
     * set up a stack and enter the C kernel.
	 */
	mov $stack_top, %esp

	/* Enter the high-level kernel! */
	call kernel_main

	/* 
     * If the system has nothing more to do, put the computer into an 
     * infinite loop. To do that:
	 * 1) Disable interrupts with cli (clear interrupt enable in eflags).
	 * 2) Wait for the next interrupt with hlt (halt instruction).
	 * 3) Jump to the hlt instruction if it ever wakes up due to a 
	 *    non-maskable interrupt occurring or due to system management mode.
	 */
	cli
1:	hlt
	jmp 1b

.size _start, . - _start
