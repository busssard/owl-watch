#!/usr/bin/env python3
"""linux/buecher is stopped while it sends, the watch runs in between, then the same command again. BROM=brom.bin python3 test_weiter.py FOLDER"""
import json, glob, os, sys, time
from importlib.machinery import SourceFileLoader
from importlib.util import module_from_spec, spec_from_loader
sys.dont_write_bytecode = True; HERE = os.path.dirname(os.path.realpath(__file__)); OUT = os.path.abspath(sys.argv[1]); os.makedirs(OUT, exist_ok=True); sys.argv = ['test_buecher.py', OUT, '-']
l = SourceFileLoader('tb', HERE + '/test_buecher.py'); tb = module_from_spec(spec_from_loader('tb', l))
try: l.exec_module(tb)
except SystemExit: pass
import fat16
for title, change in (('nothing changed in between', False), ('the watch has saved files of its own', True)):
    chip = tb.fresh('weiter'); tb.make_books(OUT + '/hoerbuch'); names = [d for d in os.listdir(OUT + '/hoerbuch') if os.path.isdir(OUT + '/hoerbuch/' + d)]
    r, o, _ = tb.run(chip, 'schreiben', OUT + '/hoerbuch', CUT=500); n = json.load(open(glob.glob(OUT + '/vorher/*/*/arbeit.json')[0])); tb.check(f'{title}: broken off in the data', n['stand'] == 'daten' and r != 0, n.get('weit'))
    if change: f = fat16.File(chip, True); fat16.carry_out(fat16.Plan(fat16.Volume(f.read, f.blocks), {('OWL', 'START'): b'\1' * 8, ('OWL', 'UHR.A'): os.urandom(27332)}, time.time()), f.write); f.close()
    before = tb.look(chip)[1]; r, o, _ = tb.run(chip, 'schreiben', OUT + '/hoerbuch'); tb.check(f'{title}: the same command finishes', r == 0 and 'Done' in o and ('begins anew' in o) == change, r if not r else o[-400:]); tb.right(chip, before, OUT + '/hoerbuch', names, title)
sys.exit(bool(tb.bad))
