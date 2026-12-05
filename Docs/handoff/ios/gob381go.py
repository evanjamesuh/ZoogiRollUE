# Nov 26 (Claude): B381 - meteor strike + lava golem: editor build, tests, then iOS when they pass
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b381go.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '381 ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b380_golem,b381_meteor,b379_boulder"])
st = open(r'C:\dev\ios\p5_status.txt').read(); hb('tests: ' + st.replace('\n', ' | ')[-140:])
lg = open(r'C:\dev\ios\p5_b380_golem.log', errors='ignore').read(); lm = open(r'C:\dev\ios\p5_b381_meteor.log', errors='ignore').read(); lb = open(r'C:\dev\ios\p5_b379_boulder.log', errors='ignore').read()
ok = 'BUILD_RC=0' in st and 'DRILL golem over: CLEARED' in lg and 'fire meteor impact' in lm and 'DRILL shield over: CLEARED' in lb
if not ok: hb('checks FAILED - held'); raise SystemExit
hb('checks ok -> ios'); subprocess.run([py, r"C:\dev\ios\b381ios.py"]); hb('ios done')
