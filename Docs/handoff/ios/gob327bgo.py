# Nov 20 (Claude): B327b - B327 + per-Zoogi superpowers kept (no Wolf Pack for all), old charge button off. Editor rebuild + preview, then iOS.
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b327bgo.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '327b ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
hb('start - waiting for gob327 to finish')
while '327 ios done' not in open(H).read(): time.sleep(15)
hb('gob327 done -> go')
ok = False
for attempt in range(2):
    subprocess.run([py, r"C:\dev\ios\p5run.py", "b327_power"])
    if 'BUILD_RC=0' in open(r'C:\dev\ios\p5_status.txt').read(): ok = True; break
    hb('build failed, attempt %d' % (attempt + 1)); time.sleep(60)
if not ok:
    open(r'C:\dev\ios\b327ios_status.txt', 'w').write('EDITOR BUILD FAILED\n'); hb('BUILD FAILED'); raise SystemExit
hb('preview done -> ios')
os.makedirs(r'C:\dev\ios\old', exist_ok=True)
for f in ('b327ios.lock', 'b327ios.started', 'b327ios_status.txt'):
    p = os.path.join(r'C:\dev\ios', f)
    if os.path.exists(p): os.replace(p, os.path.join(r'C:\dev\ios\old', f + '.%d' % int(time.time())))
subprocess.run([py, r"C:\dev\ios\b327ios.py"])
hb('ios done')
