#!/usr/bin/env python3
"""m2c.py FILE.cpp ports|roms NAME... : convert MAME INPUT_PORTS / ROM_START blocks to the MAME 0.78 syntax.
   Region names are mapped with REGIONS (edit per driver with --map name=REGION_X)."""
import re,sys
args=sys.argv[1:]; maps={}
while args and args[0].startswith('--map'):
    k,v=args[1].split('='); maps[k]=v; args=args[2:]
src=open(args[0]).read(); kind=args[1]; names=args[2:]
DEFSTR_OK=set(re.findall(r'STR_(\w+)',open('/home/claude/mame2003-plus-libretro/src/inptport.h').read()))
def defstr(s):
    def r(m):
        n=m.group(1).strip()
        return m.group(0) if n in DEFSTR_OK else '"%s"'%n.replace('_',' ')
    return re.sub(r'DEF_STR\(\s*(\w+)\s*\)',r,s)
def strip_comment(l): return re.sub(r'\s*//.*$','',l)
def ports(name):
    m=re.search(r'INPUT_PORTS_START\(\s*%s\s*\)(.*?)INPUT_PORTS_END'%name,src,re.S)
    out=['INPUT_PORTS_START( %s )'%name]
    for l in m.group(1).split('\n'):
        l=strip_comment(l).rstrip()
        if not l.strip(): continue
        if 'PORT_INCLUDE' in l: out.append('\t/* '+l.strip()+' */'); continue
        l=re.sub(r'\s*PORT_DIPLOCATION\([^)]*\)','',l)
        mm=re.match(r'\s*PORT_START\("([^"]*)"\)',l)
        if mm: out.append('\tPORT_START\t/* %s */'%mm.group(1)); continue
        mm=re.match(r'\s*PORT_DIP(UNUSED|UNKNOWN)_DIPLOC\(\s*(\w+),\s*(\w+),[^)]*\)',l)
        if mm:
            out.append('\tPORT_DIPNAME( %s, %s, DEF_STR( %s ) )'%(mm.group(2),mm.group(3),'Unused' if mm.group(1)=='UNUSED' else 'Unknown'))
            out.append('\tPORT_DIPSETTING(      %s, DEF_STR( Off ) )'%mm.group(2)); out.append('\tPORT_DIPSETTING(      0x0000, DEF_STR( On ) )'); continue
        mm=re.match(r'\s*PORT_SERVICE_DIPLOC\(\s*(\w+),\s*(\w+),[^)]*\)',l)
        if mm: out.append('\tPORT_SERVICE( %s, %s )'%(mm.group(1),mm.group(2))); continue
        mm=re.match(r'(\s*PORT_BIT\(\s*\w+,\s*\w+,\s*)(\w+)\s*\)(.*)$',l)
        if mm:
            fl=[]; rest=mm.group(3)
            for w,f in (('PORT_8WAY','IPF_8WAY'),('PORT_4WAY','IPF_4WAY'),('PORT_2WAY','IPF_2WAY'),('PORT_COCKTAIL','IPF_COCKTAIL')):
                if w in rest: fl.append(f)
            p=re.search(r'PORT_PLAYER\((\d)\)',rest)
            if p: fl.append('IPF_PLAYER'+p.group(1))
            typ=mm.group(2)
            if 'PORT_VBLANK' in rest or typ=='IPT_CUSTOM' and 'vblank' in rest.lower(): typ='IPT_VBLANK'
            extra=''.join(' | '+f for f in fl)
            note=' /* %s */'%rest.strip() if re.search(r'PORT_(CUSTOM|READ_LINE|WRITE_LINE|NAME|IMPULSE|TOGGLE|CODE)',rest) else ''
            out.append('%s%s%s )%s'%(mm.group(1),typ,extra,note)); continue
        out.append(defstr(l))
    out.append('INPUT_PORTS_END'); return '\n'.join(out)
REG={'maincpu':'REGION_CPU1','audiocpu':'REGION_CPU2','oki':'REGION_SOUND1','tiles':'REGION_GFX2','sprites':'REGION_GFX1'}
REG.update(maps)
def roms(name):
    m=re.search(r'ROM_START\(\s*%s\s*\)(.*?)ROM_END'%name,src,re.S)
    out=['ROM_START( %s )'%name]
    for l in m.group(1).split('\n'):
        c=re.search(r'//\s*(.*)$',l); l2=strip_comment(l).rstrip()
        if not l2.strip(): continue
        mm=re.match(r'(\s*ROM_REGION(?:16_BE|16_LE|32_BE|32_LE)?\(\s*\w+,\s*)"([^"]+)"(.*)$',l2)
        if mm:
            if mm.group(2) not in REG: sys.stderr.write('unmapped region %s in %s\n'%(mm.group(2),name))
            l2=mm.group(1).replace('ROM_REGION16_BE','ROM_REGION')+REG.get(mm.group(2),'REGION_USER9')+mm.group(3).replace('ROMREGION_ERASEFF','ROMREGION_ERASEFF').replace('ROMREGION_ERASE00','ROMREGION_ERASE00')
        l2=re.sub(r'\s*BAD_DUMP\s*',' ',l2)
        if c: l2+=' /* %s */'%c.group(1).replace('*/','')
        out.append(l2)
    out.append('ROM_END'); return '\n'.join(out)
for n in names: print((ports if kind=='ports' else roms)(n)); print()
