"""Fourteen pretend interfaces on a hub, joined on the grid. python3 tests/grid_test.py BINARY OUTDIR"""
import os,pty,tty,time,subprocess,sys,shutil,select
exe=os.path.abspath(sys.argv[1]);out=os.path.abspath(sys.argv[2]);d='/tmp/swrun4';shutil.rmtree(d,1);os.makedirs(d+'/dev');os.makedirs(out,exist_ok=True);shutil.copytree('profiles',d+'/profiles');m=[]
for i in range(14):
    a,b=pty.openpty();tty.setraw(a);tty.setraw(b);os.symlink(os.ttyname(b),f'{d}/dev/p{i:02}');m.append((a,b))
keys='rara'+'d'+'a'+'x'+'dddd'+'r'+'b'+'u'+'!'+'ll'+'!'+'dddddddddddda'+'!'+'a!'+'dddddddrrrrrrrrrrrra!'
p=subprocess.Popen([exe],cwd=d,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SW_WINDOWED='1',SW_MIDI=d+'/dev/*',SW_KEYS=keys,SW_SHOTS=out+'/grid'),stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
time.sleep(len(keys)*.155+3)
def rd(i):
    b=b''
    while select.select([m[i][0]],[],[],.1)[0]:b+=os.read(m[i][0],99)
    return b
os.write(m[0][0],bytes([0x90,60,100]));time.sleep(.2);got=[i for i in range(14) if rd(i)==bytes([0x90,60,100])]
sv=open(d+'/switchboard.txt').read() if os.path.exists(d+'/switchboard.txt') else ''
p.terminate();o=p.communicate()[0].decode();k=got==[1,2] and 'ERROR' not in o and 'runtime' not in o;print('ok  ' if k else 'FAIL','one in, the two joined to it out, of fourteen',got,'' if k else o[-600:]);print(sv[-300:]);sys.exit(not k)
