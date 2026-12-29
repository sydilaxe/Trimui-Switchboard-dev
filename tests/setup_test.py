"""Setups: save, change, load back, and what was there before kept. python3 tests/setup_test.py BINARY OUTDIR"""
import os,time,subprocess,sys,shutil
exe=os.path.abspath(sys.argv[1]);out=os.path.abspath(sys.argv[2]);d='/tmp/swrun5';shutil.rmtree(d,1);os.makedirs(d+'/dev');os.makedirs(out,exist_ok=True);shutil.copytree('profiles',d+'/profiles')
was='switchboard\t1\nport\tA\t1\tHapax\nport\tB\t4\tK3m\nroute\tA\tB\t1 63 65535 2 12 0 127 -1 -1 0 0 127\nsong\tOne\tA\t0 3 1 1\n';open(d+'/switchboard.txt','w').write(was)
os.makedirs(d+'/setups');open(d+'/setups/Bad.txt','w').write('nothing\n')
keys='LLx'+'a'+'x'+'RR'+'da'+'LL!'+'aa!'+'RR!'+'LL'+'daa'+'!'+'.'*25     # keep as A; add a route B to A; load A; then load Bad
p=subprocess.Popen([exe],cwd=d,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SW_WINDOWED='1',SW_MIDI=d+'/dev/*',SW_KEYS=keys,SW_SHOTS=out+'/setup'),stdout=subprocess.PIPE,stderr=subprocess.STDOUT);time.sleep(len(keys)*.155+3);p.terminate();o=p.communicate()[0].decode();f=0
def ok(w,k,x=''):
    global f;print('ok  ' if k else 'FAIL',w,'' if k else x);f+=not k
rd=lambda n:open(d+'/'+n).read() if os.path.exists(d+'/'+n) else '(none)'
ok('a setup holds all of it',rd('setups/A.txt')==was,rd('setups/A.txt'));ok('loading brings it back',rd('switchboard.txt')==was,rd('switchboard.txt'))
ok('what was there before is kept',rd('setups/Before loading.txt').count('route\t')==2,rd('setups/Before loading.txt'));ok('no trouble',not any(x in o for x in('ERROR','runtime')),o[-500:]);sys.exit(f)
