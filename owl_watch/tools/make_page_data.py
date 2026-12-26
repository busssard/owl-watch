"""Packs the compiled core and a readable list of all questions for the page. Contacts get invented numbers."""
import base64, json, sys
sys.path.insert(0, 'tools'); sys.dont_write_bytecode = True
from inhalt import lesen, ARTIKEL
stand, c, _ = lesen('inhalt.txt', 'kontakte.beispiel.txt')
b64 = lambda p: base64.b64encode(open(p, 'rb').read()).decode(); j = lambda x: json.dumps(x, ensure_ascii=False)
with open('page/owl-core.js', 'w', encoding='utf8') as f:
    f.write('// Owl Watch core, compiled from the C source with clang for wasm32, and its questions. Rebuild with build.sh\n')
    f.write('const OWL_WASM = "%s";\nconst OWL_PACK = "%s";\nconst OWL_STAND = %s;\n' % (b64('build/owl.wasm'), b64('build/test_inhalt.bin'), j(stand)))
    f.write('const OWL_FACTS = %s;\n' % json.dumps([[x[1], x[2], x[5], x[0]] for x in c['fragen']], ensure_ascii=False, indent=0))
    f.write('const OWL_LANDS = %s;\nconst OWL_WORDS = %s;\n' % (j([[x[5], x[6], x[0]] for x in c['laender']]), j([[ARTIKEL[x[1]] + ' ' + x[3], x[4], x[5], x[0]] for x in c['woerter']])))
