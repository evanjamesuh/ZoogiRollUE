# Dec 4 b437 (Claude): rig the baked golden snake -> assets_in\b437\rig\snake_rig.glb (+ _rig.json)
import subprocess, glob, os, time
D = r'C:\dev\assets_in\b437'; O = os.path.join(D, 'rig'); os.makedirs(O, exist_ok=True)
H = os.path.join(D, 'job_hb.txt')
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + s + '\n')
bl = sorted(glob.glob(r'C:\Program Files\Blender Foundation\Blender*\blender.exe'))
with open(os.path.join(O, 'rig.log'), 'w') as lf:
    rc = subprocess.run([bl[-1], '-b', '--python', r'C:\dev\ios\blend_snake_rig.py', '--', os.path.join(D, 'lo', 'snake.glb'), os.path.join(O, 'snake_rig.glb')], stdout=lf, stderr=subprocess.STDOUT).returncode
hb('rig rc %d' % rc)
