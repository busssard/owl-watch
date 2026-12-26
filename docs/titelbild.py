#!/usr/bin/env python3
"""The second sample book has no cover, only a red square. Draws one for the page: the button of a captain's coat over two waves. Format: tools/hoerbuch.py, 16 colours, 4 bits a point"""
import base64, json, math, struct, zlib
P = 'owl-books.js'; s = open(P, encoding='utf8').read(); a, e = s.index('{'), s.rindex('}') + 1; b = json.loads(s[a:e]); d = bytearray(base64.b64decode(b['LISTE.BIN'])); w = struct.unpack(f'<{len(d) // 4}I', d); at = w[(w[5] + 32) // 4 + 7]
c = lambda h: (h >> 19 << 11) | (h >> 10 & 63) << 5 | (h >> 3 & 31); PAL = [c(h) for h in (0x2c66d9, 0xffc22e, 0xe0a615, 0x1b1a3a, 0x8cc8f2, 0xffffff)] + [0] * 10
def colour(x, y):
    wave = lambda base, lift: y > base + lift * math.sin(x / 100 * 4 * math.pi)
    r = math.hypot(x - 49.5, y - 42)
    if r < 31:
        if min(math.hypot(x - 49.5 - i, y - 42 - k) for i in (-8, 8) for k in (-8, 8)) < 4.6: return 3
        return 1 if r < 21 or r > 26 else 2
    return 5 if wave(84, 3) else 4 if wave(73, 4) else 0
p = bytearray(struct.pack('<16H', *PAL))
for y in range(100):
    for x in range(0, 100, 2): p.append(colour(x, y) | colour(x + 1, y) << 4)
d[at:at + len(p)] = p; struct.pack_into('<I', d, 8, zlib.adler32(d[12:])); b['LISTE.BIN'] = base64.b64encode(d).decode(); open(P, 'w', encoding='utf8').write(s[:a] + json.dumps(b) + s[e:])
