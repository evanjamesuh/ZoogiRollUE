# Nov 24 (Claude): B363 - natural marble hit + floor tap sounds (import, editor build, film+audio test, hold, iOS)
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b363go.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '363 ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
hb('start - waiting for B362')
while not os.path.exists(r'C:\dev\ios\b362ios_status.txt') or 'DONE' not in open(r'C:\dev\ios\b362ios_status.txt').read(): time.sleep(20)
hb('sfx import start')
subprocess.run([py, r'C:\dev\ios\marble_sfx_import_run.py'])
hb('sfx import: ' + open(r'C:\dev\ios\marble_sfx_import_status.txt').read().replace('\n', ' | ')[-120:])
ok = False
for attempt in range(2):
    subprocess.run([py, r"C:\dev\ios\p5run.py", "b363_meadow"])
    if 'BUILD_RC=0' in open(r'C:\dev\ios\p5_status.txt').read(): ok = True; break
    hb('build failed, attempt %d' % (attempt + 1)); time.sleep(60)
if not ok:
    open(r'C:\dev\ios\b363ios_status.txt', 'w').write('EDITOR BUILD FAILED\n'); hb('BUILD FAILED'); raise SystemExit
subprocess.run([py, r"C:\dev\ios\p5run.py", "b363_frozen"])
hb('preview done -> held for review')
while not os.path.exists(r'C:\dev\ios\b363_go.txt'): time.sleep(20)
hb('go -> ios')
subprocess.run([py, r"C:\dev\ios\b363ios.py"])
hb('ios done')
