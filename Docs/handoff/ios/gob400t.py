# Nov 29 (Claude): B400 face-offs - editor build + test
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b400t.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob400_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
UE = r'C:\Program Files\Epic Games\UE_5.6'; P = r'C:\dev\ZoogiRollUnreal-p5style'
while os.path.exists(r'C:\dev\unreal.lock') and 'build 399' in open(r'C:\dev\unreal.lock').read() and not 'DONE' in open(r'C:\dev\ios\b399ios_status.txt').read(): time.sleep(20)
hb('start')
subprocess.run('taskkill /IM UnrealEditor.exe /F', shell=True); time.sleep(5)
subprocess.run([py, r"C:\dev\ios\p5run.py", "b400_ch9,b400_ch9one"])
hb('tests done')
