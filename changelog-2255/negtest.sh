#!/bin/sh
# negtest.sh REPO : runs tools/changelog_check.py on a clean CHANGELOG.md (expects 0 errors), then on a copy
# with three planted mistakes (romset on a new-game line, a missing clone line, a clone moved into New games)
# and restores the file. Used to review libretro/mame2003-plus-libretro PR #2263 (issue #2255).
cd "$1" || exit 1
cp CHANGELOG.md /tmp/cl.bak
python3 -I tools/changelog_check.py | tail -1
python3 - <<'PY'
s=open('CHANGELOG.md',encoding='utf-8').read()
s=s.replace("* Oriental Legend 2 (V104, Oversea)\n","* Oriental Legend 2 (V104, Oversea) - Romset `orleg2`\n",1)
s=s.replace("* Knights of Valour 3 / Sanguo Zhan Ji 3 (V102, China, Hong Kong, Taiwan)\n","",1)
s=s.replace("* Bestri (Korea, set 2)\n","",1).replace("* Bestri (Korea, set 1)\n","* Bestri (Korea, set 1)\n* Bestri (Korea, set 2)\n",1)
open('CHANGELOG.md','w',encoding='utf-8').write(s)
PY
python3 -I tools/changelog_check.py | tail -5
cp /tmp/cl.bak CHANGELOG.md
