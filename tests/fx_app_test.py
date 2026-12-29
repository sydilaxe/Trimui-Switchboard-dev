"""An effect put on with the buttons, and its timing through the whole app. python3 tests/fx_app_test.py BINARY OUTDIR"""
import os,pty,tty,time,subprocess,sys,shutil,select
exe=os.path.abspath(sys.argv[1]);out=os.path.abspath(sys.argv[2]);d='/tmp/swrun6';shutil.rmtree(d,1);os.makedirs(d+'/dev');os.makedirs(out,exist_ok=True);shutil.copytree('profiles',d+'/profiles');m=[]
for n in('a','b'):
    a,b=pty.openpty();tty.setraw(a);tty.setraw(b);os.symlink(os.ttyname(b),f'{d}/dev/{n}');m+=[a,b]
K,S=m[0],m[2]
keys='ray'+'rrr'+'!'+'d'*7+'lr'+'!'+'uuuuuuu'+'b'+'!'+'.'*3000
p=subprocess.Popen([exe],cwd=d,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SW_WINDOWED='1',SW_MIDI=d+'/dev/*',SW_KEYS=keys,SW_SHOTS=out+'/fx'),stdout=subprocess.PIPE,stderr=subprocess.STDOUT);time.sleep(6.5)
def rd(t):
    o=[];e=time.perf_counter()+t
    while time.perf_counter()<e:
        if select.select([S],[],[],.002)[0]:b=os.read(S,999);t1=time.perf_counter();o+=[(t1,b[i:i+3]) for i in range(0,len(b),3)]
    return o
f=0
def ok(w,k,x=''):
    global f;print('ok  ' if k else 'FAIL',w,'' if k else x);f+=not k
rd(.2);t0=time.perf_counter();os.write(K,bytes([0x90,60,100,0x90,64,100]));g=rd(6);on=[(t,b[1]) for t,b in g if b[0]==0x90]
ok('an arpeggio, chosen with the buttons',[n for _,n in on[:6]]==[60,64]*3,str(on[:6]))
if len(on)>10:
    gaps=[b[0]-a[0] for a,b in zip(on,on[1:])][1:];w=sorted(abs(x-.125)*1000 for x in gaps);ok(f'{len(on)} steps while the screen is drawn: typically {w[len(w)//2]:.2f} ms off, at worst {w[-1]:.2f}',w[len(w)//2]<2 and w[int(len(w)*.9)]<5)
os.write(K,bytes([0x80,60,0,0x80,64,0]));g+=rd(.6);n={}
for _,b in g:n[b[1]]=n.get(b[1],0)+(1 if b[0]==0x90 else -1)
ok('let go',set(n.values())=={0},str(n));time.sleep(2.2);sv=open(d+'/switchboard.txt').read();ok('and kept','arpeggio' in sv,sv);p.terminate();o=p.communicate()[0].decode();ok('no trouble in the app','ERROR' not in o and 'runtime' not in o,o[-900:]);sys.exit(f)
