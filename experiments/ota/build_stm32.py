"""为双槽 OTA 构建 Bootloader 和两个独立链接地址的 HomeGuard LVGL 固件。"""
import argparse
from copy import deepcopy
from pathlib import Path
import shutil
import struct
import subprocess
import xml.etree.ElementTree as ET
import zlib

ROOT = Path(__file__).resolve().parent
FIRMWARE = ROOT.parents[1] / "stm32" / "Projects" / "HomeGuard_F429"
PROJECT = FIRMWARE / "MDK-ARM" / "HomeGuard_LVGL.uvprojx"
BUILD = ROOT / "build"
APP_BASE = (0x08020000, 0x08120000)
MAX_SIZE = 0xE0000

def add_files(target, files):
    group = ET.SubElement(target.find("Groups"), "Group")
    ET.SubElement(group, "GroupName").text = "OTA"
    listing = ET.SubElement(group, "Files")
    for path in files:
        entry = ET.SubElement(listing, "File")
        ET.SubElement(entry, "FileName").text = path.name
        ET.SubElement(entry, "FileType").text = "2" if path.suffix == ".s" else "1"
        ET.SubElement(entry, "FilePath").text = str(path)

def replace_once(text, before, after):
    if text.count(before) != 1:
        raise ValueError(f"源文件集成点需要检查：{before}")
    return text.replace(before, after, 1)

def project_files():
    BUILD.mkdir(exist_ok=True)
    original = ET.parse(PROJECT).getroot()
    template = original.find("Targets/Target[TargetName='HomeGuard_LVGL_Binary']")
    for node in template.findall("Groups/Group/Files/File/FilePath"):
        node.text = str((PROJECT.parent / node.text).resolve())
    source = (FIRMWARE / "App/main.c").read_text(encoding="utf-8-sig")
    source = '#include "platform.h"\n' + source
    source = replace_once(source, "    AppSensors_Init();", "    AppSensors_Init();\n    OtaApp_Init();")
    source = replace_once(source, "        Screen_SetSecurity(&securityStatus);",
                          "        Screen_SetSecurity(&securityStatus);\n        OtaApp_Update();")
    (BUILD / "ota_main.c").write_text(source, encoding="utf-8")
    system = (FIRMWARE / "Core/system_stm32f4xx.c").read_text(encoding="utf-8-sig")
    system = replace_once(system, "#define VECT_TAB_OFFSET  0x00",
                          "#define VECT_TAB_OFFSET  HOMEGUARD_VECTOR_OFFSET")
    (BUILD / "ota_system.c").write_text(system, encoding="utf-8")

    projects = []
    for name, base in zip(("HomeGuard_OtaBoot", "HomeGuard_OtaA", "HomeGuard_OtaB"),
                          (0x08000000, *APP_BASE)):
        boot = base == 0x08000000
        project = deepcopy(original)
        targets = project.find("Targets")
        targets.clear()
        target = deepcopy(template)
        targets.append(target)
        target.find("TargetName").text = name
        for info in project.findall(".//targetInfo"):
            parent = next(parent for parent in project.iter() if info in parent)
            if info.get("name") == "HomeGuard_LVGL_Binary":
                info.set("name", name)
            else:
                parent.remove(info)
        options = target.find("TargetOption")
        output = options.find("TargetCommonOption")
        output.find("OutputName").text = name
        output.find("OutputDirectory").text = f".\\{name}\\"
        output.find("ListingPath").text = f".\\{name}\\"
        output.find("DebugInformation").text = "1"
        ads = options.find("TargetArmAds")
        controls = ads.find("Cads/VariousControls")
        includes = controls.find("IncludePath")
        paths = [(PROJECT.parent / item).resolve() for item in includes.text.split(";")]
        includes.text = ";".join(map(str, (*paths, ROOT / "common", ROOT / "stm32")))
        defines = controls.find("Define")
        defines.text += f",HOMEGUARD_VECTOR_OFFSET=0x{base - 0x08000000:X}"
        for element in ("IROM", "OCR_RVCT4"):
            memory = ads.find(f"ArmAdsMisc/OnChipMemories/{element}")
            memory.find("StartAddress").text = f"0x{base:X}"
            memory.find("Size").text = "0x10000" if boot else "0xE0000"
        ads.find("LDads/TextAddressRange").text = f"0x{base:X}"
        if boot:
            ads.find("LDads/useFile").text = "1"
            ads.find("LDads/ScatterFile").text = str(ROOT / "stm32/boot.sct")
        groups = target.find("Groups")
        boot_files = {
            "startup_homeguard_lvgl.s", "stm32f4xx_flash.c", "stm32f4xx_gpio.c",
            "stm32f4xx_rcc.c", "stm32f4xx_usart.c",
        }
        for group in list(groups):
            listing = group.find("Files")
            if listing is None:
                continue
            for entry in list(listing):
                file = entry.findtext("FileName")
                if file in {"main.c", "system_stm32f4xx.c"} or (boot and file not in boot_files):
                    listing.remove(entry)
            if len(listing) == 0:
                groups.remove(group)
        flash = FIRMWARE.parents[1] / "Libraries/STM32F4xx_StdPeriph_Driver/src/stm32f4xx_flash.c"
        files = ([ROOT / "stm32/boot.c", ROOT / "stm32/boot_system.c", ROOT / "stm32/jump.s"] if boot else
                 [ROOT / "stm32/app.c", BUILD / "ota_main.c", BUILD / "ota_system.c"])
        if not any(node.text == "stm32f4xx_flash.c" for node in target.findall(".//FileName")):
            files.append(flash)
        add_files(target, [ROOT / "stm32/platform.c", *files])
        ET.indent(project)
        path = BUILD / f"{name}.uvprojx"
        ET.ElementTree(project).write(path, encoding="utf-8", xml_declaration=True)
        projects.append(path)
    return projects

def run_keil(projects, uv4, fromelf):
    for project in projects:
        name = project.stem
        log = BUILD / f"{name}.log"
        result = subprocess.run([uv4, "-b", str(project), "-t", name, "-j0", "-o", str(log)])
        if result.returncode > 1:
            raise RuntimeError(f"{name} 构建失败，请查看 {log}")
        axf = BUILD / name / f"{name}.axf"
        subprocess.run([fromelf, "--bin", "--output", str(BUILD / f"{name}.bin"), str(axf)], check=True)

def image_bytes(name, base, size_limit=MAX_SIZE):
    data = (BUILD / f"{name}.bin").read_bytes()
    data += b"\xff" * (-len(data) % 4)
    if not 8 <= len(data) <= size_limit:
        raise ValueError(f"{name} 大小超出分区")
    stack, reset = struct.unpack_from("<II", data)
    if not (0x20000000 < stack <= 0x20030000 and stack % 8 == 0 and reset & 1 and base <= reset - 1 < base + len(data)):
        raise ValueError(f"{name} 向量表未链接到 0x{base:08X}")
    return data

def hex_record(address, kind, data):
    record = bytes([len(data)]) + address.to_bytes(2, "big") + bytes([kind]) + data
    return ":" + (record + bytes([-sum(record) % 256])).hex().upper()

def factory(version):
    boot = image_bytes("HomeGuard_OtaBoot", 0x08000000, 0x10000)
    data = image_bytes("HomeGuard_OtaA", APP_BASE[0])
    image_bytes("HomeGuard_OtaB", APP_BASE[1])
    meta = struct.pack("<6I", 0x494F4748, len(data), zlib.crc32(data), version, 0, 0)
    lines = []
    # 首次安装的有效镜像只有 A。清除旧 B 槽的启动标记，便于用 ST-LINK 恢复出厂版本。
    for base, data in ((0x08000000, boot), (0x08010000, meta), (APP_BASE[0], data), (0x08110000, b"\0" * 4)):
        high = None
        for offset in range(0, len(data), 16):
            addr = base + offset
            if addr >> 16 != high:
                high = addr >> 16
                lines.append(hex_record(0, 4, high.to_bytes(2, "big")))
            lines.append(hex_record(addr & 0xFFFF, 0, data[offset:offset + 16]))
    lines.append(hex_record(0, 1, b""))
    (BUILD / "HomeGuard_OTA_Factory.hex").write_text("\n".join(lines) + "\n", encoding="ascii")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--uv4", default=shutil.which("UV4") or r"D:\Dev\KeilSTM32\UV4\UV4.exe")
    parser.add_argument("--fromelf", default=shutil.which("fromelf") or r"D:\Dev\KeilSTM32\ARM\ARMCC\bin\fromelf.exe")
    parser.add_argument("--factory-version", type=int, default=1)
    parser.add_argument("--generate-only", action="store_true")
    args = parser.parse_args()
    if not 0 < args.factory_version <= 0xFFFFFFFF:
        parser.error("factory version 必须为 1 到 4294967295")
    projects = project_files()
    if not args.generate_only:
        run_keil(projects, args.uv4, args.fromelf)
        factory(args.factory_version)
