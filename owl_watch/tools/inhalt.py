#!/usr/bin/env python3
"""Checks inhalt.txt (and the private kontakte.txt) and packs it for the watch. Needs only Python 3.

  python3 tools/inhalt.py          checks everything, then writes linux/bin/inhalt.bin (for the watch)
                                   and core/inhalt.c (the content that is built in)
"""
import datetime, os, re, struct, sys, zlib

HERE = os.path.join(os.path.dirname(os.path.realpath(__file__)), '..')
ARTIKEL = ['der', 'die', 'das']
TAGE = {'schule': 1, 'wochenende': 2, 'ferien': 4, 'feiertag': 8, 'frei': 14, 'immer': 15}      # kinds of days, one bit each
WOCHE = ['mo', 'di', 'mi', 'do', 'fr', 'sa', 'so']
OFT = {'aus': 0, 'jeden tag': 1, 'jeden 2. tag': 2, 'jeden 3. tag': 3}
KLEIN = ['geburtstag', 'arzt', 'musik', 'schwimmen', 'sport', 'besuch', 'zahnarzt', 'ausflug', 'spielen', 'stift', 'test', 'ferien',      # the order of bild() in core/termine.h
         'zahnbürste', 'dusche', 'haare', 'schere', 'besen', 'tier', 'blumen', 'buch', 'stern']
FLAGGE = ['quer', 'hoch', 'zwei', 'kreis', 'kreuz', 'nordisch']
BILD = ['sonne', 'mond', 'stern', 'haus', 'baum', 'fisch', 'boot', 'apfel', 'blume', 'buch', 'geige']
FELDER = {'fragen': 6, 'woerter': 5, 'laender': 7, 'tagesplan': 3, 'feste': 2, 'pausen': 1, 'kontakte': 3, 'termine': 3, 'ferien': 3, 'routinen': 4}         # the order of the parts in the packet, new ones only at the end
VORWAHL = {'49': (6, 11), '43': (6, 13), '41': (9, 9), '44': (9, 10), '33': (9, 9), '31': (9, 9), '32': (8, 9)}      # digits behind the country code, as in core/kontakte.h


def fonts():
    """letter widths, from the font that the watch really uses"""
    src, out = open(os.path.join(HERE, 'core/font.c')).read(), {}
    for n in ('F14', 'F18', 'F26'):
        g = re.search(r'Glyph %s_g\[\] = \{(.*?)\};' % n, src, re.S).group(1)
        out[n] = [int(x.split(',')[5]) for x in re.findall(r'\{([^}]*)\}', g)]
    return out


def place(c):
    o = ord(c)
    return {0x2212: 95, 0x201E: 96, 0x201C: 97}.get(o, 98 + o - 0xA0 if 0xA0 <= o <= 0xFF else o - 32 if 32 <= o < 127 else None)


class Pruefer:
    def __init__(self):
        self.f, self.fehler, self.wo = fonts(), [], 0

    def nein(self, text):
        self.fehler.append(f'  Zeile {self.wo}: {text}')

    def breite(self, s, font):
        return sum(self.f[font][place(c) or 0] for c in s)

    def text(self, s, font, w, zeilen=1):
        if not s:
            self.nein('Hier fehlt ein Text.')
        for c in s:
            if place(c) is None:
                self.nein(f'Das Zeichen {c!r} kann die Uhr nicht zeigen.')
        n, line = 1, ''
        for word in s.split(' '):
            neu = (line + ' ' + word).strip()
            if line and self.breite(neu, font) > w:
                n, line = n + 1, word
            else:
                line = neu
            if self.breite(word, font) > w:
                self.nein(f'"{word}" ist zu lang.')
        if n > zeilen:
            self.nein(f'"{s}" ist zu lang: {n} Zeilen, Platz ist für {zeilen}.')

    def klasse(self, s):
        if s not in list('123456'):
            self.nein(f'Klasse "{s}" gibt es nicht, möglich ist 1 bis 6.'); return 1
        return int(s)

    def eins(self, s, liste, was):
        if s.lower() not in liste:
            self.nein(f'{was} "{s}" kenne ich nicht. Möglich: {", ".join(liste)}'); return 0
        return list(liste).index(s.lower())

    def zeit(self, s):
        m = re.fullmatch(r'(\d{1,2}):(\d\d)', s); h, mi = (int(m[1]), int(m[2])) if m else (99, 0)
        if h > 23 or mi > 59: self.nein(f'"{s}" ist keine Uhrzeit.'); return 0, 0
        return h, mi

    def datum(self, s):
        """24.12.2026, or 24.12. for every year. Gives day, month, year or None"""
        m = re.fullmatch(r'(\d{1,2})\.(\d{1,2})\.(\d{4})?', s)
        try:
            return datetime.date(int(m[3] or 2028), int(m[2]), int(m[1])) if not m[3] or 2024 <= int(m[3]) <= 2079 else None, bool(m[3])       # 2028 has a 29th of February
        except (TypeError, ValueError):
            return None, False

    def wochentage(self, s):
        """'mo do' as bits, 0 if one of the words is not a weekday"""
        w = re.split('[ ,]+', s.lower().strip()); return sum(1 << WOCHE.index(d) for d in set(w)) if all(d in WOCHE for d in w) else 0


def tag(d):
    return (d - datetime.date(2000, 1, 1)).days


def lesen(pfad, kontakte):
    p, teil, stand, worte = Pruefer(), None, '', set()
    out = {k: [] for k in [*FELDER, 'freunde']}                  # friends are written in [kontakte], but they are a part of their own at the end: older programs do not take them for parents
    zeilen = [(i, z) for i, z in enumerate(open(pfad, encoding='utf8'), 1)]
    if os.path.exists(kontakte):
        zeilen += [(f'{i} in kontakte.txt', z) for i, z in enumerate(open(kontakte, encoding='utf8'), 1)]
    for p.wo, z in zeilen:
        z = z.strip()
        if not z or z.startswith('#'):
            continue
        if z.startswith('['):
            teil = z.strip('[]')
            if teil not in FELDER:
                p.nein(f'Den Teil {z} kenne ich nicht.'); teil = None
            continue
        if teil is None:
            if z.startswith('stand'):
                stand = z.split('=', 1)[-1].strip(); p.text(stand, 'F14', 150)
            else:
                p.nein('Diese Zeile steht in keinem Teil.')
            continue
        x = [a.strip() for a in z.split('|')]
        if len(x) != FELDER[teil] and not (teil == 'feste' and len(x) == 3):
            p.nein(f'{len(x)} Felder, es müssen {FELDER[teil]} sein.'); continue
        if teil == 'fragen':
            p.text(x[1], 'F18', 226, 3)
            for a in x[2:5]: p.text(a, 'F18', 212)
            p.text(x[5], 'F18', 224, 4)
            if len(set(x[2:5])) < 3: p.nein('Zwei Antworten sind gleich.')
            out[teil].append((p.klasse(x[0]), *x[1:]))
        elif teil == 'woerter':
            a, _, w = x[1].partition(' ')
            if not re.fullmatch('[A-Z][a-z]{1,7}', w): p.nein(f'"{w}": 2 bis 8 Buchstaben, vorne groß, ohne Umlaute.')
            for t in x[2:4]: p.text(t, 'F14', 70)
            out[teil].append((p.klasse(x[0]), p.eins(a, ARTIKEL, 'Artikel'), 255 if x[4] == '-' else p.eins(x[4], BILD, 'Bild'), w, x[2], x[3]))
        elif teil == 'laender':
            p.text(x[1], 'F18', 212); p.text(x[1], 'F14', 118); p.text(x[2], 'F18', 212)
            for c in x[4:]:
                if not re.fullmatch('[0-9A-Fa-f]{6}', c): p.nein(f'"{c}" ist keine Farbe wie DD0000.'); c = '0'
            out[teil].append((p.klasse(x[0]), p.eins(x[3], FLAGGE, 'Flagge'), *[int(c, 16) if re.fullmatch('[0-9A-Fa-f]{6}', c) else 0 for c in x[4:]], x[1], x[2]))
        elif teil == 'tagesplan':
            (h, mi), bits, nur = p.zeit(x[0]), 0, 0
            for w in re.split('[ ,]+', x[1].lower()):
                if w in WOCHE: nur |= 1 << WOCHE.index(w)
                elif w in TAGE: bits |= TAGE[w]; worte.add(w)
                else: p.nein(f'"{w}" kenne ich nicht. Möglich: {", ".join([*TAGE, *WOCHE])}')
            p.text(x[2], 'F14', 164); out[teil].append((h, mi, (bits or 15) | nur << 8, x[2]))
        elif teil == 'feste':
            d, jahr = p.datum(x[0])
            if not d or jahr: p.nein(f'"{x[0]}" ist kein Tag wie 24.12.'); continue
            if len(x) == 3 and x[2].lower() != 'frei': p.nein(f'"{x[2]}": hier kann nur "frei" stehen.')
            p.text(x[1], 'F14', 200); out[teil].append((d.day | (256 if len(x) == 3 else 0), d.month, x[1]))
        elif teil == 'ferien':
            (a, ja), (b, jb) = p.datum(x[0]), p.datum(x[1]); p.text(x[2], 'F14', 200)
            if not (a and b and ja and jb): p.nein('Bitte zwei Tage mit Jahr, zum Beispiel 1.7.2027 | 14.8.2027'); continue
            if not 0 <= (b - a).days <= 80: p.nein('Der letzte Tag liegt vor dem ersten, oder die Ferien sind länger als 80 Tage.')
            out[teil].append((tag(a), tag(b), x[2]))
        elif teil == 'termine':
            w, (d, jahr) = p.wochentage(x[0]), p.datum(x[0]); p.text(x[2], 'F14', 140)
            if not w and not d: p.nein(f'"{x[0]}" ist weder ein Tag wie 24.12.2026 oder 24.12. noch ein Wochentag wie mo.')
            min_ = 1440 if x[1].lower() == 'ganzer tag' else sum(a * b for a, b in zip(p.zeit(x[1]), (60, 1)))
            bild = next((i for i in sorted(range(len(KLEIN)), key=lambda i: -len(KLEIN[i])) if KLEIN[i] in x[2].lower()), KLEIN.index('stern'))    # "Zahnarzt Dr. Weiß" gets the tooth
            for t in [i for i in range(7) if w >> i & 1] or ([tag(d) if jahr else 100 + (d.month - 1) * 32 + d.day] if d else []): out[teil].append((t, min_, bild, x[2]))
        elif teil == 'routinen':
            w = p.wochentage(x[1]); oft = 128 | w if w else OFT.get(x[1].lower())
            if oft is None: p.nein(f'"{x[1]}" kenne ich nicht. Möglich: {", ".join(OFT)}, oder Wochentage wie mo do.'); oft = 0
            p.text(x[0], 'F14', 140); bild = KLEIN.index('stern') if x[3] == '-' else p.eins(x[3], KLEIN, 'Bild')
            for z in re.split('[ ,]+', x[2]): out[teil].append((oft, sum(a * b for a, b in zip(p.zeit(z), (60, 1))), bild, x[0]))
        elif teil == 'kontakte':
            p.text(x[0], 'F14', 74, 2); n = re.sub(r'[ /()]', '', x[1]); v = next((v for v in VORWAHL if n.startswith('+' + v)), None); rest = n[1 + len(v or ''):]
            if len(x[0]) > 12 or any(ord(c) > 255 for c in x[0]): p.nein(f'"{x[0]}": höchstens 12 Buchstaben, keine besonderen Zeichen.')
            if n and not re.fullmatch(r'\+[1-9]\d{6,14}', n): p.nein(f'"{x[1]}": bitte mit Landesvorwahl, zum Beispiel +41 79 123 45 67. Notrufe wie 112 gehören nicht hierher.')
            elif v and rest.startswith('0'): p.nein(f'"{x[1]}": nach +{v} kommt keine 0.')
            elif v and not VORWAHL[v][0] <= len(rest) <= VORWAHL[v][1]: p.nein(f'"{x[1]}": die Nummer ist zu {"kurz" if len(rest) < VORWAHL[v][0] else "lang"}.')
            elif v == '49' and rest[0] == '1' and rest[1] in '567' and len(rest) < 10: p.nein(f'"{x[1]}": die Nummer ist zu kurz.')
            r = p.eins(x[2], ['immer', 'zeit', 'freund'], 'Regel')
            if r == 2: out['freunde'].append((x[0], n))
            elif r == 0: out[teil].insert(sum(k[0] for k in out[teil]), (1, x[0], n))
            else: out[teil].append((0, x[0], n))
        else:
            p.text(x[0], 'F18', 232); out[teil].append((x[0],))
    p.wo = 'Ende'
    for t, n in (('fragen', 3), ('woerter', 4), ('laender', 3)):
        if sum(r[0] == 1 for r in out[t]) < n: p.nein(f'[{t}] braucht mindestens {n} Zeilen für Klasse 1.')
    out['tagesplan'].sort(key=lambda r: r[0] * 60 + r[1])
    for w, bit in ('ferien', 4), ('feiertag', 8):                # a file from before there were kinds of days: "wochenende" means every free day
        if not worte & {w, 'frei'}: out['tagesplan'] = [(h, m, b | bit if b & 2 else b, t) for h, m, b, t in out['tagesplan']]
    for art, bit in ('schule', 1), ('wochenende', 2), ('ferien', 4), ('feiertag', 8):
        for i, w in enumerate(WOCHE):
            n = sum(1 for r in out['tagesplan'] if r[2] & bit and (r[2] < 256 or r[2] >> 8 + i & 1))
            if not 5 <= n <= 24: p.nein(f'[tagesplan] hat {n} Zeilen für {art} am {w}, es müssen 5 bis 24 sein.'); break
    if len(out['termine']) > 60: p.nein('Es sind mehr als 60 Termine.')
    if len(out['routinen']) > 24: p.nein('Es sind mehr als 24 Routinen. Jede Uhrzeit zählt einzeln.')
    if len(out['kontakte']) > 8: p.nein('Es sind mehr als 8 Kontakte in der Familie (immer oder zeit).')
    if len(out['freunde']) > 5: p.nein('Es sind mehr als 5 Freunde.')
    for n in {k[2] for k in out['kontakte']} & {k[1] for k in out['freunde']} - {''}: p.nein(f'{n} steht bei der Familie und bei den Freunden. Es gelten verschiedene Regeln, darum geht nur eins.')
    if not any(k[0] for k in out['kontakte']): p.nein('Mindestens ein Kontakt muss "immer" haben, sonst hat SOS kein Ziel.')
    if not out['pausen']: p.nein('[pausen] ist leer.')
    return stand, out, p.fehler


def packen(stand, out, alt=False):
    """numbers of 32 bit: mark, size, check sum, place of the date text, then count and place of every part; texts at the end"""
    if alt:                                                      # as it was before there were kinds of days, only for the test
        out = {k: v for k, v in out.items() if k not in ('termine', 'ferien', 'routinen', 'freunde')}
        out['tagesplan'] = [(h, m, 3 if b & 3 == 3 else b & 3, t) for h, m, b, t in out['tagesplan'] if b & 3 and b < 256]; out['feste'] = [(d & 255, m, t) for d, m, t in out['feste']]
    head = 4 + 2 * len(out); texte, wo = bytearray(), {}
    n = head + sum(len(r) * len(v) for v in out.values() for r in v[:1])
    def t(s):
        if s not in wo:
            wo[s] = n * 4 + len(texte); texte.extend(s.encode() + b'\0')
        return wo[s]
    kopf, rest = [t(stand)], []
    for v in out.values():
        kopf += [len(v), (head + len(rest)) * 4]
        for r in v: rest += [t(a) if isinstance(a, str) else a for a in r]
    texte.extend(b'\0' * (-len(texte) % 4))
    body = struct.pack(f'<{len(kopf) + len(rest)}I', *kopf, *rest) + texte
    return struct.pack('<4sII', b'OWLC', len(body) + 12, zlib.adler32(body)) + body


if __name__ == '__main__':
    muster, privat = os.path.join(HERE, 'kontakte.beispiel.txt'), os.path.join(HERE, 'kontakte.txt')
    stand, out, fehler = lesen(os.path.join(HERE, 'inhalt.txt'), privat if os.path.exists(privat) else muster)
    if fehler:
        print('Bitte in inhalt.txt ändern:\n' + '\n'.join(fehler)); sys.exit(1)
    if sys.argv[1:2] == ['--test']:                              # invented numbers for sim/test.c and the page
        k = ['Mama', 'Papa', 'Oma', 'Opa', 'Uroma', 'Onkel', 'Tante', 'Schwester']; D = lambda *a: tag(datetime.date(*a)); b = KLEIN.index
        out.update(kontakte=[(int(i < 2), n, f'+49151000000{i + 1}') for i, n in enumerate(k)],
                   freunde=[(n, f'+4915100000{i + 91}') for i, n in enumerate(['Mia', 'Ben', 'Lina', 'Jonas'])],
                   termine=[(2, 960, b('musik'), 'Chor'), (100 + 32 + 29, 1440, b('geburtstag'), 'Geburtstag Mia'), (D(2027, 3, 9), 545, b('zahnarzt'), 'Zahnarzt')],
                   ferien=[(D(2026, 12, 23), D(2027, 1, 2), 'Weihnachtsferien'), (D(2027, 7, 1), D(2027, 8, 14), 'Sommerferien')],
                   routinen=[(1, 435, 12, 'Zähne putzen'), (1, 1170, 12, 'Zähne putzen'), (2, 1110, 13, 'Duschen'), (128 | 64, 1125, 14, 'Haare waschen'), (3, 1000, 18, 'Blumen gießen'), (0, 900, 20, 'Eigenes')])
        for pfad, alt in zip(sys.argv[2:], (False, True)): open(pfad, 'wb').write(packen(stand, out, alt))
        sys.exit(0)
    d = packen(stand, out)
    open(os.path.join(HERE, 'linux/bin/inhalt.bin'), 'wb').write(d)
    e = packen(*lesen(os.path.join(HERE, 'inhalt.txt'), muster)[:2])       # the program and the page only ever contain the example, never private names, numbers or entries from kontakte.txt
    w = struct.unpack(f'<{len(e) // 4}I', e)
    open(os.path.join(HERE, 'core/inhalt.c'), 'w').write('/* made by tools/inhalt.py from inhalt.txt, do not edit */\n#include <stdint.h>\nconst uint32_t INHALT[] = {' + ','.join(f'0x{x:x}u' for x in w) + '};\n')
    print(f'Alles in Ordnung. Stand: {stand}. ' + ', '.join(f'{len(v)} {k}' for k, v in out.items()) + f'. {len(d)} Bytes.')
    if out['ferien']: print('Ferien eingetragen bis ' + (datetime.date(2000, 1, 1) + datetime.timedelta(max(f[1] for f in out['ferien']))).strftime('%d.%m.%Y') + '.')
    else: print('Es sind noch keine Ferien eingetragen.')
    fehlt = [k[1] for k in out['kontakte'] if not k[2]] + [k[0] for k in out['freunde'] if not k[1]]
    if fehlt: print('Noch ohne Nummer: ' + ', '.join(fehlt))
    print('Fragen, Wörter und Länder ab Klasse: ' + ', '.join(f'{k}: {sum(r[0] <= k for t in ("fragen", "woerter", "laender") for r in out[t])}' for k in range(1, 7)))
