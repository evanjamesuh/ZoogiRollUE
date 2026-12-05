# Nov 15 (Claude): B290 iOS retry - the Mac compile hung at [228/239] for 40+ min (no UBT_RC). Kill the stuck Mac build, clear the
# b290ios guards (renamed aside, not deleted) and run b290ios.py again (cook iterates, so it is quick up to the Mac build).
import subprocess, os, time
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '290retry ' + s + '\n')
SSH = ['ssh', '-i', 'C:/dev/k_t.key', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=30', 'user294974@TX544.macincloud.com']
try:
    r = subprocess.run(SSH + ['pkill -f build3.sh; pkill -f UnrealBuildTool; pkill -f "dotnet.*UnrealBuildTool"; pkill -x clang++; pkill -x clang; sleep 3; ps aux | grep -c [U]nrealBuildTool; tail -c 300 ~/zr/build290.log'], capture_output=True, timeout=90)
    hb('mac kill: ' + r.stdout.decode(errors='replace').replace('\n', ' | ')[-300:])
except Exception as e: hb('mac kill exc %r' % e)
stamp = time.strftime('%H%M%S')
for f in ('b290ios.lock', 'b290ios.started'):
    p = os.path.join(r'C:\dev\ios', f)
    if os.path.exists(p): os.rename(p, p + '.hung' + stamp)
hb('guards moved -> rerun b290ios')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r'C:\dev\ios\b290ios.py'])
hb('rerun done')
