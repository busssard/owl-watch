#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests stock/telefon.h inside the original software. The network is played by hand: the functions of the telephone are replaced, and what they are asked for is written down. Our own
functions get the events over the three words in memory where the original looks for them. No SIM, no radio, no real number.

  python3 telefon.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER [--only NAME,NAME]"""
import struct, subprocess, sys
from home import *
from speaker import Speaker

A, B, C, F = '+491510000001', '+491510000002', '+491510000003', '+491510000099'      # two parents, somebody of the family, a stranger
AT = ROOM + 0x400                                                                    # events and messages lie here
REQUEST, CALLS, REDIAL = 0xF008D104, 0xF008D110, 0xF008D11C
OUT, IN, TALK = 1, 2, 4
SYM = dict(ready=0x103787E0, service=0x103723E2, busy=0x10371228, count=0x1037D39C, request=0x10370A48, answer=0x10324810, loud=0x1036FC3C, still=0x10371C70, enter=0x10377AF6, reply=0x1032A78C, away=0x10378108, vendor=0x102F6582)
FORBIDDEN = dict(make_call=0x10376C80, vendor_sos=0x104115C8, launcher=0x10370164)


def layout(out):
    """where the contacts lie in the saved block"""
    c = out / 'wo.c'; core = HERE.parents[1]; c.write_text(f'#include "{core}/core/owl.c"\n#include <stdio.h>\n#include <stddef.h>\nint main(void) {{ printf("%d %d %d %d", (int)offsetof(Save, kon), (int)sizeof(Kon), (int)offsetof(Kon, immer), (int)offsetof(Kon, num)); return 0; }}\n')
    subprocess.run(['gcc', '-std=gnu99', '-w', '-o', str(out / 'wo'), str(c), *(str(core / 'core' / f) for f in ('gfx.c', 'font.c', 'inhalt.c')), '-lm'], check=True, env={'PATH': '/usr/bin:/bin'}); return [int(x) for x in subprocess.run([str(out / 'wo')], capture_output=True, text=True).stdout.split()]


def main():
    a = arguments(__doc__, (('--nm', dict(type=Path, required=True)), ('--only', dict(default='')))); image, brom, names = a.image[0].read_bytes(), a.brom.read_bytes(), names_of(a.nm); bad = []; a.out.mkdir(exist_ok=True); kon, each, immer, num = layout(a.out)
    def say(*x): print(*x, flush=True)
    def check(t, ok, more=''): say(('  good  ' if ok else '  BAD   ') + t, more); ok or bad.append(t)

    def new(sim=1, service=3):
        w = Watch(image, brom, names); w.exceptions = True; w.start(); w.tick(150)
        if w.screen() == ALARM: w.tap(45, 267); w.tick(60)
        w.g = lambda n: w.r32(names[n]); w.n = n = dict(ready=sim, service=service, busy=0, state=0, asked=[], dialled=[], sound=[], replies=[], wrong=[])
        def request(m):
            what, d = m.arg(0), m.arg(1); n['asked'].append(what)
            if what == 1:
                s = ''.join(chr(m.r16(d + 2 + 2 * i)) for i in range(41)).split('\0')[0]; n['dialled'].append(s); n['busy'] = 1; assert m.r16(d) == 1
            return 0
        for k, f in dict(ready=lambda m: n['ready'], service=lambda m: n['service'], busy=lambda m: n['busy'], count=lambda m: int(bool(n['state'] & m.arg(0))), request=request, answer=lambda m: n['asked'].append('answer') or 0,
                         loud=lambda m: n['sound'].append('loud') or 0, still=lambda m: n['sound'].append('still') or 0, enter=lambda m: 0, away=lambda m: 0, reply=lambda m: n['replies'].append(('refused' if m.arg(0) == 1 else 'yes', m.arg(1), m.arg(2))) or 0,
                         vendor=lambda m: n['replies'].append(('vendor',)) or 0).items(): w.stub(SYM[k], f)
        for k, f in FORBIDDEN.items(): w.at(f, lambda k=k: n['wrong'].append(k))
        w.was = [w.r32(x) for x in (REQUEST, CALLS, REDIAL)]; w.stub(0x10408C6C, 0); w.mmi(0x1042E5C0); w.mmi(0x1042E540, 0); w.tick(40); assert w.screen() == OWL; w.s = Speaker(w)
        for i, (x, imm) in enumerate(((A, 1), (B, 1), (C, 0))): p = names['sv'] + kon + each * i; w.uc.mem_write(p + num, x.encode().ljust(17, b'\0')); w.uc.mem_write(p + immer, bytes([imm]))
        w.w32(names['dirty'], 1); w.tick(217 * 4); return w
    ours = lambda w: w.r32(CALLS) != w.was[1]
    def event(w, where, data): f = w.r32(w.r32(where)); w.uc.mem_write(AT, data); r = w.mmi(f, AT); w.tick(12); return r
    def info(w, call=1, was=0): w.uc.mem_write(AT + 0x40, bytes(0x140)); w.uc.mem_write(AT + 0x40, struct.pack('<Hhh', 1, 0, call)); w.uc.mem_write(AT + 0x40 + 0xB5, bytes([was])); return AT + 0x40
    def call(w, kind, call=1, was=0): return event(w, CALLS, struct.pack('<HHIB3xI', 0x3F2B, 16, 0, kind, info(w, call, was)))
    def done(w, what, result=0): w.uc.mem_write(AT + 0x20, bytes([result])); w.n['busy'] = 0; return event(w, REQUEST, struct.pack('<HHI4BI', 0x3F29, 16, 0, what, what, 0, 1, AT + 0x20))
    def outgoing(w): w.n['state'] = OUT; call(w, 1); done(w, 1)
    def ended(w, was, **k): w.n['state'] = 0; call(w, 6, was=was, **k)
    def ring(w, number, kind=0x91, seq=7):
        m = bytearray(0xB6); m[4], m[5], m[6] = 3, kind, len(number); m[7:7 + len(number)] = number.encode(); m[0xB5] = seq; w.uc.mem_write(AT + 0x200, bytes(m)); w.mmi(names['t_ask'] | 1, AT + 0x200, 0x10, 0); w.tick(12)
    def dial(w, i):
        while w.g('screen'): w.press()
        w.menu(); w.tap(120, 22 + 214); w.tick(10); w.tap(60 + i % 2 * 120, 22 + 43 + i // 2 * 40); w.tick(20)
    light = lambda w: w.r8(w.r32(0xF008C92C) + 3)
    never = lambda w: check('only saved numbers, no screen or SOS of the original', set(w.n['dialled']) <= {A, B, C} and not w.n['wrong'], (w.n['dialled'], w.n['wrong']))

    def no_sim():
        w = new(sim=0, service=1); check('no SIM: the core has no telephone, the events stay with the original', w.g('phone_there') == 0 and not ours(w)); w.menu(); w.png(a.out / 'ohne_sim.png'); w.press(); w.button_down(); w.tick(541); w.button_long(); w.tick(480); check('4 seconds: our own page, as before', w.g('page') == 1); w.button_up(); w.tick(20)
        w.n['ready'] = 1; w.n['service'] = 2; w.tap(120, 60); w.tick(217 * 4); check('a SIM without a full network: no telephone', w.g('phone_there') == 0 and ours(w)); w.n['service'] = 3; w.tick(217 * 4); check('full network: the telephone is there', w.g('phone_there') == 1); w.n['service'] = 1; w.tick(217 * 4); check('network gone: it is not shown', w.g('phone_there') == 0)
        check('the question before the ringing goes to us: the real function of the original has taken our address', w.ram.raw.count(struct.pack('<I', names['t_ask'] | 1)) > 0); w.n['ready'] = 0; w.tick(217 * 4); check('SIM gone: the events go back to the original', not ours(w)); check('nothing was dialled', w.n['asked'] == [] and w.n['wrong'] == [])
    def out():
        w = new(); check('SIM and network: the telephone is there', w.g('phone_there') == 1 and ours(w)); w.menu(); w.png(a.out / 'menue.png'); w.press(); dial(w, 2); w.png(a.out / 'waehlt.png'); check('a tap on a contact dials its number', w.n['dialled'] == [C] and w.n['asked'] == [1], w.n['dialled'])
        outgoing(w); call(w, 2); w.n['state'] = TALK; call(w, 4); check('connected: loud speaker, the page of the talk', w.g('call') == 2 and w.n['sound'] == ['loud']); w.tick(300); w.png(a.out / 'spricht.png'); w.n['state'] = 0; call(w, 6, was=TALK); check('the other side hangs up', w.g('call') == 0 and w.g('screen') == 0 and w.n['sound'] == ['loud', 'still'] and 10 not in w.n['asked'])
        w.tick(400); dial(w, 2); outgoing(w); ended(w, OUT); check('busy: over, dialled once', w.g('call') == 0 and w.n['dialled'] == [C] * 2)
        w.tick(400); dial(w, 2); done(w, 1, 9); check('refused by the network at once', w.g('call') == 0 and w.g('t_on') == 0)
        w.tick(400); dial(w, 2); k = len(w.n['asked']); w.tap(120, 22 + 205); w.tick(217 * 2); check('hung up too early: nothing is sent while the request is running', w.n['asked'][k:] == [] and w.g('call') == 0 and w.g('t_on') == 1, w.n['asked'][k:]); outgoing(w); w.tick(217); check('and then it is ended', 10 in w.n['asked'][k:], w.n['asked'][k:]); ended(w, OUT); w.tick(20); check('gone', w.g('t_on') == 0); never(w)
    def sos():
        w = new(); w.button_down(); w.tick(541); w.button_long(); w.tick(217 * 3); check('5 seconds: SOS, not our own page', w.g('screen') == 30 and w.g('page') == 0, (w.g('screen'), w.g('page'))); w.png(a.out / 'sos.png'); w.tick(217 * 3); check('held on for 9 seconds: the watch stays on', w.screen() == OWL and w.g('asked_off') == 0); w.button_up(); w.tick(217 * 4); check('the first parent is called', w.n['dialled'] == [A], w.n['dialled'])
        outgoing(w); w.tick(217 * 31); check('no answer for 30 s: the old call is ended first', w.n['dialled'] == [A] and 10 in w.n['asked'], w.n['asked']); ended(w, OUT); w.tick(217 * 3); check('then the second parent', w.n['dialled'] == [A, B], w.n['dialled']); outgoing(w); ended(w, OUT); w.tick(217 * 3); check('busy: the first one again, never the one without "immer"', w.n['dialled'] == [A, B, A], w.n['dialled'])
        outgoing(w); w.n['state'] = TALK; call(w, 4); check('somebody answers', w.g('call') == 2 and w.n['sound'][-1] == 'loud'); w.png(a.out / 'sos_spricht.png'); w.n['state'] = 0; call(w, 6, was=TALK); w.tick(217 * 3); check('after the talk it is over', w.g('call') == 0 and len(w.n['dialled']) == 3)
        for i in range(2): w.uc.mem_write(names['sv'] + kon + each * i + num, b'+49112'.ljust(17, b'\0'))                # somebody has brought 112 into the memory: the last lock
        k = len(w.n['dialled']); w.button_down(); w.tick(541); w.button_long(); w.tick(217 * 3); w.button_up(); w.tick(217 * 20); check('112 as the number of a parent: nothing is dialled', len(w.n['dialled']) == k and w.n['wrong'] == [], w.n['dialled'][k:]); never(w)
    def incoming():
        w = new(); ring(w, F[1:]); check('a stranger: refused before anything rings', w.n['replies'] == [('refused', 3, 7)] and w.g('call') == 0, w.n['replies']); ring(w, ''); check('hidden number: refused', w.n['replies'][-1][0] == 'refused' and len(w.n['replies']) == 2)
        for _ in range(200):
            if not light(w): break
            w.tick(100)
        w.tick(300); ring(w, A[1:]); check('a parent, in the dark: may ring, the page is there', w.n['replies'][-1] == ('vendor',) and w.g('call') == 3, w.n['replies'][-1]); w.n['state'] = IN; call(w, 0); w.tick(300); check('light and bell', light(w) != 0 and len(w.s.starts) > 0, len(w.s.starts)); w.png(a.out / 'klingelt.png'); check('nothing is answered or ended by itself', w.n['asked'] == [])
        w.tap(180, 22 + 205); w.tick(40); check('answered', w.n['asked'] == ['answer'] and w.g('call') == 2); w.n['state'] = TALK; done(w, 2); check('loud speaker', w.n['sound'] == ['loud']); ring(w, B[1:]); check('a second caller while we talk: refused', w.n['replies'][-1][0] == 'refused' and w.g('call') == 2); call(w, 6, call=2, was=IN); check('the end of another call does not end ours', w.g('call') == 2)
        w.tap(120, 22 + 205); w.tick(217); check('hung up', w.n['asked'][-1] == 10); ended(w, TALK); w.tick(217 * 2)
        ring(w, C[1:]); w.n['state'] = IN; call(w, 0); w.tap(60, 22 + 205); w.tick(217); check('refused by the child', w.n['asked'][-1] == 10 and w.n['asked'].count('answer') == 1 and w.g('call') == 0, w.n['asked']); ended(w, IN); w.tick(217 * 2)
        ring(w, A[1:]); w.n['state'] = IN; call(w, 0); w.tick(100); ended(w, IN); check('the caller gives up', w.g('call') == 0 and w.g('t_on') == 0 and w.r32(names['t_motor']) == 0)
        w.tick(217 * 4); ring(w, A[1:]); w.tick(217 * 12); check('asked, but it never rings: forgotten after 10 s', w.g('t_on') == 0 and w.g('call') == 0); never(w)
    def covered():
        w = new(); w.mmi(0x1042B084); w.tick(60); check('covered: the events go back to the original', w.screen() == GAME1 and not ours(w)); ring(w, F[1:]); check('a stranger is refused there too', w.n['replies'][-1][0] == 'refused'); ring(w, A[1:]); check('a parent rings with the screen of the original', w.n['replies'][-1] == ('vendor',) and w.g('call') == 0)
        w.mmi(0x100893B4, 0x8ABA); w.tick(217 * 4); check('back: ours again', w.screen() == OWL and ours(w)); dial(w, 0); outgoing(w); w.n['state'] = TALK; call(w, 4); w.mmi(0x1042B084); w.tick(217 * 3); check('covered in a talk: it goes on, and stays ours', w.screen() == GAME1 and ours(w) and w.g('call') == 2 and 10 not in w.n['asked']); w.n['state'] = 0; call(w, 6, was=TALK); w.tick(217 * 2); check('its end: given back', not ours(w) and w.g('call') == 0)
        w.mmi(0x100893B4, 0x8ABA); w.tick(217 * 4); check('and we are back', w.screen() == OWL and ours(w)); never(w)

    tests = dict(no_sim=no_sim, out=out, sos=sos, incoming=incoming, covered=covered)
    for n, f in tests.items():
        if a.only and n not in a.only.split(','): continue
        say(n)
        try: f()
        except Exception:
            import traceback; check(f'{n} came to its end', False, traceback.format_exc()[-700:])
    say('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__': sys.exit(main())
