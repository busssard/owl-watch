	.arch armv5te
	.syntax unified
	.arm
	.global _start
_start:	mrs	r0, cpsr
	orr	r0, r0, #0xC0			@ no interrupts, nobody feeds the watchdog from now on
	msr	cpsr_c, r0
	ldr	r1, =0xA0030000
	ldr	r2, =0x1FE8			@ about 4 seconds, as the old software sets it
	strh	r2, [r1, #4]
	ldr	r2, =0x2245			@ key, on, as the watch had it (0x0005)
	bic	r2, r2, #0x40
	strh	r2, [r1]
	ldr	r2, =0x1971			@ count from now
	strh	r2, [r1, #8]
	ldr	r3, =0xA0180104			@ 32768 per second
	ldr	r4, [r3]
	ldr	r5, =400000000			@ second net, if this clock stands still
1:	ldr	r0, [r3]			@ the hang
	sub	r0, r0, r4
	cmp	r0, #0xA0000			@ 20 seconds
	bhs	2f
	subs	r5, r5, #1
	bne	1b
2:	ldr	r2, =0x1209			@ net: the watchdog has not come, restart by command
	strh	r2, [r1, #0x1C]
3:	b	3b
	.ltorg
