import sys,re,os,subprocess,json
sys.path.insert(0,'tools'); import changelog_check as cc
sets=cc.load_sets('.',['cc']); errs=[]
held,_=cc.load_table('tools/changelog_mame078.txt',sets,errs)
lines=open('CHANGELOG.md',encoding='utf-8').read().split('\n')
sec=None; misc=[]
for l in lines:
    if l.startswith('## '): sec=cc.section_of(l[3:]); continue
    if sec=='Misc Changes' and l.startswith('* '): misc.append(l)
def ok(old,now): return any(re.search(r'`%s`'%re.escape(old),l) and re.search(r'`%s`'%re.escape(now),l) for l in misc)
ren=sorted((now,old) for now,(old,st) in held.items() if st=='good' and old!=now)
miss=[(n,o) for n,o in ren if not ok(o,n)]
# driver file of each set
files={}
for f in subprocess.run(['git','grep','-l','-E',r'GAME\w*\s*\(','--','src/drivers'],capture_output=True,text=True).stdout.split():
    t=open(f,encoding='latin-1').read()
    for m in re.finditer(r'GAME\w*\s*\(\s*[^,]*,\s*(\w+)\s*,',t): files.setdefault(m.group(1),os.path.basename(f))
out=[]
for n,o in miss:
    # commit that added DRIVER( n ) to driver.c
    r=subprocess.run(['git','-C','/home/claude/mame2003-plus-libretro','log','upstream/master','--reverse','--format=%h|%an|%ad|%s','--date=short','-S','DRIVER( %s )'%n,'--','src/driver.c'],capture_output=True,text=True).stdout.split('\n')[0]
    out.append((files.get(n,'?'),o,n,r))
json.dump(out,open('/tmp/ren2.json','w'))
print(len(ren),len(miss))
for x in out: print(x)
