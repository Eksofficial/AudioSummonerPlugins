# Builds docs/layouts.html (the layout gallery) from website/screens/*.png. Run from the repo root: python3 tools/make-layouts-page.py
# Groups are listed in `groups` below (move a plugin by moving its name). Then publish docs/layouts.html as the artifact.
import base64, io, html
from PIL import Image
S='website/screens/'
def thumb(name, w):
    im=Image.open(S+name+'.png').convert('RGB'); h=round(im.height*w/im.width)
    im=im.resize((w,h), Image.LANCZOS); b=io.BytesIO(); im.save(b,'WEBP',quality=78,method=6)
    return 'data:image/webp;base64,'+base64.b64encode(b.getvalue()).decode(), im.width, im.height
def full(name, w):
    return thumb(name, w)[0]
groups=[
 ("Rite","560 × 612","The small card window. A near-black card with a worn gold border; the plugin draws its own scene on the stage (a picture you drag on, or dials standing on a ritual ring). Top right: a preset chip, a gear that opens the settings drawer, and a help button. Along the foot: up to two buttons and a drag chip. Wears only the family marks, no Book. Used by Cantrips II and III, and the newer plugins that are one idea with a few dials.",
  ['Aether','Revenant','Loot','Augur','Shroom','Temper','Aeolus','Visage','BellOfSilence','Plate','Quarrel','Undercroft','Hallmark','Corruption','Congregation','Grindstone','Ono','Ouroboros','Penrose','Tongues'],360,
  "Rift (Cantrips III, new) uses this layout too; it has no screenshot yet."),
 ("Cantrip (pixel scene)","417 × 365","The first, smallest windows: a pixel-art scene with a corner dot, a wax seal and drawer cards. Kept as it was.",
  ['Bonecrawl','Bramble','Gnomicide','GoblinGate','Leyline','Mimic','Sieve','SirLongbody','Wayfarer'],300,""),
 ("Wide Hand","900 × 624","The kit's big window (frame 3). A plate across the top over a row of cards, each with a picture that follows its settings; extras live in a gear popup. Wears one of the four Books. (Farcall, Vessel, Slumber and Reaver put the plate on a card.)",
  ['Beastiary','Siegecraft','Castbound','Gauntlet','Portal','Legion','Liturgy','Liturgy_page2','Farcall','Vessel','Slumber','Reaver','Coven','Exorcist','Herald','Masquerade'],440,""),
 ("Grand Hand","900 × 624","The wide Hand's big sibling for modular plugins: a plate, three macro cards, and one big card (span 2) for the layer or module you have selected. Conflux's Ritual tab uses it; its other tabs keep a plate.",
  ['Lich','Harbinger','Conjure','Conflux','Puppeteer'],440,""),
 ("Grimoire standalone","860 – 1000 wide","The standalones that share FabUI and the Grimoire look: engraved caps on soot, a title with the preset bar in the header, then a main display (a plan, a spectrum, a map) over labelled panels of mini sliders, switches and lists. Atlas was redone to match Masonry and Hollow, with a gold accent.",
  ['Masonry','Hollow','Atlas','Apothecary','Apothecary_Track','Loudmark','Pan71','DownmixCheck','Upmix71','QuickSolo71'],440,""),
 ("Classic standalone","900 – 940 wide","Matterize and Warband keep their own art and code: Matterize in graphite and navy with a light left panel, Warband with a live map and tabs. Not restyled.",
  ['Matterize','Warband'],440,""),
]
css='''
:root{--bg:#0d0a0b;--panel:#15110f;--line:#3a2f2a;--fg:#e8dfcd;--dim:#a39a8a;--gold:#d9b45a;color-scheme:dark}
@media (prefers-color-scheme:light){:root:not([data-theme="dark"]){--bg:#f3eee4;--panel:#fbf8f1;--line:#d6ccb8;--fg:#2a211c;--dim:#6f6254;--gold:#8a6a16;color-scheme:light}}
:root[data-theme="light"]{--bg:#f3eee4;--panel:#fbf8f1;--line:#d6ccb8;--fg:#2a211c;--dim:#6f6254;--gold:#8a6a16;color-scheme:light}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--fg);font:16px/1.55 Georgia,"Times New Roman",serif;padding-block:0;padding-left:max(16px,env(safe-area-inset-left,0px));padding-right:max(16px,env(safe-area-inset-right,0px))}
body::before{content:"";position:fixed;inset:0 0 auto;height:env(safe-area-inset-top,0px);z-index:10;background:var(--bg)}
.wrap{max-width:1200px;margin:0 auto;min-width:0}
header{padding:48px 0 24px}
h1{font:600 clamp(1.8rem,5vw,2.6rem)/1.1 Georgia,serif;letter-spacing:.04em;margin:0 0 .5rem;color:var(--gold);text-wrap:balance}
header p{color:var(--dim);max-width:70ch;margin:.2rem 0}
nav{display:flex;flex-wrap:wrap;gap:8px;position:sticky;top:env(safe-area-inset-top,0px);background:var(--bg);z-index:5;padding:10px 0}
nav a{color:var(--fg);text-decoration:none;border:1px solid var(--line);padding:5px 12px;border-radius:2px;font-size:.82rem;letter-spacing:.06em;text-transform:uppercase}
nav a:hover,nav a:focus-visible{border-color:var(--gold);color:var(--gold);outline:none}
section{padding:36px 0 20px;border-top:1px solid var(--line);margin-top:12px}
h2{font:600 1.5rem/1.2 Georgia,serif;letter-spacing:.05em;margin:0 0 .3rem}
h2 small{font-size:.78rem;color:var(--gold);margin-left:.7rem;letter-spacing:.1em;white-space:nowrap}
section>p{color:var(--dim);max-width:78ch;margin:.4rem 0 1.2rem}
section>p.note{color:var(--gold);font-size:.9rem}
.grid{display:grid;gap:22px 18px;grid-template-columns:repeat(auto-fill,minmax(min(100%,var(--w)),1fr))}
figure{margin:0;background:var(--panel);border:1px solid var(--line);padding:8px;border-radius:2px;min-width:0}
figure img{width:100%;height:auto;display:block;cursor:zoom-in}
figcaption{padding:8px 4px 2px;font-size:.82rem;letter-spacing:.08em;text-transform:uppercase;color:var(--dim)}
#lb{position:fixed;inset:0;background:rgba(5,3,3,.94);display:none;align-items:center;justify-content:center;z-index:20;cursor:zoom-out;padding:16px}
#lb.on{display:flex}#lb img{max-width:100%;max-height:100%;border:1px solid var(--line)}

.mock{display:grid;gap:22px 18px;grid-template-columns:repeat(auto-fit,minmax(min(100%,420px),1fr))}
.m{position:relative;width:100%;background:var(--panel);border:1px solid var(--line);padding:8px;border-radius:2px;min-width:0}
.m .win{position:relative;width:100%;background:#0b0908;border:1px solid var(--line);overflow:hidden}
.m .a{position:absolute}
.m .card{border:1.5px solid #8f7d4b;background:#100d0b;border-radius:3px}
.m .card::before{content:"";position:absolute;inset:3px;border:1px dashed #4b4230;border-radius:2px;pointer-events:none}
.m .plate{border:1px solid #4b4230;background:#17120f}
.m .t{position:absolute;left:0;right:0;top:4%;text-align:center;font:600 .62rem/1 Georgia,serif;letter-spacing:.14em;color:#b9a56b;text-transform:uppercase}
.m .t2{position:absolute;left:6%;top:5%;font:600 .58rem/1 Georgia,serif;letter-spacing:.14em;color:#b9a56b;text-transform:uppercase}
.m .dot{position:absolute;width:5.2%;aspect-ratio:1;border:1.5px solid #d9b45a;border-radius:50%;transform:translate(-50%,-50%);background:#0b0908}
.m .ring{position:absolute;border:1px solid #4b4230;border-radius:50%;transform:translate(-50%,-50%)}
.m .pic{position:absolute;border:1px solid #3a2f2a;background:repeating-linear-gradient(135deg,#1b1511 0 6px,#151010 6px 12px)}
.m .bar{position:absolute;height:5px;background:#3a2f2a;border-radius:3px}
.m .bar i{position:absolute;left:0;top:0;bottom:0;background:#d9b45a;border-radius:3px}
.m .chip{position:absolute;border:1px solid #8f7d4b;border-radius:99px;font:.55rem/1 Georgia,serif;color:#b9a56b;text-align:center;padding-top:.5%;letter-spacing:.1em}
.m .lbl{position:absolute;font:.54rem/1.1 Georgia,serif;color:#a39a8a;letter-spacing:.1em;text-transform:uppercase}
.m figcaption{padding:10px 4px 2px}
.m p.d{margin:.2rem 4px .4rem;color:var(--dim);font-size:.88rem;max-width:60ch}
.m .tag{display:inline-block;border:1px solid var(--gold);color:var(--gold);font-size:.7rem;letter-spacing:.12em;padding:1px 7px;margin-right:8px}
footer{padding:30px 0 60px;color:var(--dim);font-size:.85rem;border-top:1px solid var(--line);margin-top:24px}
'''
out=['<title>Summoner Layout Gallery</title><meta name="claude:viewport-fit-sides" content="cover"><style>',css,'</style><div class="wrap">']
out.append('<header><h1>Audio Summoner: the layouts</h1><p>Every plugin window in the repo, grouped by the frame it is built on. The pictures are the real windows drawn by <code>tools/screenshots</code>; tap one to see it larger.</p></header>')
out.append('<nav>'+''.join('<a href="#g%d">%s</a>'%(i,html.escape(g[0])) for i,g in enumerate(groups))+'<a href="#gX">Rite Hand</a><a href="#gY">Triptych, Tome, Strip</a></nav>')
for i,(title,size,desc,names,w,note) in enumerate(groups):
    out.append('<section id="g%d"><h2>%s<small>%s px</small></h2><p>%s</p>'%(i,html.escape(title),size,html.escape(desc)))
    if note: out.append('<p class="note">%s</p>'%html.escape(note))
    out.append('<div class="grid" style="--w:%dpx">'%(w-40))
    for n in names:
        t,wi,hi=thumb(n,w*2 if w<400 else w*2) if False else thumb(n,min(1000,w*2))
        out.append('<figure><img loading="lazy" src="%s" width="%d" height="%d" alt="%s" data-full="1"><figcaption>%s</figcaption></figure>'%(t,wi,hi,html.escape(n),html.escape(n.replace('_',' '))))
    out.append('</div></section>')

def dots(cx,cy,r,n,start=-90):
    import math
    o=''
    for i in range(n):
        a=math.radians(start+360*i/n); o+='<div class="dot" style="left:%.1f%%;top:%.1f%%"></div>'%(cx+r*math.cos(a)*1.0, cy+r*math.sin(a)*1.0)
    return o
def bars(x,y,w,vals,gap=4.2):
    o=''
    for i,v in enumerate(vals): o+='<div class="bar a" style="left:%d%%;top:%.1f%%;width:%d%%"><i style="width:%d%%"></i></div>'%(x,y+i*gap,w,v)
    return o
A=('<div class="win" style="aspect-ratio:900/624">'
 # the card stage (left), ring of dials
 '<div class="a card" style="left:2%;top:3%;width:44%;height:63%"><div class="t">The scene</div>'
 '<div class="ring" style="left:50%;top:54%;width:62%;aspect-ratio:1"></div><div class="pic" style="left:30%;top:36%;width:40%;height:36%"></div>'+dots(50,54,36,8)+'</div>'
 # plate (right): macro bars + chip
 '<div class="a plate" style="left:48%;top:3%;width:50%;height:63%"><div class="t2">Plate</div><div class="chip" style="right:4%;top:5%;width:30%;height:6%">Preset</div>'+bars(7,22,86,[70,45,85,30,60,55],7.6)+'<div class="lbl" style="left:7%;top:15.5%">Macros</div></div>'
 # row of hand cards below
 +''.join('<div class="a card" style="left:%.1f%%;top:69%%;width:%.1f%%;height:28%%"><div class="t2" style="left:8%%">Card %d</div><div class="pic" style="left:8%%;top:26%%;width:84%%;height:40%%"></div>%s</div>'%(2+i*24.5,23,i+1,bars(8,76,84,[60],0)) for i in range(4))
 +'<div class="chip a" style="right:2%;top:0.6%;width:8%;height:3%;border-color:#4b4230">&#9881;</div></div>')
B=('<div class="win" style="aspect-ratio:560/760">'
 '<div class="a chip" style="left:4%;top:1.6%;width:34%;height:3.2%">Preset</div><div class="a chip" style="right:12%;top:1.6%;width:7%;height:3.2%;">&#9881;</div><div class="a chip" style="right:3%;top:1.6%;width:7%;height:3.2%">?</div>'
 '<div class="a card" style="left:3%;top:7%;width:94%;height:50%"><div class="t">The scene</div><div class="ring" style="left:50%;top:54%;width:70%;aspect-ratio:1"></div><div class="pic" style="left:32%;top:34%;width:36%;height:34%"></div>'+dots(50,54,40,8)+'</div>'
 +''.join('<div class="a card" style="left:%.1f%%;top:59%%;width:30%%;height:29%%"><div class="t2" style="left:8%%">Card %d</div><div class="pic" style="left:8%%;top:27%%;width:84%%;height:38%%"></div>%s</div>'%(3+i*32,i+1,bars(8,78,84,[55],0)) for i in range(3))
 +'<div class="a chip" style="left:4%;top:92%;width:24%;height:4%">Button</div><div class="a chip" style="left:31%;top:92%;width:24%;height:4%">Button</div><div class="a chip" style="right:4%;top:92%;width:34%;height:4%">Drag me to a track</div></div>')
out.append('<section id="gX"><h2>Rite Hand (wide)<small>900 × 624 PX · FIRST BUILT: CHANGELING</small></h2><p>A mix of the two: the Rite\'s card with a scene and a ring of dials as the heart of the window, and the Wide Hand\'s cards under it, each with a picture that follows its settings. For plugins that are one idea with a few modules: the scene shows the whole, the cards are the parts. The real window comes first, then the two wireframes it came from (A is the one built; B, the tall one, is not). <strong>Changeling 1.10.0 is the first plugin on A</strong> (an opt-in layout in the kit: <code>EditorSpec::riteHand</code>, <code>side()</code>). It compiled first time and has been drawn (below); it has not been heard or used in a DAW.</p><div class="mock">'
 '<figure class="m"><img loading="lazy" src="'+thumb('Changeling',1000)[0]+'" alt="Changeling" style="width:100%;height:auto;display:block;cursor:zoom-in"><figcaption><span class="tag">BUILT</span>Changeling 1.10.0, the first test of A</figcaption><p class="d">The real window, on the new <code>riteHand</code> layout of the kit: a tall scene card (the roll disc) on the left, a side plate with the Mode and Look-ahead lists, three dials and two buttons beside it, and a shorter row of four cards under both.</p></figure>'
 '<figure class="m">'+A+'<figcaption><span class="tag">A</span>Wide, 900 × 624</figcaption><p class="d">The card replaces the Hand\'s plate as the first thing you see. Macros and the preset chip sit on a slim plate beside it; four cards run along the foot; extras stay in the gear popup. Suits plugins with a few clear modules (a scope plus its curve, a room plus its walls).</p></figure>'
 '<figure class="m">'+B+'<figcaption><span class="tag">B</span>Tall, 560 × 760</figcaption><p class="d">The Rite window kept as it is (chip, gear and help on top, the card, the foot buttons and the drag chip), with a permanent row of three small cards where the gear drawer used to hide them. Fits where the Rite is almost enough but has two or three controls that deserve a picture.</p></figure>'

 '</div></section>')

def knobs(xs,y,r=7):
    return ''.join('<div class="dot a" style="left:%.1f%%;top:%.1f%%;width:%.1f%%"></div>'%(x,y,r) for x in xs)
TOME=('<div class="win" style="aspect-ratio:900/624">'
 '<div class="a card" style="left:2%;top:4%;width:47%;height:86%"><div class="t">The scene</div><div class="ring" style="left:50%;top:50%;width:70%;aspect-ratio:1"></div><div class="pic" style="left:25%;top:30%;width:50%;height:40%"></div>'+dots(50,50,38,8)+'<div class="lbl" style="left:8%;bottom:4%">Page 1</div></div>'
 '<div class="a" style="left:49%;top:6%;width:.4%;height:82%;background:#4b4230"></div>'
 '<div class="a card" style="left:50%;top:4%;width:45%;height:86%"><div class="t2">Chapter II: the roll</div>'+bars(8,16,80,[70,45,85,30,60,55,40,75],9.2)+'<div class="lbl" style="right:6%;bottom:4%">Page 2</div></div>'
 +''.join('<div class="chip a" style="right:0.2%%;top:%d%%;width:4.4%%;height:6%%;border-radius:3px 0 0 3px;border-right:0">%s</div>'%(10+i*9,'IVXL'[i]) for i in range(4))
 +'<div class="chip a" style="left:2%;bottom:1.5%;width:9%;height:4%">Preset</div><div class="chip a" style="right:6%;bottom:1.5%;width:16%;height:4%">Drag me</div></div>')
TRI=('<div class="win" style="aspect-ratio:900/624">'
 '<div class="a plate" style="left:2%;top:4%;width:22%;height:70%"><div class="t2">Listen</div>'+bars(10,18,80,[60,40,75,50,30,65],9)+'</div>'
 '<div class="a card" style="left:26%;top:4%;width:48%;height:70%"><div class="t">The scene</div><div class="pic" style="left:10%;top:16%;width:80%;height:70%"></div></div>'
 '<div class="a plate" style="left:76%;top:4%;width:22%;height:70%"><div class="t2">Result</div>'+bars(10,18,80,[55,70,35,80],9)+'<div class="pic" style="left:10%;top:62%;width:80%;height:28%"></div></div>'
 '<div class="a card" style="left:2%;top:78%;width:96%;height:19%"><div class="t2" style="left:2%">The drawer</div>'+''.join('<div class="bar a" style="left:%.1f%%;top:52%%;width:10%%"><i style="width:%d%%"></i></div>'%(2+i*12,40+(i*17)%50) for i in range(8))+'</div></div>')
STRIP=('<div class="win" style="aspect-ratio:900/300">'
 '<div class="a card" style="left:1.5%;top:6%;width:36%;height:88%"><div class="t">The scene</div><div class="ring" style="left:50%;top:54%;width:62%;aspect-ratio:1"></div><div class="pic" style="left:34%;top:34%;width:32%;height:40%"></div></div>'
 '<div class="a plate" style="left:39%;top:6%;width:59.5%;height:88%"><div class="t2">Dials</div>'+knobs([9,23,37,51,65,79,92],40,7)+''.join('<div class="lbl" style="left:%.1f%%;top:62%%;width:12%%;text-align:center;transform:translateX(-50%%)">Dial</div>'%x for x in [9,23,37,51,65,79,92])+'<div class="chip a" style="right:3%;top:6%;width:16%;height:12%">Preset</div><div class="chip a" style="left:3%;bottom:6%;width:14%;height:12%">Drawer &#9650;</div></div></div>')
out.append('<section id="gY"><h2>Triptych, Tome and Strip<small>TWO BUILT, ONE IDEA</small></h2><p>Three more shapes for a plugin window. The Triptych (Canopy) and the Tome (Whorl) are built on the kit as opt-in layouts of the wide Hand and drawn by the screenshot tool; the Strip is still a wireframe. The wireframes below are the ideas they came from.</p><div class="mock">'
 '<figure class="m"><img loading="lazy" src="'+thumb('Canopy',1000)[0]+'" alt="Canopy" style="width:100%;height:auto;display:block;cursor:zoom-in"><figcaption><span class="tag">BUILT</span>Canopy 1.3.0 on the Triptych</figcaption><p class="d">The tree and its eight speaker lights are the centre scene; the source and what stays in front are on the left, what goes behind you on the right, and a drawer of three cards under them.</p></figure>'
 '<figure class="m"><img loading="lazy" src="'+thumb('Whorl',1000)[0]+'" alt="Whorl" style="width:100%;height:auto;display:block;cursor:zoom-in"><figcaption><span class="tag">BUILT</span>Whorl 1.2.0 on the Tome</figcaption><p class="d">The whorl is the left page; the right page is five chapters (the tabs) of two cards each, with a margin under them that stays: the delay range, freeze, mix, motion and output.</p></figure>'
 '<figure class="m"><img loading="lazy" src="'+thumb('Whorl_motion',1000)[0]+'" alt="Whorl, motion chapter" style="width:100%;height:auto;display:block;cursor:zoom-in"><figcaption><span class="tag">BUILT</span>Whorl, the MOTION chapter</figcaption><p class="d">In the two motion chapters the left page turns into the modulation matrix: four sources by eight destinations, each cell a bar you drag.</p></figure>'
 '<figure class="m">'+TOME+'<figcaption><span class="tag">IDEA</span>Tome, 900 × 624</figcaption><p class="d">An open book. The left page is the scene, full height; the right page is the controls, split into chapters with ribbon bookmarks on its edge. For a visual with many settings: Apothecary, Vessel, Whorl.</p></figure>'
 '<figure class="m">'+TRI+'<figcaption><span class="tag">IDEA</span>Triptych, 900 × 624</figcaption><p class="d">Three tall panels: inputs and detection on the left, the scene in the middle, outputs and meters on the right, and a thin drawer along the foot for rarely used settings. For plugins that read as a signal path: Hallmark, Temper, Aeolus, Canopy.</p></figure>'
 '<figure class="m" style="grid-column:1/-1">'+STRIP+'<figcaption><span class="tag">IDEA</span>Strip, 900 × 300</figcaption><p class="d">A short, wide window: the scene on the left, one row of knobs on the right, and a drawer that slides up over the scene for the rest. Small on screen, for the little Cantrips that need a few dials: Wayfarer, Bramble, Mimic.</p></figure>'
 '</div></section>')
out.append('<footer>Windows are 2.3x screenshots of the plugins as drawn on Linux; sizes are the design size in pixels. Layouts are chosen per plugin: see CLAUDE.md ("The Hand") and docs/design-system.</footer></div><div id="lb"><img alt=""></div>')
out.append('<script>const lb=document.getElementById("lb"),li=lb.querySelector("img");document.querySelectorAll("figure img").forEach(i=>i.addEventListener("click",()=>{li.src=i.src;lb.classList.add("on")}));lb.addEventListener("click",()=>lb.classList.remove("on"));addEventListener("keydown",e=>{if(e.key==="Escape")lb.classList.remove("on")})</script>')
open('docs/layouts.html','w').write(''.join(out))
