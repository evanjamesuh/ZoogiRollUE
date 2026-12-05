# Nov 28 (Claude): fetch the b362 ZoogiCritters.cpp/.h back from the Mac build copy (Claude overwrote them on Windows by mistake)
import subprocess
SSH = ['ssh', '-i', 'C:/dev/k_t.key', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=30', 'user294974@TX544.macincloud.com']
MAC = '$HOME/UE5/Builds/EVAN/C/dev/ZoogiRollUnreal-combined/Source/ZoogiRoll'
for rel, out in [('Private/ZoogiCritters.cpp', r'C:\dev\ios\b390\mac_ZoogiCritters.cpp'), ('Public/ZoogiCritters.h', r'C:\dev\ios\b390\mac_ZoogiCritters.h')]:
    r = subprocess.run(SSH + ['cat "%s/%s"' % (MAC, rel)], capture_output=True, timeout=120)
    open(out, 'wb').write(r.stdout)
    open(r'C:\dev\ios\b390\fetch_log.txt', 'a').write('%s rc=%d %d bytes %s\n' % (rel, r.returncode, len(r.stdout), r.stderr.decode(errors='replace')[:200]))
