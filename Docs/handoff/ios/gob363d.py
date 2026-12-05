# Nov 24 (Claude): B363 final - rebuild (no synth layers, long-sound de-stack), one logged film+audio check, held for review (Claude writes b363_go.txt).
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b363d.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '363d ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b363_awaken,b363_frozen"])
st = open(r'C:\dev\ios\p5_status.txt').read()
hb('tests done: ' + st.replace('\n', ' | ')[-160:])
hb('held for review')
