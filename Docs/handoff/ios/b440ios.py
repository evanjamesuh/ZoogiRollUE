# Dec 5 (Claude): TestFlight build 440 - the Dune Wyrm (Grok v6) coils round the Arabian raid rim as a wall; knockouts only through the head-tail gap.
# Code + Content -> cook + stage.
# Same flow as b30ios.py, with the $HOME Mac path (ios31 fix), the $TMPDIR clean-up (ios31) and a poll that survives ssh timeouts (ios33).
# 1) seed p5style Saved\Cooked\IOS from the combined copy (same assets) so the cook can iterate
# 2) RunUAT BuildCookRun IOS Shipping -skipbuild -cook -iterate -stage -pak on the p5style project (new Data/Fonts go in the pak)
# 3) stream the stage to the Mac (~/zr/stage)  4) upload every p5style source file that differs from the combined copy into the
#    Mac mirror (list -> ios30_files.txt; restore those from combined before the next combined build)  5) build3.sh 30 + poll.
import os as _o, sys as _s
_L = r'C:\dev\ios\b440ios.lock'
try:
    _fd = _o.open(_L, _o.O_CREAT | _o.O_EXCL | _o.O_WRONLY); _o.close(_fd)
except FileExistsError:
    _s.exit(0)  # b436: a second launcher instance - only one iOS build

import subprocess, time, os, sys, tarfile, filecmp
# guard (Claude): a second launcher (double click) must not run this twice
import os as _os
_m = r'C:\dev\ios\b440ios.started'
if _os.path.exists(_m): raise SystemExit
open(_m, 'w').write('started')
ST = 'C:/dev/ios/b440ios_status.txt'
def status(s): open(ST, 'a').write(time.strftime('%H:%M:%S ') + s + '\n')
open(ST, 'w').write('')
status('RUNNER_UP')
subprocess.run('taskkill /F /IM UnrealEditor.exe', shell=True, capture_output=True); time.sleep(4)
open('C:/dev/unreal.lock', 'w').write('iOS cook + stage for build 440 (Claude, ZoogiRollUnreal-p5style)')
P5 = r'C:\dev\ZoogiRollUnreal-p5style'
CB = r'C:\dev\ZoogiRollUnreal-combined'
if not os.path.isdir(P5 + r'\Saved\Cooked\IOS'):
    rc = subprocess.run(r'robocopy "%s\Saved\Cooked\IOS" "%s\Saved\Cooked\IOS" /E /NFL /NDL /NJH /NJS /NP' % (CB, P5), shell=True).returncode
    status('SEED_COOKED_RC=%d' % rc)
if not os.path.exists(P5 + r'\Binaries\IOS\ZoogiRoll-IOS-Shipping.target'):  # staging wants the iOS receipt (the Mac builds the real binary)
    rc = subprocess.run(r'robocopy "%s\Binaries\IOS" "%s\Binaries\IOS" ZoogiRoll-IOS-Shipping ZoogiRoll-IOS-Shipping.target ZoogiRoll-IOS-Shipping.stub /NFL /NDL /NJH /NJS /NP' % (CB, P5), shell=True).returncode
    status('SEED_BIN_RC=%d' % rc)
uat = r'"C:\Program Files\Epic Games\UE_5.6\Engine\Build\BatchFiles\RunUAT.bat"'
args = r' BuildCookRun -project="%s\ZoogiRoll.uproject" -noP4 -platform=IOS -clientconfig=Shipping -distribution -skipbuild -cook -iterate -stage -pak -unattended -utf8output' % P5
status('COOK_START')
with open(r'C:\dev\ios\cook440.log', 'w') as lf:
    rc = subprocess.run(uat + args, shell=True, stdout=lf, stderr=subprocess.STDOUT).returncode
status('COOK_RC=%d' % rc)
open(P5 + r'\Saved\StagedBuilds\IOS\uecommandline.txt', 'w', newline='').write('-project="../../../ZoogiRoll/ZoogiRoll.uproject"')
try: os.remove('C:/dev/unreal.lock')
except Exception: pass
if rc != 0:
    status('DONE'); raise SystemExit
SSH = ['ssh', '-i', 'C:/dev/k_t.key', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=30', '-o', 'ServerAliveInterval=30', 'user294974@TX544.macincloud.com']
for _try in range(3):  # b436: the Mac sometimes drops the ssh stream mid-copy (B323, B333) - retry
    status('UPSTAGE_START')
    t0 = time.time()
    log = open(r'C:\dev\ios\upstage34b.log', 'w')
    p = subprocess.Popen(SSH + ['rm -rf ~/zr/stage_new && mkdir -p ~/zr/stage_new && tar -xf - -C ~/zr/stage_new && rm -rf ~/zr/stage && mv ~/zr/stage_new ~/zr/stage && du -sh ~/zr/stage'],
                         stdin=subprocess.PIPE, stdout=log, stderr=log)
    try:
        with tarfile.open(fileobj=p.stdin, mode='w|') as tf:
            tf.add(P5 + r'\Saved\StagedBuilds\IOS', arcname='.')
        p.stdin.close()
    except Exception as e:
        status('UPSTAGE_EXC %r' % e)
        try: p.kill()
        except Exception: pass
    urc = p.wait()
    log.write('\nrc=%d %.0fs\n' % (urc, time.time() - t0)); log.close()
    status('UPSTAGE_RC=%d %.0fs' % (urc, time.time() - t0))
    if urc == 0: break
    time.sleep(30)
if urc != 0:
    status('DONE'); raise SystemExit
MAC = '$HOME/UE5/Builds/EVAN/C/dev/ZoogiRollUnreal-combined'
r = subprocess.run(SSH + ['rm -rf "$HOME/~"; cd "$TMPDIR" && rm -rf DTAppAnalyzerExtractorOutput-*.zip XcodeDistPipeline.* *.xcdistributionlogs; df -h /System/Volumes/Data | tail -1'], capture_output=True, timeout=120)
status('CLEAN ' + r.stdout.decode(errors='replace').strip())
files = []
for root, dirs, fs in os.walk(P5 + r'\Source'):
    for f in fs:
        pp = os.path.join(root, f)
        rel = os.path.relpath(pp, P5)
        cp = os.path.join(CB, rel)
        if not os.path.exists(cp) or not filecmp.cmp(pp, cp, shallow=False): files.append(rel)
files.append('ZoogiRoll.uproject')
files += ['Config\\DefaultEngine.ini', 'Config\\IOS\\IOSEngine.ini']  # b436: the Mac builds Info.plist from its own Config (-remoteini)  # Nov 11: plugins live in the .uproject - the Mac needs it too (B240 failed without it)
out = []
for rel in files:
    d = os.path.dirname(rel).replace('\\', '/')
    data = open(os.path.join(P5, rel), 'rb').read()
    for attempt in range(4):
        try:
            r = subprocess.run(SSH + ['mkdir -p "%s/%s" && cat > "%s/%s" && wc -c < "%s/%s"' % (MAC, d, MAC, rel.replace('\\', '/'), MAC, rel.replace('\\', '/'))], input=data, capture_output=True, timeout=120)
            if r.returncode == 0 and r.stdout.decode(errors='replace').strip() == str(len(data)): break
        except Exception as e: pass
        time.sleep(3)
    out.append('%s rc=%d %s %s' % (rel, r.returncode, r.stdout.decode(errors='replace').strip(), r.stderr.decode(errors='replace')[:440]))
open(r'C:\dev\ios\ios440_files.txt', 'w').write('\n'.join(out))
status('SOURCES_UP %d' % len(files))
# b436: fin.sh on the Mac - put the dSYM in the xcarchive and upload symbols (only when its UUID matches the app binary;
# if the export fails with symbols, it retries once without them). Backup ~/zr/fin_pre440.sh.
try:
    r = subprocess.run(SSH + ['cat ~/zr/fin.sh'], capture_output=True, timeout=120); fin = r.stdout.decode()
    if fin.count('dSYM: symbols for Apple crash logs') > 1 and os.path.exists(r'C:\dev\ios\fin410.sh'):
        fin = open(r'C:\dev\ios\fin410.sh', newline='').read().replace('b410 dSYM', 'b440 dSYM')
        subprocess.run(SSH + ['cat > ~/zr/fin.sh; chmod +x ~/zr/fin.sh'], input=fin.encode(), capture_output=True, timeout=120); status('FIN_RESTORED clean b410 fin.sh')
    if 'dSYM: symbols for Apple crash logs' not in fin and 'cp -R "$APP" $ARCH/Products/Applications/\n' in fin and '<key>uploadSymbols</key><false/>' in fin and 'RC=${PIPESTATUS[0]}\n' in fin:
        xc = [l for l in fin.split('\n') if l.startswith('xcodebuild -exportArchive')][0]
        fin = fin.replace('cp -R "$APP" $ARCH/Products/Applications/\n', 'cp -R "$APP" $ARCH/Products/Applications/\n' + """# b440 dSYM: symbols for Apple crash logs
UPSYM=false
BIND=~/UE5/Builds/EVAN/C/dev/ZoogiRollUnreal-combined/Binaries/IOS
DS=$(ls -d $BIND/ZoogiRoll-IOS-Shipping.dSYM 2>/dev/null | head -1)
if [ -z "$DS" ] && [ -f $BIND/ZoogiRoll-IOS-Shipping.dSYM.zip ]; then mkdir -p dsz && (cd dsz && unzip -qo $BIND/ZoogiRoll-IOS-Shipping.dSYM.zip) && DS=$(ls -d $PWD/dsz/*.dSYM 2>/dev/null | head -1); fi
EXE=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$APP/Info.plist" 2>/dev/null || true)
if [ -n "$DS" ] && [ -n "$EXE" ]; then
  AU=$(dwarfdump --uuid "$APP/$EXE" 2>/dev/null | awk '{print $2}' | sort | tr '\\n' ' ' || true)
  DU=$(dwarfdump --uuid "$DS" 2>/dev/null | awk '{print $2}' | sort | tr '\\n' ' ' || true)
  echo "DSYM $DS app=[$AU] dsym=[$DU]"
  if [ -n "$AU" ] && [ "$AU" = "$DU" ]; then mkdir -p $ARCH/dSYMs && cp -R "$DS" $ARCH/dSYMs/ && UPSYM=true; fi
else echo "DSYM none (DS=$DS EXE=$EXE)"; fi
echo "UPSYM=$UPSYM"
""", 1)
        fin = fin.replace('<key>uploadSymbols</key><false/>', '<key>uploadSymbols</key><$UPSYM/>', 1)
        fin = fin.replace('RC=${PIPESTATUS[0]}\n', 'RC=${PIPESTATUS[0]}\n' + 'if [ "$RC" != "0" ] && [ "$UPSYM" = "true" ]; then echo RETRY_NO_SYMBOLS; sed -i \'\' "s#<key>uploadSymbols</key><true/>#<key>uploadSymbols</key><false/>#" ~/zr/export2.plist; rm -rf $ARCH/dSYMs ~/zr/export2\n' + xc + '\nRC=${PIPESTATUS[0]}; fi\n', 1)
        r2 = subprocess.run(SSH + ['cp ~/zr/fin.sh ~/zr/fin_pre440.sh; cat > ~/zr/fin.sh; chmod +x ~/zr/fin.sh; echo FIN_OK'], input=fin.encode(), capture_output=True, timeout=120)
        open(r'C:\dev\ios\fin440.sh', 'w', newline='\n').write(fin)
        status('FIN_PATCH ' + r2.stdout.decode(errors='replace').strip())
    else: status('FIN_PATCH skipped (already or anchors missing)')
except Exception as e: status('FIN_PATCH_EXC %r' % e)
b3 = open(r'C:\dev\ios\build3.sh', 'rb').read().replace(b'\r\n', b'\n')
r = subprocess.run(SSH + ['cat > ~/zr/build3.sh; chmod +x ~/zr/build3.sh; nohup ~/zr/build3.sh 440 > ~/zr/build440.log 2>&1 < /dev/null & echo started'], input=b3, capture_output=True, timeout=120)
status('IOS440 ' + r.stdout.decode(errors='replace').strip() + r.stderr.decode(errors='replace').strip())
for k in range(40):
    time.sleep(64)
    try: r = subprocess.run(SSH + ['tail -c 4360 ~/zr/build440.log; echo; echo ===ERR; grep -n "error:\|UBT_RC" ~/zr/build440.log | head -40; ls -la $HOME/UE5/Builds/EVAN/C/dev/ZoogiRollUnreal-combined/Binaries/IOS/ZoogiRoll-IOS-Shipping'], capture_output=True, timeout=120)
    except Exception as e: status('POLL_EXC %r' % e); continue
    t = r.stdout.decode(errors='replace') + r.stderr.decode(errors='replace')
    open(r'C:\dev\ios\tail440.txt', 'w', encoding='utf-8', errors='replace').write(t)
    if 'EXPORT_UPLOAD_RC' in t or 'BUILD FAILED' in t or ('UBT_RC=' in t and 'UBT_RC=0' not in t):
        status('IOS440_FINISHED'); break
try:
    UE = r'C:\Program Files\Epic Games\UE_5.6'
    0 and subprocess.Popen([UE + r'\Engine\Binaries\Win64\UnrealEditor.exe', CB + r'\ZoogiRoll.uproject'], creationflags=0x00000008 | 0x00000200, close_fds=True)
    status('EDITOR_REOPENED')
except Exception as e: status('EDITOR_REOPEN_FAIL %r' % e)
try:
    r = subprocess.run(SSH + ['grep -h "DSYM\\|UPSYM\\|RETRY_NO" ~/zr/build440.log; echo LS; ls ~/UE5/Builds/EVAN/C/dev/ZoogiRollUnreal-combined/Binaries/IOS/; echo FIND; find ~/UE5/Builds/EVAN ~/zr -maxdepth 7 -iname "*dSYM*" 2>/dev/null | head; grep -n -i "dsym" ~/zr/build440.log | head -5'], capture_output=True, timeout=120); status('SYMBOLS ' + r.stdout.decode(errors='replace').replace(chr(10), ' | ')[:1500])
except Exception as e: status('SYMBOLS_EXC %r' % e)
status('DONE')
