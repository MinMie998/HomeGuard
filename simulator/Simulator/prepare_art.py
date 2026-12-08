from functools import reduce
from pathlib import Path
import sys

from PIL import Image, ImageChops

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "DoorAnimation"))
from build_system_preview import room

SIZE = 170
DOOR_FRAMES = 31

def rgb565(image):
    data = image.tobytes()
    return [((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
            for r, g, b in zip(data[::3], data[1::3], data[2::3], strict=True)]

def pixels(name, image):
    data = rgb565(image)
    rows = [
        "    " + ", ".join(f"0x{value:04x}" for value in data[i:i+12]) + ","
        for i in range(0, len(data), 12)
    ]
    return f"static const uint16_t {name}[] = {{\n" + "\n".join(rows) + "\n};\n\n"

def descriptor(name, width, height):
    return (f"{{ .header = {{ .magic = LV_IMAGE_HEADER_MAGIC, .w = {width}, .h = {height}, "
            f".stride = {width * 2}, .cf = LV_COLOR_FORMAT_RGB565 }},\n"
            f"  .data_size = sizeof({name}), .data = (const uint8_t *){name} }}")

def unite(a, b):
    return min(a[0], b[0]), min(a[1], b[1]), max(a[2], b[2]), max(a[3], b[3])

def door_angle(frame):
    progress = frame / (DOOR_FRAMES - 1)
    # Ease in and out while keeping the door moving between frames near each end.
    return 55 * (0.25 * progress + 0.75 * progress ** 2 * (3 - 2 * progress))


rooms = [room(door_angle(frame), False, 0).resize((SIZE, SIZE), Image.Resampling.LANCZOS)
         for frame in range(DOOR_FRAMES)]
source = rooms[0]
left, top, right, bottom = reduce(
    unite, (ImageChops.difference(source, image).getbbox() for image in rooms[1:])
)
patches = [image.crop((left, top, right, bottom)) for image in rooms]
parts = [
    '#include "lvgl.h"\n\n',
    pixels("home_pixels", source),
    "const lv_image_dsc_t validation_home_art = "
    + descriptor("home_pixels", SIZE, SIZE) + ";\n\n",
    f"const lv_point_t validation_door_origin = {{ .x = {left}, .y = {top} }};\n",
    f"const unsigned validation_door_count = {len(patches)};\n\n",
]
parts.extend(pixels(f"door_{i}", patch) for i, patch in enumerate(patches))
parts.append("const lv_image_dsc_t validation_door_art[] = {\n")
parts.extend("    " + descriptor(f"door_{i}", right - left, bottom - top) + ",\n"
             for i in range(len(patches)))
parts.append("};\n")
Path(sys.argv[1]).write_text("".join(parts), encoding="utf-8")

