"""The PORTS page: a profile chosen there changes what goes out."""
import os,pty,tty,time,subprocess,sys,shutil,select
exe=os.path.abspath(sys.argv[1]);d='/tmp/swrun2';shutil.rmtree(d,1);os.makedirs(d+'/dev');shutil.copytree('profiles',d+'/profiles');m=[]
for n in('a','b'):
    a,b=pty.openpty();tty.setraw(a);tty.setraw(b);os.symlink(os.ttyname(b),f'{d}/dev/{n}');m+=[a,b]
import glob;np=len(glob.glob('profiles/*.txt'))
open(d+'/switchboard.txt','w').write('switchboard\t1\nport\tMIDI\t0\t-\nport\tMIDI #2\t0\tK3m\nroute\tMIDI\tMIDI #2\t1 63 65535 -1 0 0 127 128 74 0 0 127\n')
os.makedirs(d+'/patches/K3m');open(d+'/patches/K3m/Knobs.snp','wb').write(bytes([0xb0,1,9,0xb0,7,100]))
p=subprocess.Popen([exe],cwd=d,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SW_WINDOWED='1',SW_MIDI=d+'/dev/*',SW_KEYS='RRR!LLraR',SW_SHOTS=d+'/p'),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
time.sleep(3.2);b=b''
while select.select([m[2]],[],[],.1)[0]:b+=os.read(m[2],999)
k=b==bytes([0xb0,1,9,0xb0,7,100]);print('ok  ' if k else 'FAIL','knob positions sent',b.hex())
os.write(m[0],bytes([0xd0,63]));time.sleep(.2);g=os.read(m[2],99);j=g==bytes.fromhex('f04000100001'+'0a0301f7');print('ok  ' if j else 'FAIL','breath reaches the K3m as its own SysEx',g.hex());p.terminate();sys.exit(not(k and j))
