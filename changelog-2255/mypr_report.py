#!/usr/bin/env python3
"""mypr_report.py REPO CHECKOUT UNITS : for each PR in UNITS ("hash date subject" lines, first-parent commits of
upstream master), the sets it added to src/driver.c and the sets whose GAME_NOT_WORKING flag it removed, checked
against the changelog of CHECKOUT with the functions of CHECKOUT/tools/changelog_check.py (same rules, same table).
Prints one block per PR and a summary of anything that does not square."""
import sys, os, re, subprocess, collections
repo, chk, units = sys.argv[1:4]
sys.path.insert(0, os.path.join(chk, 'tools'))
import changelog_check as cc
sets = cc.load_sets(chk, ['cc'])
errs = []
held, _ = cc.load_table(os.path.join(chk, 'tools', 'changelog_mame078.txt'), sets, errs)
era = {}
for n, e in sets.items():
    era[n] = 'not working' if not e['working'] else ('new' if n not in held else ('worked' if held[n][1] == 'good' else held[n][1]))
old_of = {now: old for now, (old, st) in held.items()}
# changelog lines: section by desc / romset
lines = open(os.path.join(chk, 'CHANGELOG.md'), encoding='utf-8').read().split('\n')
sec = None; by_desc = collections.defaultdict(list); by_rom = {}
for i, l in enumerate(lines, 1):
    if l.startswith('## '): sec = cc.section_of(l[3:]); continue
    if not l.startswith('* ') or sec is None: continue
    m = re.fullmatch(r'\* (.+) - Romset `(\w+)`', l)
    if sec == cc.FIXED_SECTION and m: by_rom[m.group(2)] = (sec, i)
    d = l[2:]
    if d.endswith(cc.MATURE): d = d[:-len(cc.MATURE)]
    by_desc[d].append((sec, i))
def diff(h, paths):
    return subprocess.run(['git', '-C', repo, 'diff', h + '^1', h, '--'] + paths, capture_output=True, text=True, errors='replace').stdout
gamere = re.compile(r'^([+-])\s*GAME\w*\s*\(\s*[^,]*,\s*(\w+)\s*,(.*)$')
problems = []; total = collections.Counter()
for u in open(units):
    p = u.split(' ', 2)
    if len(p) < 3 or not re.fullmatch(r'[0-9a-f]{8}', p[0]): continue
    h, date, subj = p[0], p[1], p[2].strip()
    d = diff(h, ['src/driver.c'])
    added = [m for m in re.findall(r'^\+\s*DRIVER\(\s*(\w+)\s*\)', d, re.M)]
    removed = set(re.findall(r'^-\s*DRIVER\(\s*(\w+)\s*\)', d, re.M))
    added = [a for a in dict.fromkeys(added) if a not in removed]
    gd = diff(h, ['src/drivers'])
    oldflag, newflag = {}, {}
    for l in gd.split('\n'):
        m = gamere.match(l)
        if m: (oldflag if m.group(1) == '-' else newflag)[m.group(2)] = 'GAME_NOT_WORKING' in m.group(3)
    fixed = [n for n in newflag if oldflag.get(n) and not newflag[n] and n not in added]
    if not added and not fixed: continue
    out = []
    for n in added + fixed:
        kind = 'added' if n in added else 'flag removed'
        if n not in sets:
            out.append('  %-12s %-12s not in the core now (removed or renamed later)' % (n, kind)); total['gone'] += 1; continue
        e = era[n]; desc = sets[n]['desc']
        if e == 'new':
            hit = by_desc.get(desc, [])
            if hit: out.append('  %-12s %-12s new          -> %s line %d' % (n, kind, hit[0][0], hit[0][1])); total['ok'] += 1
            else: out.append('  %-12s %-12s new          -> NO LINE' % (n, kind)); problems.append((h, n, 'new set without line')); total['bad'] += 1
        elif e in ('preliminary', 'broken'):
            hit = by_rom.get(n)
            if hit: out.append('  %-12s %-12s fixed (0.78 %s, %s) -> Games fixed line %d' % (n, kind, old_of.get(n, n), e, hit[1])); total['ok'] += 1
            else: out.append('  %-12s %-12s fixed (0.78 %s, %s) -> NO LINE' % (n, kind, old_of.get(n, n), e)); problems.append((h, n, 'fixed set without line')); total['bad'] += 1
        elif e == 'not working':
            out.append('  %-12s %-12s still GAME_NOT_WORKING now -> no line (rule)' % (n, kind)); total['notworking'] += 1
        else:
            out.append('  %-12s %-12s a 0.78 set that worked (0.78 name %s): no game-list line needed' % (n, kind, old_of.get(n, n))); total['worked'] += 1
    print('%s %s %s' % (h, date, subj[:95])); print('\n'.join(out))
print('\nSUMMARY', dict(total))
for p in problems: print('PROBLEM', *p)
