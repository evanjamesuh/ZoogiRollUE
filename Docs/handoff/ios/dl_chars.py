# Nov 28 (Claude): fetch Buzzy results listed in C:\dev\proofs\chars395\dl.txt (name url per line)
import urllib.request, os
import sys
D = sys.argv[1] if len(sys.argv) > 1 else r'C:\dev\proofs\chars395'
out = []
for ln in open(os.path.join(D, 'dl.txt')).read().split('\n'):
    if not ln.strip(): continue
    n, u = ln.split()
    try:
        r = urllib.request.Request(u, headers={'User-Agent': 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 Chrome/131 Safari/537.36', 'Accept': '*/*'})
        open(os.path.join(D, n), 'wb').write(urllib.request.urlopen(r, timeout=120).read()); out.append(n + ' ok')
    except Exception as e: out.append(n + ' ERR ' + str(e))
open(os.path.join(D, 'dl_result.txt'), 'w').write('\n'.join(out))
