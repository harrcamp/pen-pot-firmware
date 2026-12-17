"""Approval screens: a request from Claude Code on the 128 x 296 portrait e-ink, 4 greys."""
from PIL import Image, ImageDraw, ImageFont
import sys, os
OUT = sys.argv[1]; S = 4; W, H = 128, 296
F = "/usr/share/fonts/opentype/inter/"
MONO = "/usr/share/fonts/truetype/jetbrains-mono/JetBrainsMono-Medium.ttf"
def font(px, w="Bold"): return ImageFont.truetype(F + f"Inter-{w}.otf", int(px * S))
def mono(px): return ImageFont.truetype(MONO if os.path.exists(MONO) else "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", int(px * S))
def canvas(): im = Image.new("L", (W * S, H * S), 255); return im, ImageDraw.Draw(im)
def q(im): return im.resize((W, H), Image.LANCZOS).point(lambda v: (0, 85, 170, 255)[min(3, int(round(v / 85)))])
def hline(d, y, x0=6, x1=W - 6, w=1): d.rectangle([x0 * S, y * S, x1 * S, (y + w) * S - 1], fill=0)
def wrap(d, text, f, width):
    lines, cur = [], ""
    for word in text.split(" "):
        t = (cur + " " + word).strip()
        if d.textlength(t, font=f) <= width * S: cur = t
        else:
            if cur: lines.append(cur)
            while d.textlength(word, font=f) > width * S:      # break long tokens (paths, URLs)
                k = len(word)
                while d.textlength(word[:k], font=f) > width * S: k -= 1
                lines.append(word[:k]); word = word[k:]
            cur = word
    if cur: lines.append(cur)
    return lines
def btn(d, x, y, filled, r=4.2):
    box = [(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S]
    d.ellipse(box, fill=0 if filled else 255, outline=0, width=int(1.2 * S))

def request(idx, count, source, title, detail, page=None, locked=False):
    im, d = canvas()
    d.text((8 * S, 9 * S), source.upper(), font=font(8, "SemiBold"), fill=0)
    d.text(((W - 8) * S - d.textlength(f"{idx} OF {count}", font=font(8, "SemiBold")), 9 * S), f"{idx} OF {count}", font=font(8, "SemiBold"), fill=0)
    hline(d, 24)
    d.text((8 * S, 34 * S), "WANTS TO", font=font(8, "SemiBold"), fill=85)
    y = 46
    for ln in wrap(d, title, font(17), W - 16):
        d.text((8 * S, y * S), ln, font=font(17), fill=0); y += 21
    y += 8
    box_top = y
    y += 7
    for ln in wrap(d, detail, mono(10), W - 30)[:7]:
        d.text((14 * S, y * S), ln, font=mono(10), fill=0); y += 14
    d.rounded_rectangle([7 * S, box_top * S, (W - 7) * S, (y + 6) * S], radius=4 * S, outline=0, width=S)
    if page:
        d.text((8 * S, (y + 11) * S), page, font=font(8, "SemiBold"), fill=85)
    hline(d, 226)
    rows = [(True, "hold", "approve"), (True, "tap twice", "deny"), (False, "tap", "next")]
    if locked:
        rows = [(False, "tap", "more"), (True, "tap twice", "deny")]
    for i, (filled, how, what) in enumerate(rows):
        yy = 238 + i * 18
        btn(d, 13, yy + 6, filled)
        d.text((22 * S, yy * S), how, font=font(9, "Medium"), fill=0)
        d.text(((W - 8) * S - d.textlength(what, font=font(9)), yy * S), what, font=font(9), fill=0)
    return q(im)

def verdict(word, mark):
    im, d = canvas()
    d.text((8 * S, 9 * S), "CLAUDE · PEN-POT", font=font(8, "SemiBold"), fill=0)
    hline(d, 24)
    cx, cy, r = W / 2, 110, 30
    d.ellipse([(cx - r) * S, (cy - r) * S, (cx + r) * S, (cy + r) * S], outline=0, width=3 * S)
    if mark == "check":
        d.line([((cx - 13) * S, (cy + 1) * S), ((cx - 3) * S, (cy + 11) * S), ((cx + 14) * S, (cy - 11) * S)], fill=0, width=5 * S)
    tw = d.textlength(word, font=font(20))
    d.text(((W * S - tw) / 2, 156 * S), word, font=font(20), fill=0)
    sub = "git push origin main"
    sw = d.textlength(sub, font=mono(9))
    d.text(((W * S - sw) / 2, 186 * S), sub, font=mono(9), fill=85)
    return q(im)

C1 = request(1, 3, "Claude · pen-pot", "Run a command", "git push origin main")
C2 = request(2, 3, "Claude · pen-pot", "Run a command", "docker compose -f deploy/prod.yml run --rm migrate && ./scripts/seed.sh --env=prod --yes", page="PAGE 1 OF 2 · TAP TO SEE ALL", locked=True)
D = verdict("Approved", "check")
im, d = canvas()
d.text((8 * S, 9 * S), "PAIR A COMPUTER", font=font(8, "SemiBold"), fill=0)
hline(d, 24)
d.text((8 * S, 40 * S), "Type this in", font=font(13, "SemiBold"), fill=0)
d.text((8 * S, 58 * S), "Claude Code:", font=font(13, "SemiBold"), fill=0)
d.text((8 * S, 84 * S), "/pen-pot:pair", font=mono(10), fill=85)
for i, grp in enumerate(("7BH6", "J0WX", "YDBX")):
    d.text((14 * S, (112 + i * 34) * S), grp, font=mono(26), fill=0)
d.text((8 * S, 230 * S), "Valid for 5 minutes.", font=font(8, "Medium"), fill=0)
d.text((8 * S, 244 * S), "Never share this code.", font=font(8, "Medium"), fill=0)
E = q(im)
for n, img in (("C1_request", C1), ("C2_request", C2), ("D_approved", D), ("E_pairing", E)): img.save(os.path.join(OUT, f"portrait_{n}.png"))
cap = ImageFont.truetype(F + "Inter-Medium.otf", 22)
capb = ImageFont.truetype(F + "Inter-SemiBold.otf", 26)
sheet = Image.new("RGB", (W * 3 * 4 + 200, H * 3 + 200), (233, 231, 226))
sd = ImageDraw.Draw(sheet)
sd.text((40, 26), "APPROVALS ON THE PEN POT", font=capb, fill=(70, 70, 70))
sd.text((40, 60), "silver taps scroll · hold orange 1 s to approve · tap orange twice to deny · no answer = asked on screen as usual · approve unlocks once every page is seen", font=cap, fill=(110, 110, 110))
labels = ["a request arrives", "a long one: scroll to unlock approve", "held: approved", "pairing (both buttons, 5 s)"]
for i, img in enumerate((C1, C2, D, E)):
    big = img.resize((W * 3, H * 3), Image.NEAREST)
    rgb = Image.merge("RGB", [big.point(lambda v, c=c: int(34 + (c - 34) * v / 255)) for c in (228, 226, 218)])
    x = 40 + i * (W * 3 + 40)
    sheet.paste(rgb, (x, 110))
    sd.text((x, 110 + H * 3 + 18), labels[i], font=cap, fill=(90, 90, 90))
sheet.save(os.path.join(OUT, "pen_pot_approval_screens.png"))
