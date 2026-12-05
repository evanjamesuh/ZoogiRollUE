# Nov 24 (Claude): B363 release - editor compile check of the last critter-throttle edit, then release the iOS step (b363_go.txt).
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b363e.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '363e ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "none"])
st = open(r'C:\dev\ios\p5_status.txt').read()
hb('compile: ' + st.replace('\n', ' | ')[-120:])
if 'BUILD_RC=0' in st:
    open(r'C:\dev\ios\b363_go.txt', 'w').write('go'); hb('released iOS')
    time.sleep(90)
    if not os.path.exists(r'C:\dev\ios\b363ios.started'):
        hb('no waiting launcher - running iOS directly'); subprocess.run([py, r"C:\dev\ios\b363ios.py"]); hb('ios done')
