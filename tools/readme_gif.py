"""Makes docs/browse.gif, the moving picture of the README, from the Release build. Run it in the root; needs Pillow.
renders/gif_check.png has all its frames on one sheet."""
import subprocess, os
from concurrent.futures import ThreadPoolExecutor
from PIL import Image, ImageDraw
X=os.path.abspath('build/plugin/Release/VolcaMos_snapshot.exe'); R='renders/readme/g/'; os.makedirs(R,exist_ok=True)
def scenes(names): return [a for i,n in enumerate(names) for a in ('--preset',n,'--scene',str(i+1))]
K=['--synth','keys','--done']+scenes(['Moss Organ','Lost Radio','Rusted Swing','Ghost Ferry','Two-Headed Dog'])
B=['--synth','bass','--done']+scenes(['Alarm Clock Dream','Crooked Stair','Sick Whale','Fever','Iron Lung'])
ease=lambda t:1-(1-t)**3
shots={}; story=[]
def shot(args,ms,click=None):
    key=tuple(args); shots.setdefault(key,f'{R}{len(shots):02}.png'); story.append((key,ms,click))
def keys(n,*a): return K+['--scene',str(n)]+list(a)+['--heard']
def bass(n,*a): return B+['--chip','Strange','--scene',str(n)]+list(a)+['--heard']
tags,strange,grip,edge,basstab=(363,98),(310,187),(410,424),(6,424),(456,40)
shot(keys(1),1100); shot(keys(1),450,tags)
shot(keys(1,'--tags'),800); shot(keys(1,'--tags'),450,strange)
shot(keys(1,'--tags','--chip','Strange'),900); shot(keys(1,'--tags','--chip','Strange'),450,tags)
s=('--chip','Strange')
shot(keys(1,*s),600); shot(keys(2,*s),1000); shot(keys(3,*s),900); shot(keys(3,*s),450,grip)
for i in range(1,6): shot(keys(3,*s,'--nolist','--folded',f'{ease(i/6):.3f}'),40)
w=s+('--nolist',)
shot(keys(3,*w),900); shot(keys(4,*w),1000); shot(keys(5,*w),1000); shot(keys(5,*w),450,basstab)
shot(bass(2,'--nolist'),1000); shot(bass(3,'--nolist'),1000); shot(bass(3,'--nolist'),450,edge)
for i in range(1,6): shot(bass(3,'--folded',f'{1-ease(i/6):.3f}'),40)
shot(bass(3),900); shot(bass(4),1200)
with ThreadPoolExecutor(6) as p: list(p.map(lambda kv: subprocess.run([X,kv[1],*kv[0]],check=True),shots.items()))
W,H=944,618
def pointer(im,at):
    k=4; f=W/1180; x,y=at[0]*f,at[1]*f
    big=Image.new('RGBA',(W*k,H*k)); d=ImageDraw.Draw(big)
    p=[(0,0),(0,17),(4.2,13.2),(7,19.4),(10,18),(7.2,12),(12.6,12)]
    d.polygon([((x+a*1.15)*k,(y+b*1.15)*k) for a,b in p],fill=(255,255,255,255),outline=(15,20,35,255),width=6)
    return Image.alpha_composite(im.convert('RGBA'),big.resize((W,H),Image.LANCZOS)).convert('RGB')
base={k:Image.open(f).convert('RGB').resize((W,H),Image.LANCZOS) for k,f in shots.items()}
def palette(ims):  # one for each synth, so that what stands still does not flicker; the flat inks keep their exact colour
    sheet=Image.new('RGB',(W,H*len(ims)))
    for i,m in enumerate(ims): sheet.paste(m,(0,i*H))
    inks=[c for _,c in sorted(sheet.getcolors(1<<24),reverse=True)[:48]]
    rest=sheet.quantize(200,method=Image.Quantize.MAXCOVERAGE,dither=Image.Dither.NONE).getpalette()[:600]
    p=Image.new('P',(1,1)); p.putpalette([v for c in inks for v in c]+rest); return p
pal={n:palette([m for k,m in base.items() if k[1]==n]+[pointer(next(m for k,m in base.items() if k[1]==n),(600,300))]) for n in('keys','bass')}
fr=[(pointer(base[k],c) if c else base[k]).quantize(palette=pal[k[1]],dither=Image.Dither.NONE) for k,_,c in story]
fr[0].save('docs/browse.gif',save_all=True,append_images=fr[1:],duration=[m for _,m,_ in story],loop=0,optimize=False,disposal=1)
g=Image.open('docs/browse.gif'); n=g.n_frames; o=Image.new('RGB',(4*480,((n+3)//4)*316)); d=[]
for i in range(n):
    g.seek(i); d.append(g.info['duration']); o.paste(g.convert('RGB').resize((472,309),1),((i%4)*480,(i//4)*316))
o.save('renders/gif_check.png'); print(n,len(story),sum(d)/1000,'s',os.path.getsize('docs/browse.gif')//1024,'KB',d)
