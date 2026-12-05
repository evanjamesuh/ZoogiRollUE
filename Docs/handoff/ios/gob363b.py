# Nov 24 (Claude): B363 part 2 - natural SFX for everything (import, editor build, film+audio tests). Releases the waiting gob363go (b363_go.txt) only by hand.
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b363b.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '363b ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
hb('nat sfx import start')
subprocess.run([py, r'C:\dev\ios\nat_sfx_import_run.py'])
hb('nat sfx import: ' + open(r'C:\dev\ios\nat_sfx_import_status.txt').read().replace('\n', ' | ')[-120:])
subprocess.run([py, r"C:\dev\ios\p5run.py", "b363_meadow,b363_frozen,b363_tomb,b363_awaken"])
hb('tests done: ' + open(r'C:\dev\ios\p5_status.txt').read().replace('\n', ' | ')[-160:])
