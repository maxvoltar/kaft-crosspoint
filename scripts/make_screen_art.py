#!/usr/bin/env python3
"""Regenerates the Kaft artwork headers from the Figma exports in assets/kaft/:

  src/images/ScreenArt.h               boot, sleep and crash screen art
  src/components/icons/tabIcons.h      bottom tab bar icons
  src/components/icons/statusBarIcons.h  status bar icons
  src/components/icons/controlCenterIcons.h  frontlight panel icons
  src/components/icons/kaftIcons.h     list, header and picker icons

Inputs (Figma file UqA1GqkJgcLfs31Yyye0Y7, exported as SVG / PNG at 2x)
  Icons: logo 1:556, sleep 1:277, error 26:1775, home 1:395, library 4:1392,
  folder 1:433, transfer 4:1334, settings 1:305, battery-100 1:31, -75 1:37,
  -50 1:43, -25 1:49, -00 1:55, -charging 1:66, wifi-100 1:192, -66 1:201,
  -33 1:217, -00 1:233, -off 1:242, bluetooth 1:273, -disconnected 28:3161,
  -off 28:3175. Frontlight panel: minus 1:487, plus 1:491, light 1:363, moon 1:351,
  restart 1:283, warmth 36:5416, orientation-portrait 43:5892, -portrait-inverted
  44:5908, -landscape 44:5934, -landscape-inverted 44:5989. Lists, headers,
  pickers: trash 1:401, chevron-right 1:81, folder-closed 53:8487, book 1:407,
  usb 1:261, hotspot 68:10388, refresh 1:495, search 49:7284, online 76:16688,
  sun 1:324, add 107:10264, finished 107:12145, info 107:12101 (logo and settings
  as above). Titles: boot 26:1762, sleep 28:1839, going-to-sleep 36:4805
  (same title art as sleep, so not used), crash 26:1804.:
  assets/kaft/icons/*.svg    24x24 icon components
  assets/kaft/titles/*.png   title blocks at 2x (556 px wide); only the title
                             rows are used, the subtitle is UI text

Needs rsvg-convert and ImageMagick (magick). Usage, from the repository root:
  python3 scripts/make_screen_art.py [assets/kaft]

Masks are 1 bit, row-major, MSB first, natural orientation. Screen art and
status icons are 0 = ink, tab icons 1 = ink, as their drawing code expects
(see components/MaskIcon.h). Screen art sizes are physical pixels (1.5x UI
scale: every size is a multiple of 3, so it maps to whole logical units).
"""
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCREEN_ICON = 192  # px; the 24 px component at 8x
TAB_ICON = 112  # px; 28 design px at 4x
STATUS_ICON = 48  # px; 24 design px at 2x
TITLE_ROWS = 105  # 2x px kept from the top of a title block

SCREEN_ICONS = [("IconLogo", "logo"), ("IconSleep", "sleep"), ("IconError", "error")]
SCREEN_TITLES = [("TitleKaft", "boot"), ("TitleShhh", "sleep"), ("TitleCrash", "crash")]
TAB_ICONS = [
    ("kTabIconHome", "home"),
    ("kTabIconLibrary", "library"),
    ("kTabIconFolder", "folder"),
    ("kTabIconTransfer", "transfer"),
    ("kTabIconSettings", "settings"),
]
STATUS_ICONS = [
    ("icon_battery100_mask", "battery-100"),
    ("icon_battery75_mask", "battery-75"),
    ("icon_battery50_mask", "battery-50"),
    ("icon_battery25_mask", "battery-25"),
    ("icon_battery00_mask", "battery-00"),
    ("icon_batteryCharging_mask", "battery-charging"),
    ("icon_wifi66_mask", "wifi-66"),
    ("icon_wifi00_mask", "wifi-00"),
    ("icon_wifiOff_mask", "wifi-off"),
    ("icon_bluetooth_mask", "bluetooth"),
    ("icon_bluetoothDisconnected_mask", "bluetooth-disconnected"),
    ("icon_bluetoothOff_mask", "bluetooth-off"),
]
CONTROL_ICONS = [
    ("icon_cc_minus_mask", "minus"),
    ("icon_cc_plus_mask", "plus"),
    ("icon_cc_light_mask", "light"),
    ("icon_cc_warmth_mask", "warmth"),
    ("icon_cc_sleep_mask", "sleep"),
    ("icon_cc_moon_mask", "moon"),
    ("icon_cc_restart_mask", "restart"),
    ("icon_cc_portrait_mask", "orientation-portrait"),
    ("icon_cc_portraitInverted_mask", "orientation-portrait-inverted"),
    ("icon_cc_landscape_mask", "orientation-landscape"),
    ("icon_cc_landscapeInverted_mask", "orientation-landscape-inverted"),
]
# List rows, screen headers and picker options.
KAFT_ICONS = [
    ("icon_k_trash_mask", "trash"),
    ("icon_k_chevronRight_mask", "chevron-right"),
    ("icon_k_folder_mask", "folder-closed"),
    ("icon_k_book_mask", "book"),
    ("icon_k_wifi_mask", "wifi-100"),
    ("icon_k_library_mask", "library"),
    ("icon_k_hotspot_mask", "hotspot"),
    ("icon_k_usb_mask", "usb"),
    ("icon_k_refresh_mask", "refresh"),
    ("icon_k_search_mask", "search"),
    ("icon_k_online_mask", "online"),
    ("icon_k_logo_mask", "logo"),
    ("icon_k_sun_mask", "sun"),
    ("icon_k_add_mask", "add"),
    ("icon_k_settings_mask", "settings"),
    ("icon_k_finished_mask", "finished"),
    ("icon_k_info_mask", "info"),
]


def run(*args):
    return subprocess.run(args, check=True, capture_output=True)


def pack_pbm(pbm, ink_is_zero):
    # P4: header, then rows of bytes with 1 = black.
    m = re.match(rb"P4\s+(\d+)\s+(\d+)\s", pbm)
    w, h = int(m.group(1)), int(m.group(2))
    body = pbm[m.end():]
    return w, h, bytes((b ^ 0xFF) if ink_is_zero else b for b in body)


def to_mask(args, ink_is_zero=True):
    out = run("magick", *args, "-colorspace", "Gray", "-threshold", "50%", "pbm:-").stdout
    return pack_pbm(out, ink_is_zero)


def render_svg(path, size, tmp):
    """Rasterizes an icon without the Figma backdrop rects: black on white,
    with every non-transparent part (gray ones too) as ink."""
    src = re.sub(r"<rect[^>]*/>\n?", "", open(path).read())
    svg = os.path.join(tmp, "icon.svg")
    open(svg, "w").write(src)
    png = os.path.join(tmp, "icon.png")
    open(png, "wb").write(run("rsvg-convert", "-w", str(size), "-h", str(size), svg).stdout)
    # Alpha to black on white.
    flat = os.path.join(tmp, "flat.png")
    run("magick", png, "-alpha", "extract", "-negate", flat)
    return flat


def icon_mask(path, size, tmp, ink_is_zero):
    return to_mask([render_svg(path, size, tmp)], ink_is_zero)


# Figma fills that are painted: primary ink and the secondary gray. Anything
# else on a path (debug reds, #d9d9d9 helpers) is never rendered.
INK_FILLS = {"#20201f"}
GRAY_FILLS = {"#92908d"}


def split_layers(path):
    """Splits a Figma icon export into (ink svg, gray svg or None) by path fill.
    Backdrop rects are dropped; paths with other fills are skipped with a warning."""
    src = re.sub(r"<rect[^>]*/>\n?", "", open(path).read())
    layers = {"ink": src, "gray": src}
    found = {"ink": False, "gray": False}
    for m in re.finditer(r"<path\b[^>]*/>", src):
        fill = re.search(r'\sfill="([^"]*)"', m.group(0))
        color = fill.group(1).lower() if fill else ""
        if color in INK_FILLS:
            kind = "ink"
        elif color in GRAY_FILLS:
            kind = "gray"
        else:
            print(f"warning: {os.path.basename(path)}: skipping path with fill {color!r}", file=sys.stderr)
            for k in layers:
                layers[k] = layers[k].replace(m.group(0), "")
            continue
        found[kind] = True
        other = "gray" if kind == "ink" else "ink"
        layers[other] = layers[other].replace(m.group(0), "")
    return tuple(layers[k] if found[k] else None for k in ("ink", "gray"))


def layer_mask(svg_text, size, tmp):
    svg = os.path.join(tmp, "layer.svg")
    open(svg, "w").write(svg_text)
    return icon_mask(svg, size, tmp, True)[2]


def two_tone_header(name_for, items, icons, size, tmp):
    """Emits per icon: `<name>_mask` (primary layer, only if there is one),
    `<name>_gray` (secondary layer, only if there is one) and `<name>`, a
    MaskArt {ink, gray}."""
    text = ""
    for name, f in items:
        ink_svg, gray_svg = split_layers(f"{icons}/{f}.svg")
        base = name[: -len("_mask")]
        ink = layer_mask(ink_svg, size, tmp) if ink_svg else None
        gray = layer_mask(gray_svg, size, tmp) if gray_svg else None
        if ink:
            text += array(base + "_mask", ink)
        if gray:
            text += array(base + "_gray", gray)
        text += (
            f"static constexpr MaskArt {base} = {{{base + '_mask' if ink else 'nullptr'}, "
            f"{base + '_gray' if gray else 'nullptr'}}};\n\n"
        )
    return text


def title_mask(path):
    base = ["(", path, "-background", "white", "-alpha", "remove", "-crop", f"556x{TITLE_ROWS}+0+0", "+repage", ")"]
    trim = run("magick", *base, "-colorspace", "Gray", "-threshold", "50%", "-trim", "-format", "%w", "info:").stdout
    w = int(trim) + 6
    w += (-w) % 3
    return to_mask(base + ["-gravity", "center", "-background", "white", "-extent", f"{w}x{TITLE_ROWS}"])


def array(name, data):
    s = f"static const uint8_t {name}[] = {{\n"
    for i in range(0, len(data), 16):
        s += "    " + ", ".join(f"0x{b:02X}" for b in data[i : i + 16]) + ",\n"
    return s + "};\n\n"


def write(path, text):
    with open(os.path.join(ROOT, path), "w") as f:
        f.write(text)


def main():
    src = os.path.join(ROOT, sys.argv[1] if len(sys.argv) > 1 else "assets/kaft")
    icons = os.path.join(src, "icons")
    with tempfile.TemporaryDirectory() as tmp:
        # Screen art: 0 = ink.
        arrays, dims = "", ""
        items = [(n, icon_mask(f"{icons}/{f}.svg", SCREEN_ICON, tmp, True)) for n, f in SCREEN_ICONS]
        items += [(n, title_mask(f"{src}/titles/{f}.png")) for n, f in SCREEN_TITLES]
        for name, (w, h, data) in items:
            arrays += f"// {name}: {w}x{h}\n" + array(name, data)
            dims += f"constexpr int {name}W = {w};\nconstexpr int {name}H = {h};\n"
        write(
            "src/images/ScreenArt.h",
            "#pragma once\n#include <cstdint>\n\n// Generated by scripts/make_screen_art.py from assets/kaft. 1-bit masks,\n"
            "// 0 = ink, physical pixels (see the script header).\n\n" + arrays + dims,
        )

        # Tab icons: 1 = ink.
        text = (
            "#pragma once\n#include <cstdint>\n\n// Generated by scripts/make_screen_art.py from assets/kaft. Tab bar icons\n"
            f"// (home, library, folder, transfer, settings): {TAB_ICON}x{TAB_ICON}, row-major, MSB first,\n"
            "// 1 = ink; drawn by drawMaskIcon at 56 px physical (28 px in the design).\n"
            f"constexpr int TAB_ICON_SRC = {TAB_ICON};\n\n"
        )
        for name, f in TAB_ICONS:
            text += array(name, icon_mask(f"{icons}/{f}.svg", TAB_ICON, tmp, False)[2])
        write("src/components/icons/tabIcons.h", text.rstrip("\n") + "\n")

        # Status bar icons: 0 = ink. Two-tone icons keep their secondary gray
        # (#92908d) in a second mask; each icon is a MaskArt {ink, gray}.
        text = (
            "#pragma once\n#include <cstdint>\n\n#include \"components/MaskIcon.h\"\n\n"
            "// Generated by scripts/make_screen_art.py from assets/kaft. Status bar\n"
            "// icons (24x24 in the design) as 1-bit masks in natural orientation: bit 0 = ink.\n"
            "// `<name>_mask` is the primary layer, `<name>_gray` the secondary one (only where\n"
            "// the icon has it); `<name>` pairs them for drawMaskArt.\n"
            f"constexpr int STATUS_ICON_SRC = {STATUS_ICON};\n\n"
        )
        text += two_tone_header(None, STATUS_ICONS, icons, STATUS_ICON, tmp)
        write("src/components/icons/statusBarIcons.h", text.rstrip("\n") + "\n")


        # Frontlight panel icons: same format as the status bar icons.
        text = (
            "#pragma once\n#include <cstdint>\n\n#include \"components/MaskIcon.h\"\n\n"
            "// Generated by scripts/make_screen_art.py from assets/kaft. Frontlight\n"
            "// panel icons (24x24 in the design) as 1-bit masks in natural orientation: bit 0 = ink.\n"
            "// Drawn by drawMaskArt; same format and size as statusBarIcons.h, whose icon_bluetooth\n"
            f"// and icon_bluetoothOff the Bluetooth tile reuses.\nconstexpr int CC_ICON_SRC = {STATUS_ICON};\n\n"
        )
        text += two_tone_header(None, CONTROL_ICONS, icons, STATUS_ICON, tmp)
        write("src/components/icons/controlCenterIcons.h", text.rstrip("\n") + "\n")

        # List, header and picker icons: same format as the status bar icons.
        text = (
            "#pragma once\n#include <cstdint>\n\n#include \"components/MaskIcon.h\"\n\n"
            "// Generated by scripts/make_screen_art.py from assets/kaft. List row, screen\n"
            "// header and picker icons (24x24 in the design) as 1-bit masks in natural\n"
            "// orientation: bit 0 = ink. Drawn by drawMaskArt.\n"
            f"constexpr int KAFT_ICON_SRC = {STATUS_ICON};\n\n"
        )
        text += two_tone_header(None, KAFT_ICONS, icons, STATUS_ICON, tmp)
        write("src/components/icons/kaftIcons.h", text.rstrip("\n") + "\n")


main()
