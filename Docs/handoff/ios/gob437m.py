# Dec 4 b437 (Claude): bake Evan's 4 Tripo exports (assets_in\b437) -> assets_in\b437\lo\<name>.glb
import subprocess, glob, os, time
D = r'C:\dev\assets_in\b437'; O = os.path.join(D, 'lo'); os.makedirs(O, exist_ok=True)
H = os.path.join(D, 'job_hb.txt')
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + s + '\n')
hb('start')
bl = sorted(glob.glob(r'C:\Program Files\Blender Foundation\Blender*\blender.exe'))
for k, tris, tex in [('snake', 60000, 2048), ('courtyard', 160000, 4096), ('runeseal', 40000, 2048), ('wizard', 60000, 2048)]:
    with open(os.path.join(O, k + '_bake.log'), 'w') as lf:
        rc = subprocess.run([bl[-1], '-b', '--python', r'C:\dev\ios\blend_tripo_bake.py', '--', os.path.join(D, k + '.glb'), os.path.join(O, k + '.glb'), str(tris), str(tex)], stdout=lf, stderr=subprocess.STDOUT).returncode
    hb('bake %s rc %d' % (k, rc))
hb('ALLDONE')
