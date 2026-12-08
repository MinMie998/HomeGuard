from functools import lru_cache
from math import ceil, sin, pi

from PIL import Image, ImageDraw, ImageFilter, ImageFont

import build_preview as scene

TICK_MS = 40
END_MS = 16800
CARD_AT, AUTH_END = 4680, 8680
ALARM_AT, CLEAR_AT = 10800, 15160
ON_MS, PAUSE_MS = 120, 1000
THRESHOLD_CM = 30

AMBER = (255, 177, 95)
GREEN = (159, 220, 125)
INK = (40, 50, 54)
DIVIDER = (69, 80, 83)
font_dir = scene.font_dir
small_font = ImageFont.truetype(str(font_dir / "segoeui.ttf"), scene.pixel(9))

def smooth(start, end, low, high, now):
    position = min(1.0, max(0.0, (now - start) / (end - start)))
    return low + (high - low) * (3 - 2 * position) * position ** 2

def demo_distance(now):
    if now < 2800:
        return smooth(720, 1920, 68, 18, now)
    return smooth(2800, 4120, 18, 68, now)

def demo_door(now):
    if now < 8400:
        return smooth(7040, 7920, 0, 52, now)
    if now < 10560:
        return smooth(8400, 9240, 52, 0, now)
    if now < ALARM_AT:
        return smooth(10560, ALARM_AT, 0, 15, now)
    if now < 12800:
        return smooth(ALARM_AT, 11360, 15, 55, now)
    return smooth(12800, 13600, 55, 0, now)

def buzzer_phase(now):
    if not ALARM_AT <= now < CLEAR_AT:
        return "Off"
    return "BEEP" if (now - ALARM_AT) % (ON_MS + PAUSE_MS) < ON_MS else "Pause"

def line(draw, vertices, color, width=1):
    draw.line([scene.point(vertex) for vertex in vertices],
              fill=color, width=scene.pixel(width))

def ellipse(draw, bounds, color):
    draw.ellipse(tuple(map(scene.pixel, bounds)), fill=color)

def arc(draw, bounds, start, end, color, width=1):
    draw.arc(tuple(map(scene.pixel, bounds)), start, end,
             fill=color, width=scene.pixel(width))

def small(draw, xy, text, color=scene.MUTED, anchor="lt"):
    draw.text(scene.point(xy), text, font=small_font, fill=color, anchor=anchor)

def home_icon(draw):
    scene.outline(draw, [(14, 16), (20, 10), (26, 16),
                         (26, 23), (22, 23), (22, 19),
                         (18, 19), (18, 23), (14, 23)], scene.IVORY)

def draw_wifi(draw, online):
    color = GREEN if online else scene.MUTED
    arc(draw, (151, 10, 169, 28), 224, 316, color)
    arc(draw, (154, 14, 166, 26), 225, 315, color)
    arc(draw, (157, 17, 163, 23), 225, 315, color)
    ellipse(draw, (159, 21, 161, 23), color)
    scene.label(draw, (226, 12), "Wi-Fi ready" if online else "Wi-Fi offline",
                "normal", color, anchor="rt")

def draw_reader(surface, strength):
    draw = ImageDraw.Draw(surface)
    scene.rectangle(draw, (191, 128, 209, 155), (49, 38, 31), radius=3)
    scene.rectangle(draw, (192, 128, 208, 154), (29, 34, 34), radius=3)
    scene.rectangle(draw, (195, 135, 204, 141), (164, 174, 160), radius=1)
    line(draw, [(196, 137), (203, 137)], (55, 62, 58))
    if strength:
        glow = Image.new("L", surface.size)
        brush = ImageDraw.Draw(glow)
        ellipse(brush, (193, 142, 207, 155), 65 + 6 * strength)
        surface.paste((161, 233, 116), (0, 0),
                      glow.filter(ImageFilter.GaussianBlur(scene.pixel(3))))
    draw = ImageDraw.Draw(surface)
    color = GREEN if strength else (117, 125, 113)
    ellipse(draw, (198, 145, 202, 149), color)

@lru_cache(maxsize=32)
def room(angle, alarm, reader_strength):
    surface = scene.base.copy()
    if alarm:
        scene.draw_alarm_light(surface, angle)
    scene.draw_door(surface, angle, alarm)
    draw_reader(surface, reader_strength)
    bounds = tuple(map(scene.pixel, (8, 48, 232, 272)))
    return surface.crop(bounds).resize((scene.pixel(180), scene.pixel(180)), scene.RESAMPLING)

def draw_card_status(draw, now):
    line(draw, [(14, 246), (226, 246)], DIVIDER)
    if CARD_AT <= now < AUTH_END:
        remaining = AUTH_END - now
        scene.label(draw, (14, 228), "RFID", "button", scene.MUTED)
        scene.label(draw, (51, 228), "Card accepted", "button", GREEN)
        arc(draw, (209, 224, 227, 242), -90, 270, DIVIDER, width=2)
        arc(draw, (209, 224, 227, 242), -90, -90 + 360 * remaining / (AUTH_END - CARD_AT),
            GREEN, width=2)
        small(draw, (218, 233), f'{ceil(remaining / 1000)}s', GREEN, anchor="mm")
    else:
        scene.label(draw, (14, 228), "RFID", "button", scene.MUTED)
        scene.label(draw, (51, 228), "Ready", "normal")

def draw_distance(draw, distance):
    ruler_left, ruler_right = 16, 224
    ruler_width = ruler_right - ruler_left
    near = distance <= THRESHOLD_CM
    color = AMBER if near else scene.IVORY
    scene.label(draw, (14, 250), "Distance", "button", scene.MUTED)
    scene.label(draw, (225, 250), f"{distance:.1f} cm", "button", color, anchor="rt")

    threshold_x = ruler_left + ruler_width * THRESHOLD_CM / 100
    scene.rectangle(draw, (ruler_left - 3, 267, threshold_x + 2, 278),
                    (70, 47, 34) if near else (50, 42, 35), radius=2)
    for tick in range(0, 101, 5):
        x = ruler_left + ruler_width * tick / 100
        length = 9 if tick in (0, THRESHOLD_CM, 100) else 6
        tint = (212, 141, 78) if tick <= THRESHOLD_CM else (116, 130, 130)
        line(draw, [(x, 273 - length / 2), (x, 273 + length / 2)], tint)
    dot_x = ruler_left + ruler_width * min(distance, 100) / 100
    ellipse(draw, (dot_x - 3.3, 269.7, dot_x + 3.3, 276.3), color)
    small(draw, (16, 281), "0")
    small(draw, (threshold_x, 281), "30", AMBER, anchor="mt")
    small(draw, (224, 281), "100 cm", anchor="rt")

def draw_buzzer(draw, phase, alarm, angle, now):
    line(draw, [(14, 296), (226, 296)], DIVIDER)
    tint = scene.CORAL if phase == "BEEP" else scene.MUTED
    scene.outline(draw, [(14, 305), (18, 305), (22, 302),
                         (22, 315), (18, 312), (14, 312)], tint)
    if phase == "BEEP":
        arc(draw, (17, 304, 27, 313), -53, 53, tint)
        arc(draw, (15, 301, 31, 316), -53, 53, tint)
    scene.label(draw, (36, 302), "Buzzer", "button")
    chip = (131, 47, 42) if phase == "BEEP" else INK
    scene.rectangle(draw, (85, 301, 132, 317), chip, radius=4)
    small(draw, (108.5, 309), phase, scene.IVORY if phase == "BEEP" else scene.MUTED, anchor="mm")

    if alarm:
        waiting_for_close = angle > 8
        chip = INK if waiting_for_close else (109, 48, 43)
        scene.rectangle(draw, (175, 301, 226, 317), chip, radius=4)
        small(draw, (200.5, 309), "Clear", scene.MUTED if waiting_for_close else scene.IVORY, anchor="mm")
    elif CLEAR_AT <= now < 15920:
        small(draw, (226, 305), "Cleared", GREEN, anchor="rt")

def frame(now):
    angle = demo_door(now)
    distance = demo_distance(now)
    alarm = ALARM_AT <= now < CLEAR_AT
    authorized = CARD_AT <= now < AUTH_END
    online = not 9840 <= now < 15920

    title, tint = "Armed", scene.IVORY
    if alarm:
        title, tint = ("Forced open" if angle > 8 else "Alarm latched"), scene.CORAL
    elif authorized:
        title = "Authorized open" if angle >= 15 else "Access granted"
        tint = GREEN
    elif AUTH_END <= now < ALARM_AT and angle > 8:
        title, tint = "Authorized open", GREEN
    elif distance <= THRESHOLD_CM:
        title, tint = "Object near", AMBER

    strength = 0
    if authorized:
        elapsed = min(320, now - CARD_AT)
        strength = 5 + round(6 * sin(pi * elapsed / 320))

    surface = Image.new("RGB", scene.size, scene.PANEL)
    surface.paste(room(round(angle, 1), alarm, strength), scene.point((30, 51)))
    draw = ImageDraw.Draw(surface)
    home_icon(draw)
    scene.label(draw, (31, 10), "HomeGuard", "brand")
    draw_wifi(draw, online)
    line(draw, [(14, 30), (226, 30)], DIVIDER)
    scene.label(draw, (14, 35), title, "status", tint)
    draw_card_status(draw, now)
    draw_distance(draw, distance)
    draw_buzzer(draw, buzzer_phase(now), alarm, angle, now)
    return surface.resize((scene.WIDTH, scene.HEIGHT), scene.RESAMPLING)

def main():
    times = range(0, END_MS, TICK_MS)
    rgb = [frame(now) for now in times]

    sample_times = (0, 2200, 4960, 7720, 10920, 11400, 13880, 15200)
    swatch = Image.new("RGB", (scene.WIDTH * 4, scene.HEIGHT * 2))
    for index, time in enumerate(sample_times):
        swatch.paste(rgb[time // TICK_MS],
                     ((index % 4) * scene.WIDTH, (index // 4) * scene.HEIGHT))
    palette = swatch.quantize(colors=256)
    indexed = [image.quantize(palette=palette, dither=Image.Dither.NONE) for image in rgb]
    indexed[0].save(scene.ROOT / "HomeGuard_System_Animation.gif", save_all=True,
                    append_images=indexed[1:], duration=TICK_MS, disposal=1,
                    loop=0, optimize=False)

if __name__ == "__main__":
    main()

