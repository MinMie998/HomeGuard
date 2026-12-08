from math import ceil, cos, radians, sin
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

from build_system_preview import (
    ALARM_AT, AUTH_END, CARD_AT, CLEAR_AT, END_MS, THRESHOLD_CM, TICK_MS,
    buzzer_phase, demo_distance, demo_door,
)

WIDTH, HEIGHT = 240, 320
ROOT = Path(__file__).resolve().parent
BG, PANEL, LINE = "#101721", "#1b2635", "#334455"
TEXT, MUTED = "#f3ebdb", "#adb9c8"
GREEN, AMBER, RED = "#9bd3a3", "#ffc081", "#ff8a7f"
FONT_DIR = Path("C:/Windows/Fonts")
FONTS = {
    "size": ImageFont.truetype(str(FONT_DIR / "segoeuib.ttf"), 21),
    "status": ImageFont.truetype(str(FONT_DIR / "segoeuib.ttf"), 20),
    "label": ImageFont.truetype(str(FONT_DIR / "segoeuib.ttf"), 12),
    "small": ImageFont.truetype(str(FONT_DIR / "segoeui.ttf"), 10),
}

def text(draw, location, content, kind="label", color=TEXT, anchor="lt"):
    draw.text(location, content, fill=color, font=FONTS[kind], anchor=anchor)

def draw_wifi(draw, online):
    tone = GREEN if online else MUTED
    if online:
        for i, height in enumerate((3, 5, 8)):
            left = 168 + 4 * i
            draw.rectangle((left, 24 - height, left + 2, 24), fill=tone)
    else:
        draw.line([(169, 16), (178, 25)], fill=tone, width=2)
        draw.line([(178, 16), (169, 25)], fill=tone, width=2)
    text(draw, (226, 15), "Wi-Fi on" if online else "Wi-Fi off",
         "small", tone, anchor="rt")

def room_background(brush):
    # Three wall faces and a stepped floor. Geometry is drawn on a 2 px grid.
    brush.polygon([(19, 41), (27, 46), (27, 94), (19, 89)], fill="#775e64")
    brush.polygon([(27, 46), (91, 35), (91, 86), (27, 96)], fill="#c39278")
    brush.polygon([(19, 41), (83, 30), (91, 35), (27, 46)], fill="#e3b290")
    brush.line([(27, 47), (91, 36)], fill="#f6c797")
    brush.line([(28, 47), (28, 94)], fill="#f0b78d")
    brush.polygon([(27, 91), (91, 81), (91, 86), (27, 96)], fill="#995e52")
    brush.polygon([(27, 96), (91, 86), (104, 97), (42, 108)], fill="#a76b59")
    brush.polygon([(27, 96), (42, 108), (42, 112), (27, 100)], fill="#503f4c")
    brush.polygon([(42, 108), (104, 97), (104, 101), (42, 112)], fill="#765046")
    for i in range(3):
        brush.line([(31 + i * 4, 98 + i * 3), (93 + i * 3, 88 + i * 3)], fill="#d49770")
    brush.polygon([(48, 96), (69, 92), (75, 96), (54, 101)], fill="#744e56")
    brush.line([(52, 97), (69, 94)], fill="#957069")
    brush.polygon([(50, 46), (73, 42), (74, 86), (49, 91)], fill="#684552")
    brush.polygon([(51, 47), (72, 43), (72, 86), (51, 90)], fill="#403a4c")
    brush.polygon([(53, 49), (71, 46), (71, 85), (53, 88)], fill="#232637")
    brush.line([(50, 47), (73, 43), (73, 86)], fill="#ae765f")
    brush.polygon([(34, 70), (40, 69), (43, 61), (41, 53), (34, 54), (31, 64)],
                  fill="#d5a284")
    brush.polygon([(34, 65), (39, 64), (40, 58), (35, 58), (33, 61)], fill="#e8b48c")
    brush.rectangle((35, 55, 38, 57), fill="#6b4a55")
    brush.rectangle((34, 58, 39, 61), fill="#ffda99")
    brush.point((35, 59), fill="#fff0bd")
    brush.polygon([(34, 89), (42, 88), (41, 94), (36, 95)], fill="#9d5848")
    brush.line([(35, 89), (41, 88)], fill="#e0a27c")
    brush.line([(38, 89), (38, 80)], fill="#476958")
    brush.polygon([(38, 84), (34, 84), (33, 80), (36, 81)], fill="#638b68")
    brush.polygon([(38, 82), (39, 78), (43, 77), (42, 80)], fill="#7c9c6e")

def draw_door(brush, angle, alarm):
    if alarm:
        brush.polygon([(53, 49), (71, 46), (71, 85), (53, 88)], fill="#85454a")
        brush.line([(51, 88), (51, 48), (72, 44)], fill="#ff8a7f")
        brush.line([(53, 89), (70, 86)], fill="#dd6c61")
        if angle > 8:
            brush.polygon([(52, 91), (66, 89), (75, 96), (56, 101)], fill="#c26d5a")

    theta = radians(angle)
    ratio, swing = cos(theta), sin(theta)
    hinge_x = 71
    far_x = hinge_x - 18 * ratio
    far_y = 49 + 4 * swing
    far_bottom = 88 + 7 * swing

    def corner(u, v):
        x = far_x + (hinge_x - far_x) * u
        upper = far_y + (46 - far_y) * u
        lower = far_bottom + (85 - far_bottom) * u
        return round(x), round(upper + (lower - upper) * v)

    def face(u0, v0, u1, v1, color):
        brush.polygon([corner(u0, v0), corner(u1, v0),
                       corner(u1, v1), corner(u0, v1)], fill=color)

    face(0, 0, 1, 1, "#322b42")
    face(0.07, 0.02, 0.94, 0.98, "#5a4d5e")
    face(0.17, 0.07, 0.84, 0.42, "#3e354d")
    face(0.17, 0.57, 0.84, 0.92, "#3e354d")
    brush.line([corner(0.45, 0.49), corner(0.25, 0.49)], fill="#d8aa75")
    brush.point(corner(0.22, 0.49), fill="#f1ce9a")
    brush.line([corner(1, 0.05), corner(1, 0.28)], fill="#8f736e")

def draw_scene(draw, card_seconds, phase, ready_to_clear):
    draw.line([(18, 222), (222, 222)], fill=LINE)
    if ready_to_clear:
        draw.rectangle((18, 225, 93, 240), fill="#523843")
        text(draw, (55, 232), "Clear", "small", TEXT, anchor="mm")
    else:
        reader_color = GREEN if card_seconds else MUTED
        draw.rectangle((19, 232, 25, 237), outline=reader_color)
        draw.line([(20, 234), (24, 234)], fill=reader_color)
        reader = f"RFID · {card_seconds}s left" if card_seconds else "RFID ready"
        text(draw, (31, 228), reader, "label", reader_color)

    sound_color = RED if phase == "BEEP" else MUTED
    draw.polygon([(130, 232), (133, 232), (137, 229),
                  (137, 240), (133, 237), (130, 237)], fill=sound_color)
    if phase == "BEEP":
        draw.line([(140, 231), (143, 234), (140, 238)], fill=RED)
    text(draw, (149, 228), f"Buzzer {phase.lower()}", "label", sound_color)

def draw_range(draw, distance, show_label=True):
    draw.rectangle((12, 248, 227, 308), fill=PANEL)
    active = distance <= THRESHOLD_CM
    tone = AMBER if active else TEXT
    if show_label:
        text(draw, (22, 256), "Distance", "label", MUTED)
        text(draw, (217, 251), f"{distance:.1f} cm", "size", tone, anchor="rt")
    else:
        text(draw, (22, 251), f"{distance:.1f} cm", "size", tone)

    left, width, y = 23, 193, 283
    split = left + round(width * THRESHOLD_CM / 100)
    draw.rectangle((left - 3, 278, split, 287), fill="#574337" if active else "#3c3535")
    for tick in range(0, 101, 5):
        x = left + round(width * tick / 100)
        color = AMBER if tick <= THRESHOLD_CM else MUTED
        extent = 4 if tick in (0, THRESHOLD_CM, 100) else 2
        draw.line((x, y - extent, x, y + extent), fill=color)
    x = left + round(width * distance / 100)
    draw.rectangle((x - 2, y - 4, x + 2, y + 4), fill=tone)
    draw.rectangle((x - 4, y - 2, x + 4, y + 2), fill=tone)
    text(draw, (left, 292), "0", "small", MUTED)
    text(draw, (split, 292), "30", "small", AMBER, anchor="mt")
    text(draw, (217, 292), "100", "small", MUTED, anchor="rt")

def render_room(angle, alarm, card_seconds):
    pixels = Image.new("RGB", (WIDTH // 2, HEIGHT // 2), BG)
    brush = ImageDraw.Draw(pixels)
    brush.rectangle((6, 23, 113, 120), fill=PANEL)
    artwork = Image.new("RGBA", pixels.size)
    brush = ImageDraw.Draw(artwork)
    room_background(brush)
    draw_door(brush, angle, alarm)
    # A card-shaped mark distinguishes the RFID reader from Wi-Fi and buzzer.
    brush.rectangle((78, 56, 84, 66), fill="#453646")
    brush.rectangle((80, 58, 82, 60), fill="#ead5ae")
    brush.rectangle((80, 63, 82, 64), fill=GREEN if card_seconds else "#726378")

    pixels.paste(artwork, (0, -3), artwork)
    return pixels.resize((WIDTH, HEIGHT), Image.Resampling.NEAREST)


def render(now):
    distance = demo_distance(now)
    angle = demo_door(now)
    alarm = ALARM_AT <= now < CLEAR_AT
    online = not 9840 <= now < 15920
    card_seconds = ceil(max(0, AUTH_END - now) / 1000) if now >= CARD_AT else 0
    title, tone = "Armed", TEXT
    if alarm:
        title, tone = ("Forced open" if angle > 8 else "Alarm latched"), RED
    elif card_seconds or AUTH_END <= now < ALARM_AT and angle > 8:
        title, tone = ("Authorized" if angle >= 15 else "Access granted"), GREEN
    elif distance <= THRESHOLD_CM:
        title, tone = "Object near", AMBER

    result = render_room(angle, alarm, card_seconds)
    draw = ImageDraw.Draw(result)
    text(draw, (13, 10), title, "status", tone)
    draw_wifi(draw, online)
    draw_scene(draw, card_seconds, buzzer_phase(now), alarm and angle <= 8)
    draw_range(draw, distance)
    return result

def save_animation(renderer, output):
    rgb = [renderer(now) for now in range(0, END_MS, TICK_MS)]
    sample_times = (0, 2320, 4760, 7800, 10840, 11500, 14120, 15400)
    swatch = Image.new("RGB", (WIDTH * 4, HEIGHT * 2))
    for i, now in enumerate(sample_times):
        swatch.paste(rgb[now // TICK_MS], ((i % 4) * WIDTH, (i // 4) * HEIGHT))
    palette = swatch.quantize(colors=256)
    frames = [image.quantize(palette=palette, dither=Image.Dither.NONE) for image in rgb]
    frames[0].save(output, save_all=True,
                   append_images=frames[1:], duration=TICK_MS, disposal=1,
                   loop=0, optimize=False)

if __name__ == "__main__":
    save_animation(render, ROOT / "HomeGuard_Pixel_Animation.gif")

