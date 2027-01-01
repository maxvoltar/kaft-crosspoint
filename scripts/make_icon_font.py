#!/usr/bin/env python3
"""Packs the Figma icons in assets/kaft/icons/ into one small TrueType font:

  src/components/icons/iconFontData.h  the font bytes, for IconArt.cpp only
  src/components/icons/kaftIcons.h     one IconArt per icon: its glyphs and ink bounds

Usage, from the repository root:
  pip install fonttools skia-pathops
  python3 scripts/make_icon_font.py

To add an icon: export it from Figma as an SVG into assets/kaft/icons/, add it to
ICONS and run this. Every icon is drawn at any size from the same outlines.

An icon has one glyph per tone: ink, gray (icon/tertiary) and dark (icon/secondary),
told apart by the path fills in LAYER_FILLS. The glyphs of one icon share its artboard,
whose height is one em, so they line up when drawn at the same place.

Figma file UqA1GqkJgcLfs31Yyye0Y7: the icons are on page 26:1724, the 96 px ones come from the
"Error" and empty state frames, the button mapping drawings from "Devices" 293:9696 and 293:9695.
Nodes: logo 1:556, sleep 1:277, error 26:1775, home 1:395, library 4:1392, folder 1:433,
transfer 4:1334, settings 1:305, battery-100 1:31, -75 1:37, -50 1:43, -25 1:49, -00 1:55,
-charging 1:66, wifi-100 1:192, -66 1:201, -33 1:217, -00 1:233, -off 1:242, bluetooth 1:273,
-disconnected 28:3161, -off 28:3175. Frontlight panel: minus 1:487, plus 1:491, light 1:363,
moon 1:351, restart 1:283, warmth 36:5416, orientation-portrait 43:5892, -portrait-inverted
44:5908, -landscape 44:5934, -landscape-inverted 44:5989. Rating: star 737:36847,
star-filled 737:36856, star-half 737:36870. Lists, headers, pickers: trash 1:401,
chevron-right 1:81, chevron-left 1:77, folder-closed 53:8487, book 1:407, usb 1:261, hotspot
68:10388, refresh 1:495, search 49:7284, online 76:16688, frontlight (Figma "controls" art)
96:7745, advanced (settings, icon/secondary) 242:10865, add 107:10264, finished 107:12145, info
107:12101, settings-files /-display /-controls /-library /-wifi (Settings root rows, 328:72515
328:72435 328:72467 328:72483 328:72499), file-folder /-book /-image /-font /-other (file
browser rows, 338:61347 338:62220 338:62392 338:62511 339:62654) (logo and settings as above),
series 765:907 (each series under "Add to series"),
time and image (list cover placeholders, 18 px in 107:11622, exported on a 24 px grid), child-
tertiary (the gray "Leading Icon" of the Book details "Book in series" row, 456:70064). Empty
screens (Figma 455:68081 unread, 455:68363 finished, 455:68822 book, 96 px): empty-unread,
empty-finished, empty-book; empty-install is install 760:907 at 96 px. Titles of the boot, sleep
and crash screens (text outlined, as drawn in Figma): title-kaft 26:1734, title-shhh 28:1840,
title-crash 26:1805.
"""
import io
import math
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

import pathops
from fontTools.fontBuilder import FontBuilder
from fontTools.misc.transform import Identity, Transform
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.recordingPen import RecordingPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.svgLib.path.parser import parse_path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "assets" / "kaft" / "icons"
OUT = ROOT / "src" / "components" / "icons"

UPM = 2048
CURVE_ERROR = 0.6  # font units; 2048 units are 24 design px, so 1/140 of a design px
FIRST_CODEPOINT = 0xE000
BOUNDS = 240  # IconArt bounds are in 240ths of the artboard: 10 per design px of a 24 px icon

# Figma fills that are painted. #373635 is the X4 Pro drawing's black, #92908d the older export of
# icon/tertiary (#a09e9b). A path with any other fill is a helper (debug red, #d9d9d9) and is never drawn.
LAYERS = ("ink", "gray", "dark")
LAYER_FILLS = {"#20201f": "ink", "#373635": "ink", "#92908d": "gray", "#a09e9b": "gray", "#5c5b59": "dark"}

# (C++ name, svg). A comment starts a group in the header.
ICONS = [
    "Status row and in-book status bar",
    ("icon_battery100", "battery-100"),
    ("icon_battery75", "battery-75"),
    ("icon_battery50", "battery-50"),
    ("icon_battery25", "battery-25"),
    ("icon_battery00", "battery-00"),
    ("icon_batteryCharging", "battery-charging"),
    ("icon_wifi100", "wifi-100"),
    ("icon_wifi66", "wifi-66"),
    ("icon_wifi33", "wifi-33"),
    ("icon_wifi00", "wifi-00"),
    ("icon_wifiOff", "wifi-off"),
    ("icon_bluetooth", "bluetooth"),
    ("icon_bluetoothDisconnected", "bluetooth-disconnected"),
    ("icon_bluetoothOff", "bluetooth-off"),
    "Control panel",
    ("icon_cc_minus", "minus"),
    ("icon_cc_plus", "plus"),
    ("icon_cc_light", "light"),
    ("icon_cc_warmth", "warmth"),
    ("icon_cc_autoWarmth", "auto-warmth"),
    ("icon_cc_sleep", "sleep"),
    ("icon_cc_moon", "moon"),
    ("icon_cc_portrait", "orientation-portrait"),
    ("icon_cc_portraitInverted", "orientation-portrait-inverted"),
    ("icon_cc_landscape", "orientation-landscape"),
    ("icon_cc_landscapeInverted", "orientation-landscape-inverted"),
    ("icon_cc_inverted", "inverted"),
    "List rows, headers and pickers",
    ("icon_k_trash", "trash"),
    ("icon_k_chevronRight", "chevron-right"),
    ("icon_k_folder", "folder-closed"),
    ("icon_k_book", "book"),
    ("icon_k_wifi", "wifi-100"),
    ("icon_k_library", "library"),
    ("icon_k_hotspot", "hotspot"),
    ("icon_k_usb", "usb"),
    ("icon_k_refresh", "refresh"),
    ("icon_k_search", "search"),
    ("icon_k_online", "online"),
    ("icon_k_cloud", "cloud"),
    ("icon_k_logo", "logo"),
    ("icon_k_frontlight", "frontlight"),
    ("icon_k_add", "add"),
    ("icon_k_settings", "settings"),
    ("icon_k_finished", "finished"),
    ("icon_k_arrowLeft", "arrow-left"),
    ("icon_k_arrowRight", "arrow-right"),
    ("icon_k_arrowUp", "arrow-up"),
    ("icon_k_arrowDown", "arrow-down"),
    ("icon_k_arrowMove", "arrow-move"),
    ("icon_k_menu", "alignment-justified"),
    ("icon_k_backspace", "backspace"),
    ("icon_k_clear", "clear"),
    ("icon_k_shift", "shift-active"),
    ("icon_k_info", "info"),
    ("icon_k_home", "home"),
    ("icon_k_list", "list"),
    ("icon_k_type", "type"),
    ("icon_k_device", "device"),
    ("icon_k_advanced", "advanced"),
    ("icon_k_bookmarks", "bookmarks"),
    ("icon_k_clippings", "clippings"),
    ("icon_k_more", "more"),
    ("icon_k_chevronLeft", "chevron-left"),
    ("icon_k_child", "child"),
    ("icon_k_childTertiary", "child-tertiary"),
    ("icon_k_screenshot", "screenshot"),
    ("icon_k_plugins", "plugins"),
    ("icon_k_qrCode", "qr-code"),
    ("icon_k_clearCache", "clear-cache"),
    ("icon_k_radioChecked", "radio-checked"),
    ("icon_k_radioUnchecked", "radio-unchecked"),
    ("icon_k_x", "x"),
    ("icon_k_wifiSignal100", "wifi-signal-100"),
    ("icon_k_wifiSignal66", "wifi-signal-66"),
    ("icon_k_wifiSignal33", "wifi-signal-33"),
    ("icon_k_wifiSignal00", "wifi-00"),
    ("icon_k_lock", "lock"),
    ("icon_k_play", "play"),
    ("icon_k_time", "time"),
    ("icon_k_image", "image"),
    ("icon_k_series", "series"),
    "Bottom tab bar (NavTabBar; no theme shows it now)",
    ("icon_tab_folder", "folder"),
    ("icon_tab_transfer", "transfer"),
    "Button mapping: row badges (ink) and badges on the device drawing (dark), then the drawings",
    ("icon_k_badge1", "badge-1"),
    ("icon_k_badge2", "badge-2"),
    ("icon_k_badge3", "badge-3"),
    ("icon_k_badge4", "badge-4"),
    ("icon_k_deviceBadge1", "device-badge-1"),
    ("icon_k_deviceBadge2", "device-badge-2"),
    ("icon_k_deviceBadge3", "device-badge-3"),
    ("icon_k_deviceBadge4", "device-badge-4"),
    ("icon_device_plus", "button-device"),
    ("icon_device_x4pro", "button-device-x4pro"),
    "Settings and file browser rows",
    ("icon_k_settingsFiles", "settings-files"),
    ("icon_k_settingsDisplay", "settings-display"),
    ("icon_k_settingsControls", "settings-controls"),
    ("icon_k_settingsLibrary", "settings-library"),
    ("icon_k_settingsWifi", "settings-wifi"),
    ("icon_k_fileFolder", "file-folder"),
    ("icon_k_fileBook", "file-book"),
    ("icon_k_fileImage", "file-image"),
    ("icon_k_fileFont", "file-font"),
    ("icon_k_fileOther", "file-other"),
    "Empty states and message screens, 96 design px",
    ("icon_empty_unread", "empty-unread"),
    ("icon_empty_finished", "empty-finished"),
    ("icon_empty_book", "empty-book"),
    ("icon_empty_file", "empty-file"),
    ("icon_empty_sd_card", "empty-sd-card"),
    ("icon_empty_image", "empty-image"),
    ("icon_empty_error", "empty-error"),
    ("icon_empty_wifi", "empty-wifi"),
    ("icon_empty_wifi_failed", "empty-wifi-failed"),
    ("icon_empty_lock", "empty-lock"),
    ("icon_empty_sync", "empty-sync"),
    ("icon_empty_cloud", "empty-cloud"),
    ("icon_empty_list", "empty-list"),
    ("icon_empty_plugins", "empty-plugins"),
    ("icon_empty_settings", "empty-settings"),
    ("icon_empty_crosspoint", "empty-crosspoint"),
    ("icon_empty_usb", "empty-usb"),
    ("icon_empty_logo", "empty-logo"),
    ("icon_empty_install", "empty-install"),
    ("icon_empty_clock", "empty-clock"),
    ("icon_empty_button", "empty-button"),  # drawn for Button mapping, not in Figma
    "Rating",
    ("icon_k_star", "star"),
    ("icon_k_starHalf", "star-half"),
    ("icon_k_starFilled", "star-filled"),
    "Welcome to Kaft, with the numbers 1 to 4 of the device drawing",
    ("icon_k_deviceBadge5", "device-badge-5"),
    "Boot, sleep and crash screens: the titles' artboard is the design's 278 x 52 text box, too wide for the bounds",
    ("icon_screen_error", "error"),
    ("icon_title_kaft", "title-kaft"),
    ("icon_title_shhh", "title-shhh"),
    ("icon_title_crash", "title-crash"),
]


def parse_transform(text):
    """An SVG transform attribute; the exports only use translate and scale."""
    t = Identity
    for op, args in re.findall(r"(\w+)\(([^)]*)\)", text or ""):
        v = [float(a) for a in re.split(r"[\s,]+", args.strip())]
        if op == "translate":
            t = t.translate(v[0], v[1] if len(v) > 1 else 0)
        elif op == "scale":
            t = t.scale(v[0], v[1] if len(v) > 1 else v[0])
        else:
            sys.exit(f"error: unsupported transform {op!r}")
    return t


def svg_layers(name):
    """{layer: pathops.Path} in font units (y up, the artboard's height is UPM), and the artboard's
    width in font units. Rects (Figma's backdrops) and paths with other fills are left out."""
    root = ET.parse(SRC / f"{name}.svg").getroot()
    _, _, w, h = (float(v) for v in root.get("viewBox").split())
    k = UPM / h
    layers = {}

    def walk(node, t):
        tag = node.tag.split("}")[-1]
        if tag in ("defs", "clipPath", "mask"):
            return
        t = t.transform(parse_transform(node.get("transform")))
        if tag == "path":
            layer = LAYER_FILLS.get((node.get("fill") or "").lower())
            if node.get("stroke"):
                sys.exit(f"error: {name}.svg has a stroke; outline it in Figma first")
            if layer is None:
                print(f"note: {name}.svg: left out a path with fill {node.get('fill')!r}", file=sys.stderr)
                return
            rule = pathops.FillType.EVEN_ODD if node.get("fill-rule") == "evenodd" else pathops.FillType.WINDING
            path = pathops.Path(fillType=rule)
            parse_path(node.get("d"), TransformPen(path.getPen(glyphSet=None), t))
            # Overlaps and even-odd holes become plain outlines, wound the way TrueType fills them.
            path.simplify(fix_winding=True, keep_starting_points=False)
            path.draw(layers.setdefault(layer, pathops.Path()).getPen(glyphSet=None))
            return
        for child in node:
            walk(child, t)

    walk(root, Transform(k, 0, 0, -k, 0, UPM))
    return layers, round(w * k)


def make_glyph(path):
    pen = TTGlyphPen(None)
    path.draw(Cu2QuPen(pen, CURVE_ERROR, reverse_direction=False))
    return pen.glyph()


def build():
    glyphs = {".notdef": TTGlyphPen(None).glyph()}
    metrics = {".notdef": (UPM, 0)}
    cmap = {}
    made = {}  # svg -> its IconArt initializer
    lines = []
    for item in ICONS:
        if isinstance(item, str):
            lines.append(f"\n// {item}.")
            continue
        cname, svg = item
        if svg not in made:
            layers, width = svg_layers(svg)
            if not layers:
                sys.exit(f"error: {svg}.svg has nothing to draw")
            codes, boxes = [], []
            for layer in LAYERS:
                if layer not in layers:
                    codes.append("0")
                    continue
                code = FIRST_CODEPOINT + len(cmap)
                glyph_name = f"{svg}.{layer}"
                glyphs[glyph_name] = make_glyph(layers[layer])
                metrics[glyph_name] = (width, 0)
                cmap[code] = glyph_name
                codes.append(f"0x{code:04X}")
                boxes.append(layers[layer].bounds)
            left, right = min(b[0] for b in boxes), max(b[2] for b in boxes)
            top, bottom = UPM - max(b[3] for b in boxes), UPM - min(b[1] for b in boxes)
            clamp = lambda v: min(255, max(0, v))
            box = [clamp(math.floor(left * BOUNDS / UPM + 0.01)), clamp(math.ceil(right * BOUNDS / UPM - 0.01)),
                   clamp(math.floor(top * BOUNDS / UPM + 0.01)), clamp(math.ceil(bottom * BOUNDS / UPM - 0.01))]
            made[svg] = "{" + ", ".join(codes + [str(v) for v in box]) + "}"
        lines.append(f"inline constexpr IconArt {cname} = {made[svg]};")

    fb = FontBuilder(UPM, isTTF=True)
    fb.setupGlyphOrder(list(glyphs))
    fb.setupCharacterMap(cmap)
    fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics({n: (w, glyphs[n].xMin if hasattr(glyphs[n], "xMin") else 0)
                               for n, (w, _) in metrics.items()})
    fb.setupHorizontalHeader(ascent=UPM, descent=0)
    fb.setupPost(keepGlyphNames=False)
    font = fb.font
    font["head"].created = font["head"].modified = 0  # the same icons give the same bytes
    font.recalcTimestamp = False
    out = io.BytesIO()
    font.save(out)
    return out.getvalue(), lines, len(cmap)


def main():
    data, lines, count = build()
    head = "// Generated by scripts/make_icon_font.py from assets/kaft/icons. Do not edit; rerun the script.\n"
    rows = "\n".join("    " + ", ".join(f"0x{b:02X}" for b in data[i : i + 16]) + "," for i in range(0, len(data), 16))
    (OUT / "iconFontData.h").write_text(
        f"{head}#pragma once\n\n#include <cstdint>\n\ninline constexpr uint32_t ICON_FONT_SIZE = {len(data)};\n\n"
        f"alignas(4) static const uint8_t ICON_FONT[] = {{\n{rows}\n}};\n")
    (OUT / "kaftIcons.h").write_text(
        f'{head}#pragma once\n\n#include "components/IconArt.h"\n' + "\n".join(lines) + "\n")
    print(f"{count} glyphs, {len(data)} bytes")


main()
