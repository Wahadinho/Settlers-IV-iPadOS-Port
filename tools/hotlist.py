"""Writes the "hot" lists of config/*.json from --profile reports of the TinyCC build: per
module, the functions that make up SHARE of the game code's samples in any report.

    python tools/hotlist.py 0.99 videos.txt game.txt software.txt
    python tools/hotlist.py --add 0.99 load.txt

Run it from the checkout; it replaces the lists, or with --add adds to them
(docs/tests/performance.md, The hot list)."""
import glob
import json
import re
import sys

args = sys.argv[1:]
add = bool(args) and args[0] == '--add'
args = args[1:] if add else args
if len(args) < 2:
    sys.exit(__doc__)
share = float(args[0])
reports = args[1:]

config_of = {}
for path in glob.glob('config/*.json'):
    if path.endswith('modules.json'):
        continue
    note = json.load(open(path, encoding='utf-8')).get('notes', {}).get('module', '')
    config_of[note.split()[0].rstrip(',').lower()] = path

hot = {}
if add:
    for module, path in config_of.items():
        old = json.load(open(path, encoding='utf-8')).get('hot', [])
        if old:
            hot[module] = set(int(a, 16) for a in old)
for report in reports:
    rows = []
    for line in open(report, encoding='utf-8'):
        m = re.match(r'\s+[\d.]+%\s+(\d+)\s+0x([0-9a-f]{8})\s+(\S+)', line)
        if m and '!' not in m.group(3):
            rows.append((int(m.group(1)), int(m.group(2), 16), m.group(3).split('+')[0]))
    total = sum(r[0] for r in rows)
    taken = 0
    for n, addr, module in rows:
        if taken >= total * share:
            break
        taken += n
        hot.setdefault(module.lower(), set()).add(addr)

for module, addrs in sorted(hot.items()):
    path = config_of[module]
    text = open(path, encoding='utf-8', newline='').read()
    text = re.sub(r',\n  "hot": \[[^\]]*\]', '', text)
    items = ', '.join('"0x%08x"' % a for a in sorted(addrs))
    key = '\n  "noreturn": []'
    if text.count(key) != 1:
        sys.exit('%s: no "noreturn": [] line to put the list after' % path)
    at = text.index(key) + len(key)
    if text[at] == ',':
        text = text[:at + 1] + '\n  "hot": [' + items + '],' + text[at + 1:]
    else:
        text = text[:at] + ',\n  "hot": [' + items + ']' + text[at:]
    json.loads(text)
    open(path, 'w', encoding='utf-8', newline='').write(text)
    print('%-20s %3d  %s' % (module, len(addrs), path))
print('%d functions' % sum(len(a) for a in hot.values()))
