# Nov 17 (Claude): B317 iOS compile stalled at 160/240 - look at the Mac (read only)
import subprocess
SSH = ['ssh', '-i', 'C:/dev/k_t.key', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=30', '-o', 'ServerAliveInterval=30', 'user294974@TX544.macincloud.com']
cmd = 'date; uptime; echo ===PS; ps aux | egrep "clang|UnrealBuildTool|dotnet|xcodebuild|build3" | grep -v egrep | cut -c1-220; echo ===DF; df -h ~ | tail -1; echo ===MEM; vm_stat | head -6; echo ===LOG; tail -c 1500 ~/zr/build317.log'
try:
    r = subprocess.run(SSH + [cmd], capture_output=True, timeout=150)
    t = r.stdout.decode(errors='replace') + r.stderr.decode(errors='replace')
except Exception as e:
    t = 'EXC %r' % e
open(r'C:\dev\ios\diag317.txt', 'w', encoding='utf-8', errors='replace').write(t)
