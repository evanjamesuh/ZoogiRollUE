# Nov 26 (Claude): B380 - golem slide fix check, then iOS
import subprocess, os, time, shutil
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '380g ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b380_golem,b379_boulder"])
st = open(r'C:\dev\ios\p5_status.txt').read(); hb('tests: ' + st.replace('\n', ' | ')[-140:])
lw = open(r'C:\dev\ios\p5_b380_golem.log', errors='ignore').read(); lb = open(r'C:\dev\ios\p5_b379_boulder.log', errors='ignore').read()
if not ('BUILD_RC=0' in st and 'DRILL golem over: CLEARED' in lw and 'stone face mesh on the boulder' in lb): hb('checks FAILED - held'); raise SystemExit
os.makedirs(r'C:\dev\ios\_to_delete', exist_ok=True)
if os.path.exists(r'C:\dev\ios\b380ios.lock'): shutil.move(r'C:\dev\ios\b380ios.lock', r'C:\dev\ios\_to_delete\b380ios.lock.' + time.strftime('%H%M%S'))
hb('checks ok -> ios'); subprocess.run([py, r"C:\dev\ios\b380ios.py"]); hb('ios done')
