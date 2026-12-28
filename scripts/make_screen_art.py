#!/usr/bin/env python3
"""Regenerates the Kaft artwork headers from the Figma exports in assets/kaft/:

  src/images/ScreenArt.h               boot, sleep and crash screen art
  src/components/icons/tabIcons.h      bottom tab bar icons
  src/components/icons/statusBarIcons.h  status bar icons
  src/components/icons/controlCenterIcons.h  frontlight panel icons
  src/components/icons/kaftIcons.h     list, header and picker icons
  src/components/icons/emptyStateIcons.h  96 px icons of the empty screens

Inputs (Figma file UqA1GqkJgcLfs31Yyye0Y7, exported as SVG / PNG at 2x)
  Icons: logo 1:556, sleep 1:277, error 26:1775, home 1:395, library 4:1392,
  folder 1:433, transfer 4:1334, settings 1:305, battery-100 1:31, -75 1:37,
  -50 1:43, -25 1:49, -00 1:55, -charging 1:66, wifi-100 1:192, -66 1:201,
  -33 1:217, -00 1:233, -off 1:242, bluetooth 1:273, -disconnected 28:3161,
  -off 28:3175. Frontlight panel: minus 1:487, plus 1:491, light 1:363, moon 1:351,
  restart 1:283, warmth 36:5416, orientation-portrait 43:5892, -portrait-inverted
  44:5908, -landscape 44:5934, -landscape-inverted 44:5989. Lists, headers,
  pickers: trash 1:401, chevron-right 1:81, chevron-left 1:77, folder-closed
  53:8487, book 1:407, usb 1:261, hotspot 68:10388, refresh 1:495, search 49:7284, online 76:16688,
  frontlight (Figma "controls" art) 96:7745, advanced (settings, icon/secondary) 242:10865, add 107:10264, finished 107:12145, info 107:12101, settings-files /-display /-controls /-library /-wifi
  (Settings root rows, 328:72515 328:72435 328:72467 328:72483 328:72499), file-folder
  /-book /-image /-font /-other (file browser rows, 338:61347 338:62220 338:62392 338:62511 339:62654) (logo and settings
  as above), time and image (list cover placeholders, 18 px in 107:11622,
  exported on a 24 px grid), child-tertiary (the gray "Leading Icon" of the Book details
  "Book in series" row, 456:70064). Empty screens (Figma 455:68081 unread, 455:68363 finished,
  455:68822 book, 96 px): empty-unread, empty-finished, empty-book. Titles: boot 26:1762, sleep 28:1839, going-to-sleep 36:4805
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
STATUS_ICON = 96  # px; twice the 48 px the 4 Plus draws a 24 design px icon at, so its edges come out gray
FOUR_TONE_ICON = 72  # px; about twice the 35 px the X4 Pro draws a 24 design px icon at, in whole bytes per row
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
    ("icon_wifi100_mask", "wifi-100"),
    ("icon_wifi66_mask", "wifi-66"),
    ("icon_wifi33_mask", "wifi-33"),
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
    ("icon_cc_autoWarmth_mask", "auto-warmth"),
    ("icon_cc_sleep_mask", "sleep"),
    ("icon_cc_moon_mask", "moon"),
    ("icon_cc_portrait_mask", "orientation-portrait"),
    ("icon_cc_portraitInverted_mask", "orientation-portrait-inverted"),
    ("icon_cc_landscape_mask", "orientation-landscape"),
    ("icon_cc_landscapeInverted_mask", "orientation-landscape-inverted"),
    ("icon_cc_inverted_mask", "inverted"),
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
    ("icon_k_cloud_mask", "cloud"),
    ("icon_k_logo_mask", "logo"),
    ("icon_k_frontlight_mask", "frontlight"),
    ("icon_k_add_mask", "add"),
    ("icon_k_settings_mask", "settings"),
    ("icon_k_finished_mask", "finished"),
    ("icon_k_arrowLeft_mask", "arrow-left"),
    ("icon_k_arrowRight_mask", "arrow-right"),
    ("icon_k_arrowUp_mask", "arrow-up"),
    ("icon_k_arrowDown_mask", "arrow-down"),
    ("icon_k_menu_mask", "alignment-justified"),
    ("icon_k_backspace_mask", "backspace"),
    ("icon_k_clear_mask", "clear"),
    ("icon_k_shift_mask", "shift-active"),
    ("icon_k_info_mask", "info"),
    ("icon_k_home_mask", "home"),
    ("icon_k_list_mask", "list"),
    ("icon_k_type_mask", "type"),
    ("icon_k_device_mask", "device"),
    ("icon_k_advanced_mask", "advanced"),
    ("icon_k_bookmarks_mask", "bookmarks"),
    ("icon_k_clippings_mask", "clippings"),
    ("icon_k_more_mask", "more"),
    ("icon_k_chevronLeft_mask", "chevron-left"),
    ("icon_k_child_mask", "child"),
    ("icon_k_childTertiary_mask", "child-tertiary"),
    ("icon_k_screenshot_mask", "screenshot"),
    ("icon_k_plugins_mask", "plugins"),
    ("icon_k_qrCode_mask", "qr-code"),
    ("icon_k_clearCache_mask", "clear-cache"),
    ("icon_k_radioChecked_mask", "radio-checked"),
    ("icon_k_radioUnchecked_mask", "radio-unchecked"),
    ("icon_k_x_mask", "x"),
    ("icon_k_wifiSignal100_mask", "wifi-signal-100"),
    ("icon_k_wifiSignal66_mask", "wifi-signal-66"),
    ("icon_k_wifiSignal33_mask", "wifi-signal-33"),
    ("icon_k_wifiSignal00_mask", "wifi-00"),
    ("icon_k_lock_mask", "lock"),
    ("icon_k_play_mask", "play"),
    ("icon_k_time_mask", "time"),
    ("icon_k_image_mask", "image"),
    # Button mapping: row badges (dark ink) and the secondary-gray badges drawn on the device and the badges drawn on the device.
    ("icon_k_badge1_mask", "badge-1"),
    ("icon_k_badge2_mask", "badge-2"),
    ("icon_k_badge3_mask", "badge-3"),
    ("icon_k_badge4_mask", "badge-4"),
    ("icon_k_deviceBadge1_mask", "device-badge-1"),
    ("icon_k_deviceBadge2_mask", "device-badge-2"),
    ("icon_k_deviceBadge3_mask", "device-badge-3"),
    ("icon_k_deviceBadge4_mask", "device-badge-4"),
    # Settings root rows, in the list's secondary gray (#5c5b59).
    ("icon_k_settingsFiles_mask", "settings-files"),
    ("icon_k_settingsDisplay_mask", "settings-display"),
    ("icon_k_settingsControls_mask", "settings-controls"),
    ("icon_k_settingsLibrary_mask", "settings-library"),
    ("icon_k_settingsWifi_mask", "settings-wifi"),
    # File browser rows (#5c5b59).
    ("icon_k_fileFolder_mask", "file-folder"),
    ("icon_k_fileBook_mask", "file-book"),
    ("icon_k_fileImage_mask", "file-image"),
    ("icon_k_fileFont_mask", "file-font"),
    ("icon_k_fileOther_mask", "file-other"),
]
# Screen offset: the 96 px move icon, rendered at 2 panel px per design px.
MOVE_ICON = 192
MOVE_ICONS = [("icon_k_arrowMove_mask", "arrow-move")]
# Empty Library screens: 96 design px icons, in the tertiary gray.
EMPTY_ICONS = [
    ("icon_empty_unread_mask", "empty-unread"),
    ("icon_empty_finished_mask", "empty-finished"),
    ("icon_empty_book_mask", "empty-book"),
    ("icon_empty_file_mask", "empty-file"),
    # Message screens (error, result and empty states; Figma "Error" frames 484:*).
    ("icon_empty_sd_card_mask", "empty-sd-card"),
    ("icon_empty_image_mask", "empty-image"),
    ("icon_empty_error_mask", "empty-error"),
    ("icon_empty_wifi_mask", "empty-wifi"),
    ("icon_empty_wifi_failed_mask", "empty-wifi-failed"),
    ("icon_empty_lock_mask", "empty-lock"),
    ("icon_empty_sync_mask", "empty-sync"),
    ("icon_empty_cloud_mask", "empty-cloud"),
    ("icon_empty_list_mask", "empty-list"),
    ("icon_empty_plugins_mask", "empty-plugins"),
    ("icon_empty_settings_mask", "empty-settings"),
    ("icon_empty_crosspoint_mask", "empty-crosspoint"),
    ("icon_empty_usb_mask", "empty-usb"),
    ("icon_empty_logo_mask", "empty-logo"),  # the logo component (1:556) at 4x
    ("icon_empty_refresh_mask", "empty-refresh"),  # refresh (1:495) at 4x
    ("icon_empty_clock_mask", "empty-clock"),  # time (107:11622), the circle 72 px
    ("icon_empty_button_mask", "empty-button"),  # drawn for Button mapping, not in Figma
]
EMPTY_ICON = 288  # px; 96 design px at 3x, 1.5 times the size the 4 Plus draws it at, so its edges come out gray
FOUR_TONE_EMPTY_ICON = 192  # px; the X4 Pro draws it at about 140 px
# Button mapping device drawings (Figma "Devices" 293:9696 and 293:9695), rasterized at 2 panel px
# per design px: (svg, C name prefix, width, height). Metalio 4 Plus 123.387 x 205.645 design px,
# Xteink X4 Pro 104 x 162.
BUTTON_DEVICES = (
    ("button-device", "ButtonDevice", 247, 411),
    ("button-device-x4pro", "ButtonDeviceX4Pro", 208, 324),
)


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


def strip_backdrop(src):
    """Drops Figma's backdrop rects. Clip paths go first: their own rect would
    be dropped too, and an empty clip hides the whole icon."""
    src = re.sub(r"<clipPath\b.*?</clipPath>\n?", "", src, flags=re.S)
    src = re.sub(r'\sclip-path="[^"]*"', "", src)
    return re.sub(r"<rect[^>]*/>\n?", "", src)


def render_svg(path, size, tmp):
    """Rasterizes an icon without the Figma backdrop rects: black on white,
    with every non-transparent part (gray ones too) as ink."""
    src = strip_backdrop(open(path).read())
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


# Figma fills that are painted: primary ink and the two secondary grays.
# Anything else on a path (debug reds, #d9d9d9 helpers) is never rendered.
# The gray layer was #92908d (Ink 09) before the four-shade palette; it is now
# icon/tertiary, shade 2 (#a09e9b). Both are accepted.
LAYER_FILLS = {"ink": {"#20201f"}, "gray": {"#92908d", "#a09e9b"}, "dark": {"#5c5b59"}}
LAYERS = tuple(LAYER_FILLS)


def split_layers(path):
    """Splits a Figma icon export into (ink, gray, dark) svgs, each None when
    empty, by path fill. Backdrop rects are dropped; paths with other fills are
    skipped with a warning."""
    src = strip_backdrop(open(path).read())
    layers = {k: src for k in LAYERS}
    found = {k: False for k in LAYERS}
    for m in re.finditer(r"<path\b[^>]*/>", src):
        fill = re.search(r'\sfill="([^"]*)"', m.group(0))
        color = fill.group(1).lower() if fill else ""
        kind = next((k for k, fills in LAYER_FILLS.items() if color in fills), None)
        if kind is None:
            print(f"warning: {os.path.basename(path)}: skipping path with fill {color!r}", file=sys.stderr)
        else:
            found[kind] = True
        for k in LAYERS:
            if k != kind:
                layers[k] = layers[k].replace(m.group(0), "")
    return tuple(layers[k] if found[k] else None for k in LAYERS)


def layer_mask(svg_text, size, tmp):
    svg = os.path.join(tmp, "layer.svg")
    open(svg, "w").write(svg_text)
    return icon_mask(svg, size, tmp, True)[2]


def two_tone_header(name_for, items, icons, size, tmp):
    """Emits per icon one array per non-empty layer: `<name>_mask` (primary),
    `<name>_gray` (#92908d) and `<name>_dark` (#5c5b59), then `<name>`, a
    MaskArt {ink, gray, dark}."""
    text = ""
    for name, f in items:
        base = name[: -len("_mask")]
        names = []
        for layer, svg in zip(("_mask", "_gray", "_dark"), split_layers(f"{icons}/{f}.svg")):
            if svg:
                data = layer_mask(svg, size, tmp)
                if all(b == 0xFF for b in data):
                    sys.exit(f"error: {f}.svg: the {layer[1:]} layer has paths but renders empty")
                text += array(base + layer, data)
                names.append(base + layer)
            else:
                names.append("nullptr")
        text += f"static constexpr MaskArt {base} = {{{', '.join(names)}}};\n\n"
    return text


def icon_set(src_name, items, icons, tmp, four_tone=FOUR_TONE_ICON, gray16=STATUS_ICON):
    """The icons at both source sizes (24 design px ones by default): one for the
    four-tone X4 Pro, one for the 4 Plus. A build compiles only its own."""
    sizes = (("#if CROSSPOINT_GRAY_UI_4TONE", four_tone), ("#else", gray16))
    text = ""
    for guard, size in sizes:
        text += f"{guard}\nconstexpr int {src_name} = {size};\n\n" + two_tone_header(None, items, icons, size, tmp)
    return text + "#endif\n\n"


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

        # Status bar icons: 0 = ink. Secondary grays (#92908d, #5c5b59) get
        # masks of their own; each icon is a MaskArt {ink, gray, dark}.
        text = (
            "#pragma once\n#include <cstdint>\n\n#include \"components/MaskIcon.h\"\n\n"
            "// Generated by scripts/make_screen_art.py from assets/kaft. Status bar\n"
            "// icons (24x24 in the design) as 1-bit masks in natural orientation: bit 0 = ink.\n"
            "// `<name>_mask` is the primary layer, `<name>_gray` and `<name>_dark` the secondary\n"
            "// grays (only where the icon has them); `<name>` groups them for drawMaskArt.\n"
        )
        text += icon_set("STATUS_ICON_SRC", STATUS_ICONS, icons, tmp)
        write("src/components/icons/statusBarIcons.h", text.rstrip("\n") + "\n")


        # Frontlight panel icons: same format as the status bar icons.
        text = (
            "#pragma once\n#include <cstdint>\n\n#include \"components/MaskIcon.h\"\n\n"
            "// Generated by scripts/make_screen_art.py from assets/kaft. Frontlight\n"
            "// panel icons (24x24 in the design) as 1-bit masks in natural orientation: bit 0 = ink.\n"
            "// Drawn by drawMaskArt; same format and size as statusBarIcons.h, whose icon_bluetooth\n"
            "// the Bluetooth tile reuses.\n"
        )
        text += icon_set("CC_ICON_SRC", CONTROL_ICONS, icons, tmp)
        write("src/components/icons/controlCenterIcons.h", text.rstrip("\n") + "\n")

        # List, header and picker icons: same format as the status bar icons.
        text = (
            "#pragma once\n#include <cstdint>\n\n#include \"components/MaskIcon.h\"\n\n"
            "// Generated by scripts/make_screen_art.py from assets/kaft. List row, screen\n"
            "// header and picker icons (24x24 in the design) as 1-bit masks in natural\n"
            "// orientation: bit 0 = ink. Drawn by drawMaskArt.\n"
        )
        text += icon_set("KAFT_ICON_SRC", KAFT_ICONS, icons, tmp)
        text += f"constexpr int KAFT_MOVE_SRC = {MOVE_ICON};\n\n"
        text += two_tone_header(None, MOVE_ICONS, icons, MOVE_ICON, tmp)
        write("src/components/icons/kaftIcons.h", text.rstrip("\n") + "\n")

        # Empty screen icons: same format as the list icons, at 96 design px.
        text = (
            "#pragma once\n#include <cstdint>\n\n#include \"components/MaskIcon.h\"\n\n"
            "// Generated by scripts/make_screen_art.py from assets/kaft. The 96 px icons of the\n"
            "// empty Library screens as 1-bit masks in natural orientation: bit 0 = ink.\n"
        )
        text += icon_set("EMPTY_ICON_SRC", EMPTY_ICONS, icons, tmp, FOUR_TONE_EMPTY_ICON, EMPTY_ICON)
        write("src/components/icons/emptyStateIcons.h", text.rstrip("\n") + "\n")

        # Button mapping device drawings: one 0 = ink mask each, rendered at its own size.
        text = (
            "#pragma once\n#include <cstdint>\n\n// Generated by scripts/make_screen_art.py from assets/kaft. The Button mapping\n"
            "// device drawings, row-major, MSB first, bit 0 = ink.\n"
        )
        for name, cname, dw, dh in BUTTON_DEVICES:
            svg = os.path.join(tmp, "device.svg")
            open(svg, "w").write(strip_backdrop(open(f"{icons}/{name}.svg").read()))
            png = os.path.join(tmp, "device.png")
            open(png, "wb").write(run("rsvg-convert", "-w", str(dw), "-h", str(dh), svg).stdout)
            flat = os.path.join(tmp, "device-flat.png")
            run("magick", png, "-alpha", "extract", "-negate", flat)
            w, h, data = to_mask([flat])
            macro = re.sub(r"(?<!^)(?=[A-Z])", "_", cname).upper()
            text += (
                f"\nconstexpr int {macro}_W = {w};\nconstexpr int {macro}_H = {h};\n"
                + array(f"k{cname}Mask", data)
            )
        write("src/components/icons/buttonDeviceArt.h", text.rstrip("\n") + "\n")


main()
