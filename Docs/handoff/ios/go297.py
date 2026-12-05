# Nov 15 (Claude): B297 - download the last 6 Buzzy clips, then the B297 build (gob297go.py). Chapter 9 film is rebuilt by Claude in the VM after the download.
import subprocess, os, time
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r'C:\dev\ios\dl_story.py'])
open(r'C:\dev\proofs\story_clips\dl_done297.txt', 'w').write('done')
# wait for the VM to drop the new film, then build
while not os.path.exists(r'C:\dev\proofs\story_clips\film_ready297.txt'): time.sleep(10)
subprocess.run([py, r'C:\dev\ios\gob297go.py'])
