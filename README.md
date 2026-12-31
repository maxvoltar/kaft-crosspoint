# Kaft

<table>
  <tr>
    <td width="33%"><img src="docs/images/photos/library.jpg" alt="Kaft library screen showing the book you are reading" width="100%"></td>
    <td width="33%"><img src="docs/images/photos/keyboard.jpg" alt="Kaft on-screen keyboard" width="100%"></td>
    <td width="33%"><img src="docs/images/photos/reader-menu.jpg" alt="Kaft reader menu over a book page" width="100%"></td>
  </tr>
</table>

Kaft is a calm interface for e-readers, designed from scratch. Your books are
the home screen, and what doesn't help you read is left out.

This page is for the small readers in the table below. Do you have a Kindle,
Kobo, PocketBook or something else?
[Find your reader and its download here](https://github.com/maxvoltar/kaft#downloads).
It's the same Kaft.

Kaft is an early, personal project. Expect rough edges and changes between
versions.

## Supported devices

| Device | Status |
| --- | --- |
| Metalio E-Ink 4 Plus | Supported. This is the device Kaft is designed and tested on. |
| Xteink X4 Pro | Tested, and works okay. Some screens can be slow to change, but reading isn't. Its screen shows 4 gray levels instead of 16. |
| Metalio E-Ink 4, EEGO Reader A4, M5Stack Paper Mono, BOOX Picco, Seeed reTerminal Sticky | Not tried on a real device yet. Releases have a file for each, for people who want to help test. |

Kaft is designed for a touch screen and needs extra memory (PSRAM). A few
other devices CrossPoint runs on have that memory, but get no Kaft file. You
can [compile Kaft for those yourself](#install-with-an-ai-agent), at your own
risk. The Xteink X3 and X4 can't run Kaft: use
[CrossPoint Reader](https://crosspointreader.com) itself.

## Install

You need a supported device, a USB-C cable and a computer with Chrome or
Edge.

1. Download the file for your device from the
   [latest release](https://github.com/maxvoltar/kaft-crosspoint/releases/latest).
   The end of its name tells you which reader it is for:

   | Reader | File ends in |
   | --- | --- |
   | Metalio E-Ink 4 Plus | `metalio_eink4_plus.bin` |
   | Xteink X4 Pro | `x4pro.bin` |
   | Metalio E-Ink 4 | `metalio_eink4.bin` |
   | EEGO Reader A4 | `eego_a4.bin` |
   | M5Stack Paper Mono | `papermono.bin` |
   | BOOX Picco | `picco.bin` |
   | Seeed reTerminal Sticky | `sticky.bin` |

2. Connect the device to your computer with the USB-C cable and wake it.
3. Open the install page at <https://crosspointreader.com/#flash-tools> and
   select your device. It belongs to CrossPoint, the software Kaft is built on.
4. Choose "Custom .bin" and give it the file you downloaded. The page adds the
   other parts the device needs.
5. Wait for it to finish. The device restarts into Kaft.

Installing does not touch the books on the memory card.

To add reading fonts, copy `.ttf` or `.otf` files to a `fonts` folder on the
memory card. See [SD card fonts](docs/sd-card-fonts.md).

### Install with an AI agent

An AI coding agent that runs on your computer, such as Claude Code or Codex,
can install Kaft with you. It can also compile Kaft for a device that has no
file in our releases. Connect your device and give the agent this:

```text
Help me install Kaft on my e-reader. Read this page first and follow it:
https://raw.githubusercontent.com/maxvoltar/kaft-crosspoint/theme/docs/agent-install.md
Ask me which reader I have, and ask before you write anything to it.
```

**At your own risk.** Of the devices on this page, we have only tried the
Metalio E-Ink 4 Plus and the Xteink X4 Pro. On any other, the screen, touch or
battery may not work, or it may not start at all. The agent makes a copy of
what is on your device first, but we can't promise that you can put it back.
If you try it, please [tell us how it went](https://github.com/maxvoltar/kaft/issues/new/choose).

The steps are in [Install Kaft with an AI agent](docs/agent-install.md). You
can follow them without an agent too.

### Update

Install the newer file the same way. The device can also look for a new Kaft
release itself over Wi-Fi: Settings > System > Check for updates. It picks the
file for its own model.

### Go back to CrossPoint

Open the same install page, select your device and install a CrossPoint
release.

## Report a problem

[Open an issue](https://github.com/maxvoltar/kaft/issues/new/choose) and say
which reader you have. A photo of the screen helps a lot. Ideas are welcome in
the same place.

## The thinking behind it

The goal is to design an e-reader interface from scratch, and to rethink what
readers need from their reading device.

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
  into chapters, so you can see how far the next break is. Page numbers or a
  percentage can count the chapter or the whole book.
- **Real type.** The interface uses the [Allo](https://github.com/joshpuckett/allo)
  typeface. Books use it too, or any `.ttf` or `.otf` font you put on the
  memory card, including variable fonts. Text size and weight are adjustable
  for both; a variable font uses its own weights. (`.cpfont` files have a fixed
  weight.)
- **Even grays.** Icons, covers and the edges of letters use the screen's real
  grays instead of a pattern of dots.
- **Quiet moments.** The start, sleep and error screens are designed too. When
  the device goes to sleep it shows the cover of your book first and does its
  background work after.

The interface is designed in Figma first and then built to match.

## Made with AI

Everything Kaft adds to CrossPoint was made with AI. The interface is designed
by a person in Figma; the code that builds it was written by AI coding agents
([Claude Code](https://claude.com/claude-code)), then checked on a real
device. This README was written the same way.

---

The rest of this page is for people who want to know how Kaft compares with
CrossPoint, or who want to build it themselves.

## What's different from CrossPoint

Kaft for these readers is a fork of
[CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader).
CrossPoint does the hard work of reading books and talking to the hardware, and
Kaft replaces what you see and touch. These are the biggest differences:

- A new look, also called Kaft: lists, menus, keyboard and control panel. It is
  the only look: CrossPoint's other themes and the UI Theme setting are gone.
- Your library is the home screen, split into Reading, Unread and Finished.
  Unread and Finished show covers, as a list or a grid (Settings > Library).
- The reading progress bar is cut into chapters, and page numbers or a
  percentage can count the whole book.
- You choose where to tap to turn pages or open the menu, from four layouts.
- Allo is the built-in typeface, and you can make text heavier.
- Reads EPUB and text books. XTC books are not supported.
- Auto warmth: the light gets warmer in the evening on a schedule you set
  (Settings > Display > Auto warmth). Changing the warmth by hand pauses the
  schedule until its next step. It needs the clock to have been set, over
  Wi-Fi or by hand.
- The books of a series stand together as one stack, and you can add books to a
  series yourself or hide them from the Library.
- The sleep screen can show a clock, with your book's cover in the digits if you
  like. Metalio E-Ink 4 Plus and Xteink X4 Pro only.
- New start, sleep and crash screens.
- Made for the Metalio E-Ink 4 Plus, with support for the Xteink X4 Pro.
- Its own version numbers, releases and updates.

## How current it is with CrossPoint

Kaft is built on top of CrossPoint and takes in its changes from time to time.

| What | Details |
| --- | --- |
| Last update from CrossPoint | 17 December 2026 |
| CrossPoint version | 2.1.0 |
| CrossPoint commit | [`7b87ed8a`](https://github.com/crosspoint-reader/crosspoint-reader/commit/7b87ed8a) on the Metalio E-Ink 4 Plus branch ([pull request 4277](https://github.com/crosspoint-reader/crosspoint-reader/pull/4277)) |
| Single fixes taken since | 17 December 2026: the first automatic Wi-Fi connection gets the full time ([`665c2ec2`](https://github.com/crosspoint-reader/crosspoint-reader/commit/665c2ec2)), a refused Wi-Fi scan is retried ([`e0f8fa18`](https://github.com/crosspoint-reader/crosspoint-reader/commit/e0f8fa18)), the reader stays awake during auto page turn ([`1946892a`](https://github.com/crosspoint-reader/crosspoint-reader/commit/1946892a)), 100% only at a book's end ([`57c17e41`](https://github.com/crosspoint-reader/crosspoint-reader/commit/57c17e41)). 28 December 2026: faster code on the Metalio E-Ink 4 Plus ([`77ef104b`](https://github.com/crosspoint-reader/crosspoint-reader/commit/77ef104b)), a second Bluetooth remote keeps the first one paired ([`82bb8a3c`](https://github.com/crosspoint-reader/crosspoint-reader/commit/82bb8a3c)) |

Other fixes and features added to CrossPoint after 3 December 2026 are not in
Kaft yet.

## Versions

Kaft has its own version number, separate from CrossPoint's. The device shows
it when it starts, next to System in Settings and under Settings > System > About.

- `1.0.0` is a release, downloaded from the releases page.
- `1.0.1-dev.1735-65ef328` is a build made from source: the version it is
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

Build and flash a connected Metalio E-Ink 4 Plus:

```bash
pio run -e metalio_eink4_plus -t upload
```

The Xteink X4 Pro uses another platform version. Build it in its own
PlatformIO folder, so the two never share tools:

```bash
PLATFORMIO_CORE_DIR=~/.platformio-x4pro pio run -e x4pro -t upload
```

[THEME-NOTES.md](THEME-NOTES.md) explains how the Kaft code is laid out, how
to run the desktop preview and how to pull in changes from CrossPoint.

### Making a release

1. Set the new version under `[kaft]` in `platformio.ini` and push.
2. Publish a GitHub release whose tag is that version, for example `0.2.0`
   (no `v`). Start its text with a `## What's new` heading and a list of three
   to six short lines (`- Fixed: old text left on the page`). Readers show that
   list before they update, and nothing else from the page. Keep it at the very
   top: only the first 2 KB of the text is read.
3. The "Kaft release" workflow builds the firmware for each device and
   attaches it to the release as `kaft-<version>-<device>.bin`, each with its
   license file. Mark a test version, such as `1.2.0-rc.1`, as a pre-release:
   devices are only offered finished releases.

The tag must equal the version in `platformio.ini`, or the workflow stops.

## Credits and license

Kaft is built on [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader)
and the [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk), and would not
exist without the people who make them. Metalio E-Ink 4 Plus support comes
from the CrossPoint community.

The code is under the [MIT License](LICENSE), as CrossPoint is. Fonts and
third-party code keep their own licenses, listed in [licenses](licenses/).
