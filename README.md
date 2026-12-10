# Kaft

<table>
  <tr>
    <td width="33%"><img src="docs/images/photos/library.jpg" alt="Kaft library screen showing the book you are reading" width="100%"></td>
    <td width="33%"><img src="docs/images/photos/keyboard.jpg" alt="Kaft on-screen keyboard" width="100%"></td>
    <td width="33%"><img src="docs/images/photos/reader-menu.jpg" alt="Kaft reader menu over a book page" width="100%"></td>
  </tr>
</table>

Kaft is e-reader firmware for small e-ink devices, with a user interface
designed from scratch. It is a fork of
[CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader):
CrossPoint does the hard work of reading books and talking to the hardware,
and Kaft replaces what you see and touch.

Kaft is an early, personal project. Expect rough edges and changes between
versions.

## The thinking behind it

The goal is to design an e-reader interface for small devices, starting from
scratch, and to rethink what readers need from their reading device.

Most e-reader software copies the conventions of older e-reader software.
Kaft questions each of them instead: if a screen, setting or control does not
help someone read, it should not be there. So far that has led to these
choices:

- **Your books are the home screen.** The device opens on what you are
  reading now, with the cover in front. Unread and finished books are one tap
  away. There is no separate home screen and no tab bar.
- **Made for touch.** Controls have a comfortable minimum size, sheets close
  with a tap outside or a swipe down, and the selection cursor stays hidden
  until you press a button.
- **Menus turn pages, long lists scroll.** A menu that covers part of the
  screen turns pages: reader settings take at most 60% of the screen height
  (80% in landscape), so your book stays in view, and the rest goes on the
  next page. A list that fills the whole screen, like the chapters of a book
  or your unread books, scrolls when you swipe.
- **A progress bar that shows the book's shape.** The bar in the reader is cut
  into chapters, so you can see how far the next break is. Page numbers can
  count the chapter or the whole book.
- **Real type.** The interface uses the [Allo](https://github.com/joshpuckett/allo)
  typeface. Books use it too, or any `.ttf` or `.otf` font you put on the
  memory card, including variable fonts. Text size and weight are adjustable
  for both; a variable font uses its own weights.
- **Grays, not dither.** The interface uses the panel's 16 gray levels as flat
  tones for icons, covers and smooth text edges.
- **Quiet moments.** Boot, sleep and error screens are designed screens. When
  the device goes to sleep it shows the cover of your book first and does its
  background work after.

The interface is designed in Figma first and then built to match.

## What Kaft changes

Compared with CrossPoint, these are the biggest differences:

- A new look, also called Kaft: lists, menus, keyboard and control panel. It is
  the only look: CrossPoint's other themes and the UI Theme setting are gone.
- Your library is the home screen, split into Reading, Unread and Finished.
  Unread and Finished show covers, as a list or a grid (Settings > Library).
- The reading progress bar is cut into chapters, and page numbers can count
  the whole book.
- You choose where to tap to turn pages or open the menu, from four layouts.
- Allo is the built-in typeface, and you can make text heavier.
- Auto warmth: the light gets warmer in the evening on a schedule you set
  (Settings > Display > Auto warmth). Changing the warmth by hand pauses the
  schedule until its next step. It needs the clock to have been set over Wi-Fi.
- New start, sleep and crash screens.
- One device only: the Metalio E-Ink 4 Plus.
- Its own version numbers, releases and updates.

## Made with AI

Everything Kaft adds to CrossPoint was made with AI. The interface is designed
by a person in Figma; the code that builds it was written by AI coding agents
([Claude Code](https://claude.com/claude-code)), then checked on a real
device. This README was written the same way.

## How current it is with CrossPoint

Kaft is built on top of CrossPoint and takes in its changes from time to time.

| What | Details |
| --- | --- |
| Last update from CrossPoint | 3 December 2026 |
| CrossPoint version | 2.1.0 (in development) |
| CrossPoint commit | [`899f10e7`](https://github.com/crosspoint-reader/crosspoint-reader/commit/899f10e7) on the Metalio E-Ink 4 Plus branch ([pull request 4277](https://github.com/crosspoint-reader/crosspoint-reader/pull/4277)) |
| Single fixes taken since | 8 December 2026: missing characters in books that use CSS `text-transform` ([`0528c2f7`](https://github.com/crosspoint-reader/crosspoint-reader/commit/0528c2f7)), fewer cover reloads on the home screen of CrossPoint's Cover Grid theme, which Kaft does not use ([`82b59e25`](https://github.com/crosspoint-reader/crosspoint-reader/commit/82b59e25)) |

Other fixes and features added to CrossPoint after 3 December 2026 are not in
Kaft yet.

## Supported devices

| Device | Status |
| --- | --- |
| Metalio E-Ink 4 Plus | Supported. This is the device Kaft is designed and tested on. |

Kaft needs what the 4 Plus has: a touch screen, 16 gray levels and extra
memory (PSRAM) for `.ttf` fonts. The other devices CrossPoint runs on are not
supported and get no Kaft builds. For those, use
[CrossPoint Reader](https://crosspointreader.com) itself.

## Install

You need a Metalio E-Ink 4 Plus, a USB-C cable and a computer with Chrome or
Edge.

1. Download `kaft-<version>-metalio_eink4_plus.bin` from the
   [latest release](https://github.com/maxvoltar/kaft-crosspoint/releases/latest).
2. Connect the device to your computer with the USB-C cable and wake it.
3. Open the CrossPoint flash tools at <https://crosspointreader.com/#flash-tools>
   and select the Metalio E-Ink 4 Plus.
4. Choose "Custom .bin" and give it the file you downloaded. The page adds the
   other parts the device needs.
5. Wait for it to finish. The device restarts into Kaft.

Installing does not touch the books on the memory card.

To add reading fonts, copy `.ttf` or `.otf` files to a `fonts` folder on the
memory card. See [SD card fonts](docs/sd-card-fonts.md).

### Update

Install the newer file the same way. The device can also look for a new Kaft
release itself over Wi-Fi: Settings > System > Check for updates.

### Go back to CrossPoint

Open the same flash tools page, select the Metalio E-Ink 4 Plus and install a
CrossPoint release.

## Versions

Kaft has its own version number, separate from CrossPoint's. The device shows
it when it starts, at the bottom of Settings and under Settings > System > About.

- `0.1.0` is a release, downloaded from this page.
- `0.1.0-dev.1735-65ef328` is a build made from source: the version it is
  working toward, a build number that goes up with every change, and the exact
  commit. A `+` at the end means it had unsaved changes.

Each [release](https://github.com/maxvoltar/kaft-crosspoint/releases) lists what
changed.

## Build it yourself

You need [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html)
6.2 or newer, running on Python 3.13.

```bash
git clone --recursive https://github.com/maxvoltar/kaft-crosspoint.git
```

```bash
cd kaft-crosspoint
```

Build and flash a connected device:

```bash
pio run -e metalio_eink4_plus -t upload
```

[THEME-NOTES.md](THEME-NOTES.md) explains how the Kaft code is laid out, how
to run the desktop preview and how to pull in changes from CrossPoint.

### Making a release

1. Set the new version under `[kaft]` in `platformio.ini` and push.
2. Publish a GitHub release whose tag is that version, for example `0.2.0`
   (no `v`).
3. The "Kaft release" workflow builds the firmware and attaches
   `kaft-<version>-metalio_eink4_plus.bin` to the release.

The tag must equal the version in `platformio.ini`, or the workflow stops.

## Credits and license

Kaft is built on [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader)
and the [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk), and would not
exist without the people who make them. Metalio E-Ink 4 Plus support comes
from the CrossPoint community.

The code is under the [MIT License](LICENSE), as CrossPoint is. Fonts and
third-party code keep their own licenses, listed in [licenses](licenses/).
