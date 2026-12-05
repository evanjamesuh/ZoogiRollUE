# Nov 24 (Claude): B377 - REACTION lesson, guide taps, no ch1 earth events (editor build, film tests, hold, iOS)
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b377go.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '377 ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
hb('start - waiting for B376')
while not os.path.exists(r'C:\dev\ios\b376ios_status.txt') or 'DONE' not in open(r'C:\dev\ios\b376ios_status.txt').read(): time.sleep(20)
subprocess.run([py, r"C:\dev\ios\p5run.py", "b377_guide,b377_react"])
st = open(r'C:\dev\ios\p5_status.txt').read(); hb('tests: ' + st.replace('\n', ' | ')[-140:])
if 'BUILD_RC=0' not in st: open(r'C:\dev\ios\b377ios_status.txt', 'w').write('EDITOR BUILD FAILED\n'); raise SystemExit
hb('held for review')
while not os.path.exists(r'C:\dev\ios\b377_go.txt'): time.sleep(20)
hb('go -> ios'); subprocess.run([py, r"C:\dev\ios\b377ios.py"]); hb('ios done')
