# Nov 24 (Claude): B367 tests: P5 GUARD plate during rolls + camera after human launches.
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b367a.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '367a ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b366_guard,b367_camL,b367_camP"])
hb('tests done: ' + open(r'C:\dev\ios\p5_status.txt').read().replace('\n', ' | ')[-160:])
