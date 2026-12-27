#!/usr/bin/env python3
"""Generate matching Star Trek LCARS 640x480 24-bit BMPs for the RG28XX BaseOS boot partition:
  - bootlogo.bmp            (shown by the bootloader on normal boot)
  - bat/battery_charge.bmp  (shown by the bootloader when charging while powered off)
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent
ART = ROOT / "art"
OUT = ROOT / "build" / "boot"
W, H = 640, 480

# LCARS palette (matches workspace/all/common/trek_home.h)
BG = (10, 17, 27)
PANEL = (20, 34, 49)
SEL = (30, 47, 63)
LINE = (54, 72, 87)
WHITE = (250, 241, 223)
MUTED = (180, 195, 212)
GOLD = (246, 194, 116)
CYAN = (104, 206, 214)
CRIMSON = (228, 122, 108)
LAVENDER = (164, 152, 220)

display_font = ImageFont.truetype(str(ART / "BarlowCondensed-SemiBold.ttf"), 54)
heading_font = ImageFont.truetype(str(ART / "BarlowCondensed-SemiBold.ttf"), 42)
small_font = ImageFont.truetype(str(ART / "AtkinsonHyperlegible-Regular.ttf"), 19)


def draw_frame(title: str, badge: str, accent):
    img = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(img)
    # Top-left sweeping LCARS elbow + right endcap pill
    d.rounded_rectangle([14, 14, 626, 56], radius=18, fill=accent)
    d.rectangle([14, 38, 38, 466], fill=accent)
    d.rectangle([38, 46, 626, 466], fill=BG)
    # Segmented left rail
    d.rectangle([14, 130, 38, 136], fill=BG)
    d.rectangle([14, 136, 38, 240], fill=CYAN)
    d.rectangle([14, 240, 38, 246], fill=BG)
    d.rectangle([14, 246, 38, 360], fill=CRIMSON)
    d.rectangle([14, 360, 38, 366], fill=BG)
    d.rectangle([14, 366, 38, 466], fill=LAVENDER)
    # Title cutout + pill
    bw = d.textlength(badge, font=small_font)
    right_w = max(104, int(bw) + 30)
    d.rectangle([136, 14, 626 - right_w, 56], fill=BG)
    d.text((148, 12), title, font=heading_font, fill=WHITE)
    pill_x = 626 - right_w
    d.text((pill_x + (right_w - bw) / 2, 18), badge, font=small_font, fill=BG)
    return img, d


def make_bootlogo():
    img, d = draw_frame("STARFLEET OS", "LCARS 47", GOLD)
    card = [58, 108, 616, 394]
    d.rounded_rectangle(card, radius=14, fill=PANEL, outline=LINE, width=1)
    d.rounded_rectangle([64, 126, 72, 376], radius=4, fill=CYAN)

    eyebrow = "UNITED FEDERATION OF PLANETS  ·  PERSONAL PADD"
    d.text((94, 136), eyebrow, font=small_font, fill=MUTED)

    greeting = "WELCOME, BOB"
    gw = d.textlength(greeting, font=display_font)
    d.text((58 + (558 - gw) / 2, 182), greeting, font=display_font, fill=GOLD)

    sub = "BOOTING LCARS INTERFACE  ·  STANDBY"
    sw = d.textlength(sub, font=small_font)
    d.text((58 + (558 - sw) / 2, 258), sub, font=small_font, fill=WHITE)

    # 20-segment bar (dim standby state before minui animates it)
    segs, bx, by, bw, gap = 20, 94, 308, 494, 4
    seg_w = (bw - gap * (segs - 1)) // segs
    for i in range(segs):
        x = bx + i * (seg_w + gap)
        color = GOLD if i < 4 else SEL
        d.rounded_rectangle([x, by, x + seg_w, by + 34], radius=4, fill=color,
                            outline=(None if i < 4 else LINE), width=1)

    d.text((58, 438), "STARDATE READY", font=small_font, fill=MUTED)
    out = OUT / "bootlogo.bmp"
    out.parent.mkdir(parents=True, exist_ok=True)
    img.save(out, format="BMP")
    print("saved", out, img.size)


def make_battery_charge():
    img, d = draw_frame("POWER STATUS", "CHARGING", GOLD)
    card = [58, 108, 616, 394]
    d.rounded_rectangle(card, radius=14, fill=PANEL, outline=LINE, width=1)
    d.rounded_rectangle([64, 126, 72, 376], radius=4, fill=GOLD)

    d.text((94, 136), "EPS POWER RESERVE", font=small_font, fill=MUTED)

    # Clean LCARS rounded battery icon with gold lightning bolt (supersampled visually via crisp coords)
    bx, by, bw, bh = 236, 198, 194, 88
    d.rounded_rectangle([bx, by, bx + bw, by + bh], radius=16, fill=GOLD)
    d.rounded_rectangle([bx + 8, by + 8, bx + bw - 8, by + bh - 8], radius=10, fill=PANEL)
    d.rounded_rectangle([bx + bw - 2, by + 26, bx + bw + 12, by + bh - 26], radius=6, fill=GOLD)
    # Centered lightning bolt inside the battery
    cx, cy = bx + bw // 2, by + bh // 2
    pts = [
        (cx + 4, cy - 26),
        (cx - 16, cy + 4),
        (cx - 2, cy + 4),
        (cx - 6, cy + 26),
        (cx + 16, cy - 4),
        (cx + 2, cy - 4),
    ]
    d.polygon(pts, fill=CYAN)

    sub = "EXTERNAL POWER ENGAGED  ·  CHARGING"
    sw = d.textlength(sub, font=small_font)
    d.text((58 + (558 - sw) / 2, 326), sub, font=small_font, fill=MUTED)

    d.text((58, 438), "POWER  BOOT", font=small_font, fill=WHITE)
    out = OUT / "bat" / "battery_charge.bmp"
    out.parent.mkdir(parents=True, exist_ok=True)
    img.save(out, format="BMP")
    print("saved", out, img.size)


if __name__ == "__main__":
    make_bootlogo()
    make_battery_charge()
