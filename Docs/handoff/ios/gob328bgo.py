# Nov 20 (Claude): B328b - B328 + Wolf Pack power works (was ignored). Editor rebuild + preview, then iOS.
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b328bgo.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '328b ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
hb('start - waiting for gob328 to finish')
while '328 ios done' not in open(H).read(): time.sleep(15)
hb('gob328 done -> go')
ok = False
for attempt in range(2):
    subprocess.run([py, r"C:\dev\ios\p5run.py", "b328_bolt"])
    if 'BUILD_RC=0' in open(r'C:\dev\ios\p5_status.txt').read(): ok = True; break
    hb('build failed, attempt %d' % (attempt + 1)); time.sleep(60)
if not ok:
    open(r'C:\dev\ios\b328ios_status.txt', 'w').write('EDITOR BUILD FAILED\n'); hb('BUILD FAILED'); raise SystemExit
hb('preview done -> ios')
os.makedirs(r'C:\dev\ios\old', exist_ok=True)
for f in ('b328ios.lock', 'b328ios.started', 'b328ios_status.txt'):
    p = os.path.join(r'C:\dev\ios', f)
    if os.path.exists(p): os.replace(p, os.path.join(r'C:\dev\ios\old', f + '.%d' % int(time.time())))
subprocess.run([py, r"C:\dev\ios\b328ios.py"])
hb('ios done')
