# side.py GAME[.TAG] FRAME[+OFF]... : core | MAME | difference, one row per frame, to /tmp/side.png
import sys
from PIL import Image, ImageChops
g=sys.argv[1]; rows=[]
for f in sys.argv[2:]:
    n,_,o=f.partition('+'); n=int(n); o=int(o or 0)
    a=Image.open('out/%s/f%06d.ppm'%(g,n+o)).convert('RGB'); b=Image.open('ref/%s/f%06d.png'%(g,n)).convert('RGB')
    d=ImageChops.difference(a,b).point(lambda v:255 if v>7 else 0)
    r=Image.new('RGB',(a.width*3,a.height)); r.paste(a,(0,0)); r.paste(b,(a.width,0)); r.paste(d,(a.width*2,0)); rows.append(r)
o=Image.new('RGB',(rows[0].width,sum(r.height for r in rows))); y=0
for r in rows: o.paste(r,(0,y)); y+=r.height
o.save(sys.argv[0]=='x' and 'x' or '/tmp/side.png')
