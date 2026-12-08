#!/usr/bin/env python3
"""Generate Smart-Home glassmorphic assets (Bayer-dithered RGB565 & crisp A8 masks)
for both PcSimulator (LVGL v9.2 C arrays) and simulator (offline HTML bundle).
"""

import base64
import io
import json
import math
import os
from PIL import Image, ImageDraw, ImageEnhance, ImageOps

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PC_SIM_DIR = os.path.dirname(SCRIPT_DIR)
ASSETS_SRC_DIR = os.path.abspath(
    os.path.join(PC_SIM_DIR, "..", "..", "..", "..", "simulator", "assets")
)
BUNDLE_OUT = os.path.join(ASSETS_SRC_DIR, "..", "build", "smarthome_bundle.json")

OUT_H = os.path.join(PC_SIM_DIR, "homeguard_assets.h")
OUT_C = os.path.join(PC_SIM_DIR, "homeguard_assets.c")

BAYER_4X4 = (
    (0, 8, 2, 10),
    (12, 4, 14, 6),
    (3, 11, 1, 9),
    (15, 7, 13, 5),
)


def pack_rgb565_dithered(r: int, g: int, b: int, x: int, y: int) -> tuple[int, int]:
    """4x4 Bayer ordered dither to eliminate RGB565 dark-blue gradient banding."""
    t = (BAYER_4X4[y & 3][x & 3] / 16.0) - 0.5
    rd = max(0, min(255, int(r + t * 8.0)))
    gd = max(0, min(255, int(g + t * 4.0)))
    bd = max(0, min(255, int(b + t * 8.0)))
    c = ((rd >> 3) << 11) | ((gd >> 2) << 5) | (bd >> 3)
    return (c & 0xFF, (c >> 8) & 0xFF)


def format_c_bytes(data: bytes | list[int], cols: int = 16) -> str:
    lines = []
    for i in range(0, len(data), cols):
        chunk = ", ".join(f"0x{b:02x}" for b in data[i : i + cols])
        lines.append(f"    {chunk},")
    return "\n".join(lines)


def img_to_data_uri(im: Image.Image, fmt: str, **kwargs) -> str:
    buf = io.BytesIO()
    im.save(buf, format=fmt, **kwargs)
    mime = "image/jpeg" if fmt.upper() == "JPEG" else "image/png"
    return f"data:{mime};base64,{base64.b64encode(buf.getvalue()).decode('ascii')}"


def load_wallpaper(filename: str, w: int, h: int, brightness: float = 1.0) -> Image.Image:
    """Center-crop and LANCZOS-resize a user wallpaper cleanly without distortion."""
    path = os.path.join(ASSETS_SRC_DIR, filename)
    im = Image.open(path).convert("RGB")
    fitted = ImageOps.fit(im, (w, h), method=Image.Resampling.LANCZOS)
    if brightness != 1.0:
        fitted = ImageEnhance.Brightness(fitted).enhance(brightness)
    return fitted


def create_smarthome_splash(base_im: Image.Image) -> Image.Image:
    """Smart-home atmospheric splash screen with supersampled architectural shield & radar arcs."""
    w, h = base_im.size
    base = base_im.convert("RGBA")
    # 4x supersampled overlay for crisp anti-aliased geometry
    sw, sh = w * 4, h * 4
    ov = Image.new("RGBA", (sw, sh), (0, 0, 0, 0))
    draw = ImageDraw.Draw(ov)

    cx, cy = sw // 2, int(sh * (114.0 / 320.0))

    # Subtle glowing concentric radar rings
    for radius, alpha in ((340, 26), (260, 44), (184, 68)):
        draw.ellipse(
            (cx - radius, cy - radius, cx + radius, cy + radius),
            outline=(125, 211, 252, alpha),
            width=4,
        )

    # Outer frosted badge halo
    halo_r = 128
    draw.ellipse(
        (cx - halo_r, cy - halo_r, cx + halo_r, cy + halo_r),
        fill=(255, 255, 255, 24),
        outline=(186, 230, 253, 90),
        width=4,
    )

    # Minimalist smart-home architectural house-shield silhouette
    house_pts = [
        (cx, cy - 82),
        (cx + 76, cy - 22),
        (cx + 60, cy - 22),
        (cx + 60, cy + 62),
        (cx - 60, cy + 62),
        (cx - 60, cy - 22),
        (cx - 76, cy - 22),
    ]
    draw.polygon(house_pts, fill=(255, 255, 255, 38), outline=(255, 255, 255, 240))
    draw.line(house_pts + [house_pts[0]], fill=(255, 255, 255, 250), width=10, joint="curve")

    # Inner cyan doorway / ultrasonic arc + glowing emerald center pinpoint
    draw.rounded_rectangle(
        (cx - 26, cy - 4, cx + 26, cy + 62),
        radius=12,
        fill=(56, 189, 248, 52),
        outline=(125, 211, 252, 235),
        width=7,
    )
    draw.ellipse(
        (cx - 10, cy - 42, cx + 10, cy - 22),
        fill=(52, 211, 153, 255),
    )

    ov_down = ov.resize((w, h), Image.Resampling.LANCZOS)
    return Image.alpha_composite(base, ov_down).convert("RGB")


def draw_emblem_standby(s: int) -> Image.Image:
    im = Image.new("L", (s, s), 0)
    d = ImageDraw.Draw(im)
    c = s // 2
    # Clean geometric shield outline
    pts = [
        (c, int(s * 0.12)),
        (int(s * 0.82), int(s * 0.24)),
        (int(s * 0.80), int(s * 0.56)),
        (c, int(s * 0.88)),
        (int(s * 0.20), int(s * 0.56)),
        (int(s * 0.18), int(s * 0.24)),
    ]
    d.line(pts + [pts[0]], fill=255, width=max(4, s // 14), joint="curve")
    # Crisp check mark inside
    chk = [
        (int(s * 0.35), int(s * 0.50)),
        (int(s * 0.46), int(s * 0.62)),
        (int(s * 0.67), int(s * 0.39)),
    ]
    d.line(chk, fill=255, width=max(4, s // 13), joint="curve")
    return im


def draw_emblem_alert(s: int) -> Image.Image:
    im = Image.new("L", (s, s), 0)
    d = ImageDraw.Draw(im)
    c = s // 2
    lw = max(4, s // 14)
    # Minimalist siren dome + base
    d.rounded_rectangle(
        (int(s * 0.34), int(s * 0.32), int(s * 0.66), int(s * 0.68)),
        radius=int(s * 0.16),
        fill=235,
    )
    d.rounded_rectangle(
        (int(s * 0.26), int(s * 0.66), int(s * 0.74), int(s * 0.80)),
        radius=int(s * 0.04),
        fill=255,
    )
    # Alert rays
    for angle in (-38, 0, 38):
        rad = math.radians(angle - 90)
        x1 = c + math.cos(rad) * (s * 0.26)
        y1 = int(s * 0.44) + math.sin(rad) * (s * 0.26)
        x2 = c + math.cos(rad) * (s * 0.40)
        y2 = int(s * 0.44) + math.sin(rad) * (s * 0.40)
        d.line((x1, y1, x2, y2), fill=255, width=lw)
    # Side sound arcs
    d.arc((int(s * 0.10), int(s * 0.24), int(s * 0.46), int(s * 0.66)), 135, 225, fill=235, width=lw)
    d.arc((int(s * 0.54), int(s * 0.24), int(s * 0.90), int(s * 0.66)), -45, 45, fill=235, width=lw)
    return im


def draw_emblem_auth(s: int) -> Image.Image:
    im = Image.new("L", (s, s), 0)
    d = ImageDraw.Draw(im)
    lw = max(4, s // 14)
    # Minimalist contactless RFID card + NFC arcs
    d.rounded_rectangle(
        (int(s * 0.14), int(s * 0.24), int(s * 0.70), int(s * 0.76)),
        radius=int(s * 0.08),
        outline=255,
        width=lw,
    )
    d.rectangle(
        (int(s * 0.16), int(s * 0.36), int(s * 0.68), int(s * 0.46)),
        fill=235,
    )
    d.arc((int(s * 0.56), int(s * 0.32), int(s * 0.84), int(s * 0.68)), -55, 55, fill=255, width=lw)
    d.arc((int(s * 0.66), int(s * 0.24), int(s * 0.96), int(s * 0.76)), -55, 55, fill=235, width=lw)
    return im


def draw_emblem_calibrate(s: int) -> Image.Image:
    im = Image.new("L", (s, s), 0)
    d = ImageDraw.Draw(im)
    c = s // 2
    lw = max(4, s // 14)
    # Outer gimbal ring + inner reticle + center dot
    r1 = int(s * 0.36)
    d.ellipse((c - r1, c - r1, c + r1, c + r1), outline=255, width=lw)
    d.line((int(s * 0.08), c, int(s * 0.28), c), fill=255, width=lw)
    d.line((int(s * 0.72), c, int(s * 0.92), c), fill=255, width=lw)
    d.line((c, int(s * 0.08), c, int(s * 0.28)), fill=255, width=lw)
    d.line((c, int(s * 0.72), c, int(s * 0.92)), fill=255, width=lw)
    r2 = int(s * 0.10)
    d.ellipse((c - r2, c - r2, c + r2, c + r2), fill=255)
    return im


def encode_rgb565(im: Image.Image) -> bytes:
    im = im.convert("RGB")
    w, h = im.size
    px = im.load()
    raw = bytearray()
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y]
            raw.extend(pack_rgb565_dithered(r, g, b, x, y))
    return bytes(raw)


def emit_rgb565(raw: bytes, w: int, h: int, sym_name: str) -> tuple[str, str]:
    stride = w * 2
    decl = f"extern const lv_image_dsc_t {sym_name};"
    defn = (
        f"static const LV_ATTRIBUTE_MEM_ALIGN uint8_t {sym_name}_map[] = {{\n"
        f"{format_c_bytes(raw)}\n"
        f"}};\n\n"
        f"const lv_image_dsc_t {sym_name} = {{\n"
        f"    .header.magic = LV_IMAGE_HEADER_MAGIC,\n"
        f"    .header.cf = LV_COLOR_FORMAT_RGB565,\n"
        f"    .header.flags = 0,\n"
        f"    .header.w = {w},\n"
        f"    .header.h = {h},\n"
        f"    .header.stride = {stride},\n"
        f"    .data_size = sizeof({sym_name}_map),\n"
        f"    .data = {sym_name}_map,\n"
        f"}};\n"
    )
    print(f"[RGB565] {sym_name}: {w}x{h}, stride={stride}, bytes={len(raw)}")
    return decl, defn


def emit_splash_patch(base: bytes, splash: bytes, w: int) -> tuple[str, str]:
    # 量化后比较，保留全屏坐标对应的 Bayer 抖动和准确的 RGB565 像素。
    changed = []
    for i in range(0, len(splash), 2):
        if base[i : i + 2] != splash[i : i + 2]:
            y, x = divmod(i // 2, w)
            changed.append((x, y))
    if not changed:
        changed.append((0, 0))

    xs, ys = zip(*changed)
    left, right = min(xs), max(xs) + 1
    top, bottom = min(ys), max(ys) + 1
    patch = b"".join(
        splash[(y * w + left) * 2 : (y * w + right) * 2]
        for y in range(top, bottom)
    )
    decl, defn = emit_rgb565(patch, right - left, bottom - top, "img_splash_patch")
    decl = f"#define HOMEGUARD_SPLASH_PATCH_X {left}\n#define HOMEGUARD_SPLASH_PATCH_Y {top}\n" + decl
    return decl, defn


def emit_a8_from_alpha(alpha_img: Image.Image, sym_name: str, boost: bool = False) -> tuple[str, str]:
    im = alpha_img.convert("L")
    w, h = im.size
    px = im.load()
    raw: list[int] = []
    for y in range(h):
        for x in range(w):
            a = px[x, y]
            if boost:
                a = max(0, min(255, int((a - 18) * 1.65)))
            raw.append(a)

    stride = w
    decl = f"extern const lv_image_dsc_t {sym_name};"
    defn = (
        f"static const LV_ATTRIBUTE_MEM_ALIGN uint8_t {sym_name}_map[] = {{\n"
        f"{format_c_bytes(raw)}\n"
        f"}};\n\n"
        f"const lv_image_dsc_t {sym_name} = {{\n"
        f"    .header.magic = LV_IMAGE_HEADER_MAGIC,\n"
        f"    .header.cf = LV_COLOR_FORMAT_A8,\n"
        f"    .header.flags = 0,\n"
        f"    .header.w = {w},\n"
        f"    .header.h = {h},\n"
        f"    .header.stride = {stride},\n"
        f"    .data_size = sizeof({sym_name}_map),\n"
        f"    .data = {sym_name}_map,\n"
        f"}};\n"
    )
    print(f"[A8] {sym_name}: {w}x{h}, stride={stride}, bytes={len(raw)}")
    return decl, defn


def alpha_to_white_png(alpha_img: Image.Image) -> Image.Image:
    alpha = alpha_img.convert("L")
    out = Image.new("RGBA", alpha.size, (255, 255, 255, 0))
    out.putalpha(alpha)
    return out


def main() -> None:
    os.makedirs(ASSETS_SRC_DIR, exist_ok=True)
    os.makedirs(os.path.dirname(BUNDLE_OUT), exist_ok=True)

    decls: list[str] = []
    defns: list[str] = []
    bundle: dict[str, str] = {}

    # C 界面只存一张底图，启动页额外存叠加图案所在的矩形。
    base_1x = load_wallpaper("bg_silk.jpg", 240, 320)
    base_rgb565 = encode_rgb565(base_1x)
    d, c = emit_rgb565(base_rgb565, *base_1x.size, "img_bg_silk")
    decls.append(d)
    defns.append(c)

    splash_rgb565 = encode_rgb565(create_smarthome_splash(base_1x))
    d, c = emit_splash_patch(base_rgb565, splash_rgb565, base_1x.width)
    decls.append(d)
    defns.append(c)

    # 三套 HTML 预览仍使用完整的 480×640 JPEG。
    wallpapers = (
        ("bg_livingroom.jpg", "bg_livingroom", "splash_livingroom", 1.02),
        ("bg_silk.jpg",       "bg_silk",       "splash_silk",       1.00),
        ("bg_ocean.jpg",      "bg_ocean",      "splash_ocean",      1.14),
    )
    for filename, bg_key, sp_key, bright in wallpapers:
        bg_2x = load_wallpaper(filename, 480, 640, brightness=bright)
        bundle[bg_key] = img_to_data_uri(bg_2x, "JPEG", quality=88, optimize=True)

        sp_2x = create_smarthome_splash(bg_2x)
        bundle[sp_key] = img_to_data_uri(sp_2x, "JPEG", quality=86, optimize=True)

    # 4 Crisp Minimalist 28x28 A8 Hero Emblems (4x supersampled 112x112 -> 28x28)
    emblem_builders = (
        ("emblem_standby_glass", "img_emblem_standby", draw_emblem_standby),
        ("emblem_alert_glass", "img_emblem_alert", draw_emblem_alert),
        ("emblem_auth_glass", "img_emblem_auth", draw_emblem_auth),
        ("emblem_calibrate_glass", "img_emblem_calibrate", draw_emblem_calibrate),
    )
    for asset_key, sym_name, builder in emblem_builders:
        hi = builder(112)
        hi_56 = hi.resize((56, 56), Image.Resampling.LANCZOS)
        bundle[asset_key] = img_to_data_uri(alpha_to_white_png(hi_56), "PNG", optimize=True)

        lv = hi.resize((28, 28), Image.Resampling.LANCZOS)
        alpha_to_white_png(lv).save(os.path.join(ASSETS_SRC_DIR, f"{asset_key}.png"), format="PNG", optimize=True)
        d, c = emit_a8_from_alpha(lv, sym_name, boost=False)
        decls.append(d)
        defns.append(c)

    # 9 Crisp 16x16 A8 Icons from existing icon_*.png (plus sharp white-alpha PNGs for HTML)
    icon_names = (
        ("icon_ultrasonic.png", "img_icon_ultrasonic"),
        ("icon_door.png", "img_icon_door"),
        ("icon_pir.png", "img_icon_pir"),
        ("icon_rfid.png", "img_icon_rfid"),
        ("icon_led.png", "img_icon_led"),
        ("icon_buzzer.png", "img_icon_buzzer"),
        ("icon_imu.png", "img_icon_imu"),
        ("icon_zero.png", "img_icon_zero"),
        ("icon_touch.png", "img_icon_touch"),
    )
    for src_name, sym_name in icon_names:
        src_path = os.path.join(ASSETS_SRC_DIR, src_name)
        src_rgba = Image.open(src_path).convert("RGBA")
        alpha_src = src_rgba.split()[3]

        # Sharpened 32x32 black mask for HTML CSS mask-image
        hi_alpha = alpha_src.resize((32, 32), Image.Resampling.LANCZOS)
        hi_black = Image.new("RGBA", (32, 32), (0, 0, 0, 0))
        hi_black.putalpha(hi_alpha.point(lambda v: max(0, min(255, int((v - 16) * 1.6)))))
        bundle[src_name.replace(".png", "")] = img_to_data_uri(hi_black, "PNG", optimize=True)

        lv_alpha = alpha_src.resize((16, 16), Image.Resampling.LANCZOS)
        d, c = emit_a8_from_alpha(lv_alpha, sym_name, boost=True)
        decls.append(d)
        defns.append(c)

    header_src = (
        "#ifndef HOMEGUARD_ASSETS_H\n"
        "#define HOMEGUARD_ASSETS_H\n\n"
        "#include \"lvgl.h\"\n\n"
        + "\n".join(decls)
        + "\n\n#endif /* HOMEGUARD_ASSETS_H */\n"
    )

    c_src = (
        "/* Auto-generated by tools/gen_lvgl_assets.py - do not edit manually. */\n\n"
        "#include \"homeguard_assets.h\"\n\n"
        + "\n".join(defns)
    )

    with open(OUT_H, "w", encoding="utf-8", newline="\n") as f:
        f.write(header_src)
    with open(OUT_C, "w", encoding="utf-8", newline="\n") as f:
        f.write(c_src)
    os.makedirs(os.path.dirname(BUNDLE_OUT), exist_ok=True)
    with open(BUNDLE_OUT, "w", encoding="utf-8") as f:
        json.dump(bundle, f)

    print(f"Generated {OUT_H}, {OUT_C}, and {BUNDLE_OUT} (keys={len(bundle)})")


if __name__ == "__main__":
    main()
