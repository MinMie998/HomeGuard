from math import ceil

from PIL import ImageDraw

import build_pixel_preview as base

def wifi_icon(draw, online):
    color = base.GREEN if online else base.MUTED
    for bounds in ((203, 12, 225, 32), (207, 16, 221, 29), (211, 20, 217, 27)):
        draw.arc(bounds, 220, 320, fill=color, width=2)
    draw.rectangle((213, 26, 215, 28), fill=color)
    if not online:
        draw.line((204, 12, 225, 29), fill=base.BG, width=4)
        draw.line((204, 12, 225, 29), fill=color, width=1)

def speaker_icon(draw, phase):
    color = base.RED if phase == "BEEP" else base.MUTED
    draw.polygon([(200, 227), (205, 227), (210, 222),
                  (210, 239), (205, 234), (200, 234)], fill=color)
    if phase == "BEEP":
        draw.arc((205, 224, 218, 237), -58, 58, fill=color, width=1)
        draw.arc((204, 220, 223, 241), -52, 52, fill=color, width=1)
    elif phase == "Pause":
        for x in (215, 219):
            draw.line((x, 227, x, 234), fill=color, width=2)
    else:
        draw.line((215, 227, 220, 233), fill=color)
        draw.line((220, 227, 215, 233), fill=color)

def render(now, *, entryway=base.render_room, countdown_x=179):
    angle = base.demo_door(now)
    distance = base.demo_distance(now)
    alarm = base.ALARM_AT <= now < base.CLEAR_AT
    online = not 9840 <= now < 15920
    card_seconds = ceil(max(0, base.AUTH_END - now) / 1000) if now >= base.CARD_AT else 0

    title, tone = "Armed", base.TEXT
    if alarm:
        title, tone = ("Forced open" if angle > 8 else "Alarm latched"), base.RED
    elif base.CARD_AT <= now < base.ALARM_AT and angle > 8:
        title, tone = "Authorized", base.GREEN

    screen = entryway(angle, alarm, card_seconds)
    draw = ImageDraw.Draw(screen)
    base.text(draw, (13, 10), title, "status", tone)
    wifi_icon(draw, online)
    speaker_icon(draw, base.buzzer_phase(now))
    if card_seconds:
        draw.rectangle((countdown_x, 109, countdown_x + 31, 130), fill="#263d3d")
        base.text(draw, (countdown_x + 15, 119), f"{card_seconds}s", "label", base.GREEN, anchor="mm")
    if alarm and angle <= 8:
        draw.rectangle((18, 222, 92, 240), fill="#523843")
        base.text(draw, (55, 231), "Clear", "label", base.TEXT, anchor="mm")
    base.draw_range(draw, distance, show_label=False)
    return screen

if __name__ == "__main__":
    base.save_animation(render, base.ROOT / "HomeGuard_Pixel_Minimal.gif")

