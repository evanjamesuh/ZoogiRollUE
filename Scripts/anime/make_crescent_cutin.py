# b360 (Evan): CRESCENT SLASH duel cut-in from his picture SourceArt/Anime/crescent_cutin_src.png -> Content/Anime/Movies/Anime_Any_Any_CrescentSlash_01.mp4
# 2.4 s @ 24 fps, 1280x720: push-in, a white/cyan crescent sweeps across, flash + shake + red pulse on the hit, speed lines, title plate.
import sys, os, math, subprocess, numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
R = sys.argv[1]  # project root
src = Image.open(os.path.join(R, 'SourceArt/Anime/crescent_cutin_src.png')).convert('RGB')
font = ImageFont.truetype(os.path.join(R, 'Content/Data/Fonts/Bangers-Regular.ttf'), 132)
W, H, FPS, N = 1280, 720, 24, 58
out = os.path.join(R, 'Content/Anime/Movies/Anime_Any_Any_CrescentSlash_01.mp4')
tmp = out[:-4] + '.tmp.mp4'
def ease(x): x = max(0.0, min(1.0, x)); return 1 - (1 - x) ** 3
rng = np.random.default_rng(7)
lines = [(rng.uniform(0, 2 * math.pi), rng.uniform(0.55, 1.0)) for _ in range(70)]
p = subprocess.Popen(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', str(FPS), '-i', '-',
                      '-c:v', 'libx264', '-preset', 'veryfast', '-crf', '18', '-pix_fmt', 'yuv420p', '-movflags', '+faststart', tmp], stdin=subprocess.PIPE)
for f in range(N):
    t = f / FPS
    hit = 0.55
    z = 1.06 + 0.10 * t / 2.4 + (0.08 * math.exp(-(t - hit) * 9) if t >= hit else 0.0)
    sh = (rng.uniform(-1, 1, 2) * 26 * math.exp(-(t - hit) * 6)) if t >= hit else np.zeros(2)
    sw, shh = int(W * z), int(H * z)
    im = src.resize((sw, shh), Image.LANCZOS)
    x0 = (sw - W) // 2 + int(sh[0]); y0 = (shh - H) // 2 + int(sh[1])
    fr = im.crop((x0, y0, x0 + W, y0 + H))
    if t < hit: fr = Image.blend(Image.new('RGB', (W, H), (8, 4, 20)), fr, 0.35 + 0.65 * ease(t / hit))
    ov = Image.new('RGBA', (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(ov)
    # speed lines from the centre after the hit
    if t >= hit:
        k = math.exp(-(t - hit) * 1.4)
        for a, r0 in lines:
            r1 = r0 * 900; cx, cy = W / 2, H / 2
            d.line([(cx + math.cos(a) * r1 * 0.45, cy + math.sin(a) * r1 * 0.45), (cx + math.cos(a) * 1500, cy + math.sin(a) * 1500)], fill=(255, 255, 255, int(150 * k)), width=3)
    # the crescent: a thick white arc with a cyan rim sweeping from upper-left to lower-right
    sweep = ease((t - 0.12) / 0.40)
    if t > 0.10:
        fade = 1.0 if t < hit + 0.25 else max(0.0, 1 - (t - hit - 0.25) / 0.6)
        box = [-200, -640, W + 200, 520]
        a1 = 168; a0 = 168 - 150 * sweep
        for wdt, col in ((90, (60, 200, 255)), (56, (190, 240, 255)), (24, (255, 255, 255))):
            d.arc(box, a0, a1, fill=col + (int(255 * fade),), width=wdt)
    fr = Image.alpha_composite(fr.convert('RGBA'), ov.filter(ImageFilter.GaussianBlur(1.2)))
    # red pulse + white flash on the hit
    if t >= hit:
        fl = math.exp(-(t - hit) * 10)
        fr = Image.blend(fr, Image.new('RGBA', (W, H), (255, 255, 255, 255)), min(0.95, fl))
        rp = 0.18 * math.exp(-(t - hit) * 4)
        fr = Image.blend(fr, Image.new('RGBA', (W, H), (255, 40, 60, 255)), rp)
    # title plate
    if t >= 0.8:
        k = ease((t - 0.8) / 0.22)
        tl = Image.new('RGBA', (W, H), (0, 0, 0, 0)); td = ImageDraw.Draw(tl)
        txt = 'CRESCENT SLASH!'; tw = td.textlength(txt, font=font)
        px = -900 + (W / 2 - tw / 2 - 60 + 900) * k; py = H - 230
        pw, ph = tw + 120, 170
        td.polygon([(px + 40 + 10, py + 10), (px + pw + 10, py + 10), (px + pw - 40 + 10, py + ph + 10), (px + 10, py + ph + 10)], fill=(10, 6, 20, 230))
        td.polygon([(px + 40, py), (px + pw, py), (px + pw - 40, py + ph), (px, py + ph)], fill=(255, 30, 150, 255))
        td.polygon([(px + 52, py + 10), (px + pw - 12, py + 10), (px + pw - 50, py + ph - 10), (px + 14, py + ph - 10)], fill=(40, 16, 90, 255))
        td.text((px + 60, py + 12), txt, font=font, fill=(255, 255, 255, 255), stroke_width=6, stroke_fill=(10, 6, 20, 255))
        fr = Image.alpha_composite(fr, tl)
    p.stdin.write(fr.convert('RGB').tobytes())
p.stdin.close(); rc = p.wait()
if rc == 0: os.replace(tmp, out); print('ok', out)
else: print('ffmpeg rc', rc)
