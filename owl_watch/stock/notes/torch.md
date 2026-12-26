# The lamp on the side of the case

Read on 25 December 2026 from the owner's backup, run in the emulator (`../emu`), without the watch. Grades: **A** run in the emulator and
seen in the registers, **B** read from caller and body, **C** guess. Addresses are without the Thumb bit.

**There is a real lamp, the original does not only make the screen white.** The owner has seen it on the watch, also switched by us:
in version 1.0 the page Licht switches it on and off (confirmed on the real watch, 25 December 2026). The emulator shows only registers.

## From the finger to the register: grade A

The torch page of the original was opened with its own function and tapped at 120, 140 through the original touch queue.

| Step | Address |
|---|---|
| open the page: group `0x6D50`, screen `0x6D51` | `0x10425478`, screen `0x1042897c` |
| finger down, move, up | `0x1042ed10`, `0x1042ede4`, `0x1042ee84` |
| change the state (16 bit at `0xF01867EC`), paint picture 1 (off) or 2 (on) | `0x10431326`, `0x104312a8` |
| switch the lamp to the state | `0x10431310` |
| **lamp, argument 1 on, 0 off** | **`0x10376714`** |
| first half: pin 8 | `0x10398c0c` |
| second half: message `0x36d8` to the phone task, part 5, level 3 | `0x1037137c`, then `0x1008ac00` |

A tap changes the state, a finger that moves up switches on, down switches off. The two pictures lie on the storage chip, so they were not seen.

| All register writes, in this order | On | Off |
|---|---|---|
| `0xA0020C10` pin 8 to mode 0, `0xA0020004` output | `0x100` | `0x100` |
| pin 8 | high, `0xA0020304 = 0x100` | low, `0xA0020308 = 0x100` |
| pulse of the key light | `0xA0740014 = 1` | |
| clock of this pulse | `0xA0730010 = 2` | `0xA073000C = 2` |
| key light output `0xA0700C80` bit 0 | 1 | 0 |

* **Which of the two outputs feeds the LED is not known.** So call the function and do not copy half of it.
* Brightness: no steps. Levels 1 to 5 of part 5 all give the pulse value 1. The code knows 0, 1 and 2 for 0, 50 and 100 percent (B), so 1 is half.
* Current limit: not found. The original writes only bit 0 of `0xA0700C80` when it switches. What the other bits hold on the watch is not known.
* The key light clock tells the chip not to sleep deeply (`0x1030c288`, B). So the lamp costs more than the LED alone.

## What the original does by itself

| Case | Result | Grade |
|---|---|---|
| glass goes dark, 60 s | lamp **stays on**, on after waking too | A |
| 5.4 minutes with the glass kept on | stays on, no time limit seen | A |
| another screen covers the page | stays on | A |
| the group of the page is closed | stays on. The way out with the button was not run | A |
| start of the watch | off, `0x102e7600` on the way to the home screen | A |
| call, low battery | nothing found: only five places call the lamp function, the start, the torch page, and three of a test page (`0x1039a602`, `0x1039a610`, `0x1040ccd0`). A run with low voltage failed to change the percent, so it proves nothing | B |

So whoever switches the lamp on must switch it off.

## Other lamps

Part 5 is the only key light, and the factory test uses it too (`0x103d615e`). No flash light for the camera and no charging LED was found: the camera
uses only the pins 26 and 9, and the table of pins at `0x1012e67c` has no other free output (B).

## Why our bare metal test gave no light

`torch()` in `linux/hw/a23.c` came from this same firmware, not from another phone, and pin and bit are right. It lacks the pulse (`0xA0740014`) and its clock (`0xA0730010`). If the LED
hangs on the key light output, that explains the dark lamp. **C**, not measured.

## Addresses, proposal for `sym_system.h`

```
#define sy_torch        SY_FN(void (*)(int on), 0x10376715)     /* [A] MMI task, does not wait. The original never switches it off by itself */
#define SY_PART_TORCH   5                                       /* [A] the key light half of it, for sy_part and sy_part_ask */
```

Directly by register, for a moment when no task runs any more: `0xA0020308 = 0x100`, then clear bit 0 of `0xA0700C80`.

## Our side

mvp3 has its own version: `st_torch` in `stock.h`, `lamp()` in `port.c`, `os_torch()` in `core/owl.c`. It switches off when the page is left, in `leave()`, in the dark, on our own
page, and before the chip is restarted. A second patch, not applied, changes only three things:

* Battery: off at the lowest step. The percent byte `0xF010D3A8` never goes below 10, so the test must be "10 or less", "below 10" would never be true.
* 5 minutes after opening instead of 2 minutes after the last touch.
* The lamp stays on in the dark, as in the original.

Run in the emulator with this patch, **A**: button, tap, covered and back, dark, battery 10 and 50, five minutes (299 s), button held for 4 s: the registers were written on and off
each time. Not covered: near the lowest step the lamp could go off and on again when the voltage recovers. The choice between lamp and white screen is not made yet.

`sim/test.c` passes with sanitizers in its short form (`QUICK`). Two old checks were changed for the new rules (Licht no longer closes after 2 minutes, and no longer in the dark). Each longer wait in this test
also shifts the random numbers of the dice check. One such shift failed it (20.7, limit 20.5) with the untouched core as well. 200 shifts gave the mean values of fair dice and one value above a limit.

## Proposal for `linux/owl test`

Compiled, not run. `torch(how)` gets two bits, 1 pin 8 and 2 the key light output with pulse and clock. Command `0xF6` takes 2, 4 or 6, and step 6 of the test shows them one after the other for one second
each and asks after each. The answer tells which output feeds the LED. The limit of 2 seconds in `main.c` stays.

```
void torch(int how)
{
	pin_put(8, how & 1); pin_mode(8, 0); pin_dir(8, 1);
	if (how & 2) { R16(0xA0740014u) = 1; R16(0xA0730010u) = 2; }
	R16(0xA0700C80u) = (uint16_t)((R16(0xA0700C80u) & ~1u) | (how >> 1 & 1));
	if (!(how & 2)) R16(0xA073000Cu) = 2;
}
main.c   if ((on | outputs) & 6) torch(on >> 1 & 3);
```
