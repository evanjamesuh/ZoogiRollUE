# Nov 29 (Claude): PUT files to presigned URLs listed in C:\dev\ios\up_list.txt (local_path<TAB>url per line); result -> up_list_result.txt
import urllib.request, os
out = []
for ln in open(r'C:\dev\ios\up_list.txt').read().split('\n'):
    if not ln.strip(): continue
    p, u = ln.split('\t')
    data = open(p, 'rb').read()
    r = urllib.request.Request(u, data=data, method='PUT', headers={'If-None-Match': '*', 'Content-Type': ('image/jpeg' if p.lower().endswith('.jpg') else 'image/png'), 'Content-Length': str(len(data))})
    try:
        with urllib.request.urlopen(r, timeout=120) as resp: out.append('%s %d' % (p, resp.status))
    except Exception as e: out.append('%s ERR %s' % (p, e))
open(r'C:\dev\ios\up_list_result.txt', 'w').write('\n'.join(out))
