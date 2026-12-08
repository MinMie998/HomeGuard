from math import cos, radians, sin
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent
WIDTH, HEIGHT = 240, 320
SCALE = 3
PANEL = (24, 33, 39)
IVORY = (246, 231, 208)
MUTED = (173, 178, 177)
CORAL = (255, 129, 108)
RESAMPLING = Image.Resampling.LANCZOS

def pixel(value):
    return round(SCALE * value)

def point(position):
    return tuple(map(pixel, position))

def outline(draw, vertices, fill):
    draw.polygon([point(vertex) for vertex in vertices], fill=fill)

def rectangle(draw, bounds, fill, radius=0):
    scaled = tuple(map(pixel, bounds))
    if radius:
        draw.rounded_rectangle(scaled, radius=pixel(radius), fill=fill)
    else:
        draw.rectangle(scaled, fill=fill)

font_dir = Path("C:/Windows/Fonts")
fonts = {
    "brand": ImageFont.truetype(str(font_dir / "segoeuib.ttf"), pixel(15)),
    "status": ImageFont.truetype(str(font_dir / "segoeuib.ttf"), pixel(23)),
    "normal": ImageFont.truetype(str(font_dir / "segoeui.ttf"), pixel(12)),
    "button": ImageFont.truetype(str(font_dir / "segoeuib.ttf"), pixel(12)),
}

def label(draw, xy, text, style, color=IVORY, anchor="lt"):
    draw.text(point(xy), text, font=fonts[style], fill=color, anchor=anchor)

size = (pixel(WIDTH), pixel(HEIGHT))
base = Image.new("RGB", size, PANEL)
plate = Image.open(ROOT / "entryway-background.png").convert("RGB")
plate = plate.resize((pixel(224), pixel(224)), RESAMPLING)
# The illustration's outer edge fades into the LCD background. The room stays fixed.
matte = Image.new("L", plate.size)
ImageDraw.Draw(matte).rectangle(
    (pixel(3), pixel(3), pixel(221), pixel(221)), fill=255
)
matte = matte.filter(ImageFilter.GaussianBlur(pixel(3)))
base.paste(plate, point((8, 48)), matte)

# Door opening coordinates measured against the generated background.
HINGE_X, LEFT_X = 178.8, 104.1
TOP, BOTTOM = 102.6, 226.5

def draw_alarm_light(surface, angle):
    mask = Image.new("L", size)
    brush = ImageDraw.Draw(mask)
    rectangle(brush, (104, 103, 179, 227), 190)
    if angle > 0:
        reach = 13 * sin(radians(angle))
        outline(brush, [(106, 225), (178, 225),
                        (177 - reach, 229 + reach), (106 - reach, 230 + reach)], 125)
    edge_mask = mask.filter(ImageFilter.GaussianBlur(pixel(4)))
    red = Image.new("RGB", size, (196, 40, 20))
    surface.paste(ImageChops.screen(surface, red), (0, 0), edge_mask)

def draw_door(surface, angle, alarm):
    rotation = radians(angle)
    swing = sin(rotation)
    left = HINGE_X - (HINGE_X - LEFT_X) * cos(rotation)
    free_top = TOP + 4 * swing
    free_bottom = BOTTOM + 16 * swing

    def vertex(u, v):
        # u runs from the free edge to the fixed hinge. v runs top to bottom.
        x = left + (HINGE_X - left) * u
        top = free_top + (TOP - free_top) * u
        bottom = free_bottom + (BOTTOM - free_bottom) * u
        return (x, top + (bottom - top) * v)

    def face(draw, bounds, color):
        x0, y0, x1, y1 = bounds
        outline(draw, [vertex(x0, y0), vertex(x1, y0),
                       vertex(x1, y1), vertex(x0, y1)], color)

    if swing > 0:
        cast = Image.new("L", size)
        brush = ImageDraw.Draw(cast)
        outline(brush, [vertex(0, 1), vertex(1, 1),
                        (HINGE_X - 3 * swing, BOTTOM + 18 * swing),
                        (left - 14 * swing, free_bottom + 5 * swing)], 108)
        surface.paste((10, 12, 15), (0, 0),
                      cast.filter(ImageFilter.GaussianBlur(pixel(2.3))))

    draw = ImageDraw.Draw(surface)
    if alarm:
        draw.line([point((103.8, 227.2)), point((103.8, 102.4)),
                   point((179.2, 102.4)), point((179.2, 227.2))],
                  fill=(228, 92, 68), width=pixel(1.2))
    if swing > 0:
        thickness = 3.0 * swing
        edge = (112, 60, 46) if alarm else (81, 76, 64)
        outline(draw, [(left - thickness, free_top - thickness),
                       (HINGE_X, TOP - thickness), vertex(1, 0), vertex(0, 0)], edge)
        outline(draw, [(left - thickness, free_top - thickness), vertex(0, 0),
                       vertex(0, 1), (left - thickness, free_bottom - thickness)],
                (52, 44, 41))
    face(draw, (0, 0, 1, 1), (28, 31, 33))
    face(draw, (0.023, 0.011, 0.975, 0.987), (53, 55, 55))
    face(draw, (0.050, 0.026, 0.950, 0.974), (41, 43, 44))
    for upper, lower in ((0.10, 0.48), (0.54, 0.90)):
        face(draw, (0.12, upper, 0.87, lower), (26, 29, 31))
        face(draw, (0.140, upper + 0.014, 0.86, lower - 0.007), (62, 63, 61))
        face(draw, (0.166, upper + 0.021, 0.836, lower - 0.018), (46, 48, 49))
    hx, hy = vertex(0.15, 0.515)
    draw.ellipse((*point((hx - 2.4, hy - 2.5)), *point((hx + 2.4, hy + 2.5))),
                 fill=(154, 101, 52))
    draw.ellipse((*point((hx - 1.8, hy - 2.0)), *point((hx + 0.2, hy - 0.0))),
                 fill=(234, 182, 110))

def frame(angle, alarm):
    surface = base.copy()
    if alarm:
        draw_alarm_light(surface, angle)
    draw_door(surface, angle, alarm)
    draw = ImageDraw.Draw(surface)

    outline(draw, [(15, 18), (22, 12.5), (29, 18),
                   (29, 25), (24, 25), (24, 21), (20, 21),
                   (20, 25), (15, 25)], IVORY)
    label(draw, (35, 12), "HomeGuard", "brand")
    label(draw, (15, 36), "Forced open" if alarm else "Armed",
          "status", CORAL if alarm else IVORY)
    draw.line([point((15, 265)), point((225, 265))], fill=(75, 82, 83), width=pixel(1))
    label(draw, (15, 273), "42.6 cm", "button")
    label(draw, (225, 273), "Door open" if angle > 0 else "Door closed",
          "normal", MUTED, anchor="rt")

    if alarm and angle > 0:
        label(draw, (15, 298), "Close door to clear", "normal")
        rectangle(draw, (152, 291, 225, 313), (54, 62, 68), radius=5)
        label(draw, (188.5, 302), "Clear", "button", (139, 147, 151), anchor="mm")
    elif alarm:
        label(draw, (15, 298), "Alarm latched", "normal", CORAL)
        rectangle(draw, (152, 291, 225, 313), (134, 46, 44), radius=5)
        label(draw, (188.5, 302), "Clear", "button", anchor="mm")
    else:
        rectangle(draw, (15, 291, 96, 313), (228, 213, 187), radius=5)
        label(draw, (55.5, 302), "Sensors", "button", PANEL, anchor="mm")

    return surface.resize((WIDTH, HEIGHT), RESAMPLING)

def movement(opening):
    angles = []
    for step in range(1, 11):
        progress = step / 10
        eased = progress ** 2 * (3 - 2 * progress)
        degrees = (eased if opening else 1 - eased) * 55
        angles.append((degrees, degrees >= 15 if opening else True, 60))
    return angles

def main():
    stages = ([(0, False, 1050)] + movement(True) + [(55, True, 1350)]
              + movement(False) + [(0, True, 1400), (0, False, 800)])
    frames = [frame(angle, alarm) for angle, alarm, _ in stages]

    # One shared palette keeps fixed pixels from shifting colour between GIF frames.
    samples = [frames[i] for i in (0, 8, 12, -2)]
    swatch = Image.new("RGB", (WIDTH * len(samples), HEIGHT))
    for i, sample in enumerate(samples):
        swatch.paste(sample, (i * WIDTH, 0))
    palette = swatch.quantize(colors=256)
    indexed = [image.quantize(palette=palette, dither=Image.Dither.NONE) for image in frames]
    indexed[0].save(ROOT / "HomeGuard_Door_Animation.gif", save_all=True,
                    append_images=indexed[1:], duration=[ms for _, _, ms in stages],
                    loop=0, disposal=1, optimize=False)

if __name__ == "__main__":
    main()

