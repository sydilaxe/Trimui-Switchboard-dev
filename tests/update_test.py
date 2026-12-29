# SPDX-License-Identifier: GPL-3.0-or-later
"""The app gets its own update, through launch.sh as on the Brick, from a stand-in for GitHub on this computer. The same in Pneuma and Switchboard.
   python3 tests/update_test.py build/<app for this computer> [folder for pictures]"""
import os, re, shutil, stat, subprocess, sys, tempfile, time, urllib.request, zipfile
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); exe = os.path.abspath(sys.argv[1]); pics = os.path.abspath(sys.argv[2]) if len(sys.argv) > 2 else None
src = open(root + '/src/update_app.h').read(); D = lambda n: re.search(r'#define APP_%s "(.*)"' % n, src).group(1)
name, binary, version, E = D('NAME'), D('BINARY'), D('VERSION'), D('ENV'); asset = name + '-mustardos.muxapp'
sb = name == 'Switchboard'; settings = binary + '.txt'
work = tempfile.mkdtemp(prefix='update-'); fails = 0; servers = []
def ok(w, k, x=''):
    global fails; print('ok  ' if k else 'FAIL', w, '' if k else x); fails += not k
def put(p, t, x=False):
    os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(t.encode() if isinstance(t, str) else t); os.chmod(p, 0o755 if x else 0o644)
launch = re.sub(r'(?m)^APP=.*', 'APP=' + binary, open(root + '/vendor/templates/mustardos/launch.sh').read()).replace('/sys/devices/system/cpu', '/nonexistent').replace('echo performance >', 'true ||  echo >')
ca = open(root + '/vendor/cacert.pem').read()
# the release: a program that only says it ran, and files with the names of the player's
R = {binary: '#!/bin/sh\necho new >> started\n', 'launch.sh': launch + '# new\n', 'cacert.pem': ca, 'glyph/new/a.svg': 'new', settings: 'theirs', 'log.txt': 'theirs', 'no_keep_awake': 'theirs'}
keep = {settings: None, 'no_keep_awake': 'mine'}
if sb:
    R.update({'setups/Mine.txt': 'theirs', 'patches/K/Mine.syx': 'theirs', 'patches/K/Gone.syx': 'theirs', 'patches/K/New.syx': 'new', 'service/K/Mine.syx': 'theirs', 'profiles/Zz new.txt': 'new'})
    keep.update({'setups/Mine.txt': 'mine', 'patches/K/Mine.syx': 'mine', 'service/K/Mine.syx': 'mine', 'patches/_deleted/Gone.syx': 'mine'})
else: R['tunings.txt'] = 'theirs'; keep['tunings.txt'] = 'Mine: 0 1 2 3 4 5 6 7 8 9 10 11'
def package(d, damage=False, leave=None):
    os.makedirs(d); p = d + '/' + asset
    with zipfile.ZipFile(p, 'w', zipfile.ZIP_DEFLATED) as z:
        for f, t in R.items():
            if f != leave: z.writestr(name + '/' + f, t)
    if damage:
        i = zipfile.ZipFile(p).getinfo(name + '/cacert.pem'); b = bytearray(open(p, 'rb').read()); at = i.header_offset + 1000 + i.compress_size // 2; b[at:at + 8] = b'XXXXXXXX'; open(p, 'wb').write(b)
    return d
port = 20000 + os.getpid() % 20000
def serve(d, tag='v9.9.9', tls=()):
    global port; port += 1; servers.append(subprocess.Popen([sys.executable, root + '/vendor/brickio/tools/fake_github.py', d, '--port', str(port), '--tag', tag, '--asset', asset, *(['--tls', *tls] if tls else [])], stderr=subprocess.DEVNULL))
    import socket
    for _ in range(100):
        try: socket.create_connection(('127.0.0.1', port), 1).close(); break
        except OSError: time.sleep(.05)
    return '%s://127.0.0.1:%d/latest.json' % ('https' if tls else 'http', port)
def app(n):
    a = work + '/' + n; os.makedirs(a); shutil.copy(exe, a + '/' + binary); put(a + '/launch.sh', launch, True); put(a + '/cacert.pem', 'old\n' + ca)
    for f, t in keep.items():
        if t: put(a + '/' + f, t)
    return a
def files(a): return {os.path.relpath(p + '/' + f, a): open(p + '/' + f, 'rb').read() for p, _, l in os.walk(a) for f in l if not f.endswith('.ppm')}
def start(a, api, keys, **more):
    # (the log is launch.sh's: the app's own words)
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software', SYSINFO='0', **{E + '_WINDOWED': '1', E + '_KEYS': keys, E + '_UPDATE_API': api}); env.update(more)
    if sb: env['SW_SHOTS'] = a + '/shot'
    env.pop('SK_SCREEN_WAKE', None); return subprocess.Popen(['sh', a + '/launch.sh'], env=env, start_new_session=True)
def end(p):
    try: p.wait(1)
    except subprocess.TimeoutExpired: os.killpg(p.pid, 15); p.wait(8)
def log(a): return open(a + '/log.txt', errors='replace').read()
W = '.' * 22
good, bad, bare = package(work + '/good'), package(work + '/bad', damage=True), package(work + '/bare', leave=binary)
subprocess.run(['openssl', 'req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-keyout', work + '/k', '-out', work + '/c', '-days', '2', '-subj', '/CN=127.0.0.1', '-addext', 'subjectAltName=IP:127.0.0.1'], check=True, capture_output=True)
A = {n: app(n) for n in ('get', 'later', 'damaged', 'nobinary', 'current', 'untrusted', 'trusted', 'off')}; put(A['trusted'] + '/cacert.pem', open(work + '/c').read()); before = {n: files(a) for n, a in A.items()}
api = serve(good); P = {
    'get': start(A['get'], api, W + '!a!' + W + W + '!a'), 'later': start(A['later'], api, W + 'b' + W + '!a'),
    'damaged': start(A['damaged'], serve(bad), W + 'a' + W + W + '!'), 'nobinary': start(A['nobinary'], serve(bare), W + 'a' + W + W + '!'),
    'current': start(A['current'], serve(good, 'v' + version), W + '!a'), 'untrusted': start(A['untrusted'], serve(good, tls=(work + '/c', work + '/k')), W + '!a'),
    'trusted': start(A['trusted'], serve(good, tls=(work + '/c', work + '/k')), W + 'a' + W + W + 'a'),
    'off': start(A['off'], api, W + '!a', **{E + '_UPDATE': '0'})}
try:
    try: P['get'].wait(40)
    except subprocess.TimeoutExpired: ok('the new version is started', 0, log(A['get'])[-600:])
    a, now = A['get'], files(A['get'])
    ok('the new version is fetched, put in, and started once', now.get('started') == b'new\n', str(now.get('started')))
    ok('every file of it that is not the player\'s is in place', all(now.get(f) == R[f].encode() for f in (binary, 'launch.sh', 'cacert.pem', 'glyph/new/a.svg')))
    ok('the program and launch.sh can be run', all(os.stat(a + '/' + f).st_mode & stat.S_IXUSR for f in (binary, 'launch.sh')))
    ok('the player\'s files stay', all(now.get(f) == t.encode() if t else now.get(f, b'') != b'theirs' for f, t in keep.items()), str([f for f, t in keep.items() if t and now.get(f) != t.encode()]))
    ok('nothing half-written is left', not [f for f in now if f.endswith('.new')], str(list(now)))
    if sb: ok('new patches and profiles come in, a deleted patch stays away', 'patches/K/New.syx' in now and 'profiles/Zz new.txt' in now and 'patches/K/Gone.syx' not in now, str(list(now)))
    t0 = time.time()
    while time.time() - t0 < 12 and any(p.poll() is None for p in P.values()): time.sleep(.2)
    same = lambda n: all(files(A[n]).get(f) == t for f, t in before[n].items() if f != 'log.txt')
    for n in P: end(P[n])
    ok('"not now" leaves everything as it was', same('later') and 'state 3' in log(A['later']) and 'state 5' not in log(A['later']), log(A['later'])[-400:])
    ok('a damaged package changes nothing', same('damaged') and 'couldn\'t unpack' in log(A['damaged']), log(A['damaged'])[-400:])
    ok('a package without the program changes nothing', same('nobinary') and 'glyph/new/a.svg' not in files(A['nobinary']) and 'the zip has no' in log(A['nobinary']), log(A['nobinary'])[-400:])
    ok('the same version isn\'t offered', same('current') and 'state 2' in log(A['current']) and 'state 3' not in log(A['current']), log(A['current'])[-400:])
    ok('a server with a certificate nobody signed is refused', same('untrusted') and 'state 4' in log(A['untrusted']) and 'state 3' not in log(A['untrusted']), log(A['untrusted'])[-400:])
    ok('one with a certificate it knows is used', files(A['trusted']).get('started') == b'new\n', log(A['trusted'])[-400:])
    ok('switched off, it doesn\'t look', same('off') and 'update:' not in log(A['off']), log(A['off'])[-400:])
    if pics:
        os.makedirs(pics, exist_ok=True)
        for n in A:
            for f in os.listdir(A[n]):
                if f.endswith('.ppm'): shutil.copy(A[n] + '/' + f, pics + '/update-' + n + '-' + f)
finally:
    for p in P.values():
        if p.poll() is None: os.killpg(p.pid, 9)
    for s in servers: s.kill()
shutil.rmtree(work); print('failed: %d' % fails if fails else 'all passed'); sys.exit(fails > 0)
