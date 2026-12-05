# Nov 17 (Claude): B323 - story boss raids + skill tests
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b323go.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '323 ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
hb('start - waiting for B322')
while not os.path.exists(r'C:\dev\ios\b322ios_status.txt') or 'DONE' not in open(r'C:\dev\ios\b322ios_status.txt').read(): time.sleep(20)
hb('B322 done -> go')
ok = False
for attempt in range(2):
    subprocess.run([py, r"C:\dev\ios\p5run.py", "b323_raid,b323_static,b323_seal,b323_meteors"])
    if 'BUILD_RC=0' in open(r'C:\dev\ios\p5_status.txt').read(): ok = True; break
    hb('build failed, attempt %d' % (attempt + 1)); time.sleep(60)
if not ok:
    open(r'C:\dev\ios\b323ios_status.txt', 'w').write('EDITOR BUILD FAILED\n'); hb('BUILD FAILED'); raise SystemExit
hb('preview done -> ios')
subprocess.run([py, r"C:\dev\ios\b323ios.py"])
hb('ios done')
