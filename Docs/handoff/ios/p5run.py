# Oct 30 (Claude): P5-style branch (C:\dev\ZoogiRollUnreal-p5style, feat/p5-style): Win64 editor build + menu capture runs.
# argv: [runs (comma list or '' = all, 'none')] ; status -> C:/dev/ios/p5_status.txt, frames -> C:/dev/proofs/p5_style/<run>/
import subprocess, time, os, sys
if len(sys.argv) > 1 and sys.argv[1] == 'b202_turret,front_land':  # b202: two launcher instances - one test run, after the import
    if not os.path.exists(r'C:\dev\ios\b202_import_done'): sys.exit(0)
    try: os.close(os.open(r'C:\dev\ios\b202_tests.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
    except FileExistsError: sys.exit(0)
ST = 'C:/dev/ios/p5_status.txt'
def status(s): open(ST, 'a').write(time.strftime('%H:%M:%S ') + s + '\n')
open(ST, 'w').write('')
def editor_running():
    return 'UnrealEditor.exe' in subprocess.run('tasklist /FI "IMAGENAME eq UnrealEditor.exe"', shell=True, capture_output=True, text=True).stdout
ONLY = sys.argv[1] if len(sys.argv) > 1 else ''
status('RUNNER_UP')
subprocess.run('taskkill /F /IM UnrealEditor.exe', shell=True, capture_output=True); subprocess.run('taskkill /F /IM CrashReportClientEditor.exe', shell=True, capture_output=True); time.sleep(3)
t0 = time.time()
while editor_running() and time.time() - t0 < 300: time.sleep(5)
open('C:/dev/unreal.lock', 'w').write('Win64 editor build + P5-style menu captures (Claude, ZoogiRollUnreal-p5style)')
UE = r'C:\Program Files\Epic Games\UE_5.6'
P = r'C:\dev\ZoogiRollUnreal-p5style\ZoogiRoll.uproject'
status('BUILD_START')
with open('C:/dev/ios/p5_build.log', 'w') as lf:
    rc = subprocess.run('"%s\\Engine\\Build\\BatchFiles\\Build.bat" ZoogiRollEditor Win64 Development -Project="%s" -WaitMutex -NoHotReload -NoUBA -MaxParallelActions=4' % (UE, P), shell=True, stdout=lf, stderr=subprocess.STDOUT).returncode
status('BUILD_RC=%d' % rc)
if rc == 0 and ONLY != 'none':
    shots = r'C:\dev\proofs\p5_style'
    runs = (('menu_land', 1600, 900, 40, '-ZoogiP5MenuTest'),
            ('menu_port', 720, 1280, 32, '-ZoogiP5MenuTest'),
            ('match_frozen', 1600, 900, 70, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiFunTest -ZoogiArcTest -ZoogiHudPeekTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2'),
            ('crit_land', 1600, 900, 65, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiP5CritTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2'),
            ('crit_shatter', 1600, 900, 65, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CritTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2'),
            ('crit_port', 720, 1280, 65, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiP5CritTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2'),
            ('results_land', 1600, 900, 75, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiP5ResultsTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=3'),
            ('results_port', 720, 1280, 75, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiP5ResultsTest -ZoogiP5ResultsLose -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=3'),
            ('outer_frozen', 1600, 900, 85, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiOuterTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=3'),
            ('clash_ult', 1600, 900, 85, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiFunTest -ZoogiClashTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=2'),
            ('story_land', 1600, 900, 150, '-ZoogiStoryTest -ZoogiNoScreenShatter'),
            ('story_port', 720, 1280, 150, '-ZoogiStoryTest -ZoogiStoryLose -ZoogiNoScreenShatter'),
            ('story_film', 1600, 900, 75, '-ZoogiStoryTest -ZoogiStoryFilm -ZoogiNoScreenShatter'),
            ('stall_volc1', 1600, 900, 300, '-ZoogiStoryTest -ZoogiStoryMission=m2_boss -ZoogiStoryNoFinish -ZoogiNoScreenShatter'),
            ('stall_volc2', 1600, 900, 300, '-ZoogiStoryTest -ZoogiStoryMission=m2_rival -ZoogiStoryNoFinish -ZoogiNoScreenShatter'),
            ('map_select', 1600, 900, 30, '-ZoogiP5MenuTest -ZoogiMapSelectTest'),
            ('map_select_port', 720, 1280, 30, '-ZoogiP5MenuTest -ZoogiMapSelectTest'),
            ('wolf_test', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiWolfTest -ZoogiBloodMoon -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter'),
            ('b87_check', 1600, 900, 170, '-ZoogiAuto -ZoogiHumanTest -ZoogiWolfBankTest -ZoogiSPOrbTest -ZoogiArena=3 -ZoogiPlayers=2 -ZoogiRounds=4 -ZoogiNoScreenShatter'),
            ('b88_check', 1600, 900, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiWolfBankTest -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),
            ('pk_frost_spikes', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiSkillOnly=frost_spikes -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b176a
            ('pk_glacier_lance', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiSkillOnly=glacier_lance -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b176a
            ('pk_ice_shards', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiSkillOnly=ice_shards -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b176a
            ('pk_stone_pillar', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiSkillOnly=stone_pillar -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b176a
            ('pk_earthquake', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiSkillOnly=earthquake -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b176a
            ('pk_rock_rampart', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiSkillOnly=rock_rampart -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b176a
            ('pk_crescent_slash', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiSkillOnly=crescent_slash -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b176a
            ('pk_cross_slash', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiSkillOnly=cross_slash -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b176a
            ('pk_ground_slash', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiSkillOnly=ground_slash -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b176a
            ('pkf_frost_spikes', 1280, 720, 45, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiFilm -ZoogiSkillOnly=frost_spikes -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b177 film
            ('pkf_glacier_lance', 1280, 720, 45, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiFilm -ZoogiSkillOnly=glacier_lance -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b177 film
            ('pkf_ice_shards', 1280, 720, 45, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiFilm -ZoogiSkillOnly=ice_shards -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b177 film
            ('pkf_stone_pillar', 1280, 720, 45, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiFilm -ZoogiSkillOnly=stone_pillar -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b177 film
            ('pkf_earthquake', 1280, 720, 45, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiFilm -ZoogiSkillOnly=earthquake -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b177 film
            ('pkf_rock_rampart', 1280, 720, 45, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiFilm -ZoogiSkillOnly=rock_rampart -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b177 film
            ('pkf_crescent_slash', 1280, 720, 45, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiFilm -ZoogiSkillOnly=crescent_slash -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b177 film
            ('pkf_cross_slash', 1280, 720, 45, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiFilm -ZoogiSkillOnly=cross_slash -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b177 film
            ('pkf_ground_slash', 1280, 720, 45, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiFilm -ZoogiSkillOnly=ground_slash -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b177 film
            ('pk_wood_shield', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=wood_shield -ZoogiArena=4 -ZoogiPlayers=3 -ZoogiNoScreenShatter'),  # b177k locked shield
            ('meadow_v3', 1600, 900, 75, '-ZoogiAuto -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=1 -ZoogiNoScreenShatter'),  # b178d
            ('underrealm', 1600, 900, 120, '-ZoogiAuto -ZoogiUnderrealm -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),  # b178e
            ('golem_attack', 1600, 900, 90, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiBossAttackTest -ZoogiArena=2 -ZoogiPlayers=2 -ZoogiRounds=2'),  # b177g hammer
            ('dragon_peek', 1600, 900, 100, '-ZoogiAuto -ZoogiBossAlways -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b177 Dracoria
            ('dragon_breath', 1600, 900, 90, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiBossAttackTest -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=1'),  # b177 ICE BREATH
            ('skills_meteor', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiSkillOnly=meteor_rain -ZoogiArena=4 -ZoogiNoScreenShatter'),
            ('duel_soak', 1600, 900, 240, '-ZoogiAuto -ZoogiClashTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=4 -ZoogiNoScreenShatter'),
            ('wolf_front', 1600, 900, 60, '-ZoogiFrontTest -ZoogiNoScreenShatter'),
    ('crash_test', 1600, 900, 85, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiFunTest -ZoogiClashTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=2'),
    ('hang_test', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiHangTest -ZoogiReactShots -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoScreenShatter'),
    ('hang_port', 720, 1280, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiHangTest -ZoogiReactShots -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoScreenShatter'),
    ('volc_vfx', 1600, 900, 95, '-ZoogiAuto -ZoogiHumanTest -ZoogiWolfTest -ZoogiStyTest -ZoogiReactShots -ZoogiNoBloodMoon -ZoogiArena=2 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter'),
    ('wolf_look', 1600, 900, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiWolfTest -ZoogiWolfLook -ZoogiNoBloodMoon -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter'),
            ('anc_shots', 1600, 900, 140, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),
            ('anc_test', 1600, 900, 190, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiAncientTest'),
            ('anc_match', 1600, 900, 150, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiRounds=2'),
            ('anc_royale', 1600, 900, 170, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiRoyaleBotHuman -ZoogiRoyaleFrames -ZoogiRoyaleFrameHz=1 -ZoogiRelicTest -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter'),
            ('weapons_royale', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiRoyaleBotHuman -ZoogiRoyaleFrames -ZoogiRoyaleFrameHz=1 -ZoogiWeaponCycle -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter'),  # b120 weapons
            ('royale_pause', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiRoyaleBotHuman -ZoogiRoyalePauseTest -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter'),
            ('classic_clean', 720, 1280, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiFunTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter'),
            ('skills_land', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiArena=4 -ZoogiNoScreenShatter'),
            ('precision_test', 1600, 900, 90, '-ZoogiAuto -ZoogiForceCard=precision -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoScreenShatter'),
            ('frozen_open', 1600, 900, 70, '-ZoogiAuto -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter'),
            ('skill_lab', 1600, 900, 560, '-ZoogiAuto -ZoogiSoloTrain -ZoogiSkillLabTest -ZoogiArena=4 -ZoogiNoScreenShatter'),
            ('wc_test', 1600, 900, 45, '-ZoogiAuto -ZoogiSoloTrain -ZoogiSkillLabTest -ZoogiWcYawTest -ZoogiArena=4 -ZoogiNoScreenShatter'),
            ('train_bots', 1600, 900, 40, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiTrainBotsTest -ZoogiArena=4 -ZoogiNoScreenShatter'),
            ('showtime_test', 1600, 900, 150, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiShowtimeTest -ZoogiAwakenBall=Hotstreak -ZoogiArena=4 -ZoogiPlayers=2 -ZoogiRounds=3'),
            ('bolt_air', 1600, 900, 60, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiSkyDiveTest -ZoogiBoltAirTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2'),
            ('trick_test', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiTrickShot -ZoogiNoCosmosBoss -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter'),
            ('trick_ancient', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiTrickShot -ZoogiAncientClassic -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter'),
            ('dragon_poster', 1600, 900, 70, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiDragonPoster -ZoogiNoHUD -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=2'),  # b179 frontal map art
            ('earth_meadow', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiEarthEventsTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b180 earth events
            ('tr_blastopts', 1280, 720, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoGuide -ZoogiFilm -ZoogiFilmNoUI -ZoogiDemoReel -ZoogiDemoBlasts -ZoogiFilmMaxClips=10 -ZoogiNoLoadScreen -ZoogiNoEarthEvents -ZoogiNoTutorial -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b215 rock-impact blast options 1-8 (demo rig, fixed camera)
            ('tr_rockblast', 1280, 720, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiEarthSlamTest -ZoogiRockBlastTour -ZoogiFilm -ZoogiFilmNoUI -ZoogiFilmRock=2.6 -ZoogiFilmMaxClips=10 -ZoogiNoLoadScreen -ZoogiNoTutorial -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b215 rock-impact blast options 1-8
            ('tr_rockframes', 1280, 720, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiEarthSlamTest -ZoogiImpactFrameTour -ZoogiFilm -ZoogiFilmNoUI -ZoogiFilmRock=2.6 -ZoogiFilmMaxClips=10 -ZoogiNoLoadScreen -ZoogiNoTutorial -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b215 rock impact-frame options 1-10
            ('tr_raid_meadow', 1280, 720, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiBossAttackTest -ZoogiFilm -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilmNoUI -ZoogiFilmRoll=7 -ZoogiFilmBoss=7 -ZoogiFilmMaxClips=6 -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=4'),  # b214 trailer footage (film + audio)
            ('tr_raid_volc', 1280, 720, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiBossAttackTest -ZoogiFilm -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilmNoUI -ZoogiFilmRoll=7 -ZoogiFilmBoss=7 -ZoogiFilmMaxClips=6 -ZoogiArena=2 -ZoogiPlayers=3 -ZoogiRounds=4'),  # b214 trailer footage (film + audio)
            ('tr_raid_frozen', 1280, 720, 160, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiBossAttackTest -ZoogiFilm -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilmNoUI -ZoogiFilmAt=0.5 -ZoogiFilmLen=12 -ZoogiFilmName=intro -ZoogiFilmRoll=7 -ZoogiFilmBoss=7 -ZoogiFilmMaxClips=6 -ZoogiArena=1 -ZoogiPlayers=3 -ZoogiRounds=4'),  # b214 trailer footage (film + audio)
            ('tr_raid_dark', 1280, 720, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiBossAttackTest -ZoogiDarkRealm -ZoogiFilm -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilmNoUI -ZoogiFilmRoll=7 -ZoogiFilmBoss=7 -ZoogiFilmMaxClips=6 -ZoogiArena=3 -ZoogiPlayers=3 -ZoogiRounds=4'),  # b214 trailer footage (film + audio)
            ('tr_ballers', 1280, 720, 75, '-ZoogiFrontTest -ZoogiBallerTour -ZoogiFilm -ZoogiFilmNoUI -ZoogiFilmAt=3 -ZoogiFilmLen=45 -ZoogiFilmName=ballers -ZoogiNoScreenShatter'),  # b214 trailer footage (film + audio)
            ('tr_aw_blue', 1280, 720, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiShowtimeTest -ZoogiAwakenBall=Blue -ZoogiFilm -ZoogiFilmNoUI -ZoogiFilmAwaken=11 -ZoogiFilmMaxClips=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3'),  # b215 Awaken film (SHOWTIME path) + audio
            ('tr_aw_vex', 1280, 720, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiShowtimeTest -ZoogiAwakenBall=Vex -ZoogiFilm -ZoogiFilmNoUI -ZoogiFilmAwaken=11 -ZoogiFilmMaxClips=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiArena=3 -ZoogiPlayers=3 -ZoogiRounds=3'),  # b215 Awaken film (SHOWTIME path) + audio
            ('tr_aw_frosti', 1280, 720, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiShowtimeTest -ZoogiAwakenBall=Frosti -ZoogiFilm -ZoogiFilmNoUI -ZoogiFilmAwaken=11 -ZoogiFilmMaxClips=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiArena=1 -ZoogiPlayers=3 -ZoogiRounds=3'),  # b215 Awaken film (SHOWTIME path) + audio
            ('tr_aw_hotstreak', 1280, 720, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiShowtimeTest -ZoogiAwakenBall=Hotstreak -ZoogiFilm -ZoogiFilmNoUI -ZoogiFilmAwaken=11 -ZoogiFilmMaxClips=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiArena=2 -ZoogiPlayers=3 -ZoogiRounds=3'),  # b215 Awaken film (SHOWTIME path) + audio
            ('tr_aw_lumi', 1280, 720, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiShowtimeTest -ZoogiAwakenBall=Lumi -ZoogiFilm -ZoogiFilmNoUI -ZoogiFilmAwaken=11 -ZoogiFilmMaxClips=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiArena=4 -ZoogiPlayers=3 -ZoogiRounds=3'),  # b215 Awaken film (SHOWTIME path) + audio
            ('tr_howto', 1280, 720, 110, '-ZoogiTutorialTest -ZoogiHumanTest -ZoogiGuideAuto -ZoogiFilm -ZoogiFilmAt=4 -ZoogiFilmLen=70 -ZoogiFilmName=tutorial -ZoogiNoScreenShatter'),  # b214 trailer footage (film + audio)
            ('tr_skills', 1280, 720, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiFilmRoll=7 -ZoogiFilmMaxClips=4 -ZoogiFilm -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiArena=4 -ZoogiPlayers=3 -ZoogiRounds=3'),  # b214 trailer footage (film + audio)
            ('tr_demo', 1280, 720, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoGuide -ZoogiFilm -ZoogiFilmNoUI -ZoogiDemoReel -ZoogiNoLoadScreen -ZoogiNoEarthEvents -ZoogiNoTutorial -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b214 trailer footage (film + audio)
            ('tr_demo_p', 720, 1280, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoGuide -ZoogiFilm -ZoogiFilmNoUI -ZoogiDemoReel -ZoogiNoLoadScreen -ZoogiNoEarthEvents -ZoogiNoTutorial -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b214 trailer footage (film + audio)
            ('b270s_sword_slash', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=sword_slash -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b270 skill review check
            ('b270s_frost_spikes', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=frost_spikes -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b270 skill review check
            ('b270s_cross_slash', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=cross_slash -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b270 skill review check
            ('b270s_glacier_lance', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=glacier_lance -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b270 skill review check
            ('b270s_ice_wall', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=ice_wall -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b270 skill review check
            ('b270s_ice_shards', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=ice_shards -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b270 skill review check
            ('b276_menu', 1948, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b276 menu at SUPERPOWER
            ('b276_react', 1948, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiReactComboTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=50 -ZoogiFilmName=b276_react'),  # b276 combo plates
            ('b277_react', 1948, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiReactComboTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=50 -ZoogiFilmName=b277_react'),  # b277 combo plates right of SUPERPOWER
            ('b278_react', 1948, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiReactComboTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=50 -ZoogiFilmName=b278_react'),  # b278 combo plates beside REACTION
            ('b279_react', 1948, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiReactComboTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=50 -ZoogiFilmName=b279_react'),  # b279 skill then REACTION keeps the roll
            ('b280_desc', 1948, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiDescTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b280 skill how-to band
            ('b281_port', 720, 1280, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b281 portrait menu at the Zoogi
            ('b282_react', 1948, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiReactComboTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=50 -ZoogiFilmName=b282_react'),  # b282 camera glides back on reaction
            ('b283_koth', 1948, 900, 40, '-ZoogiAuto -ZoogiHumanTest -ZoogiLoadScreen -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiParty=1'),  # b283 loading screens
            ('b283_royale', 720, 1280, 40, '-ZoogiAuto -ZoogiHumanTest -ZoogiLoadScreen -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiLoadMode=royale'),
            ('b283_trick', 1948, 900, 40, '-ZoogiAuto -ZoogiHumanTest -ZoogiLoadScreen -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiLoadMode=trickcourse'),
            ('b283_train', 1948, 900, 40, '-ZoogiAuto -ZoogiHumanTest -ZoogiLoadScreen -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiLoadMode=training'),
            ('b284_royale', 720, 1280, 40, '-ZoogiAuto -ZoogiHumanTest -ZoogiLoadScreen -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiLoadMode=royale'),  # b284 portrait tip strip
            ('b285_fall', 720, 1280, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiArena=4 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiLoadScreen -ZoogiFallTest'),  # b285 raid tips + fall guard
            ('b286_koth', 1948, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiParty=1 -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=4 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=3 -ZoogiFilmLen=60 -ZoogiFilmName=b286_koth'),  # b286 fort KOTH
            ('b287_koth', 1948, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiParty=1 -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=4 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=3 -ZoogiFilmLen=60 -ZoogiFilmName=b287_koth'),  # b287 KOTH points per turn
            ('b288_classic', 1948, 900, 120, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiArena=1'),  # b288 CPU sim planner
            ('b288_koth', 1948, 900, 120, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiArena=1 -ZoogiParty=1'),
            ('b288_hotorb', 1948, 900, 120, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiArena=1 -ZoogiParty=2'),
            ('b288_raid', 1948, 900, 120, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiRaid -ZoogiArena=4 -ZoogiPlayers=3 -ZoogiRounds=3'),
            ('b288_stage1', 1948, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiUnlockStage=1 -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b288 unlocks
            ('b289_new_a0', 1948, 900, 330, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiPlayers=4 -ZoogiRounds=5 -ZoogiArena=0'),  # b289 balance pass
            ('b289_new_a1', 1948, 900, 330, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiPlayers=4 -ZoogiRounds=5 -ZoogiArena=1'),  # b289 balance pass
            ('b289_new_a2', 1948, 900, 330, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiPlayers=4 -ZoogiRounds=5 -ZoogiArena=2'),  # b289 balance pass
            ('b289_old_a0', 1948, 900, 330, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiPlayers=4 -ZoogiRounds=5 -ZoogiArena=0 -ZoogiOldCPU'),  # b289 balance pass
            ('b289_old_a1', 1948, 900, 330, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiPlayers=4 -ZoogiRounds=5 -ZoogiArena=1 -ZoogiOldCPU'),  # b289 balance pass
            ('b289_old_a2', 1948, 900, 330, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiPlayers=4 -ZoogiRounds=5 -ZoogiArena=2 -ZoogiOldCPU'),  # b289 balance pass
            ('b289_load', 1948, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiLoadScreen -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4'),  # b289 classic: no skills (load screen tip + menu)
            ('b356_story', 1600, 900, 75, '-ZoogiFrontTest -ZoogiHomeStoryTest -ZoogiNoScreenShatter'),  # b356 story season cards
            ('b355_awaken_vex', 1600, 900, 120, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiShowtimeTest -ZoogiShowtimeAnywhere -ZoogiAwakenBall=Vex -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoLoadScreen'),  # b355 awaken landing pick, no wolf pack
            ('b355_awaken_dark', 1600, 900, 120, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiShowtimeTest -ZoogiShowtimeAnywhere -ZoogiAwakenBall=Dark -ZoogiArena=1 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoLoadScreen'),
            ('b354_trickplay', 1600, 900, 45, '-ZoogiTrickTest -ZoogiTrickPlayTest -ZoogiNoScreenShatter'),  # b354 trick shot: PLAY -> loading screen -> match
            ('b354_trick', 1600, 900, 30, '-ZoogiTrickTest -ZoogiNoScreenShatter'),  # b354 trick shot frame art
            ('b353_trick', 1600, 900, 30, '-ZoogiTrickTest -ZoogiNoScreenShatter'),  # b353 daily trick shot pop-up restyle
            ('b352_front', 1600, 900, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b352 home restyle (Evan's mockup)
            ('b368_tether', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiTetherTest -ZoogiTetherAway -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=26 -ZoogiFilmName=band -ZoogiFilmMaxClips=1 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2'),  # b368 TETHER rubber band
            ('b369_pillar', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiTetherTest -ZoogiTetherAway -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=26 -ZoogiFilmName=pillar -ZoogiFilmMaxClips=1 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2'),  # b369 light pillar on cast
            ('b367_camL', 1600, 900, 60, '-ZoogiAuto -ZoogiHumanTest -ZoogiUnlockStage=4 -ZoogiFilm -ZoogiFilmAt=2 -ZoogiFilmLen=32 -ZoogiFilmName=cam -ZoogiFilmMaxClips=1 -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b367 camera after a human launch (landscape)
            ('b367_camP', 416, 900, 60, '-ZoogiAuto -ZoogiHumanTest -ZoogiUnlockStage=4 -ZoogiFilm -ZoogiFilmAt=2 -ZoogiFilmLen=32 -ZoogiFilmName=cam -ZoogiFilmMaxClips=1 -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b367 camera after a human launch (portrait)
            ('b366_guard', 1600, 900, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiFullSP -ZoogiRollGuardTest -ZoogiUnlockStage=4 -ZoogiSfxLog -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b366 GUARD during a rival's roll
            ('b370_pad', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiPadThroughTest -ZoogiFullSP -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2'),  # b370 SUPERPOWER tap during a roll
            ('b371_impA', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiPadThroughTest -ZoogiPowerSkill=meteor_rain -ZoogiFullSP -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2'),  # b371 IMPULSE tapped while aiming
            ('b371_impR', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiPadThroughTest -ZoogiPowerSkill=meteor_rain -ZoogiFullSP -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2 -ZoogiPadThroughRollOnly'),  # b371 IMPULSE tapped mid-roll
            ('b371_beam', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiTetherTest -ZoogiTetherAway -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=26 -ZoogiFilmName=beam -ZoogiFilmMaxClips=1 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2'),  # b371 TETHER light beam
            ('b372_neon', 1600, 900, 70, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=6 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=8'),  # b372 crowd check
            ('b373_c2m1', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c2_m1 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=70 -ZoogiFilmName=c2m1 -ZoogiFilmMaxClips=1'),  # b373 Ch2 stop 1 ice spikes
            ('b373_mapA', 1600, 900, 60, '-ZoogiStoryTest -ZoogiStoryTestChapter=1 -ZoogiNoScreenShatter -ZoogiOldFrozenMtn'),  # b373 Ch2 map before
            ('b373_mapB', 1600, 900, 60, '-ZoogiStoryTest -ZoogiStoryTestChapter=1 -ZoogiNoScreenShatter'),  # b373 Ch2 map after
            ('b373_mapD', 1600, 900, 60, '-ZoogiStoryTest -ZoogiStoryTestChapter=1 -ZoogiNoScreenShatter -ZoogiMapNearDiag'),  # b373 Ch2 map after
            ('b373_drill', 1600, 900, 200, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c1_m3 -ZoogiDrillAutoShield -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=90 -ZoogiFilmName=drill -ZoogiFilmMaxClips=1'),  # b373 boulder drill
            ('b374_slash', 1600, 900, 220, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c1_m4 -ZoogiDuelTest -ZoogiForceDuel -ZoogiCrescentTest -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=110 -ZoogiFilmName=slash -ZoogiFilmMaxClips=1'),  # b374 crescent drill
            ('b375_slash', 1600, 900, 220, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c1_m4 -ZoogiDuelTest -ZoogiForceDuel -ZoogiCrescentTest -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=110 -ZoogiFilmName=slash2 -ZoogiFilmMaxClips=1'),  # b374 crescent drill
            ('b376_slash', 1600, 900, 220, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c1_m4 -ZoogiDuelTest -ZoogiForceDuel -ZoogiCrescentTest -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=110 -ZoogiFilmName=slash3 -ZoogiFilmMaxClips=1'),  # b374 crescent drill
            ('b377_guide', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiGuideTest -ZoogiGuideTap -ZoogiGuideClickTest -ZoogiNoScreenShatter -ZoogiPlayers=2 -ZoogiRounds=1 -ZoogiArena=7'),  # b377 guide owns the taps
            ('b377_react', 1600, 900, 200, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c1_mr -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=90 -ZoogiFilmName=react -ZoogiFilmMaxClips=1'),  # b377 REACTION drill
            ('b378_shock', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c1_m2 -ZoogiDrillAuto -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=60 -ZoogiFilmName=shock -ZoogiFilmMaxClips=1'),  # b378 shockwave drill
            ('b378_c2m4', 1600, 900, 130, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c2_m4'),  # b378 Frost Dragon as a raid
            ('b378_c7m1', 1600, 900, 110, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c7_m1 -ZoogiStoryHuman -ZoogiHumanTest -ZoogiPadThroughTest -ZoogiPadTaps=2'),  # b378 fire + water in one turn
            ('b378_c3m1', 1600, 900, 110, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m1 -ZoogiStoryHuman -ZoogiHumanTest -ZoogiPadThroughTest'),  # b378 only static shock
            ('b378_c1m3', 1600, 900, 110, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c1_m3 -ZoogiStoryHuman -ZoogiHumanTest -ZoogiPadThroughTest'),  # b378 wood shield from SUPERPOWER
            ('b378_c4m4', 1600, 900, 120, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c4_m4 -ZoogiStoryHuman -ZoogiHumanTest -ZoogiPadThroughTest -ZoogiPadTaps=4'),  # b378 four powers
            ('b378_c5m1', 1600, 900, 100, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c5_m1 -ZoogiStoryHuman -ZoogiHumanTest -ZoogiPadThroughTest'),  # b378 recovery roll
            ('b378_shockh', 1600, 900, 120, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c1_m2 -ZoogiStoryHuman -ZoogiHumanTest -ZoogiPadThroughTest -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=70 -ZoogiFilmName=shockh -ZoogiFilmMaxClips=1'),  # b378 human SUPERPOWER = ENERGY SHOCKWAVE
            ('b379_boulder', 1600, 900, 120, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c1_m3 -ZoogiDrillAutoShield -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=60 -ZoogiFilmName=boulder -ZoogiFilmMaxClips=1'),  # b379 giant boulder prop
            ('b379_wood', 1600, 900, 120, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c1_m3 -ZoogiStoryHuman -ZoogiHumanTest -ZoogiRedirectTest -ZoogiDrillShieldAfterReact'),  # b379 wood shield after a reaction
            ('b409_wall', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiRedirectTest -ZoogiRollGuardTest -ZoogiB401Shots -ZoogiAnyHand -ZoogiFullSP -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiArena=0 -ZoogiPicks=2,0,12'),  # b409 wall rises in the reaction pause
            ('b424_meadow', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b424_frozen', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b424_volcanic', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=2 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b424_cosmic', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b424_arabian', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b424_tomb', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=5 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b424_neon', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=6 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b424_training', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=7 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b424_ancient', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=9 -ZoogiAncientClassic -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b424_under', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiDarkRealm'),
            ('b425_meadow', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b425_frozen', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b425_volcanic', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=2 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b425_cosmic', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b425_arabian', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b425_tomb', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=5 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b425_training', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=7 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b425_under', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiDarkRealm'),
            ('b426_meadow', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b426_frozen', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b426_volcanic', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=2 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b426_cosmic', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b426_arabian', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b426_tomb', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=5 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b426_neon', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=6 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b426_training', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=7 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b426_ancient', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=9 -ZoogiAncientClassic -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b426_under', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiDarkRealm'),
            ('b427_alt_training1', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=7 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiLmkAlt=1'),
            ('b427_alt_training2', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=7 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiLmkAlt=2'),
            ('b427_alt_cosmic', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiLmkAlt=1'),
            ('b427_alt_volcanic', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=2 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiLmkAlt=1'),
            ('b427_alt_arabian', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiLmkAlt=1'),
            ('b427_alt_tomb', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=5 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiLmkAlt=1'),
            ('b427_alt_frozen', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiLmkAlt=1'),
            ('b427_alt_meadow', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiLmkAlt=1'),
            ('b427_alt_neon', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=6 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiLmkAlt=1'),
            ('b427_alt_under', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiLmkAlt=1 -ZoogiDarkRealm'),
            ('b427_shot1', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=6 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiSmashShot=1'),
            ('b427_shot2', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiSmashShot=2'),
            ('b427_shot3', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=5 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiSmashShot=3'),
            ('b427_shot4', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiSmashShot=4'),
            ('b427_shot5', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiSmashShot=5'),
            ('b427_shot6', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=7 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiSmashShot=6'),
            ('b427_shot7', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiSmashShot=7'),
            ('b427_shot8', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiScreenSmashTest -ZoogiFilm -ZoogiSmashShot=8'),
            ('b427_edge', 1600, 900, 60, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiEdgeSaveTest -ZoogiFilm'),
            ('b427_edge2', 1600, 900, 60, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=2 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiEdgeSaveTest -ZoogiFilm'),
            ('b427_imps', 1600, 900, 95, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c4_m3 -ZoogiCritterTest -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=75 -ZoogiFilmName=imps -ZoogiFilmMaxClips=1'),
            ('b428_volcanic', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=2 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiScreenSmashTest'),
            ('b429_fl', 1600, 900, 170, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c11_m1 -ZoogiFlourishAuto -ZoogiFlourishGoal=900 -ZoogiFlourishFast -ZoogiFlourishElemCycle -ZoogiFlourishElem=5 -ZoogiFilm'),
            ('b431_ko_player', 1600, 900, 45, '-ZoogiAuto -ZoogiSoloTrain -ZoogiSkillLabTest -ZoogiLabOnly=ko_player -ZoogiArena=1 -ZoogiNoScreenShatter'),
            ('b431_ev_fall', 1600, 900, 45, '-ZoogiAuto -ZoogiSoloTrain -ZoogiSkillLabTest -ZoogiLabOnly=ev_fall -ZoogiArena=1 -ZoogiNoScreenShatter'),
            ('b431_ev_spikes', 1600, 900, 45, '-ZoogiAuto -ZoogiSoloTrain -ZoogiSkillLabTest -ZoogiLabOnly=ev_spikes -ZoogiArena=1 -ZoogiNoScreenShatter'),
            ('b431_ev_rock_hit', 1600, 900, 45, '-ZoogiAuto -ZoogiSoloTrain -ZoogiSkillLabTest -ZoogiLabOnly=ev_rock_hit -ZoogiArena=1 -ZoogiNoScreenShatter'),
            ('b431_ev_building', 1600, 900, 45, '-ZoogiAuto -ZoogiSoloTrain -ZoogiSkillLabTest -ZoogiLabOnly=ev_building -ZoogiArena=1 -ZoogiNoScreenShatter'),
            ('b431_ev_other', 1600, 900, 45, '-ZoogiAuto -ZoogiSoloTrain -ZoogiSkillLabTest -ZoogiLabOnly=ev_other -ZoogiArena=1 -ZoogiNoScreenShatter'),
            ('b431_frozen', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiEarthEventsTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=90 -ZoogiFilmName=frozen -ZoogiFilmMaxClips=1'),
            ('b437_arab', 1600, 900, 50, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arab -ZoogiFilmMaxClips=1'),
            ('b437_ar2', 1600, 900, 50, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=2 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=ar2 -ZoogiFilmMaxClips=1'),
            ('b437_ar1', 1600, 900, 50, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=ar1 -ZoogiFilmMaxClips=1'),
            ('b437_arabx', 1600, 900, 50, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabx -ZoogiFilmMaxClips=1'),
            ('b437_arabp1', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=1 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp1 -ZoogiFilmMaxClips=1'),
            ('b437_arabp2', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=2 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp2 -ZoogiFilmMaxClips=1'),
            ('b437_arabp3', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=3 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp3 -ZoogiFilmMaxClips=1'),
            ('b437_arabp4', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=4 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp4 -ZoogiFilmMaxClips=1'),
            ('b437_arabp5', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=5 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp5 -ZoogiFilmMaxClips=1'),
            ('b437_arabp6', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=6 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp6 -ZoogiFilmMaxClips=1'),
            ('b437_arabp7', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=7 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp7 -ZoogiFilmMaxClips=1'),
            ('b437_arabp8', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=8 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp8 -ZoogiFilmMaxClips=1'),
            ('b437_arabp9', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=9 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp9 -ZoogiFilmMaxClips=1'),
            ('b437_arabp10', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=10 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp10 -ZoogiFilmMaxClips=1'),
            ('b437_arabc_Terrace', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=2 -ZoogiProbeMesh=StandIslet+Terrace -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabc_Terrace -ZoogiFilmMaxClips=1'),
            ('b437_arabc_Palace', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=2 -ZoogiProbeMesh=StandIslet+Palace -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabc_Palace -ZoogiFilmMaxClips=1'),
            ('b437_arabc_Colonnade', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=2 -ZoogiProbeMesh=StandIslet+Colonnade -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabc_Colonnade -ZoogiFilmMaxClips=1'),
            ('b437_arabc_Stands_', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=2 -ZoogiProbeMesh=StandIslet+Stands_ -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabc_Stands_ -ZoogiFilmMaxClips=1'),
            ('b437_arabsd', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=53 -ZoogiProbeGrp=2 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabsd -ZoogiFilmMaxClips=1'),
            ('b437_arabm_SM_AN_SmallBridge', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=2 -ZoogiProbeMesh=SM_AN_SmallBridge -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabm_SM_AN_SmallBridge -ZoogiFilmMaxClips=1'),
            ('b437_arabm_SM_AN_Stands_', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=2 -ZoogiProbeMesh=SM_AN_Stands_ -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabm_SM_AN_Stands_ -ZoogiFilmMaxClips=1'),
            ('b437_arabm_SM_AN_StandIslet', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=2 -ZoogiProbeMesh=SM_AN_StandIslet -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabm_SM_AN_StandIslet -ZoogiFilmMaxClips=1'),
            ('b437_arabm_Cylinder', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=2 -ZoogiProbeMesh=Cylinder -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabm_Cylinder -ZoogiFilmMaxClips=1'),
            ('b437_arabm_Cone', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=2 -ZoogiProbeMesh=Cone -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabm_Cone -ZoogiFilmMaxClips=1'),
            ('b437_arabm_SM_AN_S', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=2 -ZoogiProbeMesh=SM_AN_S -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabm_SM_AN_S -ZoogiFilmMaxClips=1'),
            ('b437_arabm_SM_AN_T', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=2 -ZoogiProbeMesh=SM_AN_T -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabm_SM_AN_T -ZoogiFilmMaxClips=1'),
            ('b437_arabsh2', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=20 -ZoogiProbeCmd=show_Lighting -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabsh2 -ZoogiFilmMaxClips=1'),
            ('b437_arabsh', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=20 -ZoogiProbeCmd=show_DynamicShadows -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabsh -ZoogiFilmMaxClips=1'),
            ('b437_arabm_Lantern', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=2 -ZoogiProbeMesh=Lantern -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabm_Lantern -ZoogiFilmMaxClips=1'),
            ('b437_arabm_Sphere', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=2 -ZoogiProbeMesh=Sphere -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabm_Sphere -ZoogiFilmMaxClips=1'),
            ('b437_arabg1', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=1 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabg1 -ZoogiFilmMaxClips=1'),
            ('b437_arabg2', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=2 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabg2 -ZoogiFilmMaxClips=1'),
            ('b437_arabg4', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiProbeGrp=4 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabg4 -ZoogiFilmMaxClips=1'),
            ('b437_arabp52', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=52 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp52 -ZoogiFilmMaxClips=1'),
            ('b437_arabp53', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=53 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp53 -ZoogiFilmMaxClips=1'),
            ('b437_arabp50', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=50 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp50 -ZoogiFilmMaxClips=1'),
            ('b437_arabp51', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=51 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp51 -ZoogiFilmMaxClips=1'),
            ('b437_arabp48', 1600, 900, 50, '-ZoogiAuto -ZoogiFxSpawnLog -ZoogiFxCentreOff -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp48 -ZoogiFilmMaxClips=1'),
            ('b437_arabp47', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=47 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp47 -ZoogiFilmMaxClips=1'),
            ('b437_arabp44', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=44 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp44 -ZoogiFilmMaxClips=1'),
            ('b437_arabp45', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=45 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp45 -ZoogiFilmMaxClips=1'),
            ('b437_arabp46', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=46 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp46 -ZoogiFilmMaxClips=1'),
            ('b437_arabp43', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=43 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp43 -ZoogiFilmMaxClips=1'),
            ('b437_arabp40', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=40 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp40 -ZoogiFilmMaxClips=1'),
            ('b437_arabp41', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=41 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp41 -ZoogiFilmMaxClips=1'),
            ('b437_arabp42', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=42 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp42 -ZoogiFilmMaxClips=1'),
            ('b437_arabp30', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=30 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp30 -ZoogiFilmMaxClips=1'),
            ('b437_arabp31', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=31 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp31 -ZoogiFilmMaxClips=1'),
            ('b437_arabp32', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=32 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp32 -ZoogiFilmMaxClips=1'),
            ('b437_arabp11', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=20 -ZoogiProbeCmd=show_GlobalIllumination+r.Lumen.DiffuseIndirect.Allow_0 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp11 -ZoogiFilmMaxClips=1'),
            ('b437_arabp12', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=20 -ZoogiProbeCmd=show_ScreenSpaceReflections+show_ReflectionEnvironment+r.Lumen.Reflections.Allow_0 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp12 -ZoogiFilmMaxClips=1'),
            ('b437_arabp13', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=20 -ZoogiProbeCmd=show_AmbientOcclusion+show_DistanceFieldAO+show_ContactShadows+r.ContactShadows_0 -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp13 -ZoogiFilmMaxClips=1'),
            ('b437_arabp14', 1600, 900, 50, '-ZoogiAuto -ZoogiFxProbe=20 -ZoogiProbeCmd=show_Fog+show_VolumetricFog+show_Atmosphere -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=25 -ZoogiFilmName=arabp14 -ZoogiFilmMaxClips=1'),
            ('b436_chain1', 1600, 900, 170, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c7_m1 -ZoogiStoryHuman -ZoogiHumanTest -ZoogiFilm -ZoogiChainTest'),
            ('b436_chain2', 1600, 900, 170, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c7_m2 -ZoogiStoryHuman -ZoogiHumanTest -ZoogiFilm -ZoogiChainTest'),
            ('b435_storm2', 1600, 900, 210, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c7_m2 -ZoogiFilm -ZoogiStormComboTest'),
            ('b435_storm1', 1600, 900, 160, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c7_m1 -ZoogiFilm -ZoogiStormComboTest'),
            ('b435_map', 1600, 900, 60, '-ZoogiStoryTest -ZoogiStoryTestChapter=6 -ZoogiNoScreenShatter'),
            ('b435_crumble', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiScreenSmashTest'),
            ('b433_titan', 1600, 900, 60, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=40 -ZoogiFilmName=match -ZoogiFilmMaxClips=1 -ZoogiArena=2'),
            ('b433_ptest', 1600, 900, 60, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiLandmarkPowerTest'),
            ('b433_wk0', 1600, 900, 100, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c4_m4 -ZoogiFilm -ZoogiWeakCineTest -ZoogiWeakCine=0'),
            ('b433_wk1', 1600, 900, 100, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c4_m4 -ZoogiFilm -ZoogiWeakCineTest -ZoogiWeakCine=1'),
            ('b433_wk2', 1600, 900, 100, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c4_m4 -ZoogiFilm -ZoogiWeakCineTest -ZoogiWeakCine=2'),
            ('b433_weak', 1600, 900, 230, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c4_m4 -ZoogiFilm -ZoogiWeakCineTest'),
            ('b433_volc', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=2 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm'),
            ('b433_power', 1600, 900, 180, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiLandmarkPower=0.3'),
            ('b432_cpu', 1600, 900, 170, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiArena=6 -ZoogiUnlockStage=4'),
            ('tr_slash', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c1_m4 -ZoogiDuelTest -ZoogiForceDuel -ZoogiCrescentTest -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=110 -ZoogiFilmName=slash -ZoogiFilmMaxClips=1'),
            ('tr_fo_neon', 1600, 900, 170, '-ZoogiAuto -ZoogiFaceOffDemo -ZoogiNoScreenShatter -ZoogiPlayers=4 -ZoogiArena=6 -ZoogiRounds=3 -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=150 -ZoogiFilmName=faceoff -ZoogiFilmMaxClips=1'),
            ('tr_fl_tomb', 1600, 900, 75, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiFlourishAuto -ZoogiFlourishGoal=900 -ZoogiFlourishTier=3 -ZoogiFilm -ZoogiStoryMission=c11_m1 -ZoogiFlourishElem=5'),
            ('tr_fl_volc', 1600, 900, 60, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiFlourishAuto -ZoogiFlourishGoal=900 -ZoogiFlourishTier=3 -ZoogiFilm -ZoogiStoryMission=c11_m2 -ZoogiFlourishElem=1 -ZoogiFlourishFast'),
            ('tr_edge_volc', 1600, 900, 60, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=2 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiEdgeSaveTest -ZoogiFilm'),
            ('tr_match_training', 1600, 900, 60, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=40 -ZoogiFilmName=match -ZoogiFilmMaxClips=1 -ZoogiArena=7'),
            ('tr_match_neon', 1600, 900, 60, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=40 -ZoogiFilmName=match -ZoogiFilmMaxClips=1 -ZoogiArena=6'),
            ('b429_web', 1600, 900, 110, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c11_m1 -ZoogiFlourishAuto -ZoogiFlourishGoal=900 -ZoogiFlourishElem=5 -ZoogiFlourishTier=3 -ZoogiFilm'),
            ('b429_port', 720, 1280, 90, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c11_m1 -ZoogiFlourishAuto -ZoogiFlourishGoal=900 -ZoogiFlourishFast -ZoogiFlourishElem=5 -ZoogiFlourishTier=3 -ZoogiFilm'),
            ('b429_meadow', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiScreenSmashTest'),
            ('b428_meadow', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiScreenSmashTest'),
            ('b428_under', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiScreenSmashTest -ZoogiDarkRealm'),
            ('b428_hint', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=5 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=6 -ZoogiFilmLen=8 -ZoogiFilmName=hint -ZoogiFilmMaxClips=1 -ZoogiNoScreenSmashTest'),
            ('b428_tomb', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=5 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiScreenSmashTest'),
            ('b428_arabian', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiScreenSmashTest'),
            ('b428_frozen', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiScreenSmashTest'),
            ('b428_neon', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=6 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiScreenSmashTest'),
            ('b428_training', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=7 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiScreenSmashTest'),
            ('b428_cosmic', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiScreenSmashTest'),
            ('b423_wyrm', 1600, 900, 110, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m4 -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=90 -ZoogiFilmName=raid -ZoogiFilmMaxClips=1'),
            ('b423_screen', 1600, 900, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=6 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiScreenSmashTest -ZoogiFilm'),
            ('b422_c2_m4', 1600, 900, 140, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c2_m4 -ZoogiWyrmCineLiveTest -ZoogiFilm'),
            ('b422_c4_m4', 1600, 900, 140, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c4_m4 -ZoogiWyrmCineLiveTest -ZoogiFilm'),
            ('b422_c5_m4', 1600, 900, 140, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c5_m4 -ZoogiWyrmCineLiveTest -ZoogiFilm'),
            ('b422_c8_m3', 1600, 900, 140, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c8_m3 -ZoogiWyrmCineLiveTest -ZoogiFilm'),
            ('b422_c9_m3', 1600, 900, 140, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c9_m3 -ZoogiWyrmCineLiveTest -ZoogiFilm'),
            ('b422_c3_m4', 1600, 900, 140, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m4 -ZoogiWyrmCineLiveTest -ZoogiFilm'),
            ('b439_load_wyrm', 1600, 900, 60, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m4 -ZoogiLoadScreen'),
            ('b439_raid_arab', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiWyrmCineLiveTest -ZoogiRaid -ZoogiArena=4 -ZoogiLoadScreen -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiNoScreenShatter'),
            ('b440_ring', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiArena=4 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=2 -ZoogiFilmLen=30 -ZoogiFilmName=ring -ZoogiFilmMaxClips=1'),
            ('b440_wall', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiArena=4 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiWyrmWallTest -ZoogiFilm -ZoogiFilmAt=2 -ZoogiFilmLen=20 -ZoogiFilmName=wall -ZoogiFilmMaxClips=1'),
            ('b440_ring_g5', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiArena=4 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=2 -ZoogiFilmLen=8 -ZoogiFilmName=ringg5 -ZoogiWyrmGlow=5 -ZoogiFilmMaxClips=1'),
            ('b439_raid_arab_p', 720, 1280, 50, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiArena=4 -ZoogiLoadScreen -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiNoScreenShatter'),
            ('b439_load_wyrm_p', 720, 1280, 60, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m4 -ZoogiLoadScreen'),
            ('b437_wyrmold', 1600, 900, 140, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m4 -ZoogiWyrmCineLiveTest -ZoogiFilm -ZoogiNoSnakeRig'),
            ('b421_live', 1600, 900, 170, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m4 -ZoogiWyrmCineLiveTest -ZoogiFilm'),
            ('b421_w1', 1600, 900, 70, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m4 -ZoogiWyrmCineTest=1 -ZoogiFilm'),
            ('b421_w2', 1600, 900, 70, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m4 -ZoogiWyrmCineTest=2 -ZoogiFilm'),
            ('b421_w3', 1600, 900, 70, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m4 -ZoogiWyrmCineTest=3 -ZoogiFilm'),
            ('b421_w4', 1600, 900, 70, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m4 -ZoogiWyrmCineTest=4 -ZoogiFilm'),
            ('b421_wyrm', 1600, 900, 120, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m4 -ZoogiWyrmCineTour -ZoogiFilm'),
            ('b421_c3m4', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m4 -ZoogiRaidAuto -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=120 -ZoogiFilmName=raid -ZoogiFilmMaxClips=1'),
            ('b420_vs1', 1600, 900, 30, '-ZoogiStoryTest -ZoogiStoryVS -ZoogiStoryMission=c2_m4 -ZoogiNoScreenShatter'),
            ('b420_vs2', 1600, 900, 30, '-ZoogiStoryTest -ZoogiStoryVS -ZoogiStoryMission=c4_m4 -ZoogiNoScreenShatter'),
            ('b420_vs3', 1600, 900, 30, '-ZoogiStoryTest -ZoogiStoryVS -ZoogiStoryMission=c5_m4 -ZoogiNoScreenShatter'),
            ('b420_vs4', 1600, 900, 30, '-ZoogiStoryTest -ZoogiStoryVS -ZoogiStoryMission=c8_m3 -ZoogiNoScreenShatter'),
            ('b420_vs5', 1600, 900, 30, '-ZoogiStoryTest -ZoogiStoryVS -ZoogiStoryMission=c9_m3 -ZoogiNoScreenShatter'),
            ('b419_vs1', 1600, 900, 30, '-ZoogiStoryTest -ZoogiStoryVS -ZoogiStoryMission=c3_m4 -ZoogiNoScreenShatter'),
            ('b418_av1', 1600, 900, 30, '-ZoogiStoryTest -ZoogiStoryVS -ZoogiStoryMission=c1_m2 -ZoogiOldVS -ZoogiNoScreenShatter'),
            ('b417_av1', 1600, 900, 30, '-ZoogiStoryTest -ZoogiStoryVS -ZoogiStoryMission=m1_final -ZoogiNoScreenShatter'),
            ('b417_av2', 1600, 900, 30, '-ZoogiStoryTest -ZoogiStoryVS -ZoogiStoryMission=c2_m2 -ZoogiNoScreenShatter'),
            ('b417_av3', 1600, 900, 30, '-ZoogiStoryTest -ZoogiStoryVS -ZoogiStoryMission=c1_mr -ZoogiNoScreenShatter'),
            ('b416_vs_a', 1600, 900, 30, '-ZoogiStoryTest -ZoogiStoryVS -ZoogiStoryMission=c1_m2 -ZoogiNoScreenShatter'),
            ('b416_vs_b', 1600, 900, 30, '-ZoogiStoryTest -ZoogiStoryVS -ZoogiStoryMission=c8_m3 -ZoogiNoScreenShatter'),
            ('b415_vs1', 1600, 900, 30, '-ZoogiStoryTest -ZoogiStoryVS -ZoogiStoryMission=c4_m1 -ZoogiNoScreenShatter'),
            ('b415_vs2', 1600, 900, 30, '-ZoogiStoryTest -ZoogiStoryVS -ZoogiStoryMission=c4_m2 -ZoogiNoScreenShatter'),
            ('b413_shop', 1600, 900, 40, '-ZoogiShopTabsTest -ZoogiNoLoginPop -ZoogiNoScreenShatter'),  # b413 shop tabs + art
            ('b412_home', 1600, 900, 45, '-ZoogiRadioTest -ZoogiNoLoginPop -ZoogiNoScreenShatter'),  # b412 radio / event / streak
            ('b412_port', 720, 1280, 30, '-ZoogiRadioTest -ZoogiNoLoginPop -ZoogiNoScreenShatter'),  # b412 portrait
            ('b411_music', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiTheme=3'),  # b411 new song in a match
            ('b410_front', 1600, 900, 50, '-ZoogiFrontTest -ZoogiCrashSim -ZoogiNoScreenShatter'),  # b410 crash toast + Settings RESTORE / CRASH REPORT
            ('b409_front', 1600, 900, 50, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b409 equipped panel + skill popup
            ('b409_hub', 1600, 900, 60, '-ZoogiFrontTest -ZoogiHomeStoryTest -ZoogiS2Hub -ZoogiNoScreenShatter'),  # b409 season 2 chapters
            ('b409_s2', 1600, 900, 160, '-ZoogiStoryTest -ZoogiStoryMission=c10_m1 -ZoogiBossHP=15 -ZoogiRoyaleBotHuman -ZoogiNoScreenShatter'),  # b409 S2 ep1 boss hunt
            ('b409_s2b', 1600, 900, 160, '-ZoogiStoryTest -ZoogiStoryMission=c10_m2 -ZoogiBossHP=15 -ZoogiRoyaleBotHuman -ZoogiNoScreenShatter'),  # b409 S2 ep2 boss hunt
            ('b409_s2c', 1600, 900, 160, '-ZoogiStoryTest -ZoogiStoryMission=c10_m3 -ZoogiBossHP=15 -ZoogiRoyaleBotHuman -ZoogiNoScreenShatter'),  # b409 S2 ep3 boss hunt
            ('b408_flourish', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c11_m1 -ZoogiFlourishAuto'),  # b408 Season 2 momentum flourish
            ('b408_port', 720, 1280, 110, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c11_m3 -ZoogiFlourishAuto -ZoogiFlourishGoal=120'),  # b408 portrait
            ('b407_pip', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiWallPipTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoTutorial -ZoogiPicks=0,3,2 -ZoogiPipShots'),  # b407 marble action shots in the cut-in window
            ('b406_free', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiCh9Test -ZoogiFullSP -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2 -ZoogiTestHand=water_cannon,meteor_rain,energy_shockwave,grapple_hook -ZoogiSkillListFree'),  # b406 skill list without chapter 9 (multiplayer / party)
            ('b405_front', 1600, 900, 45, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b405 skill categories
            ('b404_ep1', 1600, 900, 70, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c1_m1 -ZoogiStoryHuman -ZoogiB401Shots'),  # b404 TOUCH ANYWHERE in episode 1
            ('b404_free', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiB401Shots -ZoogiFullSP -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2'),  # b404 no TOUCH ANYWHERE elsewhere
            ('b403_list', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiCh9Test -ZoogiCh9Cleared -ZoogiFullSP -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2 -ZoogiTestHand=water_cannon,meteor_rain,energy_shockwave,grapple_hook -ZoogiSkillListMode'),  # b403 skill list after chapter 9 (raid / party / multi / training)
            ('b403_classic', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiCh9Test -ZoogiCh9Cleared -ZoogiFullSP -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2 -ZoogiTestHand=water_cannon,meteor_rain,energy_shockwave,grapple_hook'),  # b403 classic keeps the single power
            ('b401_vex', 1600, 900, 120, '-ZoogiAuto -ZoogiExprDemo -ZoogiShots -ZoogiNoScreenShatter -ZoogiPlayers=4 -ZoogiPicks=2,12,11,13 -ZoogiArena=0 -ZoogiRounds=1'),  # b401 Vex marble faces
            ('b401_menu', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiRedirectTest -ZoogiRollGuardTest -ZoogiB401Shots -ZoogiAnyHand -ZoogiFullSP -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiArena=0 -ZoogiPicks=2,0,12'),  # b401 button rules
            ('b401_raid', 1600, 900, 300, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c1_m4 -ZoogiDuelTest -ZoogiForceDuel -ZoogiCrescentTest -ZoogiRaidAuto -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=260 -ZoogiFilmName=raid -ZoogiFilmMaxClips=1'),  # b401 court titan raid round
            ('b400_ch9', 1600, 900, 100, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c9_m2 -ZoogiStoryHuman -ZoogiCh9Test -ZoogiFullSP -ZoogiTestHand=water_cannon,meteor_rain,energy_shockwave,grapple_hook'),  # b400 chapter 9 skill list
            ('b400_ch9one', 1600, 900, 100, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c9_m2 -ZoogiStoryHuman -ZoogiCh9Test -ZoogiFullSP -ZoogiTestHand=water_cannon'),  # b400 chapter 9 one skill = straight cast
            ('b400_wall', 1600, 900, 90, '-ZoogiWallTest -ZoogiFullSP -ZoogiNoScreenShatter -ZoogiPlayers=4 -ZoogiPicks=0,12,11,13 -ZoogiArena=0 -ZoogiRounds=1 -ZoogiUnlockStage=4'),  # b400 ICE WALL plate above GUARD
            ('b400_demo', 1600, 900, 300, '-ZoogiAuto -ZoogiFaceOffDemo -ZoogiNoScreenShatter -ZoogiPlayers=4 -ZoogiPicks=0,12,11,13 -ZoogiArena=0 -ZoogiRounds=3 -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=260 -ZoogiFilmName=faceoff -ZoogiFilmMaxClips=1'),  # b400 all 10 face-off scenes
            ('b400_fo2', 1600, 900, 260, '-ZoogiAuto -ZoogiFaceOffTest -ZoogiNoScreenShatter -ZoogiPlayers=4 -ZoogiPicks=0,12,11,13 -ZoogiArena=0 -ZoogiRounds=2 -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=220 -ZoogiFilmName=faceoff -ZoogiFilmMaxClips=1'),  # b400 face-offs, longer
            ('b400_faceoff', 1600, 900, 150, '-ZoogiAuto -ZoogiFaceOffTest -ZoogiNoScreenShatter -ZoogiPlayers=4 -ZoogiPicks=0,12,11,13 -ZoogiArena=0 -ZoogiRounds=1 -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=110 -ZoogiFilmName=faceoff -ZoogiFilmMaxClips=1'),  # b400 face-off scenes
            ('b399_expr', 1600, 900, 120, '-ZoogiAuto -ZoogiExprDemo -ZoogiShots -ZoogiNoScreenShatter -ZoogiPlayers=4 -ZoogiPicks=0,12,11,13 -ZoogiArena=0 -ZoogiRounds=1'),  # b399 marble faces, every expression
            ('b399_match', 1600, 900, 110, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiPlayers=4 -ZoogiPicks=0,12,11,13 -ZoogiArena=0 -ZoogiRounds=1 -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=60 -ZoogiFilmName=faces -ZoogiFilmMaxClips=1'),  # b399 marble faces in a match
            ('b399_exprN', 1600, 900, 110, '-ZoogiAuto -ZoogiExprDemo -ZoogiShots -ZoogiNoScreenShatter -ZoogiPlayers=4 -ZoogiPicks=13,12,11,0 -ZoogiArena=0 -ZoogiRounds=1'),  # b399 Nightshade in P1's seat
            ('b399_old', 1600, 900, 100, '-ZoogiAuto -ZoogiExprDemo -ZoogiShots -ZoogiNoScreenShatter -ZoogiPlayers=4 -ZoogiPicks=0,12,11,13 -ZoogiArena=0 -ZoogiRounds=1 -ZoogiOldMarbles'),  # b399 colour reference: the old Blue marble
            ('b397_pin', 1600, 900, 90, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c2_m1 -ZoogiStoryGuideTest'),  # b397 Pinpoint face
            ('b397_night', 1600, 900, 90, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=m1_escape'),  # b397 Nightshade face
            ('b396_ep1', 1600, 900, 150, '-ZoogiStoryTest -ZoogiNoScreenShatter -ZoogiStoryTestChapter=10'),  # b396 Frosti / Bolt faces in the EP1 scene + VS
            ('b396_ch1', 1600, 900, 150, '-ZoogiStoryTest -ZoogiNoScreenShatter'),  # b396 Frosti face on the chapter 1 VS + guide
            ('b393_story', 1600, 900, 110, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m1 -ZoogiStoryHuman -ZoogiHumanTest -ZoogiRedirectTest -ZoogiPowerInPickTest'),  # b393 static shock in the REACTION pause
            ('b393_aim', 1600, 900, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiRedirectTest -ZoogiPowerInPickTest -ZoogiPowerSkill=meteor_rain -ZoogiFullSP -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2'),  # b393 aimed power pick on top of the REACTION pause
            ('b392_shock', 1600, 900, 90, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m1 -ZoogiShockTest -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=45 -ZoogiFilmName=shock -ZoogiFilmMaxClips=1'),  # b392 static shock bolts
            ('b391_penguins', 1600, 900, 120, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c2_m1 -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=80 -ZoogiFilmName=penguins -ZoogiFilmMaxClips=1'),  # b391 penguins in play
            ('b390_scarabs', 1600, 900, 70, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c3_m2 -ZoogiCritterTest -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=40 -ZoogiFilmName=scarabs -ZoogiFilmMaxClips=1'),
            ('b390_imps', 1600, 900, 70, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c4_m3 -ZoogiCritterTest -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=40 -ZoogiFilmName=imps -ZoogiFilmMaxClips=1'),
            ('b390_wisps', 1600, 900, 70, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c5_m2 -ZoogiCritterTest -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=40 -ZoogiFilmName=wisps -ZoogiFilmMaxClips=1'),
            ('b390_bots', 1600, 900, 70, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c6_m2 -ZoogiCritterTest -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=40 -ZoogiFilmName=bots -ZoogiFilmMaxClips=1'),
            ('b390_sprites', 1600, 900, 70, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c7_m1 -ZoogiCritterTest -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=40 -ZoogiFilmName=sprites -ZoogiFilmMaxClips=1'),
            ('b390_leeches', 1600, 900, 70, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c8_m3 -ZoogiCritterTest -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=40 -ZoogiFilmName=leeches -ZoogiFilmMaxClips=1'),
            ('b390_motes', 1600, 900, 70, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c9_m2 -ZoogiCritterTest -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=40 -ZoogiFilmName=motes -ZoogiFilmMaxClips=1'),
            ('b385_mites', 1600, 900, 120, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c2_m2 -ZoogiDrillAuto -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=70 -ZoogiFilmName=mites -ZoogiFilmMaxClips=1'),  # b385 frost mites
            ('b384_guide', 1600, 900, 60, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c4_m1 -ZoogiStoryGuideTest -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=30 -ZoogiFilmName=guide -ZoogiFilmMaxClips=1'),  # b384 story guide boxes
            ('b380_golem', 1600, 900, 120, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c4_m1 -ZoogiDrillAuto -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=70 -ZoogiFilmName=golem -ZoogiFilmMaxClips=1'),  # b380 gate golem + fire meteors
            ('b380_hex', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiSkillOnly=hex_shield -ZoogiArena=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=40 -ZoogiFilmName=hex -ZoogiFilmMaxClips=1'),  # b380 hex shield
            ('b380_map8', 1600, 900, 50, '-ZoogiStoryTest -ZoogiStoryTestChapter=7 -ZoogiNoScreenShatter'),  # b380 Ch8 map: one stop
            ('b380_boulder', 1600, 900, 100, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c1_m3 -ZoogiDrillAutoShield'),  # b380 boulder portrait
            ('b381_meteor', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiSkillOnly=fire_meteors -ZoogiArena=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=1 -ZoogiFilmLen=40 -ZoogiFilmName=meteor -ZoogiFilmMaxClips=1'),  # b381 meteor strike
            ('b378_c1m4', 1600, 900, 110, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiNoScreenShatter -ZoogiStoryMission=c1_mr -ZoogiStoryHuman -ZoogiHumanTest -ZoogiPadThroughTest'),  # b378 no superpower in the reaction stop
            ('b372_ncdiag', 1600, 900, 40, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=6 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiNcSeatDiag'),  # b372 crowd check
            ('b372_cosmic', 1600, 900, 70, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=3 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=8'),  # b372 crowd check
            ('b372_tomb', 1600, 900, 70, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=5 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=8'),  # b372 crowd check
            ('b372_arabian', 1600, 900, 70, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=4 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=8'),  # b372 crowd check
            ('b372_volcanic', 1600, 900, 70, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=2 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=8'),  # b372 crowd check
            ('b366_hits', 1280, 720, 75, '-ZoogiSfxLog -ZoogiAuto -ZoogiFilm -ZoogiFilmAt=3 -ZoogiFilmLen=40 -ZoogiFilmName=snd -ZoogiFilmMaxClips=1 -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b366 first-contact clacks, no glass, rolling group
            ('b365_tomb', 1280, 720, 75, '-ZoogiSfxLog -ZoogiAuto -ZoogiFilm -ZoogiFilmAt=3 -ZoogiFilmLen=40 -ZoogiFilmName=snd -ZoogiFilmMaxClips=1 -ZoogiArena=5 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b365 tomb without the hum
            ('b364_c651', 1280, 720, 40, '-ZoogiStoryTest -ZoogiStoryFilm -ZoogiStoryFilmId=Story_C6_51 -ZoogiNoScreenShatter'),  # b364 JP ch6 clip 1
            ('b364_c652', 1280, 720, 40, '-ZoogiStoryTest -ZoogiStoryFilm -ZoogiStoryFilmId=Story_C6_52 -ZoogiNoScreenShatter'),  # b364 JP ch6 clip 2
            ('b363_tomb', 1280, 720, 75, '-ZoogiSfxLog -ZoogiAuto -ZoogiFilm -ZoogiFilmAt=3 -ZoogiFilmLen=40 -ZoogiFilmName=snd -ZoogiFilmMaxClips=1 -ZoogiArena=5 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b363 sounds: scarabs, bats, stone taps
            ('b363_awaken', 1280, 720, 75, '-ZoogiSfxLog -ZoogiAuto -ZoogiHumanTest -ZoogiShowtimeTest -ZoogiAwakenBall=Vex -ZoogiFilm -ZoogiFilmAt=2 -ZoogiFilmLen=45 -ZoogiFilmName=snd -ZoogiFilmMaxClips=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiArena=2 -ZoogiPlayers=3 -ZoogiRounds=3'),  # b363 sounds: Awaken charge + element stingers, volcanic bats / lizards
            ('b363_meadow', 1280, 720, 75, '-ZoogiSfxLog -ZoogiAuto -ZoogiFilm -ZoogiFilmAt=3 -ZoogiFilmLen=40 -ZoogiFilmName=snd -ZoogiFilmMaxClips=1 -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b363 marble sounds (film + audio, wood floor)
            ('b363_frozen', 1280, 720, 75, '-ZoogiSfxLog -ZoogiAuto -ZoogiFilm -ZoogiFilmAt=3 -ZoogiFilmLen=40 -ZoogiFilmName=snd -ZoogiFilmMaxClips=1 -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b363 marble sounds (film + audio, stone floor)
            ('b362_meadow', 1600, 900, 50, '-ZoogiAuto -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b362 arena creatures
            ('b362_frozen', 1600, 900, 50, '-ZoogiAuto -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b362 arena creatures
            ('b362_volcanic', 1600, 900, 50, '-ZoogiAuto -ZoogiArena=2 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b362 arena creatures
            ('b362_cosmic', 1600, 900, 50, '-ZoogiAuto -ZoogiArena=3 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b362 arena creatures
            ('b362_arabian', 1600, 900, 50, '-ZoogiAuto -ZoogiArena=4 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b362 arena creatures
            ('b362_tomb', 1600, 900, 50, '-ZoogiAuto -ZoogiArena=5 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b362 arena creatures
            ('b362_neon', 1600, 900, 50, '-ZoogiAuto -ZoogiArena=6 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b362 arena creatures
            ('b362_training', 1600, 900, 50, '-ZoogiAuto -ZoogiArena=7 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b362 arena creatures
            ('b362_ancient', 1600, 900, 50, '-ZoogiAuto -ZoogiArena=9 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b362 arena creatures
            ('b361_port', 416, 900, 75, '-ZoogiFrontTest -ZoogiCrescentTest -ZoogiNoScreenShatter'),  # b361 portrait home / inventory / shop restyle
            ('b361_port2', 506, 900, 75, '-ZoogiFrontTest -ZoogiNoScreenShatter'),
            ('b361_front', 1600, 900, 75, '-ZoogiFrontTest -ZoogiNoScreenShatter'),
            ('b360_duel', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c1_m4 -ZoogiDuelTest -ZoogiForceDuel -ZoogiCrescentTest -ZoogiNoScreenShatter'),
            ('b360_stop4', 1600, 900, 200, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c1_m4 -ZoogiDuelTest -ZoogiNoScreenShatter'),  # b360 crescent slash duel critical
            ('b360_front', 1600, 900, 40, '-ZoogiFrontTest -ZoogiCrescentTest -ZoogiNoScreenShatter'),  # b360 loadout DUEL row
            ('b359_blast', 1600, 900, 120, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiShowtimeTest -ZoogiShowtimeAnywhere -ZoogiAwakenBall=Vex -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoLoadScreen'),  # b359 smaller non-KO blasts
            ('b358_front', 1600, 900, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b358 inventory + chest restyle (home background)
            ('b357_front', 1600, 900, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b357 loadout frame (Evan's mockup)
            ('b357_phone', 2340, 1080, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b357 loadout frame at phone aspect
            ('b351_front', 1600, 900, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b351 home: SEASON 1 STORY card on the mode-select background
            ('b351_phone', 1950, 900, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b351 the same at the iPhone's 19.5:9
            ('b351_story', 1600, 900, 75, '-ZoogiFrontTest -ZoogiHomeStoryTest -ZoogiNoScreenShatter'),  # b351 tap the card -> Story
            ('b350_front', 1600, 900, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b350 home restored (pre-B347)
            ('b349_coach', 1600, 900, 210, '-ZoogiAuto -ZoogiHumanTest -ZoogiCoachTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=0,3,2'),  # b349 coach VO: missed first REACT, too slow, power result
            ('b349_coach_b', 1600, 900, 210, '-ZoogiAuto -ZoogiHumanTest -ZoogiCoachTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiArena=1 -ZoogiUnlockStage=4 -ZoogiPicks=8,3,2'),
            ('b349_sayall', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiCoachSayAll -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiArena=0 -ZoogiUnlockStage=4'),  # b349 every coach line plays
            ('b348_front', 1600, 900, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b348 home on the mode-select backdrop
            ('b347_front', 1600, 900, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b347 home: no model, P5 background, big title
            ('b347_front_p', 900, 1600, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),
            ('b346_bosscam', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiNoScreenShatter -ZoogiArena=0 -ZoogiUnlockStage=4'),  # b346 generic boss cam
            ('b346_bosscam_c', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiArena=2 -ZoogiUnlockStage=4'),
            ('b345_intro', 1600, 900, 60, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=1 -ZoogiPicks=11,3,0'),  # b345 dragon intro first shot
            ('b345_hud', 1600, 900, 60, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiSoloHud -ZoogiP5CmdTest -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=2,3,0'),
            ('b345_pause', 1600, 900, 50, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiHudPeekTest -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=2,3,0'),
            ('b344_menu', 1600, 900, 60, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiP5CmdTest -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=2,3,0'),
            ('b343_menu', 1600, 900, 60, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiP5CmdTest -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=2,3,0'),  # b343 only your card, moved right, while the menu is up
            ('b342_front2', 1600, 900, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),
            ('b342_menu', 1600, 900, 60, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiP5CmdTest -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=2,3,0'),
            ('b342_rune2', 1600, 900, 130, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiPickupTest -ZoogiPickupKind=3 -ZoogiPickupGrab -ZoogiItemTest -ZoogiItemPick=RUNE_SEAL -ZoogiItemRound=3 -ZoogiPlayers=3 -ZoogiRounds=4 -ZoogiArena=0 -ZoogiPicks=0,3,2'),
            ('b342_bounce2', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiItemTest -ZoogiItemPick=BOUNCE_PAD -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2'),
            ('b342_load_classic', 1600, 900, 40, '-ZoogiAuto -ZoogiLoadScreen -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiArena=2 -ZoogiNoScreenShatter'),
            ('b342_load_training', 1600, 900, 40, '-ZoogiAuto -ZoogiLoadScreen -ZoogiLoadMode=training -ZoogiPlayers=2 -ZoogiRounds=1 -ZoogiNoScreenShatter'),
            ('b342_front', 1600, 900, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),
            ('b342_lab', 1600, 900, 45, '-ZoogiFrontLabTest -ZoogiNoScreenShatter'),
            ('b342_pillar', 1600, 900, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiBossSkillTest -ZoogiBossSkill=pillar_field -ZoogiNoScreenShatter -ZoogiArena=0 -ZoogiUnlockStage=4'),
            ('b342_hex', 1600, 900, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiBossSkillTest -ZoogiBossSkill=hex -ZoogiNoScreenShatter -ZoogiArena=0 -ZoogiUnlockStage=4'),
            ('b342_rico', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiPickupTest -ZoogiPickupKind=1 -ZoogiPickupGrab -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiArena=0 -ZoogiPicks=0,3,2'),
            ('b342_rune', 1600, 900, 130, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiPickupTest -ZoogiPickupKind=3 -ZoogiPickupGrab -ZoogiItemTest -ZoogiItemPick=RUNE_SEAL -ZoogiItemRound=3 -ZoogiPlayers=3 -ZoogiRounds=4 -ZoogiArena=0 -ZoogiPicks=0,3,2'),
            ('b342_bounce', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiItemTest -ZoogiItemPick=BOUNCE_PAD -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2'),
            ('b342_decoy', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiItemTest -ZoogiItemPick=DECOY -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2'),
            ('b342_tether', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiTetherTest -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2'),
            ('b342_grapple', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiUnlockStage=4 -ZoogiClassicButtonsTest -ZoogiPowerSkill=grapple_hook -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiPicks=0,3,2'),
            ('b341_front', 1600, 900, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b341 GUARD row on the LOADOUT
            ('b340_whirl', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiWhirlTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=2,3,0'),  # b340 standing twisters pull orbs
            ('b340_front', 1600, 900, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b340 GUARD chip clear
            ('b339_front', 1600, 900, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b339 GUARD chip fits
            ('b338_glacier', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiGlacierTest -ZoogiPickupTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiArena=1 -ZoogiUnlockStage=4 -ZoogiPicks=11,3,0'),  # b338 Glacier Lance event + field pickups
            ('b338_raid', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiBossSkillTest -ZoogiNoScreenShatter -ZoogiArena=0 -ZoogiUnlockStage=4'),  # b338 boss attacks
            ('b338_react', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiRedirectTest -ZoogiPickupTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=0,3,2'),  # b338 reaction floor ring / smash, pickups
            ('b338_front', 1600, 900, 40, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b338 GUARD slot chip
            ('b337_vex', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiClassicButtonsTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=2,3,0'),  # b337 Black Hole
            ('b337_hot', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiClassicButtonsTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=9,3,0'),  # b337 Lava Burst
            ('b337_frosti', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiClassicButtonsTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=11,3,0'),  # b337 Blizzard
            ('b337_water', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiClassicButtonsTest -ZoogiPowerSkill=water_cannon -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=0,3,2'),  # b337 aimed power pauses for the pick
            ('b336_awaken', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiShowtimeTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=0,3,2'),  # b336 Awaken target pick + no SHOWTIME in classic
            ('b336_royale', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiRoyaleBotHuman -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter'),  # b336 SHOWTIME allowed in battle royale (no crash)
            ('b335_vex', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiClassicButtonsTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=2,3,0'),  # b335 power centred on the Zoogi
            ('b335_frosti', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiClassicButtonsTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=11,3,0'),  # b335 power centred on the Zoogi
            ('b334_guard', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiGuardTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=0,3,2'),  # b334 GUARD = ice wall pick
            ('b333_skill', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiClassicButtonsTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=0,3,2 -ZoogiPowerSkill=energy_shockwave'),  # b333 loadout power skill replaces the baller power
            ('b333_front', 1948, 900, 90, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b333 skills tab: one power skill
            ('b332_lumi', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiClassicButtonsTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=6,3,2'),  # b332 SUPERPOWER button fires the power (red when ready)
            ('b330_blue', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=0,6,3'),  # b330 instant power
            ('b330_zephyr', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=14,7,9'),  # b330 instant power
            ('b330_lumi', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=6,3,2'),  # b330 instant power
            ('b330_terra', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=3,12,0'),  # b330 instant power
            ('b330_dark', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=7,6,14'),  # b330 instant power
            ('b329_wolf', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=8,12,1'),  # b329 Wolfgang's Wolf Pack power + GUARD 1 SP
            ('b328_bolt', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=12,2,8'),  # b328 Bolt Balls power + CPU wolf pack
            ('b328_moss', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiPicks=3,1,6'),  # b328 instant shot power (lock-on launches)
            ('b327_power', 1600, 900, 170, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiArena=0 -ZoogiUnlockStage=4'),  # b327 POWER plate = the Zoogi's superpower
            ('b327_front', 1948, 900, 90, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b327 loadout without skill slots
            ('b326_brawl', 1600, 900, 170, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c9_m1 -ZoogiNoScreenShatter'),  # b326 brawl stop back to classic + anime smash
            ('b326_classic', 1600, 900, 150, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArena=0'),  # b326 anime smash in a CPU classic match
            ('b325_perf', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiArena=6 -ZoogiUnlockStage=4 -ZoogiPerfLog'),  # b325 perf with the FX preload (compare with b324_perf_neon)
            ('b324_perf_neon', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiArena=6 -ZoogiUnlockStage=4 -ZoogiPerfLog'),  # b324 perf: classic Neon (see-through on)
            ('b324_perf_neon_nost', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiArena=6 -ZoogiUnlockStage=4 -ZoogiPerfLog -ZoogiNoSeeThrough'),  # b324 perf: same, see-through off
            ('b324_perf_raid', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c3_m4 -ZoogiNoScreenShatter -ZoogiPerfLog'),  # b324 perf: story raid
            ('b324_perf_brawl', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter -ZoogiPerfLog'),  # b324 perf: story brawl
            ('b323_raid', 1600, 900, 200, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c3_m4 -ZoogiNoScreenShatter'),  # b323 Dune Wyrm story raid
            ('b323_static', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=static_shock -ZoogiPlayers=2 -ZoogiArena=0 -ZoogiNoScreenShatter'),  # b322 static shock
            ('b323_seal', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=rune_seal -ZoogiPlayers=2 -ZoogiArena=0 -ZoogiNoScreenShatter'),  # b322 rune seal
            ('b323_meteors', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=fire_meteors -ZoogiPlayers=2 -ZoogiArena=0 -ZoogiNoScreenShatter'),  # b322 fire meteors
            ('b322_skills', 1600, 900, 200, '-ZoogiAuto -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiArena=0 -ZoogiUnlockStage=4 -ZoogiTestHand=static_shock,rune_seal,fire_meteors,bank_strike'),  # b322 new / unlocked skills
            ('b321_loadout', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4'),  # b321 loadout-only hand + item
            ('b320_cpu', 1600, 900, 170, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4'),  # b320 classic: CPU turns without the menu or visible picks
            ('b319_raid', 1600, 900, 260, '-ZoogiStoryTest -ZoogiStoryNoFinish -ZoogiStoryMission=c8_m3 -ZoogiNoScreenShatter'),  # b319 Heart Titan story raid + titan-only duel
            ('b318_cpu', 1600, 900, 170, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=0 -ZoogiUnlockStage=4'),  # b318 classic: CPU turns open SKILL, CPU reaction waits for its hit
            ('b318_see', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoScreenShatter -ZoogiPlayers=3 -ZoogiRounds=1 -ZoogiArena=6 -ZoogiUnlockStage=4'),  # b318 see-through on Neon
            ('b317_turns', 1600, 900, 260, '-ZoogiStoryTest -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter'),  # b317 brawl turn-based every round, SKILL list, no duel
            ('b316_playtest', 1600, 900, 330, '-ZoogiStoryTest -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter -ZoogiBrawlPlaytest'),  # b316 edge brake playtest
            ('b315_playtest', 1600, 900, 330, '-ZoogiStoryTest -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter -ZoogiBrawlPlaytest'),  # b315 playtest fixes re-run
            ('b314_playtest', 1600, 900, 330, '-ZoogiStoryTest -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter -ZoogiBrawlPlaytest'),  # b314 brawl playtest bot (human side)
            ('b313_center', 1600, 900, 300, '-ZoogiStoryTest -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter'),  # b313 BRAWL shield + aim centred on the Zoogi
            ('b312_shield', 1600, 900, 300, '-ZoogiStoryTest -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter'),  # b312 BRAWL plant + lunge + shield lock
            ('b311_p5', 1600, 900, 300, '-ZoogiStoryTest -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter'),  # b311 BRAWL P5 command menu + dash stick
            ('b310_hud', 1600, 900, 300, '-ZoogiStoryTest -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter'),  # b310 BRAWL raid-style buttons + right stick
            ('b309_brawl', 1600, 900, 300, '-ZoogiStoryTest -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter'),  # b309 BRAWL round 2: dash, skills menu, crits, KO cam
            ('b308_recover', 1600, 900, 170, '-ZoogiStoryTest -ZoogiStoryMission=c5_m1 -ZoogiNoScreenShatter'),  # b308 recovery roll stop + new roll/hit sounds
            ('b307_boss', 1600, 900, 220, '-ZoogiStoryTest -ZoogiStoryMission=c2_m4 -ZoogiBossHP=15 -ZoogiNoScreenShatter'),  # b307 BOSS HUNT vs Dracoria (boss spawn fix)
            ('b306_boss', 1600, 900, 220, '-ZoogiStoryTest -ZoogiStoryMission=c2_m4 -ZoogiBossHP=25 -ZoogiNoScreenShatter'),  # b306 BOSS HUNT vs Dracoria
            ('b305_brawl', 1600, 900, 120, '-ZoogiStoryTest -ZoogiNoScreenShatter'),  # b305 story hub: 10 cards incl. SEASON 2 VOYAGER
            ('b304_brawl', 1600, 900, 260, '-ZoogiStoryTest -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter'),  # b304 BRAWL: round 2 pure real time
            ('b303_brawl', 1600, 900, 260, '-ZoogiStoryTest -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter'),  # b303 BRAWL: round 1 turns -> round 2 real time
            ('b302_brawl', 1600, 900, 200, '-ZoogiStoryTest -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter'),  # b302 BRAWL polish
            ('b301_brawl', 1600, 900, 200, '-ZoogiStoryTest -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter'),  # b301 turn-based BRAWL stop: Dark Bolt, no orbs, top view, CPU guard/impulse
            ('b300_brawl', 1600, 900, 170, '-ZoogiStoryTest -ZoogiStoryMission=c6_m3 -ZoogiNoScreenShatter'),  # b300 BRAWL stop: Dark Bolt, top view, GUARD + IMPULSE
            ('b299_c6', 1600, 900, 200, '-ZoogiStoryTest -ZoogiStoryMission=c6_m1 -ZoogiNoScreenShatter'),  # b299 chapter 6 stop 1: four-way brawl at the Neon Circuit
            ('b297_end', 1600, 900, 120, '-ZoogiStoryTest -ZoogiNoScreenShatter'),  # b297 story hub: chapter 9 film now runs to the credits
            ('b296_films', 1600, 900, 120, '-ZoogiStoryTest -ZoogiNoScreenShatter'),  # b296 story hub: 9 chapter cards with WATCH FILM
            ('b295_skill', 1600, 900, 170, '-ZoogiStoryTest -ZoogiHumanTest -ZoogiStoryMission=c1_m2 -ZoogiNoScreenShatter'),  # b295 story skill stop: SUPERPOWER casts ENERGY SHOCKWAVE
            ('b294_hub', 1600, 900, 120, '-ZoogiStoryTest -ZoogiNoScreenShatter'),  # b294 story hub: anime chapters only
            ('b293_aim', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryMission=c1_m1 -ZoogiNoScreenShatter'),  # b293 TRAINING banner, aim only
            ('b293_item', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryMission=c2_m2 -ZoogiNoScreenShatter'),  # b293 item stop: ITEM shown, GUARD hidden
            ('b292_aim', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryMission=c1_m1 -ZoogiNoScreenShatter'),  # b292 aim-only stop: no skill/awaken/showtime/superpower/challenge
            ('b292_skill', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryMission=c1_m2 -ZoogiNoScreenShatter'),  # b292 skill stop
            ('b291_story', 1600, 900, 150, '-ZoogiStoryTest -ZoogiNoScreenShatter'),  # b291 story without music
            ('b290_ch2', 1600, 900, 160, '-ZoogiStoryTest -ZoogiStoryMission=c2_m1 -ZoogiNoScreenShatter'),  # b290 chapter 2 stop
            ('b290_ch3', 1600, 900, 160, '-ZoogiStoryTest -ZoogiStoryMission=c3_m2 -ZoogiNoScreenShatter'),  # b290 chapter 3 stop
            ('b289_story', 1600, 900, 160, '-ZoogiStoryTest -ZoogiNoScreenShatter'),  # b289 chapter 1 anime stop
            ('b289_skill', 1600, 900, 160, '-ZoogiStoryTest -ZoogiStoryMission=c1_m2 -ZoogiNoScreenShatter'),  # b289 story skill in hand
            ('b275_match', 1948, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=60 -ZoogiFilmName=b275_match'),  # b275 CPU bubble position
            ('b274_hotorb', 1948, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiParty=2 -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=120 -ZoogiFilmName=b274_hotorb'),  # b274 hot orb toucher
            ('b274_rush', 1948, 900, 200, '-ZoogiAuto -ZoogiHumanTest -ZoogiParty=4 -ZoogiRaid -ZoogiRaidHP=25 -ZoogiArena=2 -ZoogiPlayers=3 -ZoogiRounds=4 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b274 boss rush chain (weak titans)
            ('b273_koth', 1948, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiParty=1 -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=120 -ZoogiFilmName=b273_koth'),  # b273 party mode
            ('b273_hotorb', 1948, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiParty=2 -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=120 -ZoogiFilmName=b273_hotorb'),  # b273 party mode
            ('b273_storm', 1948, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiParty=3 -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=120 -ZoogiFilmName=b273_storm'),  # b273 party mode
            ('b273_rush', 1948, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiParty=4 -ZoogiRaid -ZoogiArena=2 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=120 -ZoogiFilmName=b273_rush'),  # b273 party mode
            ('b273_trick', 1948, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiParty=5 -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=120 -ZoogiFilmName=b273_trick'),  # b273 party mode
            ('b273_front', 1948, 900, 90, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b273 play styles
            ('b272s_grapple_hook', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=grapple_hook -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b272 new skill
            ('b272s_bounce_pad', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=bounce_pad -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b272 new skill
            ('b272s_hex', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=hex -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b272 new skill
            ('b272s_tether', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=tether -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b272 new skill
            ('b272s_decoy', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=decoy -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b272 new skill
            ('b272s_edge_save', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=edge_save -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoLoadScreen'),  # b272 new skill
            ('b272_front', 1948, 900, 90, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b272 skills tab
            ('b271_raid', 1948, 900, 190, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiNoLoadScreen -ZoogiArena=2 -ZoogiPlayers=3 -ZoogiRounds=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=160 -ZoogiFilmName=b271_raid'),  # b271 rescue, combo, MVP
            ('b271_match', 1948, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b271 element bonus check
            ('b270_match', 1948, 900, 170, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=140 -ZoogiFilmName=b270_match'),  # b270 KO cam framing
            ('b269_match', 1948, 900, 170, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=140 -ZoogiFilmName=b269_match'),  # b269 KO cam, crystals, combo badge
            ('b269_raid', 1948, 900, 190, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiNoLoadScreen -ZoogiArena=2 -ZoogiPlayers=3 -ZoogiRounds=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=160 -ZoogiFilmName=b269_raid'),  # b269 raid orb volley
            ('b268_match', 1948, 900, 170, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=140 -ZoogiFilmName=b268_match'),  # b268 spectacle: KO moment, shot cam, chain rings, final round
            ('b268_raid', 1948, 900, 190, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiNoLoadScreen -ZoogiArena=2 -ZoogiPlayers=3 -ZoogiRounds=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=5 -ZoogiFilmLen=160 -ZoogiFilmName=b268_raid'),  # b268 raid playtest (Evan: learn how to increase combat)
            ('b267_awaken', 1948, 900, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiShowtimeTest -ZoogiAwakenBall=Blue -ZoogiFilm -ZoogiFilmAwaken=11 -ZoogiFilmMaxClips=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3'),  # b267 Awaken camera
            ('b267_match', 1948, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiReactShots -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=6 -ZoogiFilmLen=40 -ZoogiFilmName=b267_match'),  # b267 crowd + HUD
            ('b266_chest', 1948, 900, 80, '-ZoogiFrontTest -ZoogiChestTest -ZoogiNoScreenShatter'),  # b266 straight chest rows
            ('b266_front', 1948, 900, 90, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b266 menus overlap check
            ('b266_awaken', 1948, 900, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiShowtimeTest -ZoogiAwakenBall=Blue -ZoogiFilm -ZoogiFilmAwaken=11 -ZoogiFilmMaxClips=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3'),  # b266 Awaken cinematic via SHOWTIME
            ('b266_match', 1948, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiReactShots -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=6 -ZoogiFilmLen=50 -ZoogiFilmName=b266_match'),  # b266 meadow crowd + HUD
            ('b265_chest', 1948, 900, 80, '-ZoogiFrontTest -ZoogiChestTest -ZoogiNoScreenShatter'),  # b265 chest cards, iPhone aspect
            ('b265_front', 1948, 900, 90, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b265 menu tour, iPhone aspect (overlap check)
            ('b265_awaken', 1948, 900, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiShowtimeTest -ZoogiAwakenBall=Blue -ZoogiFilm -ZoogiFilmAwaken=11 -ZoogiFilmMaxClips=1 -ZoogiNoScreenShatter -ZoogiNoLoadScreen -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3'),  # b265 Awaken cinematic with HUD
            ('b265_match', 1948, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiReactShots -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=6 -ZoogiFilmLen=60 -ZoogiFilmName=b265_match'),  # b265 gameplay HUD + banners
            ('b264_htl', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiShooter=1 -ZoogiRoyaleBotHuman -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=10 -ZoogiFilmLen=18 -ZoogiFilmName=b264_shooter'),  # b264 aim zoom + recoil
            ('b249_hero', 1600, 900, 120, '-ZoogiNoSplash -ZoogiNoTutorial -ZoogiNoScreenShatter -ZoogiVoyLevel=1 -ZoogiVoyShots=C:/dev/proofs/p5_style/b249_hero'),
            ('win_demo2', 1600, 900, 480, '-ZoogiAuto -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoTutorial -ZoogiNoScreenShatter -ZoogiNoSplash -ZoogiFilm -ZoogiFilmMaxClips=14'),  # b247 Evan: demo of Claude winning
            ('b247_cover', 1600, 900, 120, '-ZoogiNoSplash -ZoogiNoTutorial -ZoogiNoScreenShatter -ZoogiVoyLevel=3 -ZoogiVoyPadTest -ZoogiVoyShots=C:/dev/proofs/p5_style/b247_cover'),
            ('win_demo', 1600, 900, 300, '-ZoogiAuto -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoTutorial -ZoogiNoScreenShatter -ZoogiNoSplash'),  # Evan: demo of Claude winning (P1 = CPU brain)
            ('b246_padui', 1600, 900, 90, '-ZoogiNoSplash -ZoogiNoTutorial -ZoogiNoScreenShatter -ZoogiVoyLevel=1 -ZoogiVoyPadTest'),
            ('b246_pad', 1600, 900, 130, '-ZoogiNoSplash -ZoogiNoTutorial -ZoogiNoScreenShatter -ZoogiVoyLevel=1 -ZoogiVoyPadTest -ZoogiVoyShots=C:/dev/proofs/p5_style/b246_pad'),  # b246 touch pad + Zoogi hero
            ('voy_wave', 1600, 900, 120, '-ZoogiNoSplash -ZoogiNoTutorial -ZoogiNoScreenShatter -ZoogiVoyLevel=1 -ZoogiVoyShots=C:/dev/proofs/p5_style/voy_wave'),  # Nov 11 voyager port
            ('voy_ai', 1600, 900, 120, '-ZoogiNoSplash -ZoogiNoTutorial -ZoogiNoScreenShatter -ZoogiVoyLevel=2 -ZoogiVoyShots=C:/dev/proofs/p5_style/voy_ai'),  # Nov 11 voyager port
            ('voy_city', 1600, 900, 120, '-ZoogiNoSplash -ZoogiNoTutorial -ZoogiNoScreenShatter -ZoogiVoyLevel=3 -ZoogiVoyShots=C:/dev/proofs/p5_style/voy_city'),  # Nov 11 voyager port
            ('b245_pip', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiWallPipTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoTutorial -ZoogiFilm -ZoogiFilmMaxClips=4'),
            ('b245_pip_port', 720, 1280, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiWallPipTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoTutorial -ZoogiFilm -ZoogiFilmMaxClips=4'),
            ('b244_cpu', 1600, 900, 150, '-ZoogiAuto -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoTutorial -ZoogiAllSkills -ZoogiFilm -ZoogiFilmMaxClips=6'),  # b244 CPU earth block
            ('b243_dark', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiDarkArena -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiNoTutorial'),  # b243 dark arena + no arches
            ('b241_menu', 1600, 900, 100, '-ZoogiP5MenuTest'),
            ('b241_voy', 1600, 900, 200, '-ZoogiP5MenuTest -ZoogiVoySelTest'),
            ('b239_front', 1600, 900, 75, '-ZoogiFrontTest -ZoogiNoScreenShatter'),
            ('b239_live', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiAwardBannerTest -ZoogiWallCineAlways -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=4 -ZoogiNoScreenShatter -ZoogiNoTutorial -ZoogiFilm -ZoogiFilmMaxClips=8'),
            ('b238_front', 1600, 900, 75, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b238 Grok-style inventory
            ('b238_front_port', 720, 1280, 75, '-ZoogiFrontTest -ZoogiNoScreenShatter'),
            ('b238_live', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiAwardBannerTest -ZoogiWallCineAlways -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=4 -ZoogiNoScreenShatter -ZoogiNoTutorial -ZoogiFilm -ZoogiFilmMaxClips=8'),  # b238 live cine triggers + award banner
            ('b237_meadow', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiArenaShots -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmRoll=8 -ZoogiFilmMaxClips=2'),  # b237 Meadow villages
            ('b237_htl', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiShooter=1 -ZoogiShooterDashTest -ZoogiRoyaleBotHuman -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=10 -ZoogiFilmLen=18 -ZoogiFilmName=hold_the_line'),  # b237 shooter on Meadow
            ('b236_htl', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiShooter=1 -ZoogiShooterDashTest -ZoogiRoyaleBotHuman -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=10 -ZoogiFilmLen=18 -ZoogiFilmName=hold_the_line'),  # b236 Tripo head + crystals + ball dash
            ('b236_tdm', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiShooter=3 -ZoogiTdmGoal=6 -ZoogiRoyaleBotHuman -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=12 -ZoogiFilmLen=14 -ZoogiFilmName=team_deathmatch'),  # b236 Tripo heads on the squads
            ('b236_story', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryMission=m5_line -ZoogiNoScreenShatter'),  # b236 smaller head
            ('b235_htl', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiShooter=1 -ZoogiRoyaleBotHuman -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=12 -ZoogiFilmLen=16 -ZoogiFilmName=hold_the_line'),  # b235 Zoogi-look hero vs Void Hollows
            ('b235_tdm', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiShooter=3 -ZoogiTdmGoal=6 -ZoogiRoyaleBotHuman -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=12 -ZoogiFilmLen=14 -ZoogiFilmName=team_deathmatch'),  # b235 Zoogi-look squads
            ('b235_cine', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiWallCineTour -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoTutorial -ZoogiFilm -ZoogiFilmMaxClips=2'),  # b235 Zoogi-look fighters close up
            ('b235_story', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryMission=m5_line -ZoogiNoScreenShatter'),  # b235 EPISODE 5 mission
            ('b234_htl', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiShooter=1 -ZoogiRoyaleBotHuman -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=12 -ZoogiFilmLen=16 -ZoogiFilmName=hold_the_line'),  # b234 HOLD THE LINE
            ('b234_sroyale', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiShooter=2 -ZoogiRoyaleBotHuman -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=12 -ZoogiFilmLen=14 -ZoogiFilmName=shooter_royale'),  # b234 SHOOTER ROYALE
            ('b234_tdm', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiShooter=3 -ZoogiTdmGoal=6 -ZoogiRoyaleBotHuman -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=12 -ZoogiFilmLen=14 -ZoogiFilmName=team_deathmatch'),  # b234 TEAM DEATHMATCH
            ('b233_royale2', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiRoyaleOld -ZoogiRoyaleBotHuman -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=18 -ZoogiFilmLen=14 -ZoogiFilmName=royale_hero'),  # b233 Voyager royale hero (pure royale)
            ('b233_cine', 1600, 900, 130, '-ZoogiAuto -ZoogiHumanTest -ZoogiWallCineTour -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoTutorial -ZoogiFilm -ZoogiFilmMaxClips=8'),  # b233 cine with Voyager fighters
            ('b233_royale', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiRoyaleBotHuman -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=25 -ZoogiFilmLen=14 -ZoogiFilmName=royale_hero'),  # b233 Voyager royale hero
            ('b233_raid', 1600, 900, 170, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=gattling_turret -ZoogiTurretShot=5 -ZoogiRaid -ZoogiRaidHP=200 -ZoogiNoLoadScreen -ZoogiArena=5 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmRoll=9 -ZoogiFilmBoss=7 -ZoogiFilmMaxClips=6'),  # b233 tomb spider + raid crew + rocket turret FX
            ('b232_cine2', 1600, 900, 130, '-ZoogiAuto -ZoogiHumanTest -ZoogiWallCineTour -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoTutorial -ZoogiFilm -ZoogiFilmMaxClips=8'),  # b232 cine re-film
            ('b232_cine', 1600, 900, 130, '-ZoogiAuto -ZoogiHumanTest -ZoogiWallCineTour -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoTutorial -ZoogiFilm -ZoogiFilmMaxClips=8'),  # b232 cine on a clean screen
            ('b231_cine', 1600, 900, 130, '-ZoogiAuto -ZoogiHumanTest -ZoogiWallCineTour -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoTutorial -ZoogiFilm -ZoogiFilmMaxClips=8'),  # b231 cine v2
            ('b230_cine', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiWallCineTour -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiNoTutorial -ZoogiFilm -ZoogiFilmMaxClips=8'),  # b230 wall-smash cinematic, trigger options 1-6
            ('b230_crowd', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiCrowdCam -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=10 -ZoogiFilmLen=7 -ZoogiFilmName=crowd_signs'),  # b230 signs the right way up
            ('b229_rock', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiEarthSlamTest -ZoogiFilm -ZoogiFilmRock=2.6 -ZoogiFilmMaxClips=3 -ZoogiNoTutorial -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b229 FIRE BLAST default (option 4)
            ('b229_crowd', 1600, 900, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiCrowdCam -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=10 -ZoogiFilmLen=7 -ZoogiFilmName=crowd_signs'),  # b229 sign close-up
            ('b229_relay', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiRapidDashTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmRoll=9 -ZoogiFilmMaxClips=1'),  # b229 relay refunds
            ('b229_front', 1600, 900, 75, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b229 gold pill + chest items
            ('b228_crowd', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmRoll=8 -ZoogiFilmMaxClips=3'),  # b228 toon crowd + signs
            ('b228_relay', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiRapidDashTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmRoll=9 -ZoogiFilmMaxClips=1'),  # b228 ORB RELAY combo + slow-mo
            ('b228_front', 1600, 900, 75, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b228 chest items + ITEM tab
            ('b227_front', 1600, 900, 75, '-ZoogiFrontTest -ZoogiNoScreenShatter'),  # b227 item counts (option A)
            ('b226_relay', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiRapidDashTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmRoll=9 -ZoogiFilmMaxClips=1'),  # b226 ORB RELAY (was GATTLING RAPID)
            ('b225_lab', 1600, 900, 50, '-ZoogiAuto -ZoogiSoloTrain -ZoogiSkillLabTest -ZoogiLabOnly=gattling_turret -ZoogiArena=0 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmAt=12 -ZoogiFilmLen=9 -ZoogiFilmName=lab_turret'),  # b225 turret in the Skill Lab
            ('b224_dashv', 1600, 900, 100, '-ZoogiAuto -ZoogiHumanTest -ZoogiRapidDashTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmRoll=9 -ZoogiFilmMaxClips=2'),  # b224 dash film
            ('b224_dash', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiRapidDashTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmRoll -ZoogiFilmMaxClips=4'),  # b224 GATTLING RAPID dashes (test run starts on the human's roll)
            ('b223_turret', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=gattling_turret -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmRoll -ZoogiFilmMaxClips=6'),  # b223 turret: 10 shots
            ('b223_raidturret', 1600, 900, 170, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=gattling_turret -ZoogiRaid -ZoogiRaidHP=200 -ZoogiNoLoadScreen -ZoogiArena=2 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmRoll -ZoogiFilmMaxClips=6'),  # b223 turret shoots the raid boss
            ('b223_dash', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=gattling_beat -ZoogiRapidDashTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmRoll -ZoogiFilmMaxClips=6'),  # b223 GATTLING RAPID dashes
            ('b223_ammo', 1600, 900, 60, '-ZoogiFrontTest -ZoogiAmmoTour -ZoogiNoScreenShatter'),  # b223 inventory AMMO row
            ('b222_turret', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=gattling_turret -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmRoll -ZoogiFilmMaxClips=6'),  # b222 rocket turret in a match
            ('tr_turretopts2', 1280, 720, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoGuide -ZoogiFilm -ZoogiFilmNoUI -ZoogiDemoReel -ZoogiDemoTurret -ZoogiDemoTurretCamH=2000 -ZoogiFilmMaxClips=8 -ZoogiNoLoadScreen -ZoogiNoEarthEvents -ZoogiNoTutorial -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b221 turret options, wider top view
            ('b221_itemko2', 1600, 900, 240, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoLoadScreen -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=4 -ZoogiNoScreenShatter -ZoogiItemKOTest'),  # b221 item-KO crystals, long enough for P1's 2nd roll
            ('b221_itemko', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoLoadScreen -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=4 -ZoogiNoScreenShatter -ZoogiItemKOTest'),  # b221 item-KO crystals (test throws P2 off on P1's roll)
            ('tr_turretopts', 1280, 720, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoGuide -ZoogiFilm -ZoogiFilmNoUI -ZoogiDemoReel -ZoogiDemoTurret -ZoogiFilmMaxClips=8 -ZoogiNoLoadScreen -ZoogiNoEarthEvents -ZoogiNoTutorial -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b221 turret shot options 1-6, top view
            ('b220_itemko', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoLoadScreen -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=4 -ZoogiNoScreenShatter -ZoogiItemKOTest'),  # b220 item knockouts pay +2 crystals (test: every KO counts)
            ('b219_meadow', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiNoLoadScreen -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b219 Meadow robot titan back, Z medallion centre, no hub pillar
            ('b218_meadow', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiNoLoadScreen -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilm -ZoogiFilmBoss=7 -ZoogiFilmMaxClips=6 -ZoogiFilmName=b218_golem'),  # b218 rigged golem stone material
            ('b217_meadow', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiNoLoadScreen -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter -ZoogiFilmBoss=7 -ZoogiFilmMaxClips=5'),  # b217 rigged + animated Meadow golem, banners hidden on the boss cam
            ('b216_meadow', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiNoLoadScreen -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b216 Meadow golem original colour, whole body
            ('b215_meadow', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiNoLoadScreen -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b215 Meadow titan faces the centre
            ('b215_dark', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiNoLoadScreen -ZoogiDarkRealm -ZoogiArena=3 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b215 Dark Realm titan faces the centre
            ('b214_meadow', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiNoLoadScreen -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b214 purple stone golem = Meadow titan
            ('b214_dark', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiNoLoadScreen -ZoogiDarkRealm -ZoogiArena=3 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b214 crystal brute = Dark Realm titan
            ('b213_demo', 1280, 720, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiNoGuide -ZoogiFilm -ZoogiFilmNoUI -ZoogiDemoReel -ZoogiNoLoadScreen -ZoogiNoEarthEvents -ZoogiNoTutorial -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b213 previs reel: burnout roll, model fight, fly, rock smash
            ('b213_slam', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiEarthSlamTest -ZoogiNoLoadScreen -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b213 solid rock bends + side blast
            ('b213_wall', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiSkillTest -ZoogiSkillOnly=sapphire_wall -ZoogiShowEarthCol -ZoogiNoLoadScreen -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b213 skill wall solid (pink = the solid)
            ('b211_buddy', 1600, 900, 60, '-ZoogiFrontTest -ZoogiBuddyTest -ZoogiNoScreenShatter'),  # b211 Blue buddy on the home screen
            ('b211_first', 1600, 900, 230, '-ZoogiSplashTest -ZoogiTutorialTest -ZoogiHumanTest -ZoogiGuideAuto -ZoogiNoScreenShatter'),  # b211 splash -> guided first match -> home + Blue buddy
            ('home_clean', 1600, 900, 70, '-ZoogiFrontTest -ZoogiFrontClean -ZoogiNoScreenShatter'),  # b209 clean home background
            ('home_clean_p', 720, 1280, 30, '-ZoogiFrontTest -ZoogiFrontClean -ZoogiNoScreenShatter'),
            ('b208_ballers', 1600, 900, 70, '-ZoogiFrontTest -ZoogiBallerTour -ZoogiNoScreenShatter'),  # b208 Tripo Ballers 3D view
            ('b207_raid', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiLoadScreen -ZoogiRaid -ZoogiRaidHP=200 -ZoogiBossAttackTest -ZoogiArena=1 -ZoogiPlayers=3 -ZoogiRounds=4 -ZoogiNoScreenShatter'),  # b207 raid HUD A + D + loading E
            ('b207_classic', 1600, 900, 60, '-ZoogiAuto -ZoogiHumanTest -ZoogiLoadScreen -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b207 loading F
            ('b206_meadow', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b206 Tally Golem
            ('b203_dark', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiDarkRealm -ZoogiArena=3 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b203 dark realm map
            ('b202_turret', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiSkillTest -ZoogiSkillOnly=gattling_turret -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b202 Tripo turret
            ('raid_ch_armor', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiRaidChallenge=ARMOR -ZoogiArena=1 -ZoogiPlayers=3 -ZoogiRounds=4 -ZoogiNoScreenShatter'),  # b201
            ('raid_ch_bank', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=200 -ZoogiRaidChallenge=BANK -ZoogiArena=3 -ZoogiPlayers=3 -ZoogiRounds=4 -ZoogiNoScreenShatter'),  # b201
            ('b200_t', 1600, 900, 300, '-ZoogiAuto -ZoogiHumanTest -ZoogiEarthEventsTest -ZoogiDumpTall -ZoogiSkillTest -ZoogiSkillOnly=gattling_beat -ZoogiArena=1 -ZoogiPlayers=3 -ZoogiRounds=4 -ZoogiNoScreenShatter'),
            ('b200_d', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiEarthEventsTest -ZoogiDumpTall -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b200 poles dump + rapid circles
            ('b196_t', 1600, 900, 240, '-ZoogiAuto -ZoogiHumanTest -ZoogiEarthEventsTest -ZoogiSkillTest -ZoogiSkillOnly=gattling_turret+gattling_burst -ZoogiArena=1 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b196 turret + bolts + earth colliders
            ('b193_frozen', 1600, 900, 330, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=4 -ZoogiNoScreenShatter'),  # b193 dracoria vs snowman + old rocks
            ('b191_t2', 1600, 900, 170, '-ZoogiAuto -ZoogiHumanTest -ZoogiBossGrabTest -ZoogiSkillTest -ZoogiSkillOnly=gattling_beat+gattling_turret -ZoogiArena=3 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b191 grab + beat + turret
            ('b190_boss', 1600, 900, 330, '-ZoogiAuto -ZoogiHumanTest -ZoogiBossAngerTest -ZoogiSkillTest -ZoogiSkillOnly=gattling_burst,gattling_beat,gattling_turret -ZoogiArena=3 -ZoogiPlayers=3 -ZoogiRounds=5 -ZoogiNoScreenShatter'),  # b190 boss + gattling
            ('gattling_test', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiGattlingTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b182 SHOWTIME
            ('gattling_port', 720, 1280, 70, '-ZoogiAuto -ZoogiHumanTest -ZoogiGattlingTest -ZoogiArena=1 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b182 SHOWTIME portrait
            ('react_closeup', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiFunTest -ZoogiReactShots -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b181 attacker close-ups
            ('meadow_build', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiBuildingTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b180 building blast
            ('meadow_stands', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiStandsTest -ZoogiArena=0 -ZoogiPlayers=3 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b180 bleacher crowd
            ('earth_frozen', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiEarthEventsTest -ZoogiNoDragonIntro -ZoogiArena=1 -ZoogiPlayers=3 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b180 earth events
            ('raid_frozen', 1600, 900, 150, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=60 -ZoogiArena=1 -ZoogiPlayers=3 -ZoogiRounds=4 -ZoogiNoScreenShatter'),  # b179 heart crystal
            ('raid_test', 1600, 900, 360, '-ZoogiAuto -ZoogiHumanTest -ZoogiRaid -ZoogiRaidHP=90 -ZoogiArena=3 -ZoogiPlayers=3 -ZoogiRounds=10 -ZoogiNoScreenShatter'),
            ('royale_mix', 1600, 900, 420, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiRoyaleBotHuman -ZoogiRounds=4 -ZoogiMixActionSec=20 -ZoogiPlayers=4 -ZoogiNoScreenShatter'),
            ('boss_meadow', 1600, 900, 55, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiBossAttackTest -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=1'),
            ('boss_frozen', 1600, 900, 55, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiBossAttackTest -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=1'),
            ('boss_volcano', 1600, 900, 55, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiBossAttackTest -ZoogiArena=2 -ZoogiPlayers=2 -ZoogiRounds=1'),
            ('boss_arabian', 1600, 900, 55, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiBossAttackTest -ZoogiArena=4 -ZoogiPlayers=2 -ZoogiRounds=1'),
            ('boss_tomb', 1600, 900, 55, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiBossAttackTest -ZoogiArena=5 -ZoogiPlayers=2 -ZoogiRounds=1'),
            ('boss_neon', 1600, 900, 55, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiBossAttackTest -ZoogiArena=6 -ZoogiPlayers=2 -ZoogiRounds=1'),
            ('boss_test', 1600, 900, 150, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiBossAttackTest -ZoogiArena=3 -ZoogiPlayers=2 -ZoogiRounds=3'),
            ('skydive_test', 1600, 900, 70, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiSkyDiveTest -ZoogiArena=3 -ZoogiPlayers=2 -ZoogiRounds=2'),
            ('item_test', 1600, 900, 70, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiItemTest -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=2'),
            ('stands_test', 1600, 900, 60, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiStandsTest -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=2'),
            ('hand_test', 1600, 900, 60, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiTestHand=water_cannon,ice_wall,wolf_pack -ZoogiArena=4 -ZoogiNoScreenShatter'),
            ('hand_wide', 1792, 828, 60, '-ZoogiAuto -ZoogiHumanTest -ZoogiSoloTrain -ZoogiTestHand=water_cannon,ice_wall,wolf_pack -ZoogiArena=4 -ZoogiNoScreenShatter'),  # b119b: iPhone landscape aspect
            ('cpu_smart', 1600, 900, 130, '-ZoogiAuto -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=3 -ZoogiNoScreenShatter'),  # b124 CPU brain
            ('cine_land', 1600, 900, 50, '-ZoogiAuto -ZoogiHumanTest -ZoogiCineDragTest -ZoogiArena=4 -ZoogiPlayers=2 -ZoogiNoScreenShatter'),  # b125 drag-back push-in (b19c: dist 1150 -> 681, fov 84 -> 72)
            ('card_art', 1200, 1000, 75, '-ZoogiAuto -ZoogiSoloTrain -ZoogiCardArtShoot -ZoogiNoHUD -ZoogiArena=7 -ZoogiNoScreenShatter'),  # b138 card art studio
            ('cosmos_boss', 1792, 828, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b136 the cosmos boss watcher
            ('volcano_meteors', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiArena=2 -ZoogiPlayers=2 -ZoogiRounds=3 -ZoogiVolcanoMeteorsTest -ZoogiNoScreenShatter'),  # b139 volcano meteor event
            ('cosmic_markers', 1600, 900, 170, '-ZoogiAuto -ZoogiArena=3 -ZoogiPlayers=2 -ZoogiRounds=4 -ZoogiNoScreenShatter'),  # b129 purple markers from round 2, growing
            ('anc_classic', 1600, 900, 150, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiAncientClassic -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiRounds=2'),  # b162 v15 ring
            ('court_match', 1600, 900, 120, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiArena=7 -ZoogiPlayers=2 -ZoogiRounds=2'),  # b163 league court
            ('mapshot_training', 1600, 900, 80, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=7 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiMapShot -ZoogiNoHUD -ZoogiShowcaseWait=12'),  # b165 story stop 1 tile
            ('chest_land', 1600, 900, 80, '-ZoogiFrontTest -ZoogiChestTest -ZoogiNoScreenShatter'),  # b166 chest shows
            ('chest_port', 720, 1280, 80, '-ZoogiFrontTest -ZoogiChestTest -ZoogiNoScreenShatter'),  # b166 chest shows (portrait)
            ('story_final', 1600, 900, 170, '-ZoogiStoryTest -ZoogiStoryMission=m1_final -ZoogiNoScreenShatter'),  # b166 2v2 story on classic
            ('story_dunes', 1600, 900, 170, '-ZoogiStoryTest -ZoogiStoryMission=m2_dunes -ZoogiNoScreenShatter'),  # b166 2v2 story on classic
            ('crush_test', 1600, 900, 80, '-ZoogiAuto -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=1 -ZoogiFeelLog -ZoogiNoScreenShatter'),  # b166 crush hit sounds (log)
            ('dev_land', 1600, 900, 70, '-ZoogiAuto -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=4 -ZoogiDevAuto -ZoogiNoScreenShatter'),  # dev mode check
            ('dev_iphone', 592, 1280, 70, '-ZoogiAuto -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=4 -ZoogiDevAuto -ZoogiNoScreenShatter'),  # dev mode check (phone)
            ('dev_menu', 1600, 900, 70, '-ZoogiAuto -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=4 -ZoogiDevAuto -ZoogiDevMenuTest -ZoogiNoScreenShatter'),  # b167 dev mode via the pause menu path (unlocked)
            ('dev_menu_pin', 592, 1280, 60, '-ZoogiAuto -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=4 -ZoogiDevAuto -ZoogiDevMenuTest -ZoogiNoScreenShatter -ZoogiDevLockedTest'),  # b167 locked device -> PIN pad
            ('dev_nopin', 592, 1280, 60, '-ZoogiAuto -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=4 -ZoogiDevAuto -ZoogiDevMenuTest -ZoogiNoScreenShatter'),  # b168 no PIN
            ('modes_land', 1600, 900, 40, '-ZoogiP5MenuTest -ZoogiP5AllModes'),  # b170 every mode card
            ('modes_port', 720, 1280, 40, '-ZoogiP5MenuTest -ZoogiP5AllModes'),  # b170 every mode card (phone)
            ('ko_now', 1600, 900, 120, '-ZoogiAuto -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiKOShow -ZoogiKOLine -ZoogiNoScreenShatter'),  # b171 KO example: today
            ('ko_new', 1600, 900, 120, '-ZoogiAuto -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiKOShow -ZoogiKOLine -ZoogiFlightCap=300 -ZoogiFallOut=300 -ZoogiRollPitch=60 -ExecCmds="zoogi.Cam.AimPitch 32" -ZoogiNoScreenShatter'),  # b171 KO example: 3 m + tilted camera
            ('ko_new_p', 592, 1280, 120, '-ZoogiAuto -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiKOShow -ZoogiKOLine -ZoogiFlightCap=300 -ZoogiFallOut=300 -ZoogiRollPitch=60 -ExecCmds="zoogi.Cam.AimPitch 32" -ZoogiNoScreenShatter'),  # b171 KO example phone
            ('trick_iphone', 592, 1280, 40, '-ZoogiTrickTest -ZoogiNoScreenShatter'),  # b171 trick pop fill

            ('trick_land', 1600, 900, 40, '-ZoogiTrickTest -ZoogiNoScreenShatter'),

            ('ko_shake', 1600, 900, 120, '-ZoogiAuto -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiKOShow -ZoogiKOLine -ZoogiNoScreenShatter'),  # b171 KO at edge + blast shake
            ('meadow_shots', 1600, 900, 120, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),  # b171e meadow ref rim + stands
            ('hud_land', 1600, 900, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiArenaHUDTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b171d big badges
            ('hud_iphone', 592, 1280, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiArenaHUDTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter'),
            ('hud_iphone2', 592, 1280, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiArenaHUDTest -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),
            ('weather_meadow', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiWeather -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b172 weather + marble finder
            ('weather_frozen', 592, 1280, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiWeather -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),
            ('weather_volc', 1600, 900, 110, '-ZoogiAuto -ZoogiHumanTest -ZoogiWeather -ZoogiArena=2 -ZoogiPlayers=2 -ZoogiRounds=3 -ZoogiNoScreenShatter'),
            ('guide_tap', 592, 1280, 40, '-ZoogiAuto -ZoogiHumanTest -ZoogiGuideTest -ZoogiGuideTap -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b176d waits for a tap
            ('guide_port', 592, 1280, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiGuideTest -ZoogiArena=0 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b172e trainer guide
            ('guide_land', 1600, 900, 90, '-ZoogiAuto -ZoogiHumanTest -ZoogiGuideTest -ZoogiArena=1 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),
            ('crash_port', 592, 1280, 85, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiFunTest -ZoogiClashTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2'),  # clash loser smash
            ('boss_volc', 1600, 900, 100, '-ZoogiAuto -ZoogiBossAlways -ZoogiArena=2 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),  # b175b stone golem magma titan
            ('boss_volc_p', 592, 1280, 100, '-ZoogiAuto -ZoogiBossAlways -ZoogiArena=2 -ZoogiPlayers=2 -ZoogiRounds=2 -ZoogiNoScreenShatter'),

            ('story_spar', 1600, 900, 150, '-ZoogiStoryTest -ZoogiStoryMission=m1_spar -ZoogiNoScreenShatter'),  # Evan 12:57 ep1 practice field review
            ('story_neon', 1600, 900, 170, '-ZoogiStoryTest -ZoogiStoryMission=m3_neon -ZoogiNoScreenShatter'),  # b151 classic Blackout Brawl + EP3 film P2
            ('story_ep3', 1600, 900, 170, '-ZoogiStoryTest -ZoogiStoryMission=m3_tavi -ZoogiNoScreenShatter'),  # b132 EP3 films
            ('skill_lab_frozen', 900, 1600, 75, '-ZoogiAuto -ZoogiSoloTrain -ZoogiSkillLabTest -ZoogiArena=1 -ZoogiNoScreenShatter'),
            ('parry_land', 1600, 900, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiFunTest -ZoogiParryShieldTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter'),
            ('shift_frozen', 1600, 900, 120, '-ZoogiAuto -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=4 -ZoogiStageShiftTest -ZoogiVortexTest -ZoogiNoScreenShatter'),
            ('front_land', 1600, 900, 75, '-ZoogiFrontTest -ZoogiNoScreenShatter'),
            ('front_port', 720, 1280, 75, '-ZoogiFrontTest -ZoogiNoScreenShatter'),
            ('front_iphone', 592, 1280, 75, '-ZoogiFrontTest -ZoogiNoScreenShatter'),
            ('turn_iphone', 592, 1280, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiGuideTest -ZoogiRedirectTest -ZoogiDuelTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter'),
            ('turn_land', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiGuideTest -ZoogiRedirectTest -ZoogiDuelTest -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter'),
            ('classic_iphone', 592, 1280, 80, '-ZoogiAuto -ZoogiHumanTest -ZoogiFunTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiNoScreenShatter'),
            ('anc_motion', 1600, 900, 120, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiRoyaleBotHuman -ZoogiRoyaleFrames -ZoogiRoyaleFrameHz=10 -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter'),
            ('shift_classic', 1600, 900, 110, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiStageShiftTest -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=4'),
            ('shift_royale', 1600, 900, 75, '-ZoogiAuto -ZoogiHumanTest -ZoogiRoyale -ZoogiRoyaleBotHuman -ZoogiRoyaleFrames -ZoogiRoyaleFrameHz=1 -ZoogiStageShiftTest -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiNoScreenShatter'),
            ('menu_tour', 1600, 900, 90, '-ZoogiMenuTour=C:/dev/proofs/p5_style/menu_tour_shots'),
            ('map_meadow', 1600, 900, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),
            ('map_frozen', 1600, 900, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),
            ('map_volcanic', 1600, 900, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=2 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),
            ('map_cosmic', 1600, 900, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),
            ('map_arabian', 1600, 900, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),
            ('map_tomb', 1600, 900, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=5 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),
            ('map_neon', 1600, 900, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=6 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),
            ('pmap_meadow', 720, 1280, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=0 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),  # b120 portrait map art
            ('pmap_frozen', 720, 1280, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),  # b120 portrait map art
            ('pmap_volcanic', 720, 1280, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=2 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),  # b120 portrait map art
            ('pmap_cosmic', 720, 1280, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=3 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),  # b120 portrait map art
            ('pmap_arabian', 720, 1280, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=4 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),  # b120 portrait map art
            ('pmap_tomb', 720, 1280, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=5 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),  # b120 portrait map art
            ('pmap_neon', 720, 1280, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=6 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),  # b120 portrait map art
            ('pmap_ancient', 720, 1280, 140, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=9 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),  # b161 Evan 12:43 'update map image'
            ('pmap_teaser', 720, 1280, 95, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiArena=8 -ZoogiPlayers=4 -ZoogiRounds=2 -ZoogiArenaShots -ZoogiNoHUD -ZoogiShowcaseWait=10'),  # b120 portrait map art
            ('p5cmd_land', 1600, 900, 75, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2'),
            ('p5cmd_port', 720, 1280, 75, '-ZoogiAuto -ZoogiNoScreenShatter -ZoogiHumanTest -ZoogiP5CmdTest -ZoogiArena=1 -ZoogiPlayers=4 -ZoogiRounds=2'))
    for runname, rx, ry, secs, extra in runs:
        if ONLY and runname not in ONLY.split(','): continue
        d = os.path.join(shots, runname); os.makedirs(d, exist_ok=True)
        for f in os.listdir(d):
            try: os.remove(os.path.join(d, f))
            except Exception: pass
        args = '"%s\\Engine\\Binaries\\Win64\\UnrealEditor.exe" "%s" -game -windowed -ResX=%d -ResY=%d -WinX=200 -WinY=40 -ZoogiShots=%s %s -log -abslog=C:\\dev\\ios\\p5_%s.log -nosplash' % (UE, P, rx, ry, d, extra, runname)
        try:  # b361: the editor's saved window size (WindowsEditor GameUserSettings) wins over -ResX/-ResY - set it per run
            import re as _re
            _g = r'C:\dev\ZoogiRollUnreal-p5style\Saved\Config\WindowsEditor\GameUserSettings.ini'
            _t = open(_g).read()
            for _k, _v in (('ResolutionSizeX', rx), ('ResolutionSizeY', ry), ('LastUserConfirmedResolutionSizeX', rx), ('LastUserConfirmedResolutionSizeY', ry)):
                _t = _re.sub(r'(?m)^%s=\d+' % _k, '%s=%d' % (_k, _v), _t)
            open(_g, 'w').write(_t)
        except Exception: pass
        status('RUN_' + runname)
        subprocess.Popen(args, shell=True)
        time.sleep(secs)
        subprocess.run('taskkill /F /IM UnrealEditor.exe', shell=True, capture_output=True)
        time.sleep(5)
    status('RUNS_DONE')
try: os.remove('C:/dev/unreal.lock')
except Exception: pass
try:
    0 and subprocess.Popen([UE + r'\Engine\Binaries\Win64\UnrealEditor.exe', r'C:\dev\ZoogiRollUnreal-combined\ZoogiRoll.uproject'], creationflags=0x00000008 | 0x00000200, close_fds=True)
    status('EDITOR_REOPENED')
except Exception as e: status('EDITOR_REOPEN_FAIL %r' % e)
status('DONE')
