# Nov 26 (Claude): B380 - boulder + wood shield (editor build, boulder + wood tests, then iOS when they pass)
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b380go.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '380 ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b379_boulder,b380_golem,b380_hex,b380_map8"])
st = open(r'C:\dev\ios\p5_status.txt').read(); hb('tests: ' + st.replace('\n', ' | ')[-140:])
lb = open(r'C:\dev\ios\p5_b379_boulder.log', errors='ignore').read(); lw = open(r'C:\dev\ios\p5_b380_golem.log', errors='ignore').read(); lh = open(r'C:\dev\ios\p5_b380_hex.log', errors='ignore').read()
ok = 'BUILD_RC=0' in st and 'DRILL shield over: CLEARED' in lb and 'stone face mesh on the boulder' in lb and 'DRILL golem over: CLEARED' in lw and 'SKILL hex shield' in lh
if not ok: hb('checks FAILED - held'); raise SystemExit
hb('checks ok -> ios'); subprocess.run([py, r"C:\dev\ios\b380ios.py"]); hb('ios done')
