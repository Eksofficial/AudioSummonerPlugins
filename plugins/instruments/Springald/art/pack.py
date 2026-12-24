# Packs the Blender layers into sprite sheets for the plugin: python3 -I pack.py <renders> <Assets dir> <SpringaldSprites.h>
# Each sheet has a palette of its own (256 colours with alpha), which keeps the files small and the flat colours exact enough.
import sys,glob,os,json,math
from PIL import Image,ImageChops
R,A,H=sys.argv[1:]; im={}; SCALE=0.85   # 106 -> 90.1 px a unit: enough for the window at twice its usual size
for f in sorted(glob.glob(R+'/*.png')):
    n=os.path.basename(f)[:-4]
    if n[0]=='_' or n.startswith('all'): continue
    i=Image.open(f).convert('RGBa'); w,h=i.size; i=i.resize((round(w*SCALE),round(h*SCALE)),Image.LANCZOS).convert('RGBA'); b=i.getbbox(); im[n]=(i.crop(b),b[0],b[1]); W0,H0=i.size
def group(n):
    if n in('base','bframe'): return 0
    if n.startswith('board'): return 1 if n[5] in '012' else 2
    if n.startswith('arm'): return 3
    if n.startswith(('sk','cap')): return 4
    if n.startswith('stock'): return 5
    return 6
meta={}; tot=0; NS=7
for g in range(NS):
    names=[n for n in im if group(n)==g]; W=max(1600,max(im[n][0].width for n in names)+2); x=y=h=0; pos={}
    for n in sorted(names,key=lambda n:-im[n][0].height):
        w,hh=im[n][0].size
        if x+w+2>W: x=0;y+=h+2;h=0
        pos[n]=(x,y);x+=w+2;h=max(h,hh)
    S=Image.new('RGBA',(W,y+h)); used=0
    for n,(a,b) in pos.items(): S.paste(im[n][0],(a,b)); meta[n]=(g,a,b,*im[n][0].size,im[n][1],im[n][2]); used=max(used,a+im[n][0].width)
    S=S.crop((0,0,used,y+h)); Q=S.quantize(256,method=Image.Quantize.FASTOCTREE,dither=Image.Dither.NONE); f=f'{A}/springald_{g}.png'; Q.save(f,optimize=True); k=os.path.getsize(f); tot+=k
    a=Image.new('RGBA',S.size,(30,24,44,255)); b=a.copy(); a.alpha_composite(S); b.alpha_composite(Q.convert('RGBA')); d=ImageChops.difference(a.convert('RGB'),b.convert('RGB')); hs=d.histogram(); n=S.width*S.height*3; mse=sum((i%256)**2*c for i,c in enumerate(hs))/n
    print(g,S.size,k//1024,'KB  psnr %.1f'%(10*math.log10(65025/max(mse,1e-9))))
print(tot//1024,'KB'); G=json.load(open(R+'/geo.json')); a3=lambda k:', '.join(f'{v}f' if '.' in str(v) else f'{v}.0f' for v in G[k])
with open(H,'w') as o:
    o.write('#pragma once\n\n// Where each part of the machine is on the sprite sheets (Assets/springald_N.png). Written by art/pack.py from the Blender renders: do not edit.\n\nnamespace spr::art\n{\n')
    o.write(f'    constexpr float kPx = {G["px"]*SCALE:.4f}f, kW = {W0}.0f, kH = {H0}.0f, kCz = {G["cz"]}f, kYaw = {G["yaw"]}.0f;   // pixels a unit; the size of a whole picture; the height the camera looks at; how far it is turned (degrees)\n')
    o.write(f'    constexpr float kBoard[4] = {{ {a3("board")} }}, kSkein[3] = {{ {a3("sk")} }}, kPivot[3] = {{ {a3("pv")} }}, kWindlass[3] = {{ {a3("wl")} }};   // the target: y, foot, half width, height\n')
    o.write(f'    constexpr float kArm = {G["alen"]}f, kArmLoose = {G["a0"]:.6f}f, kArmDrawn = {G["a1"]:.6f}f, kTilt = {G["emax"]:.6f}f;\n    constexpr int kArmFrames = {G["na"]}, kStockFrames = {G["ne"]}, kWindlassFrames = {G["nw"]}, kTwistFrames = {G["nt"]};\n')
    o.write('    struct Sprite { const char* name; short sheet, x, y, w, h, ox, oy; };\n    constexpr int kNumSprites = %d, kNumSheets = %d;\n    constexpr Sprite kSprites[kNumSprites] = {\n'%(len(meta),NS))
    for n in sorted(meta): o.write('        { "%s", %s },\n'%(n,', '.join(map(str,meta[n]))))
    o.write('    };\n}\n')
