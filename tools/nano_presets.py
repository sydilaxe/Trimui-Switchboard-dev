"""Scenes for the nanoKONTROL Studio and nanoKEY Studio, made for the TrimUI apps. python3 tools/nano_presets.py [folder of the apps' repos: checks every CC against their charts]"""
import os,re,sys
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

# ---------------------------------------------------------------- SP-1 Quartet: the same 18 controls on either one, so one set of bindings does for both
QK=['Macro 1, brighten','Macro 2, roughen','Macro 3, loosen','Macro 4, sink','Fold','FM','Cutoff','Resonance'];QP=['SP-1 number 1 on/off','SP-1 number 2 on/off','SP-1 number 3 on/off','SP-1 number 4 on/off','All on/off','Hold','Motion, while held','Chord']
def quartet_ks():
    s=Scene(KS,'Quartet')
    for i in range(8):s.knob(i+1,14+i,QK[i],1);s.row(SEL,i+1,QP[i],36+i,ch=10,note=1)
    s.slide(1,22,'Across (as the touchpad)',1);s.slide(2,23,'Up (as the touchpad)',1);s.tr('cycle','Sustain',64,ch=1,tog=1);s.tr('stop','Let every key go',123,ch=1);return s
def quartet_kk(pair):
    s=Scene(KK,'Quartet 2' if pair else 'Quartet');s.keys(1,'Play the SP-1s')
    for i in range(8):s.kk(i+1,14+i,QK[i])
    if pair:
        for i,(n,c) in enumerate([('C',(48,64,67,72)),('Dm',(50,65,69,74)),('Em',(52,67,71,76)),('F',(53,69,72,77)),('G',(55,71,74,79)),('Am',(57,72,76,81)),('B flat',(46,65,70,74)),('C add 9',(48,67,74,76))]):s.pad(i+1,'Chord: '+n,notes=c)
    else:
        for i in range(8):s.pad(i+1,QP[i],notes=[36+i],ch=10)
    s.xy(22,'Across',23,'Up');s.mod('Macro 1');s.scale(1,'Play the SP-1s');s.sus(64,'Sustain');return s
# ---------------------------------------------------------------- Jaffedrone: strips 1-5 are strings 1-5, by channel
FIVE=[13,38,64,89,115]
def jaffe_ks():
    s=Scene(KS,'Jaffedrone')
    for i in range(1,6):s.slide(i,16,f'String {i} level',i);s.knob(i,19,f'String {i} brightness',i);s.row(MUTE,i,f'String {i} mute',29,on=0,off=127,ch=i,tog=1);s.row(SOLO,i,f'String {i} pluck ring',102,ch=i,tog=1);s.row(REC,i,f'String {i} bow ring',106,ch=i,tog=1);s.choose(SEL,i,f'Choose string {i} for the keyboard',2,FIVE[i-1])
    s.slide(6,117,'Cutoff');s.slide(7,118,'Motion');s.slide(8,119,'Master');s.knob(6,115,'Drift');s.knob(7,91,'Reverb');s.knob(8,116,'Glide');s.row(SEL,6,'Play mode',113,tog=1);s.tr('cycle','Sustain',64,tog=1);s.tr('stop','Let every key go',123);return s
def jaffe_kk(pair):
    s=Scene(KK,'Jaffe 2' if pair else 'Jaffedrone');s.keys(6,'Play the chosen string')
    for i,(c,w) in enumerate([(17,'Bow'),(18,'Decay'),(20,'Fold'),(21,'Stiffness'),(22,'Position'),(23,'Buzz'),(27,'Attack'),(28,'Release')] if pair else [(16,'Level'),(17,'Bow'),(18,'Decay'),(19,'Brightness'),(20,'Fold'),(115,'Drift'),(91,'Reverb'),(2,'Choose the string')]):s.kk(i+1,c,w+(' of the chosen string' if 16<=c<30 else ''),6)
    if pair:
        for i in range(8):s.pad(i+1,f'Load preset {i+1}',pc=i)
        s.xy(25,'Voice of the chosen string',26,'Pan of the chosen string',6)
    else:
        for i,n in enumerate((36,43,48,55,60)):s.pad(i+1,f'Play string {i+1}',notes=[n],ch=i+1)
        for i in range(3):s.pad(i+6,f'Load preset {i+1}',pc=i)
        s.xy(117,'Cutoff',118,'Motion',6)
    s.mod('Bow, or what MOD picks');s.scale(6,'Play the chosen string',74,'Tone');s.sus(64,'Sustain',ch=6);return s
# ---------------------------------------------------------------- RadioScan: voice A and voice B side by side
def radio_ks():
    s=Scene(KS,'RadioScan')
    for i,(c,w) in enumerate([(20,'Voice A level'),(108,'Voice B level'),(26,'Morph A to B'),(114,'Space'),(90,'Echo'),(92,'Energy (middle: as they are)'),(1,'Scene morph'),(116,'Volume')]):s.slide(i+1,c,w)
    for i,(c,w) in enumerate([(15,'Voice A pitch'),(103,'Voice B pitch'),(16,'Voice A size'),(104,'Voice B size'),(17,'Voice A texture'),(105,'Voice B texture'),(27,'Filter'),(28,'Resonance')]):s.knob(i+1,c,w)
    s.row(MUTE,1,'Voice A mute',21,tog=1);s.row(MUTE,2,'Voice B mute',109,tog=1);s.row(MUTE,3,'Cross mute',93,tog=1);s.row(SOLO,1,'Voice A rhythm',3,tog=1);s.row(SOLO,2,'Voice B rhythm',9,tog=1)
    for i,(c,w) in enumerate([(75,'Chop'),(76,'Drift'),(77,'Dirt'),(78,'Air'),(79,'Blend')]):s.row(MUTE,i+4,w+', full while held',c)
    for r,v,e,d in((REC,'A',14,18),(SEL,'B',102,106)):
        for i,(n,x) in enumerate([('live',8),('loop',32),('wave',64),('grain',96),('pads',120)]):s.choose(r,i+1,f'Voice {v}: {n}',e,x)
        for i,(n,x) in enumerate([('forward',16),('reverse',64),('both ways',112)]):s.choose(r,i+6,f'Voice {v}: {n}',d,x)
    s.tr('stop','Let every key go',123);return s
def radio_kk(pair):
    s=Scene(KK,'Radio 2' if pair else 'RadioScan');s.keys(1,'Voice A pitch')
    for i,(c,w) in enumerate([(75,'Chop'),(76,'Drift'),(77,'Dirt'),(78,'Air'),(79,'Blend'),(29,'FM'),(30,'Ring mod'),(31,'Converse')] if pair else [(26,'Morph A to B'),(16,'Voice A size'),(17,'Voice A texture'),(104,'Voice B size'),(105,'Voice B texture'),(90,'Echo'),(114,'Space'),(92,'Energy (middle: as they are)')]):s.kk(i+1,c,w)
    for i in range(8):s.pad(i+1,f'Recall scene {i+1}',pc=i)
    s.xy(*((88,'Fold',89,'Crush') if pair else (27,'Filter',28,'Resonance')));s.mod('Scene morph');s.scale(2,'Voice B pitch',105,'Voice B texture');s.sus(3,'Voice A rhythm',tog=1);return s
# ---------------------------------------------------------------- HI5: SELECT chooses the voice the knobs work on
DR=[('sub',35),('kick',36),('snare',38),('perc',37),('hat',42)]
def hi5_ks():
    s=Scene(KS,'HI5')
    for i,(c,w) in enumerate([(14,'Tune (hat: sample)'),(15,'Ratio (hat: start)'),(16,'Index (hat: loop)'),(17,'Decay'),(18,'Sweep (hat: pitch)'),(19,'Feedback (hat: tone)'),(20,'Noise (sub: drive, hat: drift)'),(22,'Glitch')]):s.knob(i+1,c,w)
    for i,(c,w) in enumerate([(25,'Voice level'),(26,'Voice pan'),(27,'Voice drive'),(28,'Voice reverb send'),(89,'Reverb time'),(1,'Kit morph'),(87,'Master drive'),(86,'Master')]):s.slide(i+1,c,w)
    for i,(n,k) in enumerate(DR):s.choose(SEL,i+1,f'Choose the {n}',2,FIVE[i]);s.row(SOLO,i+1,f'Play the {n}',k,ch=10,note=1)
    s.row(SEL,6,'Fill, while held',69);s.row(SEL,7,'Remix, while held',68);s.row(SEL,8,'Spring reverb',88,tog=1)
    for i,(c,w) in enumerate([(29,'Voice mute'),(30,'Voice solo'),(102,'Voice hits'),(106,'Voice stutter'),(110,'Voice glitch')]):s.row(MUTE,i+1,w,c,tog=1)
    for i in range(8):s.choose(REC,i+1,f'Load pattern {"ABCDEFGH"[i]}',114,8+16*i)
    return s
def hi5_kk(pair):
    s=Scene(KK,'HI5 2' if pair else 'HI5');s.keys(1,'Play the drums (PLAY page: every key)')
    for i,(c,w) in enumerate([(23,'Algorithm (hat: resonance)'),(24,'Second ratio (hat: shine)'),(21,'Stutter'),(103,'Hit steps'),(104,'Hits'),(105,'Rotate the hits'),(90,'Reverb tone'),(85,'BPM')] if pair else [(2,'Choose the voice'),(14,'Tune (hat: sample)'),(16,'Index (hat: loop)'),(17,'Decay'),(22,'Glitch'),(25,'Voice level'),(28,'Voice reverb send'),(1,'Kit morph')]):s.kk(i+1,c,w)
    if pair:
        for i in range(8):s.pad(i+1,f'Load kit {i+1}',pc=8+i)
    else:
        for i,(n,k) in enumerate(DR):s.pad(i+1,f'Play the {n}',notes=[k],ch=10)
        for i in range(3):s.pad(i+6,f'Load pattern {"ABC"[i]}',pc=i)
    s.xy(*((81,'Which voice modulates it',82,'How much') if pair else (20,'Noise (sub: drive, hat: drift)',19,'Feedback (hat: tone)')));s.mod('Kit morph');s.scale(1,'Play the drums');s.sus(69,'Fill, while held');return s
# ---------------------------------------------------------------- TrimFX: its own template (docs/midi.md there); the jog wheel is left for the Korg editor
def trimfx_ks():
    s=Scene(KS,'TrimFX');B=['tone','mod','delay','reverb']
    for i in range(8):s.knob(i+1,21+i,f'P{i+1} of the box on screen',1)
    for i in range(4):s.slide(i+1,31+i,f'Level of {B[i]}',1);s.row(SOLO,i+1,f'Footswitch of {B[i]}',41+i,ch=1);s.row(MUTE,i+1,f'Previous algorithm of {B[i]}',51+i,ch=1);s.row(REC,i+1,f'Next algorithm of {B[i]}',61+i,ch=1)
    for i,w in enumerate(('In level','Dry','Out level','Tempo')):s.slide(i+5,35+i,w,1)
    for at,i,c,w in((SOLO,5,45,'Freeze the delay'),(SOLO,6,46,'Freeze the reverb'),(SOLO,7,47,'Sticks hold'),(SOLO,8,48,'Sticks latch'),(MUTE,5,55,'Previous order'),(REC,5,65,'Next order'),(MUTE,6,56,'Sticks focus or matrix'),(MUTE,7,57,'Delay throw, while held'),(MUTE,8,58,'Reverb throw, while held'),(REC,7,67,'Build, while held'),(REC,8,68,'Drop, while held')):s.row(at,i,w,c,ch=1)
    for i in range(5):s.row(SEL,i+1,'Show '+(B+['master'])[i],71+i,ch=1)
    for k,c,w in(('trew',81,'Previous page'),('tff',82,'Next page'),('mrew',83,'Previous slot'),('mff',84,'Next slot'),('mset',85,'Tap tempo'),('cycle',86,'Sticks focus or matrix'),('rew',87,'Previous algorithm'),('ff',88,'Next algorithm'),('play',89,'Freeze both'),('stop',90,'Footswitch'),('rec',91,'Save the slot')):s.tr(k,w,c,ch=1)
    return s
SETS=[(KS,[quartet_ks(),jaffe_ks(),radio_ks(),hi5_ks(),trimfx_ks()]),(KK,[quartet_kk(0),jaffe_kk(0),radio_kk(0),hi5_kk(0),quartet_kk(1),jaffe_kk(1),radio_kk(1),hi5_kk(1)])]
APP=lambda s:'SP-1 Quartet' if s.name[:3]=='Qua' else 'Jaffedrone' if s.name[:3]=='Jaf' else 'RadioScan' if s.name[:3]=='Rad' else s.name.split(' ')[0]
def msg(dev,*x):return bytes([0xf0,0x42,0x40,0,1,dev['id'],len(x)&127,len(x)>>7,0,*x,0xf7])
def dump(dev,d):
    o=[0x40]
    for i in range(0,len(d),7):g=d[i:i+7];o+=[sum((x>>7)<<j for j,x in enumerate(g))]+[x&127 for x in g]
    return msg(dev,*o)
def head(dev,t,z,c):n=dev['size'];return dev['mark']+t+bytes([32,0,z&255,z>>8]+[0]*6+[255,255,c,0,0,0,n&255,n>>8,0,0]+[255]*4)
def save(p,b):os.makedirs(os.path.dirname(p),exist_ok=True);open(p,'wb' if isinstance(b,bytes) else 'w').write(b)
def main(repos):
    here=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','presets');bad=0
    charts={a:{int(n) for n in re.findall(r'^\| (\d+)(?: \([^)|]*\))? \|',open(f'{repos}/Trimui-{r}-dev/docs/MIDI.md').read(),re.M)}|x for a,r,x in(('Jaffedrone','Jaffedrone',{1,64,74,91,120,123}),('RadioScan','RadioScan',{120,123}),('HI5','Hi5',set()))} if repos else {}
    md=['# Scenes for the nanoKONTROL Studio and nanoKEY Studio\n','Made by `tools/nano_presets.py` from the apps\' own MIDI charts. A scene marked **2** is for the nanoKEY beside the nanoKONTROL: its knobs and pads are what the nanoKONTROL doesn\'t have.\n','## Once, on the Brick\n','- **SP-1 Quartet** learns its controls. With Quartet closed, add the lines of `SP-1 Quartet bindings.txt` to `Quartet/data/quartet.txt` in place of any that begin with `bind`. Or learn them: MENU, SETUP, `KNOB: MACRO 1`, A, then knobs 1-8, the touchpad across and up, and pads 1-8 (scene 1 of the nanoKEY). The same bindings serve both units.\n- **Jaffedrone**: on its MIDI page set VOICE 1-5 to channels 1-5, and leave KEYS as it is. Without that, every strip moves the chosen string.\n- **RadioScan, HI5, TrimFX**: nothing, with their own CC maps as they came.\n','Play and stop are not here: the apps start on MIDI Start, which these units don\'t send. The jog wheel is off.\n']
    for dev,sc in SETS:
        n=dev['size'];save(f"{here}/{dev['name']}/All scenes for the Korg editor.{dev['ext']}_set",head(dev,b'ScnS',len(sc)*(n+32),len(sc))+b''.join(head(dev,b'ScnD',n,1)+bytes(s.d) for s in sc))
        save(f"{here}/{dev['name']}/Store all {len(sc)} scenes.syx",b''.join(dump(dev,s.d)+msg(dev,0x11,i) for i,s in enumerate(sc)))
        for i,s in enumerate(sc):
            assert len(s.d)==n;save(f"{here}/{dev['name']}/{s.name}.syx",dump(dev,s.d))
            seen=set()
            for w,what,k,num,ch,v in s.rows:
                if w in seen:print('twice',s.name,w);bad+=1
                seen.add(w)
                if k=='CC' and APP(s) in charts and num not in charts[APP(s)]:print('not in the chart:',s.name,w,num);bad+=1
            md+=[f"## {dev['name']}, scene {i+1}: {s.name}\n",'| Control | Does | Sends |','|---|---|---|']+[f"| {w} | {t} | {k}{'' if num is None else f' {num}'}{'' if v is None else f' = {v}'}, channel {ch} |" for w,t,k,num,ch,v in s.rows]+['']
    save(f'{here}/README.md','\n'.join(md));save(f'{here}/SP-1 Quartet bindings.txt',''.join(f'bind {i} 176 {14+i}\n' for i in range(10))+''.join(f'bind {10+i} 153 {36+i}\n' for i in range(8)))
    print(sum(len(s.rows) for _,l in SETS for s in l),'controls',{a:len(c) for a,c in charts.items()},'bad',bad);return bad
if __name__=='__main__':sys.exit(main(sys.argv[1] if len(sys.argv)>1 else ''))
