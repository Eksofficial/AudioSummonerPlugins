# Forged kits: writes plugins/instruments/Forged/Source/ForgedKits.h and prints the presets for ForgedParams.h.
#   python3 tools/forged_kits.py [tools/forged_kits_trims.json]
# The trims (dB per pad) come from tools/forged_kits_cal.cpp, which plays every pad at its kit's preset and prints how
# far each sits from its target; add them to the json and run this again (twice is enough: a layer's level stops at 1.5).
import json, os, sys
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STEEL,ARMOR,WOOD,STONE,BODY,GLASS,DRUM=range(7)
BLADE,STAFF,CHAIN,ARROW,CLOTH,HEAVY=range(6)
LOWB,HORNS,MACHINE=range(3)
BOWED,SPINUP,SPINDOWN,SUCK=range(4)
def place(d,kw):
    for k in ('lvl','dly','pitch','spread','send','move','az','land'):
        if k in kw: d[k]=kw[k]
    return d
def St(m,force=.8,size=.5,hard=.65,weight=.5,ring=.5,bounce=.1,rattle=.2,crush=.1,punch=.5,grit=.12,**kw):
    return place({'t':'tStrike','m':m,'k':dict(force=force,size=size,hard=hard,weight=weight,ring=ring,bounce=bounce,rattle=rattle,crush=crush,punch=punch,grit=grit)},kw)
def Sw(m,speed=.65,length=.4,size=.45,whistle=.5,pass_=.2,spin=0,ring=.35,grit=.04,**kw):
    return place({'t':'tSwing','m':m,'k':dict(speed=speed,length=length,size=size,whistle=whistle,**{'pass':pass_},spin=spin,ring=ring,grit=grit)},kw)
def Br(m,root=.43,swell=.2,length=.4,blow=.75,growl=.3,section=.75,drop=0,bell=.5,grit=.18,**kw):
    return place({'t':'tBrass','m':m,'k':dict(root=root,swell=swell,length=length,blow=blow,growl=growl,section=section,drop=drop,bell=bell,grit=grit)},kw)
def Ri(m,length=.4,range_=.5,air=.5,pulse=.35,tension=.5,tone=.55,grit=.1,**kw):
    return place({'t':'tRise','m':m,'k':dict(length=length,range=range_,air=air,pulse=pulse,tension=tension,tone=tone,grit=grit)},kw)
def P(name,vary,*layers): return (name,vary,layers)

kits=[]
def kit(name,master,pads):
    assert len(pads)==16,(name,len(pads)); kits.append((name,master,pads))

kit("Battlefield",{'pReverb':30,'pSize':70,'pTexMix':25,'pSmash':40,'pGlue':45},[
 P("Longsword clash",.3,St(STEEL,.9,.3,.97,.35,.65,.05,.1,0,.6,lvl=.9,spread=.2,send=.3),St(ARMOR,.75,.4,.85,.2,.3,.05,.35,.05,.4,lvl=.5),Sw(BLADE,.85,.12,.35,lvl=.4)),
 P("Sword parry",.35,St(STEEL,.7,.25,.95,.25,.75,.25,.05,0,.3),Sw(BLADE,.7,.15,.3,.6,lvl=.35)),
 P("Blade draw",.3,Sw(BLADE,.55,.35,.3,.7,ring=.75),St(STEEL,.35,.2,.9,.1,.8,0,0,0,0,lvl=.4,dly=260)),
 P("Mace on armor",.3,St(ARMOR,1,.55,.8,.9,.4,.05,.6,.1,.85),St(BODY,.8,.5,.4,.7,.3,0,0,0,.7,lvl=.5,dly=3)),
 P("Shield block",.3,St(WOOD,.95,.65,.7,.7,.4,.1,.3,.05,.9),St(ARMOR,.8,.6,.85,.6,.35,.05,.6,0,.6,lvl=.55,dly=2)),
 P("Axe into shield",.35,Sw(HEAVY,.65,.25,.6,.35,lvl=.45),St(WOOD,1,.6,.9,.8,.35,0,.2,.6,.9,dly=180)),
 P("Spear thrust",.3,Sw(STAFF,.85,.15,.35,.6,pass_=.4,lvl=.8),St(BODY,.85,.45,.6,.3,.3,0,.1,.2,.7,lvl=.7,dly=120)),
 P("Arrow volley",.4,Sw(ARROW,.8,.55,.3,.6,.7,.4,lvl=.7,move=1),Sw(ARROW,.75,.6,.3,.55,.6,.3,lvl=.6,dly=60,move=2,pitch=2),Sw(ARROW,.78,.5,.32,.6,.5,.35,lvl=.5,dly=130,pitch=-2)),
 P("Arrow hits shield",.3,Sw(ARROW,.8,.2,.35,.55,.3,lvl=.5),St(WOOD,1,.55,.97,.05,.5,0,.2,.25,.8,dly=130)),
 P("Chainmail rattle",.4,St(ARMOR,.5,.35,.7,.3,.25,.4,1,0,.2,lvl=.8),Sw(CHAIN,.45,.4,.35,.3,ring=.9,lvl=.6)),
 P("Body hit",.35,St(BODY,.95,.5,.25,.5,.4,0,.1,.3,.95),Sw(CLOTH,.6,.12,.5,lvl=.4)),
 P("Helmet ring",.3,St(STEEL,.9,.4,.95,.4,.9,.1,.2,0,.4,lvl=.9),St(ARMOR,.6,.35,.8,.3,.4,.1,.3,0,.3,lvl=.4)),
 P("Catapult impact",.3,St(STONE,1,.9,.8,1,.45,.15,.5,.85,1,spread=.4,send=.45),St(WOOD,.9,.95,.6,1,.3,.1,.4,.5,.8,lvl=.55,dly=10),St(DRUM,1,.95,.45,1,.5,0,0,0,1,lvl=.5)),
 P("Gate slam",.25,St(WOOD,1,1,.6,1,.6,.15,.4,.1,1,send=.5),St(STEEL,.8,.85,.8,.9,.6,0,.5,0,.6,lvl=.4,dly=8)),
 P("War horn",.15,Br(HORNS,.38,.35,.6,.85,.35,.8,0,.6,send=.5,spread=.4)),
 P("Charge",.2,Ri(SUCK,.5,.55,.6,.45,.5,.5,move=4),St(DRUM,1,.95,.45,1,.6,0,0,0,1,land=True,send=.45)),
])
kit("Trailer",{'pReverb':45,'pSize':85,'pTexMix':40,'pTexDrive':50,'pSmash':55,'pGlue':55,'pDrive':8,'pWidth':80},[
 P("Trailer boom",.2,St(DRUM,1,.95,.45,1,.7,0,.1,0,1,spread=.3,send=.5),St(STONE,1,.95,.6,1,.4,0,0,.3,.9,lvl=.45,pitch=-3)),
 P("Hit with tail",.2,St(DRUM,1,.9,.5,.9,.8,0,.2,0,1,send=.6),St(STEEL,1,.85,.75,.9,.85,0,.35,0,.8,lvl=.55,spread=.4,send=.6)),
 P("Metal slam",.25,St(STEEL,1,.8,.8,.9,.7,0,.4,0,.9,spread=.3),St(ARMOR,1,.75,.85,.9,.4,0,.6,.1,.8,lvl=.5),St(DRUM,1,.9,.4,.9,.5,0,0,0,1,lvl=.5)),
 P("Low braam",.15,Br(LOWB,.35,.15,.5,.9,.4,.85,0,.55,spread=.45,send=.5),St(DRUM,.9,.95,.4,.9,.6,0,0,0,.8,lvl=.6)),
 P("Braam swell",.15,Br(LOWB,.4,.6,.6,.9,.35,.9,0,.6,spread=.5,send=.5)),
 P("Braam with drop",.15,Br(MACHINE,.45,.1,.55,.95,.5,1,.6,.6,spread=.5,send=.5),Ri(SPINDOWN,.45,.6,.3,.3,.4,.4,lvl=.5)),
 P("Downer",.2,Ri(SPINDOWN,.55,.8,.3,.2,.3,.3),St(DRUM,.9,.95,.3,1,.7,0,0,0,1,lvl=.7)),
 P("Riser long",.15,Ri(BOWED,.75,.6,.5,.5,.6,.65,move=5)),
 P("Riser to boom",.15,Ri(BOWED,.45,.55,.45,.55,.6,.6,move=5),St(DRUM,1,.95,.45,1,.7,0,0,0,1,land=True,send=.5),Br(LOWB,.38,0,.3,.9,.4,.8,0,.5,lvl=.6,land=True)),
 P("Suck back",.2,Ri(SUCK,.45,.6,.55,.35,.6,.5),St(DRUM,1,.9,.5,.9,.6,0,0,0,1,land=True)),
 P("Whoosh to hit",.2,Sw(HEAVY,.7,.35,.65,.35,.5,lvl=.6,move=1),St(DRUM,1,.9,.45,1,.7,0,0,0,1,dly=320)),
 P("Pulse hit",.2,St(DRUM,.85,.8,.55,.7,.5,.5,.1,0,.8),St(STEEL,.7,.6,.8,.5,.6,.45,.2,0,.5,lvl=.45)),
 P("Glass and steel",.25,St(GLASS,1,.6,.95,.6,.6,0,.3,.9,.6),St(STEEL,1,.8,.8,.9,.8,0,.3,0,.9,lvl=.7)),
 P("Stone collapse",.3,St(STONE,1,.9,.85,1,.45,.3,.7,.95,1),St(STONE,.8,.6,.8,.7,.4,.4,.6,.8,.6,lvl=.5,dly=140,pitch=3)),
 P("Machine braam",.15,Br(MACHINE,.4,.2,.5,.9,.6,.9,0,.65,spread=.5,send=.45)),
 P("Final hit",.15,St(DRUM,1,1,.45,1,.85,0,.2,0,1,send=.65,spread=.4),St(STEEL,1,.95,.7,1,.9,0,.4,0,1,lvl=.6,send=.65),Br(LOWB,.33,0,.35,.95,.5,.9,.2,.5,lvl=.5)),
])
kit("Brass and braams",{'pReverb':45,'pSize':85,'pTexMix':30,'pSmash':40,'pWidth':75},[
 P("Braam low",.15,Br(LOWB,.33,.15,.45,.9,.4,.85,0,.5,spread=.4,send=.45)),
 P("Braam mid",.15,Br(LOWB,.45,.15,.45,.9,.35,.8,0,.55,spread=.4,send=.45)),
 P("Braam high",.15,Br(HORNS,.55,.15,.4,.85,.3,.75,0,.6,spread=.4,send=.45)),
 P("Horn stab",.2,Br(HORNS,.45,0,.15,.85,.25,.7,0,.6)),
 P("Horn stab low",.2,Br(LOWB,.38,0,.15,.9,.35,.75,0,.5)),
 P("Swell",.15,Br(LOWB,.42,.7,.6,.8,.25,.85,0,.55,spread=.5,send=.5)),
 P("Growl",.2,Br(LOWB,.38,.2,.45,.9,.85,.8,0,.5)),
 P("Fall off",.2,Br(HORNS,.48,.1,.4,.85,.4,.8,.7,.6)),
 P("Machine drone",.15,Br(MACHINE,.4,.4,.7,.8,.5,.85,0,.6,spread=.5,send=.5)),
 P("Machine drop",.15,Br(MACHINE,.5,.1,.5,.95,.55,1,.6,.6)),
 P("Section blast",.15,Br(LOWB,.4,0,.3,1,.45,1,0,.65),St(DRUM,.9,.9,.45,.9,.6,0,0,0,.9,lvl=.5)),
 P("Soft horns",.2,Br(HORNS,.45,.5,.55,.6,.15,.75,0,.45,send=.5,lvl=1.2)),
 P("Braam and hit",.15,Br(LOWB,.38,.1,.45,.9,.4,.85,0,.55),St(DRUM,1,.95,.45,1,.7,0,0,0,1,lvl=.7)),
 P("Rising brass",.15,Ri(BOWED,.45,.5,.3,.4,.6,.5,lvl=.6),Br(HORNS,.45,.0,.35,.9,.35,.8,0,.6,land=True)),
 P("Two braams",.15,Br(LOWB,.38,.1,.2,.9,.4,.85,0,.5),Br(LOWB,.38,.1,.35,.9,.45,.85,0,.55,dly=600)),
 P("Iron choir",.15,Br(MACHINE,.33,.5,.7,.7,.3,.9,0,.5,send=.55),Br(HORNS,.5,.5,.7,.5,.1,.6,0,.45,lvl=.5,send=.55)),
])
kit("Whooshes",{'pReverb':25,'pTexMix':15,'pSmash':30,'pWidth':75},[
 P("Blade whoosh",.35,Sw(BLADE,.75,.3,.4,.6,.35,ring=.5)),
 P("Fast blade",.35,Sw(BLADE,.9,.15,.35,.6,.4,ring=.5)),
 P("Staff whoosh",.35,Sw(STAFF,.65,.35,.45,.45,.3,ring=.2)),
 P("Staff spin",.3,Sw(STAFF,.6,.75,.45,.45,.2,.7,.2,move=5)),
 P("Heavy swing",.3,Sw(HEAVY,.6,.5,.65,.35,.25,ring=.3)),
 P("Huge swing",.3,Sw(HEAVY,.55,.7,.85,.3,.3,ring=.3)),
 P("Cloth flap",.35,Sw(CLOTH,.6,.3,.5,ring=.6)),
 P("Cape swirl",.3,Sw(CLOTH,.55,.6,.6,spin=.5,ring=.7,move=5)),
 P("Chain swing",.35,Sw(CHAIN,.7,.4,.4,.3,.3,ring=.7)),
 P("Chain spin",.3,Sw(CHAIN,.65,.75,.4,.3,.2,.7,.7,move=5)),
 P("Arrow pass",.3,Sw(ARROW,.8,.5,.3,.6,.85,.3,move=1)),
 P("Bolt pass",.3,Sw(ARROW,.9,.35,.35,.5,.9,.1,move=2)),
 P("Close pass-by",.3,Sw(HEAVY,.7,.45,.6,.4,.9,move=1)),
 P("Whoosh pair",.35,Sw(BLADE,.75,.25,.4,lvl=.8),Sw(BLADE,.78,.25,.38,lvl=.8,dly=180,pitch=2)),
 P("Spin up",.25,Ri(SPINUP,.4,.6,.5,.5,.5,.5)),
 P("Spin down",.25,Ri(SPINDOWN,.45,.6,.4,.4,.5,.5)),
])
kit("Fist fight",{'pReverb':8,'pTexMix':10,'pSmash':25,'pGlue':40,'pDrive':3,'pWidth':40},[
 P("Punch",.35,St(BODY,.95,.45,.3,.45,.35,0,.05,.2,.9),Sw(CLOTH,.65,.1,.45,lvl=.35)),
 P("Heavy punch",.35,St(BODY,1,.6,.3,.7,.4,0,.05,.3,1),Sw(CLOTH,.65,.12,.5,lvl=.35)),
 P("Jab",.4,St(BODY,.8,.35,.35,.3,.3,0,0,.1,.7)),
 P("Kick",.35,St(BODY,1,.55,.25,.8,.35,0,.05,.25,1),Sw(CLOTH,.7,.15,.55,lvl=.4)),
 P("Slap",.4,St(BODY,.9,.3,.75,.2,.25,0,0,0,.4)),
 P("Body fall",.35,St(BODY,.7,.8,.2,1,.3,.3,.2,.1,.9),St(WOOD,.6,.8,.4,.9,.25,.2,.2,0,.6,lvl=.4,dly=15)),
 P("Bone crack",.4,St(BODY,.9,.4,.5,.4,.3,0,0,.5,.8),St(WOOD,.8,.25,.95,.05,.4,0,.1,.7,.3,lvl=.5)),
 P("Grab",.4,Sw(CLOTH,.6,.2,.5,ring=.7,lvl=1.1),St(BODY,.6,.5,.2,.4,.2,0,0,0,.6,lvl=.8)),
 P("Block",.35,St(BODY,.8,.5,.4,.5,.3,0,0,0,.7),St(WOOD,.5,.4,.5,.3,.2,0,0,0,.4,lvl=.3)),
 P("Swipe",.35,Sw(CLOTH,.75,.18,.45,ring=.4),Sw(STAFF,.7,.15,.35,lvl=.4)),
 P("Uppercut",.35,Sw(CLOTH,.75,.2,.5,lvl=.4),St(BODY,1,.5,.35,.6,.35,0,0,.3,1,dly=110)),
 P("Head into wall",.3,St(BODY,.9,.55,.4,.6,.3,0,0,.2,.9),St(STONE,.8,.6,.6,.6,.3,0,.3,.2,.6,lvl=.6)),
 P("Thrown into table",.3,St(WOOD,1,.7,.5,1,.4,.3,.5,.7,1),St(BODY,.8,.6,.3,.9,.3,0,0,.1,.8,lvl=.6)),
 P("Knife stab",.35,Sw(BLADE,.8,.1,.3,lvl=.4),St(BODY,.9,.4,.95,.15,.2,0,0,.4,.5,dly=70)),
 P("Bottle smash",.35,St(GLASS,.95,.35,.9,.4,.5,0,.2,1,.5)),
 P("Knockout",.25,St(BODY,1,.65,.3,.9,.45,0,0,.3,1,send=.4),Ri(SPINDOWN,.3,.4,.2,.2,.4,.3,lvl=.4)),
])
kit("Stone and earth",{'pReverb':35,'pSize':75,'pTexMix':30,'pTexTone':40,'pSmash':40},[
 P("Rock hit",.35,St(STONE,.95,.5,.85,.7,.45,.1,.3,.5,.8)),
 P("Rock smash",.35,St(STONE,1,.6,.85,.85,.45,.1,.4,.9,.9),St(STONE,.7,.3,.8,.4,.35,.3,.5,.8,.4,lvl=.5,dly=40,pitch=4)),
 P("Boulder drop",.3,St(STONE,1,.95,.6,1,.4,.35,.4,.3,1,send=.45),St(DRUM,1,.95,.35,1,.5,0,0,0,1,lvl=.55)),
 P("Rockfall",.4,St(STONE,.8,.4,.8,.5,.35,.6,.8,.6,.5),St(STONE,.7,.3,.8,.4,.3,.6,.8,.5,.4,lvl=.7,dly=150,pitch=3),St(STONE,.6,.25,.8,.3,.3,.6,.8,.5,.3,lvl=.6,dly=330,pitch=6)),
 P("Pillar collapse",.3,St(STONE,1,1,.7,1,.5,.3,.6,.9,1,send=.5),St(STONE,.8,.6,.75,.7,.4,.4,.7,.8,.6,lvl=.6,dly=250)),
 P("Pebbles",.45,St(STONE,.5,.15,.85,.1,.3,.7,.9,.2,.1)),
 P("Gravel step",.45,St(STONE,.75,.35,.6,.6,.2,.1,.9,.4,.6,lvl=1.2)),
 P("Earth thud",.35,St(DRUM,.9,.85,.2,1,.25,0,0,0,1),St(STONE,.5,.6,.3,.8,.2,0,.6,.4,.5,lvl=.4)),
 P("Ground slam",.3,St(DRUM,1,.95,.3,1,.4,0,.2,0,1,send=.45),St(STONE,1,.8,.6,1,.35,0,.6,.7,.9,lvl=.6)),
 P("Stone door",.25,Ri(BOWED,.6,.2,.2,.25,.4,.2,grit=.15),St(STONE,1,.95,.7,1,.4,0,.2,0,1,land=True)),
 P("Rumble",.25,Ri(SPINDOWN,.7,.3,.6,.2,.4,.2),St(DRUM,.7,.95,.2,1,.3,.4,0,0,.8,lvl=.5)),
 P("Crumble",.4,St(STONE,.6,.5,.6,.5,.3,.2,.6,1,.3),St(STONE,.5,.3,.6,.3,.3,.3,.7,1,.2,lvl=.7,dly=90)),
 P("Stone on stone",.35,St(STONE,.9,.6,.95,.8,.55,.1,.2,.1,.6)),
 P("Quake hit",.2,St(DRUM,1,1,.3,1,.6,0,.2,0,1,send=.55),Ri(SPINDOWN,.4,.5,.4,.2,.4,.2,lvl=.6)),
 P("Wood and stone",.35,St(WOOD,1,.7,.7,.9,.4,.1,.3,.6,.9),St(STONE,.9,.6,.8,.8,.4,.1,.4,.5,.6,lvl=.6)),
 P("Cave in",.3,St(STONE,1,.9,.7,1,.4,.3,.7,.9,1,send=.55),St(STONE,.8,.5,.8,.5,.35,.5,.8,.7,.5,lvl=.6,dly=200,pitch=2),St(STONE,.7,.4,.8,.4,.3,.6,.8,.7,.4,lvl=.5,dly=520,pitch=5)),
])
kit("Glass and ice",{'pReverb':40,'pTexMix':55,'pTexDrive':30,'pTexTime':12,'pTexFb':80,'pTexMotion':20,'pTexTone':85},[
 P("Glass break",.4,St(GLASS,.9,.45,.95,.3,.55,0,.2,.95,.5)),
 P("Window smash",.35,St(GLASS,1,.7,.9,.6,.55,0,.3,1,.7,spread=.4),St(WOOD,.6,.6,.5,.5,.3,0,.2,.2,.4,lvl=.4)),
 P("Bottle break",.4,St(GLASS,.9,.3,.9,.4,.5,0,.2,1,.4)),
 P("Glass tink",.4,St(GLASS,.65,.3,.95,.15,.9,.2,0,0,.3,lvl=1.2),St(GLASS,.55,.25,.95,.1,.9,.2,0,0,.2,lvl=1.0,pitch=12,spread=.3)),
 P("Glass chime",.35,St(GLASS,.5,.35,.95,.05,1,.3,.1,0,0),St(GLASS,.45,.25,.95,.05,1,.3,.1,0,0,lvl=.7,dly=90,pitch=7)),
 P("Ice crack",.4,St(GLASS,.7,.6,.7,.5,.3,0,.1,.7,.6),St(STONE,.5,.4,.9,.3,.3,0,.2,.6,.3,lvl=.4)),
 P("Ice shatter",.35,St(GLASS,1,.6,.85,.7,.4,.2,.5,1,.7)),
 P("Icicle fall",.4,St(GLASS,.6,.25,.95,.2,.6,.6,.6,.8,.2)),
 P("Crystal hit",.3,St(GLASS,.9,.5,.95,.5,.95,0,.1,0,.5,send=.45)),
 P("Frozen whoosh",.3,Sw(BLADE,.7,.4,.35,.7,.4,ring=.6),St(GLASS,.4,.25,.95,.05,1,0,0,0,0,lvl=.35,dly=300)),
 P("Bowed glass",.2,Ri(BOWED,.55,.4,.3,.3,.65,.9,send=.5,lvl=1.2),Ri(BOWED,.55,.4,.25,.3,.6,.85,send=.5,lvl=1.0,pitch=7,spread=.4)),
 P("Shard rain",.45,St(GLASS,.5,.2,.95,.1,.6,.7,.9,.9,.1),St(GLASS,.45,.15,.95,.1,.6,.7,.9,.9,.1,lvl=.7,dly=200,pitch=5)),
 P("Glass and steel",.35,St(GLASS,.9,.5,.95,.5,.6,0,.3,.9,.5),St(STEEL,.8,.3,.95,.3,.8,0,.1,0,.3,lvl=.5)),
 P("Freeze",.2,Ri(SUCK,.4,.5,.7,.2,.6,.9),St(GLASS,.9,.6,.9,.5,.8,0,.2,.6,.6,land=True)),
 P("Glass table",.35,St(GLASS,1,.85,.85,.9,.5,0,.4,1,.9,send=.4)),
 P("Bell glass",.3,St(GLASS,.7,.55,.9,.3,1,0,0,0,.2,send=.5,pitch=-5)),
])
kit("Iron and rust",{'pTexMix':50,'pTexDrive':70,'pTexTime':55,'pTexFb':60,'pTexTone':30,'pGrit':130,'pDrive':10,'pReverb':30},[
 P("Iron hit",.3,St(STEEL,1,.7,.8,.8,.7,0,.4,0,.8)),
 P("Pipe hit",.35,St(STEEL,.9,.4,.9,.4,.9,.2,.1,0,.4)),
 P("Rusty clank",.4,St(ARMOR,.9,.55,.75,.6,.4,.2,.8,.1,.6)),
 P("Anvil",.3,St(STEEL,1,.45,1,.7,.9,.3,0,0,.6)),
 P("Chain drop",.4,St(ARMOR,.7,.4,.8,.6,.3,.5,1,0,.4),Sw(CHAIN,.4,.3,.4,ring=.9,lvl=.5)),
 P("Chain drag",.4,Sw(CHAIN,.35,.8,.45,.2,ring=1),St(ARMOR,.4,.4,.7,.5,.2,.6,1,0,.2,lvl=.5)),
 P("Metal door",.3,St(STEEL,1,.9,.75,1,.7,.1,.5,0,1,send=.45)),
 P("Sheet metal",.35,St(STEEL,.8,.85,.7,.5,.85,.2,.6,0,.5)),
 P("Gear grind",.3,Ri(SPINUP,.5,.3,.2,.6,.5,.7,grit=.25),St(ARMOR,.5,.4,.8,.4,.3,.5,.8,0,.2,lvl=.5)),
 P("Machine start",.25,Ri(SPINUP,.55,.6,.3,.6,.5,.6)),
 P("Machine stop",.25,Ri(SPINDOWN,.55,.6,.3,.6,.5,.6),St(STEEL,.7,.7,.7,.8,.5,0,.4,0,.6,lvl=.5,land=True)),
 P("Piston",.35,Ri(SUCK,.2,.4,.6,.2,.6,.4),St(STEEL,.9,.5,.8,.7,.5,0,.2,0,.8,land=True)),
 P("Furnace roar",.2,Br(MACHINE,.33,.4,.7,.7,.7,.8,0,.4,grit=.25)),
 P("Iron drum",.3,St(DRUM,1,.8,.6,.9,.6,0,.3,0,1),St(STEEL,.9,.7,.8,.8,.6,0,.3,0,.6,lvl=.5)),
 P("Scrap pile",.4,St(ARMOR,.9,.6,.7,.8,.4,.5,1,.2,.6),St(STEEL,.7,.4,.8,.4,.6,.5,.6,0,.3,lvl=.6,dly=80)),
 P("Bowed rust",.2,Ri(BOWED,.6,.3,.25,.3,.5,.35,grit=.2,send=.45)),
])
kit("Horror",{'pReverb':60,'pSize':90,'pPre':30,'pTexMix':45,'pTexFb':70,'pTexTone':35,'pWidth':85},[
 P("Scrape scream",.25,Ri(BOWED,.55,.6,.3,.6,.7,.85,send=.5,lvl=1.2),Ri(BOWED,.5,.6,.2,.6,.6,.8,send=.5,pitch=-12,lvl=.9,spread=.3)),
 P("Bowed metal",.25,Ri(BOWED,.7,.3,.3,.35,.6,.5,send=.55,lvl=1.2),St(STEEL,.5,.8,.5,.6,1,0,.1,0,.3,send=.55,lvl=.5)),
 P("Slam",.25,St(DRUM,1,.95,.4,1,.6,0,.2,0,1,send=.6),St(STEEL,1,.85,.7,1,.8,0,.4,0,.9,lvl=.6,send=.6)),
 P("Jump scare",.2,Ri(SUCK,.15,.4,.7,.3,.6,.6),St(DRUM,1,.95,.45,1,.7,0,.2,0,1,land=True,send=.55),Ri(BOWED,.2,.7,.2,.7,.4,.9,lvl=.7,land=True)),
 P("Chains in the dark",.4,Sw(CHAIN,.4,.7,.45,.2,ring=1,move=5),St(ARMOR,.4,.4,.7,.5,.3,.6,1,0,.2,lvl=.5,dly=300)),
 P("Creaking door",.3,Ri(BOWED,.7,.25,.25,.3,.55,.35,grit=.15,lvl=1.2),Ri(BOWED,.7,.25,.2,.35,.5,.3,grit=.15,lvl=1.1,pitch=-5,spread=.3)),
 P("Coffin lid",.3,Ri(BOWED,.35,.2,.15,.2,.4,.2),St(WOOD,1,.9,.6,1,.4,.1,.3,0,1,land=True)),
 P("Bone snap",.4,St(WOOD,.9,.2,.95,.05,.3,0,0,.9,.3),St(BODY,.7,.35,.5,.3,.2,0,0,.4,.5,lvl=.5)),
 P("Flesh hit",.35,St(BODY,1,.5,.2,.7,.3,0,0,.6,1)),
 P("Low dread",.2,Br(LOWB,.3,.7,.8,.5,.6,.9,.3,.3,send=.6)),
 P("Descent",.2,Ri(SPINDOWN,.8,.8,.3,.2,.4,.3,send=.5)),
 P("Something passes",.3,Sw(HEAVY,.45,.7,.8,.25,.95,move=1),Sw(CLOTH,.4,.7,.7,.6,.9,move=1,lvl=.5)),
 P("Breath in",.25,Ri(SUCK,.45,.3,.9,.1,.5,.3)),
 P("Metal groan",.2,Br(MACHINE,.3,.6,.7,.5,.8,.6,.4,.3,send=.5)),
 P("Distant boom",.3,St(DRUM,.8,1,.3,1,.6,0,.2,0,1,send=.8,spread=.6)),
 P("Hit with screech",.2,St(STEEL,1,.8,.8,.9,.7,0,.4,0,.9,send=.5),Ri(BOWED,.25,.5,.2,.7,.3,.9,lvl=.6)),
])
kit("Sci-fi armory",{'pReverb':20,'pTexMix':55,'pTexDrive':55,'pTexTime':15,'pTexFb':70,'pTexMotion':60,'pTexTone':70},[
 P("Charge up",.2,Ri(SPINUP,.4,.8,.3,.7,.6,.8)),
 P("Power down",.2,Ri(SPINDOWN,.5,.8,.3,.7,.4,.7)),
 P("Plasma shot",.3,Ri(SUCK,.12,.7,.5,.5,.6,.9),St(STEEL,.9,.3,.95,.3,.6,0,0,0,.6,land=True)),
 P("Rail gun",.2,Ri(SPINUP,.3,.8,.4,.9,.7,.9),St(STEEL,1,.6,.95,.8,.7,0,.2,0,1,land=True),Sw(ARROW,.95,.3,.25,.6,.9,move=1,lvl=.5,land=True)),
 P("Mech step",.35,St(STEEL,1,.8,.7,1,.5,0,.4,0,1),Ri(SPINUP,.1,.3,.4,.5,.5,.6,lvl=.4)),
 P("Servo",.35,Ri(SPINUP,.15,.4,.2,.8,.5,.8)),
 P("Hatch open",.3,Ri(SUCK,.3,.4,.8,.3,.5,.5),St(ARMOR,.8,.6,.8,.7,.4,0,.5,0,.6,lvl=.6,land=True)),
 P("Energy blade",.3,Sw(BLADE,.7,.4,.3,.9,.4,.4,.9),Ri(BOWED,.25,.3,.1,.8,.5,.9,lvl=.4)),
 P("Shield hit",.3,St(GLASS,.9,.6,.9,.6,.9,0,0,0,.7),Ri(SPINDOWN,.2,.4,.2,.8,.5,.9,lvl=.5)),
 P("Drone pass",.2,Ri(SPINUP,.6,.2,.4,.9,.5,.6,move=1)),
 P("Laser pair",.3,Ri(SPINDOWN,.08,.9,.1,.9,.5,1),Ri(SPINDOWN,.08,.9,.1,.9,.5,1,dly=130,pitch=-3)),
 P("Reactor hum",.2,Br(MACHINE,.35,.5,.8,.5,.4,.7,0,.6,send=.4)),
 P("Teleport",.25,Ri(SUCK,.35,.8,.6,.8,.7,.9),St(GLASS,.8,.5,.9,.4,1,0,0,0,.4,land=True)),
 P("Armor lock",.35,St(ARMOR,.9,.4,.9,.5,.4,0,.4,0,.5),St(STEEL,.7,.3,.95,.2,.6,0,0,0,.3,lvl=.6,dly=60)),
 P("Cannon",.25,St(DRUM,1,.95,.5,1,.7,0,.2,0,1,send=.4),Ri(SPINDOWN,.3,.6,.4,.6,.4,.7,lvl=.6)),
 P("Overload",.2,Ri(BOWED,.5,.9,.4,.9,.7,1),St(STEEL,1,.9,.8,1,.8,0,.4,.2,1,land=True,send=.5)),
])
kit("War drums",{'pReverb':40,'pSize':80,'pTexMix':15,'pSmash':45,'pGlue':55},[
 P("Taiko",.25,St(DRUM,1,.85,.45,.9,.6,0,0,0,1,send=.4)),
 P("Taiko low",.25,St(DRUM,1,1,.4,1,.65,0,0,0,1,send=.4)),
 P("Taiko rim",.3,St(DRUM,.8,.6,.85,.4,.4,0,0,0,.4),St(WOOD,.7,.3,.9,.2,.35,0,0,0,.2,lvl=.6)),
 P("Frame drum",.3,St(DRUM,.8,.55,.35,.5,.5,0,.4,0,.7)),
 P("Snare hit",.3,St(DRUM,.9,.45,.6,.5,.4,0,1,0,.6)),
 P("Wood block",.35,St(WOOD,.8,.3,.9,.3,.5,0,0,0,.2)),
 P("Log hit",.3,St(WOOD,1,.8,.7,.9,.45,0,.1,0,.9)),
 P("Stone drum",.3,St(STONE,.9,.6,.6,.8,.4,0,.2,0,.9)),
 P("Metal drum",.3,St(STEEL,.9,.7,.5,.8,.7,0,.2,0,.8)),
 P("Gong",.2,St(STEEL,.8,1,.35,.8,1,0,.2,0,.6,send=.6)),
 P("Ensemble hit",.25,St(DRUM,1,.9,.45,1,.6,0,0,0,1),St(DRUM,1,.7,.5,.8,.5,0,.3,0,.8,lvl=.7,dly=12,pitch=5),St(WOOD,.9,.4,.9,.4,.4,0,0,0,.4,lvl=.5,dly=6)),
 P("Flam",.3,St(DRUM,.7,.85,.45,.9,.6,0,0,0,.8,lvl=.6),St(DRUM,1,.85,.45,.9,.6,0,0,0,1,dly=35)),
 P("Roll",.3,St(DRUM,.6,.75,.5,.7,.5,.9,.4,0,.6)),
 P("Drum and brass",.2,St(DRUM,1,.9,.45,1,.6,0,0,0,1),Br(LOWB,.38,0,.25,.9,.4,.8,0,.5,lvl=.6)),
 P("Boom",.2,St(DRUM,1,1,.35,1,.8,0,0,0,1,send=.55),St(STONE,.8,.9,.5,1,.4,0,0,0,.9,lvl=.4)),
 P("Cymbal swell",.2,Ri(BOWED,.45,.3,.4,.2,.6,.8),St(STEEL,1,.8,.8,.6,.9,0,.3,0,.6,land=True,send=.5)),
])

KN={'tStrike':['force','size','hard','weight','ring','bounce','rattle','crush','punch','grit'],
    'tSwing':['speed','length','size','whistle','pass','spin','ring','grit'],
    'tBrass':['root','swell','length','blow','growl','section','drop','bell','grit'],
    'tRise':['length','range','air','pulse','tension','tone','grit']}
def f(v): 
    s=('%.3f'%v).rstrip('0').rstrip('.')
    if s in ('','-0'): s='0'
    return s+('f' if '.' in s or True else '')
def ff(v):
    s=('%.3f'%v).rstrip('0').rstrip('.')
    if '.' not in s: s+='.0'
    return s+'f'
def layer(L):
    kv=', '.join('{ "%s", %s }'%(k,ff(L['k'][k])) for k in KN[L['t']])
    d=dict(lvl=0.8,dly=0.0,pitch=0.0,spread=0.1,send=0.25,move=0,az=0.0,land=False)
    for k in d:
        if k in L: d[k]=L[k]
    return '{ %s, %d, { %s }, %s, %s, %s, %s, %s, %d, %s, %s }'%(L['t'],L['m'],kv,ff(d['lvl']),ff(d['dly']),ff(d['pitch']),ff(d['spread']),ff(d['send']),d['move'],ff(d['az']),'true' if d['land'] else 'false')
trims=json.load(open(sys.argv[1])) if len(sys.argv)>1 else {}
out=[]
out.append('#pragma once\n')
out.append('// Forged: the kits. Each factory preset after Forge loads one of these sixteen-pad kits with its master section')
out.append('// (ForgedParams.h). Generated by tools/forged_kits.py; the level trims are measured offline')
out.append('// (tools/forged_kits_cal.cpp) so the pads of a kit sit within about 7 LU at its preset.\n')
out.append('#include "ForgedBank.h"\n')
out.append('namespace fgd\n{')
out.append('    constexpr int kNumKits = %d;   // kit 0 is the factory bank (Forge)\n'%(len(kits)+1))
out.append('    inline Bank kitBank (int kit)\n    {')
out.append('        if (kit <= 0 || kit >= kNumKits) return factoryBank();')
out.append('        Bank b;')
out.append('        auto pad = [&] (int i, const char* name, float vary, std::initializer_list<LayerSpec> layers)')
out.append('        {')
out.append('            Pad& p = b.pads[i]; p.setName (name); p.vary = vary; p.n = 0; p.seed = 0x51ED27u * (unsigned) (i + 1) + 977u * (unsigned) kit;')
out.append('            for (const auto& s : layers) if (p.n < kLayers) p.L[p.n++] = makeLayer (s);')
out.append('        };')
out.append('        switch (kit)\n        {')
for ki,(kname,master,pads) in enumerate(kits,1):
    out.append('            case %d:   // %s'%(ki,kname))
    for pi,(pn,vary,layers) in enumerate(pads):
        ls=(',\n                    ').join(layer(L) for L in layers)
        out.append('                pad (%d, "%s", %s, {\n                    %s });'%(pi,pn,ff(vary),ls))
    t=trims.get(kname,[0.0]*16)
    out.append('                {\n                    static const float trimDb[kPads] = { %s };'%', '.join(ff(x) for x in t))
    out.append('                    for (int i = 0; i < kPads; ++i)\n                        for (int l = 0; l < b.pads[i].n; ++l) b.pads[i].L[l].lvl = clampv (b.pads[i].L[l].lvl * std::pow (10.0f, trimDb[i] / 20.0f), 0.0f, 1.5f);\n                }')
    out.append('                break;')
out.append('            default: break;\n        }')
out.append('        return b;\n    }\n')
out.append('    inline const char* kitName (int kit)\n    {')
out.append('        static const char* n[kNumKits] = { "Forge", %s };'%', '.join('"%s"'%k[0] for k in kits))
out.append('        return kit >= 0 && kit < kNumKits ? n[kit] : "";\n    }')
out.append('}')
open(os.path.join(ROOT,'plugins/instruments/Forged/Source/ForgedKits.h'),'w').write('\n'.join(out)+'\n')
# presets snippet
ps=['            { "Forge",              {} },']
for kname,master,pads in kits:
    ps.append('            { %-20s { %s } },'%('"%s",'%kname, ', '.join('{ %s, %s }'%(k,v) for k,v in master.items())))
print('\n'.join(ps))

