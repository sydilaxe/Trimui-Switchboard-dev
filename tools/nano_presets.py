"""Scenes for the nanoKONTROL Studio and nanoKEY Studio, made for the TrimUI apps. python3 tools/nano_presets.py [folder of the apps' repos: reads their MIDI charts again]"""
import json,os,re,sys
KS=dict(name='nanoKONTROL Studio',id=0x37,size=560,mark=b'1482',ext='nktrl_st');KK=dict(name='nanoKEY Studio',id=0x36,size=240,mark=b'1480',ext='nanokey_st')
G=16                                                                     # channel: 1-16 here
SOLO,MUTE,REC,SEL=0x90,0xd0,0x110,0x150;TR=dict(play=0x190,stop=0x198,rec=0x1a0,rew=0x1a8,ff=0x1b0,cycle=0x1b8,zero=0x1c0,mset=0x1c8,mrew=0x1d0,mff=0x1d8,trew=0x1e0,tff=0x1e8)
class Scene:
    def __init__(s,dev,name):
        s.dev,s.name,s.d,s.rows=dev,name,bytearray(b'\xff'*dev['size']),[];assert len(name)<12;s.d[:12]=name.encode().ljust(12,b'\0')
        if dev is KS:
            s.d[12]=0
            for i in range(16):s.put(0x10+8*i,0,1,0,0,127)               # off till given something
            for i in range(44):s.put(0x90+8*i,0,2,0,0,127,0)
            s.put(0x200,0,4,0,52,52,52,52,0,127)                         # the jog wheel: nothing
        else:
            s.chans(1,1)
            for i in range(8):s.put(0x68+8*i,0,1,0,0,127);s.put(0x20+8*i,0,3,0,128,128,128,0)
            s.put(0xa8,0,1,0,0,127);s.put(0xae,1,0,0,127);s.put(0xb3,1,0,0,127);s.put(0xb8,1,1,0,127);s.put(0xc0,0,1,0,0,127);s.put(0xc8,0,2,0,0,127,0)
    def put(s,at,*b):s.d[at:at+len(b)]=bytes(b)
    def say(s,where,what,kind,num,ch,val=None):s.rows.append((where,what,kind,num,ch,val))
    # nanoKONTROL
    def knob(s,i,cc,what,ch=G):s.put(0x10+8*(i-1),ch-1,0,cc,0,127);s.say(f'Knob {i}',what,'CC',cc,ch)
    def slide(s,i,cc,what,ch=G):s.put(0x50+8*(i-1),ch-1,0,cc,0,127);s.say(f'Slider {i}',what,'CC',cc,ch)
    def but(s,at,where,what,cc,on=127,off=0,ch=G,tog=0,note=0):s.put(at,ch-1,note,cc,off,on,tog);s.say(where,what+(' (on/off)' if tog else ''),'Note' if note else 'CC',cc,ch,on if on==off else None)
    def row(s,at,i,what,cc,**k):s.but(at+8*(i-1),{SOLO:'Solo',MUTE:'Mute',REC:'Rec',SEL:'Select'}[at]+f' {i}',what,cc,**k)
    def tr(s,k,what,cc,**kw):s.but(TR[k],dict(play='PLAY',stop='STOP',rec='REC',cycle='CYCLE',rew='REWIND',ff='FORWARD',zero='TO ZERO',mset='MARKER SET',mrew='MARKER <',mff='MARKER >',trew='TRACK <',tff='TRACK >')[k],what,cc,**kw)
    def choose(s,at,i,what,cc,v,**k):s.row(at,i,what,cc,on=v,off=v,**k)  # one press, one exact value
    # nanoKEY
    def chans(s,keys,chord):s.put(0x10,keys-1);s.put(0x60,chord-1)
    def keys(s,ch,what):s.chans(ch,ch);s.say('Keys',what,'Notes',None,ch)
    def kk(s,i,cc,what,ch=1):s.put(0x68+8*(i-1),ch-1,0,cc,0,127);s.say(f'Knob {i}',what,'CC',cc,ch)
    def pad(s,i,what,notes=None,pc=None,cc=None,ch=1):
        n=(list(notes or[])+[128]*4)[:4]
        s.put(0x20+8*(i-1),ch-1,*((0,*n) if notes else (2,pc,128,128,128) if pc is not None else (1,cc,128,128,128)),0);s.say(f'Pad {i}',what,'Note' if notes else 'Program' if pc is not None else 'CC',notes[0] if notes else pc+1 if pc is not None else cc,ch)
    def xy(s,x,wx,y,wy,ch=1):s.put(0xa8,ch-1);s.put(0xae,0,x,0,127);s.put(0xb3,0,y,0,127);s.say('Touchpad X',wx,'CC',x,ch);s.say('Touchpad Y',wy,'CC',y,ch)
    def mod(s,what,cc=1):s.put(0xb8,0,cc,0,127);s.say('Touchpad as pitch / mod',what,'CC',cc,1)
    def scale(s,ch,what,y=None,wy=''):s.put(0xc0,ch-1,*((0,y) if y else (1,0)),0,127);s.say('Touch scale',what,'Notes',None,ch);y and s.say('Touch scale, up and down',wy,'CC',y,ch)
    def sus(s,cc,what,tog=0,ch=1):s.put(0xc8,ch-1,0,cc,0,127,tog);s.say('SUSTAIN',what+(' (on/off)' if tog else ''),'CC',cc,ch)


HERE=os.path.dirname(os.path.abspath(__file__));CH={}          # app -> {cc: what the app's own chart calls it}
P5=['Tune (hat: sample)','Ratio (hat: start)','Index (hat: loop)','Decay','Sweep (hat: pitch)','Feedback (hat: tone)','Noise (sub: drive, hat: drift)','Stutter','Glitch','Algorithm (hat: resonance)','Second ratio (hat: shine)','Carrier wave','Modulator wave','Modulator decay','Microtuning','Click','Snap','Modulated by','Modulation amount','Wave scan']
def charts(repos):
    for app,r,more in(('Jaffedrone','Jaffedrone',{1:'Bow, or what MOD picks',64:'Sustain',74:'Tone',91:'Reverb',120:'All sound off',123:'Let every key go'}),('RadioScan','RadioScan',{123:'Let every key go'}),('HI5','Hi5',{})):
        d=dict(more);t=open(f'{repos}/Trimui-{r}-dev/docs/MIDI.md').read();t=t[t.index('<!-- cc table -->'):t.index('<!-- end cc table -->')]
        for m in re.finditer(r'^\| (\d+)(?: \([^)|]*\))? \| ([^|]+) \|',t,re.M):
            c,w=int(m[1]),m[2].strip();q=re.match(r'Voice param (\d+)',w);w=P5[int(q[1])-1] if q else re.split(r': |, whichever',w)[0].strip();w=re.sub(r'\b([A-Z][A-Z.]{2,})\b',lambda x:x[1].lower(),w);d.setdefault(c,w[0].upper()+w[1:])
        CH[app]=d
    json.dump(CH,open(HERE+'/nano_charts.json','w'),indent=0,sort_keys=True)
W=lambda app,c:CH[app].get(c,'?')
QK=['Macro 1, brighten','Macro 2, roughen','Macro 3, loosen','Macro 4, sink','Fold','FM','Cutoff','Resonance','Across','Up'];QP=['SP-1 number 1 on/off','SP-1 number 2 on/off','SP-1 number 3 on/off','SP-1 number 4 on/off','All on/off','Hold','Motion, while held','Next chord']
FIVE=[13,38,64,89,115];DR=[('sub',35),('kick',36),('snare',38),('perc',37),('hat',42)]
NN='C C# D D# E F F# G G# A A# B'.split();nn=lambda n:f'{NN[n%12]}{n//12-1}'
def chord(root,steps,deg):                                              # bass, then three voices near middle C
    sc=[root+12*o+x for o in range(6) for x in steps];b=sc[deg];t=[sc[deg+k] for k in(0,2,4)];return [b]+sorted(60+(n-60)%12 for n in t)
MODE=dict(major=[0,2,4,5,7,9,11],minor=[0,2,3,5,7,8,10],dorian=[0,2,3,5,7,9,10],mixo=[0,2,4,5,7,9,10])
def pads(s,kind,arg=None,ch=1):
    if kind=='chords':
        root,m=arg
        for i in range(8):c=chord(root,MODE[m],i);s.pad(i+1,'Chord: '+' '.join(nn(n) for n in c),notes=c,ch=ch)
    elif kind=='notes':
        for i,n in enumerate(arg):n=n if isinstance(n,(list,tuple)) else [n];s.pad(i+1,'Play '+' '.join(nn(x) for x in n),notes=n,ch=ch)
    elif kind=='pc':
        for i in range(8):s.pad(i+1,arg[0](i),pc=arg[1]+i)
    elif kind=='quartet':
        for i in range(8):s.pad(i+1,QP[i],notes=[36+i],ch=10)
    elif kind=='strings':
        for i,n in enumerate((36,43,48,55,60)):s.pad(i+1,f'Play string {i+1}',notes=[n],ch=i+1)
        for i in range(3):s.pad(i+6,f'Load preset {i+1}',pc=i)
    elif kind=='drums':
        for i,(n,k) in enumerate(DR):s.pad(i+1,f'Play the {n}',notes=[k],ch=10)
        for i in range(3):s.pad(i+6,f'Load pattern {"ABC"[i]}',pc=i)
PRE=('pc',(lambda i:f'Load preset {i+1}',0));SCN=('pc',(lambda i:f'Recall scene {i+1}',0));pat=lambda a:('pc',(lambda i:f'Load pattern {chr(65+a+i)}',a if a<8 else a+24));kit=lambda a:('pc',(lambda i:f'Load kit {a+i+1}',a+8))
FIFTHS=[(36,43,60),(38,45,62),(40,47,64),(41,48,65),(43,50,67),(45,52,69),(46,53,70),(48,55,72)];SUS=[(48,65,67,72),(50,67,69,74),(41,60,67,72),(43,60,62,67),(45,62,64,69),(46,60,65,70),(48,62,67,74),(41,62,67,69)];PEN=[60,63,65,67,70,72,75,77]

# ================================================================ nanoKEY: the keys play the sound; the knobs, the touchpad and the pads change with the scene
def key_scene(app,name,knobs,xy,pad,keys=(1,'Play'),cch=1,sus=None,scale=None):
    s=Scene(KK,name);s.keys(*keys)
    for i,c in enumerate(knobs):s.kk(i+1,c,W(app,c) if app!='SP-1 Quartet' else QK[c-14],cch)
    w=lambda c:W(app,c) if app!='SP-1 Quartet' else QK[c-14]
    s.xy(xy[0],w(xy[0]),xy[1],w(xy[1]),cch);pads(s,*pad);s.mod('Macro 1' if app=='SP-1 Quartet' else W(app,1));(scale or (lambda s:s.scale(*keys)))(s);s.sus(*(sus or (64,'Sustain')));return s
def jd(name,k,xy,pad):return key_scene('Jaffedrone',name,k,xy,pad,(6,'Play the chosen string'),6,(64,'Sustain',0,6),lambda s:s.scale(6,'Play the chosen string',74,'Tone'))
def rs(name,k,xy,pad,v='A'):o='B' if v=='A' else 'A';n='AB'.index(v)+1;return key_scene('RadioScan',name,k,xy,pad,(n,f'Play voice {v}'),1,((3,9)[n-1],f'Voice {v} rhythm',1),lambda s:s.scale(3-n,f'Play voice {o}',(17,105)[2-n],f'Voice {o} texture'))
def h5(name,k,xy,pad):return key_scene('HI5',name,k,xy,pad,(1,'Play the drums (on the PLAY page, every key)'),1,(69,'Fill, while held'))
def qt(name,xy,pad):return key_scene('SP-1 Quartet',name,range(14,22),xy,pad,(1,'Play the SP-1s'))
cj=lambda r,m:('chords',(r,m),6)
def zone(note,n):return min(n-1,max(0,int((note-48)*n/25)))              # as Quartet's play.c shares the keys out
def in_zone(z,n,pcs,lo=33,hi=88):return [k for k in range(lo,hi+1) if zone(k,n)==z and k%12 in pcs]
def across(root,deg,steps=MODE['minor']):                              # a chord with one note for each of four SP-1s
    sc=[(root+x)%12 for x in steps];want=[sc[(deg+k)%7] for k in(0,2,4,6,1)];o=[]
    for z in range(4):
        l=[(want.index(k%12),abs(k-(43,57,63,70)[z]),k) for k in in_zone(z,4,want,38,79) if k%12 not in {x%12 for x in o}];l=[x for x in l if z or x[0]==0] or l;o.append(min(l)[2])
    assert [zone(k,4) for k in o]==[0,1,2,3];return o
AM={(9+x)%12 for x in MODE['minor']}
TWO=in_zone(0,2,AM,45,60)[:0]+[45,41,48,43]+[[69,72,76],[65,69,72],[67,72,76],[62,67,71]];assert all(zone(k,2)==0 for k in TWO[:4]) and all(zone(k,2)==1 for c in TWO[4:] for k in c)
FOUR=[across(9,d) for d in(0,3,4,5,2,6,1)]+[[45,57,64,69]];assert [zone(k,4) for k in FOUR[7]]==[0,1,2,3]
def key_banks():return {
 'SP-1 Quartet':([qt('Control',(22,23),('quartet',)),qt('Filter',(20,21),('quartet',)),qt('Macros',(14,15),('quartet',)),qt('Fold',(18,19),('quartet',)),qt('C major',(22,23),('chords',(48,'major'))),qt('A minor',(20,21),('chords',(45,'minor'))),qt('2 SP-1s',(22,23),('notes',TWO)),qt('4 SP-1s',(20,18),('notes',FOUR))],
  [qt('C major',(22,23),('chords',(48,'major'))),qt('A minor',(20,21),('chords',(45,'minor'))),qt('C minor',(14,15),('chords',(48,'minor'))),qt('D dorian',(18,19),('chords',(50,'dorian'))),qt('Suspended',(20,18),('notes',SUS)),qt('Fifths',(22,20),('notes',FIFTHS)),qt('2 SP-1s',(16,17),('notes',TWO)),qt('4 SP-1s',(22,18),('notes',FOUR))]),
 'Jaffedrone':([jd('Play',[16,17,18,19,20,115,91,2],(117,118),('strings',)),jd('Shape',[21,22,23,24,27,28,26,2],(19,20),('strings',)),jd('Voice',[25,14,15,24,22,23,116,2],(17,18),('strings',)),jd('Pluck ring',[102,103,104,105,111,110,18,2],(104,105),PRE),jd('Bow ring',[106,107,108,109,112,17,27,2],(108,109),PRE),jd('World',[85,86,87,88,89,90,114,3],(115,116),PRE),jd('Space',[91,117,118,119,9,74,113,29],(91,117),PRE),jd('Chords',[16,17,18,19,27,28,91,119],(118,91),cj(45,'minor'))],
  [jd('Shape',[17,18,20,21,22,23,27,28],(25,26),PRE),jd('Timbre',[19,20,21,22,23,24,25,14],(21,22),('strings',)),jd('Pluck ring',[102,103,104,105,110,111,18,19],(104,105),PRE),jd('Bow ring',[106,107,108,109,110,112,17,27],(108,112),PRE),jd('World',[85,86,87,88,89,114,3,9],(115,118),PRE),jd('Space',[91,117,118,74,115,116,90,119],(117,91),PRE),jd('Minor',[27,28,17,18,19,20,91,118],(19,17),cj(45,'minor')),jd('Major',[16,26,14,15,24,23,22,21],(118,115),cj(48,'major'))]),
 'RadioScan':([rs('Play A',[26,16,17,20,27,28,90,114],(27,28),SCN),rs('Play B',[26,104,105,108,27,28,90,114],(104,105),SCN,'B'),rs('Voice A',[14,18,19,22,23,24,25,81],(16,17),SCN),rs('Voice B',[102,106,107,110,111,112,113,82],(110,111),SCN,'B'),rs('Macros',[75,76,77,78,79,92,117,80],(75,77),SCN),rs('Cross',[29,30,31,85,86,87,88,89],(29,30),SCN),rs('Mix',[20,108,26,114,115,118,119,116],(26,114),SCN),rs('Two hands',[15,103,16,104,17,105,83,92],(26,92),('notes',PEN,2))],
  [rs('Macros',[75,76,77,78,79,29,30,31],(88,89),SCN),rs('Voice A',[16,17,15,22,23,25,18,19],(16,17),SCN),rs('Voice B',[104,105,103,110,111,113,106,107],(104,105),SCN,'B'),rs('Cross',[85,86,87,88,89,29,30,31],(86,31),SCN),rs('Sources',[14,24,81,102,112,82,80,83],(26,1),SCN),rs('Space',[90,114,115,118,119,27,28,116],(27,90),SCN),rs('A and pads',[75,76,77,78,79,92,117,26],(75,92),('notes',PEN,2)),rs('B and pads',[26,27,28,29,30,20,108,114],(26,28),('notes',PEN,1),'B')]),
 'HI5':([h5('Play',[2,14,16,17,22,25,28,1],(20,19),('drums',)),h5('FM',[2,15,24,23,31,118,119,3],(16,19),('drums',)),h5('Punch',[2,9,80,18,20,27,21,83],(18,9),('drums',)),h5('Modulate',[2,81,82,83,116,117,3,119],(82,83),('drums',)),h5('Hits',[2,102,103,104,105,22,21,25],(104,105),pat(0)),h5('Stutter',[2,106,107,108,109,110,111,112],(112,113),pat(8)),h5('Mix',[2,25,26,27,28,86,87,85],(89,90),kit(0)),h5('Space',[1,88,89,90,28,116,117,86],(1,89),kit(8))],
  [h5('Play',[14,15,16,17,18,19,20,22],(16,19),('drums',)),h5('FM',[23,24,31,118,119,3,9,80],(16,23),('drums',)),h5('Modulate',[81,82,83,21,22,116,117,1],(82,83),kit(0)),h5('Hits',[102,103,104,105,110,111,112,113],(104,105),pat(0)),h5('Stutter',[106,107,108,109,21,22,20,9],(108,109),pat(8)),h5('Mix',[25,26,27,28,85,86,87,30],(26,28),pat(16)),h5('Space',[88,89,90,28,116,117,1,87],(89,90),kit(8)),h5('Morph',[1,16,18,22,17,25,28,14],(1,22),kit(16))])}
# ================================================================ nanoKONTROL
def fill(s,app,kn,sl,ch=G):
    for i,c in enumerate(kn):c and s.knob(i+1,c,W(app,c),ch)
    for i,c in enumerate(sl):c and s.slide(i+1,c,W(app,c),ch)
    return s
def qk(name,rows=None,who=None):
    s=Scene(KS,name)
    for i in range(8):s.knob(i+1,14+i,QK[i],1)
    s.slide(1,22,'Across',1);s.slide(2,23,'Up',1);s.tr('stop','Let every key go',123,ch=1)
    if not rows:
        for i in range(8):s.row(SEL,i+1,QP[i],36+i,ch=10,note=1)
        s.tr('cycle','Sustain',64,ch=1,tog=1);return s
    for j,(r,row) in enumerate(zip((SEL,REC,SOLO,MUTE),rows)):
        for i,n in enumerate(row):s.row(r,i+1,(f'SP-1 number {who[j]}: ' if who else 'Play ')+nn(n),n,ch=1,note=1)
    for i,k in enumerate(('trew','tff','rew','ff','play','cycle','rec','mset')):s.tr(k,QP[i],36+i,ch=10,note=1)
    return s
def grid(root,steps,by=7):
    sc=[root+12*o+x for o in range(7) for x in steps];return [sc[by*r:by*r+8] for r in range(4)]
def jk(name,sl,kn,gsl,gkn,gch=G):
    s=Scene(KS,name);w=lambda c:re.sub('^String ','',W('Jaffedrone',c))
    for i in range(1,6):s.slide(i,sl,f'String {i}: {w(sl)}',i);s.knob(i,kn,f'String {i}: {w(kn)}',i)
    for i in range(3):s.slide(6+i,gsl[i],W('Jaffedrone',gsl[i]));s.knob(6+i,gkn[i],W('Jaffedrone',gkn[i]))
    return jrows(s)
def jrows(s):
    for i in range(1,6):s.row(MUTE,i,f'String {i}: mute',29,on=0,off=127,ch=i,tog=1);s.row(SOLO,i,f'String {i}: pluck ring',102,ch=i,tog=1);s.row(REC,i,f'String {i}: bow ring',106,ch=i,tog=1);s.choose(SEL,i,f'Choose string {i}',2,FIVE[i-1])
    s.row(SEL,6,'Play mode',113,tog=1);s.tr('cycle','Sustain',64,tog=1);s.tr('stop','Let every key go',123);return s
def rrows(s,n=3):
    s.row(MUTE,1,'Voice A mute',21,tog=1);s.row(MUTE,2,'Voice B mute',109,tog=1);s.row(MUTE,3,'Cross mute',93,tog=1);s.row(SOLO,1,'Voice A rhythm',3,tog=1);s.row(SOLO,2,'Voice B rhythm',9,tog=1);s.tr('stop','Let every key go',123);return s
ENG=[('live',8),('loop',32),('wave',64),('grain',96),('pads',120)];DIRS=[('forward',16),('reverse',64),('both ways',112)];OSC=[('no oscillator',8),('sine',32),('triangle',64),('saw',96),('square',120)];FOC=[('all sound',16),('voices only',64),('music only',112)]
def picks(s,at,first,l,cc,who):
    for i,(n,v) in enumerate(l):s.choose(at,first+i,f'{who}: {n}',cc,v)
def rvoice(v):
    A=v=='A';s=fill(Scene(KS,'Voice '+v),'RadioScan',[15,16,17,22,23,25,29,30] if A else [103,104,105,110,111,113,29,30],[20 if A else 108,26,27,28,88,90,114,116])
    s.row(MUTE,1,f'Voice {v} mute',21 if A else 109,tog=1);s.row(MUTE,2,f'Voice {v} rhythm',3 if A else 9,tog=1);picks(s,REC,1,ENG,14 if A else 102,'Voice '+v);picks(s,REC,6,DIRS,18 if A else 106,'Voice '+v);picks(s,SEL,1,OSC,24 if A else 112,'Voice '+v);picks(s,SEL,6,FOC,19 if A else 107,'Voice '+v)
    picks(s,SOLO,1,[(f'pad {i+1}',16+16*i if i<7 else 124) for i in range(8)],81 if A else 82,'Voice '+v);s.tr('stop','Let every key go',123);return s
def rperform():
    s=rrows(fill(Scene(KS,'Perform'),'RadioScan',[15,103,16,104,17,105,27,28],[20,108,26,114,90,92,1,116]))
    for i,c in enumerate((75,76,77,78,79)):s.row(MUTE,i+4,W('RadioScan',c)+', full while held',c)
    for at,v,e,d in((REC,'A',14,18),(SEL,'B',102,106)):picks(s,at,1,ENG,e,'Voice '+v);picks(s,at,6,DIRS,d,'Voice '+v)
    return s
def rmix():s=rrows(fill(Scene(KS,'Mix'),'RadioScan',[118,119,115,89,88,90,80,83],[20,108,26,87,86,31,114,116]));picks(s,REC,1,[('off',16),('A through B',64),('B through A',112)],85,'Vocode');return s
def rrhythm():
    s=rrows(fill(Scene(KS,'Rhythm'),'RadioScan',[16,104,17,105,83,80,29,30],[75,76,77,78,79,92,117,1]))
    for at,v,c in((REC,'A',81),(SEL,'B',82)):picks(s,at,1,[(f'pad {i+1}',16+16*i if i<7 else 124) for i in range(8)],c,'Voice '+v)
    return s
def hk(name,kn,sl,kits=0):
    s=fill(Scene(KS,name),'HI5',kn,sl)
    for i,(n,k) in enumerate(DR):s.choose(SEL,i+1,f'Choose the {n}',2,FIVE[i]);s.row(SOLO,i+1,f'Play the {n}',k,ch=10,note=1)
    s.row(SEL,6,'Fill, while held',69);s.row(SEL,7,'Remix, while held',68);s.row(SEL,8,'Spring reverb',88,tog=1)
    for i in range(8):s.choose(REC,i+1,f'Load pattern {"ABCDEFGH"[i]}',114,8+16*i)
    if kits:
        for i in range(8):s.choose(MUTE,i+1,f'Load kit {i+1}',115,8+16*i)
    else:
        for i,c in enumerate((29,30,102,106,110)):s.row(MUTE,i+1,W('HI5',c),c,tog=1)
    return s
def tk(n):
    B=['tone','mod','delay','reverb'];s=Scene(KS,['On screen','Tone','Mod','Delay','Reverb'][n])
    for i in range(8):s.knob(i+1,21+i,f'P{i+1} of '+('the box on screen' if not n else B[n-1]),n+1)
    for i in range(4):s.slide(i+1,31+i,f'Level of {B[i]}',1);s.row(SOLO,i+1,f'Footswitch of {B[i]}',41+i,ch=1);s.row(MUTE,i+1,f'Previous algorithm of {B[i]}',51+i,ch=1);s.row(REC,i+1,f'Next algorithm of {B[i]}',61+i,ch=1)
    for i,w in enumerate(('In level','Dry','Out level','Tempo')):s.slide(i+5,35+i,w,1)
    for at,i,c,w in((SOLO,5,45,'Freeze the delay'),(SOLO,6,46,'Freeze the reverb'),(SOLO,7,47,'Sticks hold'),(SOLO,8,48,'Sticks latch'),(MUTE,5,55,'Previous order'),(REC,5,65,'Next order'),(MUTE,6,56,'Sticks focus or matrix'),(MUTE,7,57,'Delay throw, while held'),(MUTE,8,58,'Reverb throw, while held'),(REC,7,67,'Build, while held'),(REC,8,68,'Drop, while held')):s.row(at,i,w,c,ch=1)
    for i in range(5):s.row(SEL,i+1,'Show '+(B+['master'])[i],71+i,ch=1)
    for k,c,w in(('trew',81,'Previous page'),('tff',82,'Next page'),('mrew',83,'Previous slot'),('mff',84,'Next slot'),('mset',85,'Tap tempo'),('cycle',86,'Sticks focus or matrix'),('rew',87,'Previous algorithm'),('ff',88,'Next algorithm'),('play',89,'Freeze both'),('stop',90,'Footswitch'),('rec',91,'Save the slot')):s.tr(k,w,c,ch=1)
    return s
def control_banks():return {
 'SP-1 Quartet':[qk('Control'),qk('C major',grid(36,MODE['major'])),qk('A minor',grid(33,MODE['minor'])),qk('2 SP-1s',[in_zone(0,2,AM)[-16:-8],in_zone(0,2,AM)[-8:],in_zone(1,2,AM)[:8],in_zone(1,2,AM)[8:16]],(1,1,2,2)),qk('4 SP-1s',[in_zone(0,4,AM)[-8:],in_zone(1,4,AM),in_zone(2,4,AM),in_zone(3,4,AM)[:8]],(1,2,3,4))],
 'Jaffedrone':[jk('Mix',16,19,(117,118,119),(115,91,116)),jk('Bow',17,18,(74,9,119),(85,86,87)),jk('Body',20,21,(89,88,119),(90,114,3)),jk('Rings',104,103,(110,112,119),(107,108,109)),jrows(fill(Scene(KS,'One string'),'Jaffedrone',[14,15,24,25,22,26,27,28],[16,17,18,19,20,21,23,119]))],
 'RadioScan':[rperform(),rvoice('A'),rvoice('B'),rmix(),rrhythm()],
 'HI5':[hk('Perform',[14,15,16,17,18,19,20,22],[25,26,27,28,89,1,87,86]),hk('Voice',[14,15,16,17,18,19,20,21],[22,23,24,31,118,119,3,9]),hk('FM',[80,81,82,83,18,19,20,9],[15,16,24,23,31,118,119,25]),hk('Rhythm',[103,104,105,107,108,109,111,112],[113,25,21,22,26,28,85,86]),hk('Mix, kits',[14,17,20,22,90,89,116,117],[25,26,27,28,1,85,87,86],1)],
 'TrimFX':[tk(n) for n in range(5)]}
def msg(dev,*x):return bytes([0xf0,0x42,0x40,0,1,dev['id'],len(x)&127,len(x)>>7,0,*x,0xf7])
def dump(dev,d):
    o=[0x40]
    for i in range(0,len(d),7):g=d[i:i+7];o+=[sum((x>>7)<<j for j,x in enumerate(g))]+[x&127 for x in g]
    return msg(dev,*o)
def head(dev,t,z,c):n=dev['size'];return dev['mark']+t+bytes([32,0,z&255,z>>8]+[0]*6+[255,255,c,0,0,0,n&255,n>>8,0,0]+[255]*4)
def save(p,b):os.makedirs(os.path.dirname(p),exist_ok=True);open(p,'wb' if isinstance(b,bytes) else 'w').write(b)
def main(repos):
    here=os.path.join(HERE,'..','presets');bad=nsc=0
    charts(repos) if repos else CH.update({a:{int(c):w for c,w in d.items()} for a,d in json.load(open(HERE+'/nano_charts.json')).items()})
    kb,cb=key_banks(),control_banks()
    for app in cb:
        al,to=kb.get(app,(None,None));banks=[(KS,'nanoKONTROL',cb[app])]+([(KK,'nanoKEY alone',al),(KK,'nanoKEY with nanoKONTROL',to)] if al else [])
        used={}
        for dev,which,sc in banks:
            assert len(sc)==(5 if dev is KS else 8);n=dev['size'];nsc+=len(sc);u=used[which]=set()
            save(f"{here}/{app}/{app}, {which}.{dev['ext']}_set".replace(', ',' '),head(dev,b'ScnS',len(sc)*(n+32),len(sc))+b''.join(head(dev,b'ScnD',n,1)+bytes(s.d) for s in sc));st=b''.join(dump(dev,s.d)+msg(dev,0x11,i) for i,s in enumerate(sc))
            save(f"{here}/{app}/{app} {which}, store all.syx".replace(', ',' '),st);save(f"{here}/brick/service/{dev['name']}/{app}{'' if dev is KS else ' alone' if 'alone' in which else ' together'} - all {len(sc)}.syx",st)
            assert len({bytes(s.d[12:]) for s in sc})==len(sc),(app,which,'two scenes alike')
            for i,s in enumerate(sc):
                assert len(s.d)==n;nm=re.sub('[^A-Za-z0-9 -]','',s.name);save(f"{here}/brick/patches/{dev['name']}/{app}{'' if dev is KS else ' alone' if 'alone' in which else ' together'} {i+1} {nm}.syx",dump(dev,s.d));seen=set()
                for w,what,k,num,ch,v in s.rows:
                    if w in seen:print('twice',app,s.name,w);bad+=1
                    seen.add(w)
                    if k=='CC':
                        u.add(num)
                        if app in CH and num not in CH[app]:print('not in the chart:',app,s.name,w,num);bad+=1
        md=[f'# {app}\n']+{'SP-1 Quartet':['Once: with Quartet closed, put the lines of `Bindings for quartet.txt` in `Quartet/data/quartet.txt`, in place of any that begin with `bind`. The same lines serve both units.\n','**For how many SP-1s you have connected** (MENU, SETUP, KEYS GO TO):\n','- One, or any number as one big instrument: SPREAD. Any scene but the last two of a bank.','- Any number, all on the same notes: STACK. The same scenes.','- Two, each with its own part: ZONES, and the **2 SP-1s** scenes. The keyboard splits at C#4.','- Four, each with its own part: ZONES, and the **4 SP-1s** scenes. Each pad is a chord with one note for each SP-1; on the nanoKONTROL each row of buttons is an SP-1, Select the first. The keyboard splits at G3, C#4 and G4.','- Three: SPREAD, STACK, or ZONES with the keyboard alone (it splits at A3 and F4).\n','**A knob for each SP-1.** Knobs 1-4 are the macros, which move every SP-1. Put `A knob for each SP-1.txt` in place of the lines that begin with `macro`, and knob 1 brightens the first SP-1, knob 2 the second, and so on. It replaces your macros, so keep a copy of the file.\n','Quartet has 18 controls to give away, so that is what the scenes share: 8 knobs, the touchpad and 8 pads.\n'],'Jaffedrone':['Once: on the MIDI page set VOICE 1-5 to channels 1-5, and leave KEYS as it is. Without that the nanoKONTROL\'s strips all move the chosen string.\n']}.get(app,['Nothing to set up, with the app\'s own CC map as it came.\n'])
        if app in CH:
            al_=set(CH[app])-{120,123}
            for t,ks in(('nanoKONTROL alone',['nanoKONTROL']),('nanoKEY alone',['nanoKEY alone']),('both together',['nanoKONTROL','nanoKEY with nanoKONTROL'])):
                miss=al_-set().union(*(used[k] for k in ks));print(f'{app}, {t}: {len(al_)-len(miss)} of {len(al_)}',sorted(miss));md.append(f"- {t}: {len(al_)-len(miss)} of the app's {len(al_)} CCs"+(', all but '+', '.join(f'{W(app,c)} ({c})' for c in sorted(miss)) if miss and len(miss)<12 else ''))
            md.append('')
        for dev,which,sc in banks:
            md.append(f'## {which}\n')
            for i,s in enumerate(sc):md+=[f'### Scene {i+1}: {s.name}\n','| Control | Does | Sends |','|---|---|---|']+[f"| {w} | {t} | {k}{'' if num is None else f' {num}'}{'' if v is None else f' = {v}'}, channel {ch} |" for w,t,k,num,ch,v in s.rows]+['']
        save(f'{here}/{app}/{app} chart.md','\n'.join(md))
    save(f'{here}/SP-1 Quartet/Bindings for quartet.txt',''.join(f'bind {i} 176 {14+i}\n' for i in range(10))+''.join(f'bind {10+i} 153 {36+i}\n' for i in range(8)))
    save(f'{here}/SP-1 Quartet/A knob for each SP-1.txt',''.join(f'macro {m} 0 22 {m+1} 0 50\nmacro {m} 1 20 {m+1} 0 20\nmacro {m} 2 0 0 0 0\nmacro {m} 3 0 0 0 0\n' for m in range(4)))
    save(f'{here}/README.md',"""# Templates for the nanoKONTROL Studio and nanoKEY Studio

A folder for each app. Each unit holds one bank at a time (5 scenes in the nanoKONTROL, 8 in the nanoKEY), so load the bank of the app you are going to play.

- **nanoKONTROL**: five scenes, for playing it alone or with the nanoKEY.
- **nanoKEY alone**: eight scenes that cover the app by themselves.
- **nanoKEY with nanoKONTROL**: eight others, for when the nanoKONTROL chooses voices and mixes.

On the nanoKEY the keys play the sound in every scene; the knobs, the touchpad and the pads change. Files ending `_set` are for Korg's editor. `store all.syx` replaces every scene in the unit. `brick/` goes into the Switchboard package. Made by `tools/nano_presets.py` from the apps' own MIDI charts.

Buttons that switch on and off keep their state in the unit, so after a scene change or a loaded preset the first press may do nothing. Play and stop are not here (the apps start on MIDI Start, which these units don't send), and the jog wheel is off.
""");print(nsc,'scenes, bad',bad);return bad
if __name__=='__main__':sys.exit(main(sys.argv[1] if len(sys.argv)>1 else ''))
