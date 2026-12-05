# Nov 17 (Claude): B338 - guard slot, reaction smash, glacier event, boss attacks, items, pickups, tether
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b338go.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '338 ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
hb('start - waiting for B337')
while not os.path.exists(r'C:\dev\ios\b337ios_status.txt') or 'DONE' not in open(r'C:\dev\ios\b337ios_status.txt').read(): time.sleep(20)
hb('B337 done -> go')
ok = False
for attempt in range(2):
    subprocess.run([py, r"C:\dev\ios\p5run.py", "b338_glacier,b338_raid,b338_react,b338_front"])
    if 'BUILD_RC=0' in open(r'C:\dev\ios\p5_status.txt').read(): ok = True; break
    hb('build failed, attempt %d' % (attempt + 1)); time.sleep(60)
if not ok:
    open(r'C:\dev\ios\b338ios_status.txt', 'w').write('EDITOR BUILD FAILED\n'); hb('BUILD FAILED'); raise SystemExit
hb('preview done -> ios')
subprocess.run([py, r"C:\dev\ios\b338ios.py"])
hb('ios done')
