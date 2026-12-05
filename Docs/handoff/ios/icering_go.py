# Nov 18 (Claude): Ice Ring Arena v1 - Blender 5 headless build + 6 renders (no Unreal)
import subprocess, time, glob, os
ST = r'C:\dev\ios\icering_status.txt'
def status(s): open(ST, 'a').write(time.strftime('%H:%M:%S ') + s + '\n')
try: os.close(os.open(r'C:\dev\ios\icering_go.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
open(ST, 'w').write('')
B = sorted(glob.glob(r'C:\Program Files\Blender Foundation\Blender*\blender.exe'))
status('BLENDER %r' % B)
A = r'C:\dev\art\ice_ring_v1'
r = subprocess.run([B[-1], '-b', '--factory-startup', '--python', A + r'\build_ice_ring.py', '--', A, 'all'], capture_output=True, text=True, timeout=5400)
open(r'C:\dev\ios\icering_blender_stdout.txt', 'w').write(r.stdout[-30000:] + '\n---\n' + r.stderr[-10000:])
status('BLENDER_RC=%d' % r.returncode)
os.replace(r'C:\dev\ios\icering_go.excl', r'C:\dev\ios\old\icering_go_%d.excl' % int(time.time()))
status('DONE')
