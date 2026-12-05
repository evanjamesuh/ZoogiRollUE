# Nov 15 (Claude): B308 = wait for B307, re-import the realistic SFX (new anime-matched roll / hit sounds), then the B308 build.
import subprocess, os, time
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '308 ' + s + '\n')
hb('go308: waiting for B307')
while not os.path.exists(r'C:\dev\ios\b307ios_status.txt') or 'DONE' not in open(r'C:\dev\ios\b307ios_status.txt').read(): time.sleep(20)
hb('sfx import start')
subprocess.run([py, r'C:\dev\ios\real_sfx_import_run.py'])
hb('sfx import done: ' + open(r'C:\dev\ios\real_sfx_import_status.txt').read().replace('\n', ' | ')[-120:])
subprocess.run([py, r'C:\dev\ios\gob308go.py'])
