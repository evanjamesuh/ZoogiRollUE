# Nov 26 (Claude): B381 - bake + import the lava creature (gate golem), then tests
import subprocess, os, time, glob, shutil
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '381l ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
UE = r'C:\Program Files\Epic Games\UE_5.6'
P = r'C:\dev\ZoogiRollUnreal-p5style'
while not os.path.exists(r'C:\dev\ios\b380ios_status.txt') or 'DONE' not in open(r'C:\dev\ios\b380ios_status.txt').read(): time.sleep(20)
bl = sorted(glob.glob(r'C:\Program Files\Blender Foundation\Blender*\blender.exe'))
src = sorted(glob.glob(r'C:\dev\assets_in\lavagolem\*.glb'), key=os.path.getmtime)
if not bl or not src: hb('no blender or no lava glb'); raise SystemExit
dst = r'C:\dev\assets_in\lavagolem_lo\lava_creature.glb'; os.makedirs(os.path.dirname(dst), exist_ok=True)
with open(r'C:\dev\ios\blend_lavagolem_run.log', 'w') as lf:
    rc = subprocess.run([bl[-1], '-b', '--python', r'C:\dev\ios\blend_stoneface_bake.py', '--', src[-1], dst], stdout=lf, stderr=subprocess.STDOUT).returncode
hb('blender rc %d, out %s' % (rc, os.path.getsize(dst) if os.path.exists(dst) else -1))
if not os.path.exists(dst): raise SystemExit
subprocess.run('taskkill /IM UnrealEditor.exe /F', shell=True); time.sleep(5)
with open(r'C:\dev\ios\import_lavagolem_run.log', 'w') as lf:
    rc = subprocess.run('"%s\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe" "%s\\ZoogiRoll.uproject" -run=pythonscript -script="C:\\dev\\ios\\import_lavagolem.py" -unattended -nop4 -nosplash -NullRHI -stdout -FullStdOutLogOutput' % (UE, P), shell=True, stdout=lf, stderr=subprocess.STDOUT).returncode
hb('import rc %d' % rc)
subprocess.run([py, r"C:\dev\ios\p5run.py", "b380_golem,b381_meteor"])
hb('shots: ' + open(r'C:\dev\ios\p5_status.txt').read().replace('\n', ' | ')[-160:])
