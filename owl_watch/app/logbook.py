# SPDX-License-Identifier: GPL-3.0-or-later
"""The log of the faults that the watch keeps (stock/protokoll.h): reads it, keeps it on this computer for ever, and says it in plain German. No window here.

One file for each watch, backup/uhrprotokoll/NAME.owlg: the entries of 512 bytes one behind the other, exactly as they were on the watch. New ones are added, old ones never go, also when
the watch has overwritten them long ago. There are no names, contacts or contents in it, see the beginning of stock/protokoll.h."""
import calendar, json, os, struct, sys, time
HERE = os.path.dirname(os.path.realpath(__file__)); PAGES = {int(k): v for k, v in json.load(open(HERE + '/pages.json', encoding='utf8')).items()}
TRAIL, ENTRY, SIZE = 0x5254574F, 0x474C574F, 512
HAND, CUT, FAULT, CABLE, SHUT = range(5)
RUNS = ('ein Hörbuch lief', 'eine Aufnahme lief', 'ein Sprachmemo wurde abgespielt', 'ein Ton lief', 'ein Bild wurde geladen', 'die Uhr dachte im Spiel nach', 'die Lampe war an', 'die Bücherliste wurde gelesen', 'ein Anruf lief', 'Fokus war an')
SLOW = (None, 'Zeichnen und Rechnen', 'Start', 'Einstellungen lesen', 'Einstellungen speichern', 'Fehler zählen', 'Stellen der Bücher', 'Bücherliste', 'Hörbuch starten', 'Aufnahme', 'Memo abspielen', 'Bild laden', 'dieses Protokoll', 'Ton', 'Telefon', None)      # doing() in stock/port.c
T2000 = calendar.timegm((2000, 1, 1, 0, 0, 0))


def good(b, magic):
    if len(b) != SIZE or struct.unpack_from('<I', b)[0] != magic: return False
    s = 0
    for x in struct.unpack_from('<126I', b, 8): s = ((s << 5 | s >> 27) + x) & 0xFFFFFFFF
    return s ^ 0xFFFFFFFF == struct.unpack_from('<I', b, 4)[0]


def steps(b, at, n):
    """the way the watch counts its steps, the last one is the newest"""
    out = []
    for i in range(min(n, 16)): t, secs, where, runs, pool, longest, battery, flags = struct.unpack_from('<I5H2B', b, at + 80 + 16 * i); out.append(dict(at=t, secs=secs, where=where, runs=runs, pool=pool, longest=longest, battery=battery, light=flags & 1, cable=flags >> 1 & 1))
    return out


def trail(b, at=0):
    m, _, version, number, restarts, since, began, last, row, secs, saved, writes, slowest, late, ended, n, failed, _ = struct.unpack_from('<8I6H4B', b, at)
    if m != TRAIL: return None
    return dict(version=version, number=number, restarts=restarts, since=since, began=began, last=last, row=row, secs=secs, saved=saved, writes=writes, slowest=slowest, late=late, ended=ended, failed=failed, slow=struct.unpack_from('<16H', b, at + 48), steps=steps(b, at, n))


def entry(b):
    _, _, number, version, at, restarts, since, row, kind, battery, flags = struct.unpack_from('<7IH3B', b)
    return dict(number=number, version=version, at=at, restarts=restarts, since=since, row=row, kind=kind, battery=battery, cable=flags >> 1 & 1, first=flags >> 2 & 1, old=trail(b, 40))


def entries(d):
    """all whole ones in a file, each as its 512 bytes, in the order of their numbers"""
    e = [d[i:i + SIZE] for i in range(0, len(d) - SIZE + 1, SIZE)]; return sorted((x for x in e if good(x, ENTRY)), key=lambda x: struct.unpack_from('<2I', x, 8)[0:1] + struct.unpack_from('<I', x, 16))


def keep(folder, name, new, spur=None):
    """adds what is new to the file of this watch. Gives (all entries, how many were new)"""
    os.makedirs(folder, exist_ok=True); path = os.path.join(folder, name + '.owlg')
    try: old = entries(open(path, 'rb').read())
    except OSError: old = []
    have = set(old); add = [x for x in entries(new) if x not in have]
    if add:
        with open(path, 'ab') as f: f.write(b''.join(add)); f.flush(); os.fsync(f.fileno())
    if spur and good(spur, TRAIL): open(os.path.join(folder, name + '.spur'), 'wb').write(spur)
    return entries(b''.join(old + add)), len(add)


# ---------- in words
def when(t, short=False):
    if t < 820540800: return 'die Uhrzeit war falsch gestellt'
    x = time.gmtime(T2000 + t); return time.strftime('%d.%m. %H:%M' if short else '%d.%m.%Y, %H:%M Uhr', x)
def long(s): return f'{s} Sekunden' if s < 100 else f'{round(s / 60)} Minuten' if s < 5400 else f'{s // 3600} Stunden {s % 3600 // 60} Minuten'
def ver(v): return f'{v >> 8}.{v & 255}' if v else '?'
def page(n): return PAGES.get(n, f'Seite {n}')
def running(r): return [t for i, t in enumerate(RUNS) if r >> i & 1]


def head(e):
    return {HAND: 'Eingeschaltet', CUT: 'Ging aus, ohne dass jemand sie ausgeschaltet hat', FAULT: 'Von selbst neu gestartet', CABLE: 'Neu gestartet, während Owl Watch zu war', SHUT: 'Zu viele Fehler, Owl Watch blieb zu'}.get(e['kind'], '?')


def lines(e):
    """what happened, for people. The last step was the last sign of life"""
    out, o = [], e['old']
    if e['kind'] == CUT: out.append('Akku leer oder stehen geblieben, das kann die Uhr nicht unterscheiden.')
    if e['kind'] == CABLE: out.append('Das ist normal, wenn sie am Computer war.')
    if e['row'] > 1 and e['kind'] in (FAULT, SHUT): out.append(f'{e["row"]} Fehler hintereinander.')
    if o and o['steps']:
        s = o['steps'][-1]; r = running(s['runs']); gap = e['at'] - s['at']
        out.append(f'Zuletzt offen: {page(s["where"])}' + (', ' + ', '.join(r) if r else '') + '. ' + ('Licht an' if s['light'] else 'Bildschirm dunkel') + f', Akku {s["battery"]} %' + (', am Kabel' if s['cable'] else '') + '.')
        out.append(f'Sie lief {long(o["secs"])}, Version {ver(o["version"])}.' + (f' Letzter Eintrag der Spur {long(gap)} vor dem neuen Start.' if 0 <= gap < 86400 * 3 else ''))
        slow = sorted(((v, SLOW[i]) for i, v in enumerate(o['slow']) if v >= 500 and SLOW[i]), reverse=True)[:3]
        if slow: out.append('Am längsten dauerte: ' + ', '.join(f'{n} {v / 1000:.1f} s'.replace('.', ',') for v, n in slow) + '.')
        if o['failed']: out.append(f'Das Speichern ging {o["failed"]} mal nicht.')
    elif e['kind'] == FAULT: out.append('Davor gibt es keine Spur.')
    if o and e['kind'] == FAULT and e['row'] > o['row'] + 1: out.append('Diese Spur ist von einem Lauf davor. Der letzte war zu kurz dafür.')
    return out


def way(e):
    """all steps, for the one who looks for the fault"""
    o = e['old']; out = []
    for s in o['steps'] if o else (): out.append(f'    {when(s["at"], True)}  nach {s["secs"]:5} s  {page(s["where"]):24} {"hell  " if s["light"] else "dunkel"} Akku {s["battery"]:3}  frei {s["pool"]:4} KB  längster Aufruf {s["longest"]:5} ms  ' + ', '.join(running(s['runs'])))
    if o: out.append('    Zeiten in ms: ' + ', '.join(f'{SLOW[i]} {v}' for i, v in enumerate(o['slow']) if v and SLOW[i]) + f'. Spur: {o["writes"]} mal geschrieben, höchstens {o["slowest"]} ms. Gespeichert {o["saved"]} mal, Chip bereit nach {o["late"]} s')
    return out


def summary(es):
    if not es: return 'Noch kein Protokoll. Die Uhr führt es ab Version 1.1.'
    e = es[-1]; n = e['restarts']; return ('Kein Mal' if not n else 'Ein Mal' if n == 1 else f'{n} mal') + ' von selbst neu gestartet' + (f' seit dem {when(e["since"])[:10]}' if e['since'] else '') + f'. Version {ver(e["version"])}.'


def text(name, raw):
    """everything of one watch, to send to somebody who knows the program"""
    es = [entry(x) for x in raw]; out = [f'Protokoll von {name}', summary(es), f'{len(es)} Starts. Darin stehen nur Seiten und Teile des Programms, keine Namen, Kontakte oder Inhalte.', '']
    for e in reversed(es): out += [f'{when(e["at"])}  {head(e)}  (Nummer {e["number"]}, Akku {e["battery"]} %, Version {ver(e["version"])}, bisher {e["restarts"]} Neustarts)', *('  ' + x for x in lines(e)), *way(e)]
    return '\n'.join(out) + '\n'
