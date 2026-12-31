"""The remix played with the buttons, over a loop that comes in with its clock. python3 tests/remix_app_test.py BINARY OUTDIR"""
import os,pty,tty,time,subprocess,sys,shutil,select,threading
exe=os.path.abspath(sys.argv[1]);out=os.path.abspath(sys.argv[2]);d='/tmp/swrun_remix';shutil.rmtree(d,1);os.makedirs(d+'/dev');os.makedirs(out,exist_ok=True);shutil.copytree('profiles',d+'/profiles');m=[]
for n in('a','b'):
    a,b=pty.openpty();tty.setraw(a);tty.setraw(b);os.symlink(os.ttyname(b),f'{d}/dev/{n}');m+=[a,b]
K,S=m[0],m[2]
#    route  remix screen, 4 s     remix 3 s, back 3 s         extended, jungle, a new one, back
keys='ray'+'x'+'.'*26+'!'+'a'+'.'*18+'!'+'b'+'.'*18+'!'+'x'+'[[y'+'.'*8+'!'+'yybyb'+'.'*16+'q'
p=subprocess.Popen([exe],cwd=d,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SW_WINDOWED='1',SW_MIDI=d+'/dev/*',SW_KEYS=keys,SW_SHOTS=out+'/remix'),stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
got=[];stop=0
def rd():
    while not stop:
        if select.select([S],[],[],.05)[0]:
            got.extend(x for x in os.read(S,999) if x<0xf8)       # (the clock comes through too)
threading.Thread(target=rd,daemon=1).start();time.sleep(1.5)
os.write(K,b'\xfa');t=time.perf_counter();i=0          # 240 bpm: a bar a second; step n is key 40 + n
while p.poll() is None and i<96*40:
    b=b'\xf8'
    if i%6==0:b+=bytes([0x90,40+i//6%16,100])
    if i%6==3:b+=bytes([0x80,40+i//6%16,0])
    os.write(K,b);i+=1;time.sleep(max(0,t+i/96-time.perf_counter()))
o=p.communicate()[0].decode();time.sleep(.2);stop=1;f=0
def ok(w,k,x=''):
    global f;print('ok  ' if k else 'FAIL',w,'' if k else x);f+=not k
q=[got[i:i+3] for i in range(0,len(got)-2,3)];on=[b[1]-40 for b in q if b[0]&0x10 and b[2]];s=' '.join(map(str,on));loop=' '.join(map(str,range(16)));rem='0 1 2 3 4 5 6 7 6 7 8 9 10 11 12 13'
a=s.find(rem);ok('A: the remix, bar after bar',a>=0 and s.count(rem)>=2,s)
z=s.find(loop,a+1);ok('B: the loop again, whole',0<=z<s.rfind(loop),s);ok('and it ends on the loop after the mashing',s.rfind(loop)>z+len(loop)*2,s[z:])
n={}
for b in q:n[b[1]]=n.get(b[1],0)+(1 if b[0]&0x10 and b[2] else -1)
ok('all let go',all(v<=0 for v in n.values()),str(n));ok('no trouble in the app','ERROR' not in o and 'runtime' not in o,o[-900:]);sys.exit(f)
