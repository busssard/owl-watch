	.arch armv5te
	.syntax unified
	.section .text._start, "ax", %progbits
	.code 32
	.global _start
_start:	ldr	sp, =0x003F0000
	mov	r4, r0
	ldr	r0, =__fast_load		@ drawing code goes to the fast memory inside the chip
	ldr	r1, =__fast_start
	ldr	r2, =__fast_end
1:	cmp	r1, r2
	ldrlo	r3, [r0], #4
	strlo	r3, [r1], #4
	blo	1b
	ldr	r1, =__bss_start
	ldr	r2, =__bss_end
	mov	r3, #0
2:	cmp	r1, r2
	strlo	r3, [r1], #4
	blo	2b
	mov	r0, r4
	ldr	r1, =main_loop
	bx	r1
