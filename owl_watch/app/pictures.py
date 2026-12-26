# SPDX-License-Identifier: GPL-3.0-or-later
"""The watch as a drawing, in the colours of its own pages: three steps to connect it, and one for its card."""
import math
from gi.repository import Gtk
INK, YELLOW, CORAL, BLUE, GREEN, PAPER, CASE = (.106, .102, .227), (1, .761, .18), (.898, .325, .239), (.173, .4, .851), (.122, .541, .357), (1, .953, .839), (.98, .98, .98)


def rounded(c, x, y, w, h, r):
    c.new_sub_path(); [c.arc(px, py, r, a, a + math.pi / 2) for px, py, a in ((x + w - r, y + r, -math.pi / 2), (x + w - r, y + h - r, 0), (x + r, y + h - r, math.pi / 2), (x + r, y + r, math.pi))]; c.close_path()


def watch(c, x, y, h, on=True, cable=False, finger=0):
    """h: height with the strap. finger: 1 presses the button, 2 has let go"""
    s = h / 200; c.save(); c.translate(x, y); c.scale(s, s)
    c.set_source_rgb(*BLUE); rounded(c, -26, -100, 52, 200, 14); c.fill()
    if cable:
        c.set_source_rgb(*INK); c.set_line_width(7); c.move_to(-52, 14); c.curve_to(-88, 14, -84, 62, -118, 62); c.stroke(); rounded(c, -66, 4, 18, 20, 4); c.fill()
    c.set_source_rgb(*CASE); rounded(c, -52, -62, 104, 124, 26); c.fill(); c.set_source_rgb(*INK); rounded(c, -43, -53, 86, 94, 18); c.fill()
    if on:
        c.set_source_rgb(*PAPER); c.arc(0, -6, 34, 0, 2 * math.pi); c.fill(); c.set_line_cap(1)
        for a, l, w, col in ((-60, 18, 6, CORAL), (30, 27, 4.5, BLUE)): c.set_source_rgb(*col); c.set_line_width(w); c.move_to(0, -6); c.line_to(math.sin(math.radians(a)) * l, -6 - math.cos(math.radians(a)) * l); c.stroke()
        c.set_source_rgb(*INK); c.arc(0, -6, 4, 0, 2 * math.pi); c.fill()
    c.set_source_rgb(*(CORAL if finger == 1 else INK)); c.arc(0, 51, 6.5, 0, 2 * math.pi); c.fill()
    if finger:
        d = 0 if finger == 1 else 26; c.set_source_rgb(.96, .77, .62); c.set_line_cap(1); c.set_line_width(20); c.move_to(9 + d, 60 + d); c.line_to(48 + d, 104 + d); c.stroke()
        c.set_source_rgb(1, .87, .77); c.set_line_width(7); c.move_to(6 + d, 57 + d); c.line_to(9 + d, 60 + d); c.stroke()
        if finger == 1: c.set_source_rgb(*CORAL); c.set_line_width(3.5); [(c.new_sub_path(), c.arc(0, 51, r, math.pi * .8, math.pi * 1.35), c.stroke()) for r in (14, 21)]
    c.restore()


class Steps(Gtk.DrawingArea):
    """plug it in while it is on, hold the button until it is off, let go"""
    def __init__(s): super().__init__(content_height=150, content_width=420, hexpand=True); s.set_draw_func(s.draw)
    def draw(s, area, c, w, h):
        for i, k in enumerate((dict(on=True, cable=True), dict(on=True, cable=True, finger=1), dict(on=False, cable=True, finger=2))): watch(c, w * (2 * i + 1) / 6 + 8, h / 2, h - 14, **k)


class Face(Gtk.DrawingArea):
    def __init__(s, size=170): super().__init__(content_height=size, content_width=int(size * .62)); s.set_draw_func(lambda a, c, w, h: watch(c, w / 2, h / 2, h - 6))
