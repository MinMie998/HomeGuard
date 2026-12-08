from functools import partial

from PIL import Image, ImageDraw, ImageFilter

import build_pixel_minimal_preview as layout
import build_system_preview as art

SIZE = 180
POSITION = (30, 48)
mask = Image.new("L", (SIZE, SIZE))
ImageDraw.Draw(mask).rectangle((5, 5, SIZE - 6, SIZE - 6), fill=255)
mask = mask.filter(ImageFilter.GaussianBlur(3))

def render_entryway(angle, alarm, card_seconds):
    base = layout.base
    stage = Image.new("RGB", (base.WIDTH, base.HEIGHT), base.BG)
    ImageDraw.Draw(stage).rectangle((12, 46, 227, 241), fill=base.PANEL)
    entryway = art.room(round(angle, 1), alarm, 7 if card_seconds else 0)
    stage.paste(entryway.resize((SIZE, SIZE), art.scene.RESAMPLING), POSITION, mask)
    return stage

if __name__ == "__main__":
    render = partial(layout.render, entryway=render_entryway, countdown_x=195)
    layout.base.save_animation(render, layout.base.ROOT / "HomeGuard_Warm_Minimal.gif")

