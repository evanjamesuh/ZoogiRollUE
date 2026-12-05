# Nov 29 (Claude): B399 marble faces - import the 52 face textures (editor closed), editor build + tests
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b399t.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob399_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
UE = r'C:\Program Files\Epic Games\UE_5.6'; P = r'C:\dev\ZoogiRollUnreal-p5style'
while os.path.exists(r'C:\dev\unreal.lock') and 'build 398' in open(r'C:\dev\unreal.lock').read() and not 'DONE' in open(r'C:\dev\ios\b398ios_status.txt').read(): time.sleep(20)
hb('start')
subprocess.run('taskkill /IM UnrealEditor.exe /F', shell=True); time.sleep(5)
with open(r'C:\dev\ios\import_ballfaces_run.log', 'w') as lf:
    rc = subprocess.run('"%s\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe" "%s\\ZoogiRoll.uproject" -run=pythonscript -script="C:\\dev\\ios\\import_ballfaces.py" -unattended -nop4 -nosplash -NullRHI -stdout -FullStdOutLogOutput' % (UE, P), shell=True, stdout=lf, stderr=subprocess.STDOUT).returncode
hb('import rc %d' % rc)
subprocess.run([py, r"C:\dev\ios\p5run.py", "b399_expr,b399_match"])
hb('tests done')
