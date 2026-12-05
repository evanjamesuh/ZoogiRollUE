# Nov 22 (Claude): B349 coach test re-run (slow threshold 1.5 s, skill-miss test)
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b349t.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '349t ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
hb('start')
subprocess.run([py, r"C:\dev\ios\p5run.py", "b349_coach,b349_coach_b"])
hb('done ' + open(r'C:\dev\ios\p5_status.txt').read().strip().splitlines()[-1])
