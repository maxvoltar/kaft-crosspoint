# Install Kaft with an AI agent

This page is written for an AI coding agent (Claude Code, Codex or similar)
that runs on the person's own computer and helps them put Kaft on their
e-reader. People can follow it too.

You are installing Kaft, not developing it. Skip the contributor workflow in
`AGENTS.md` and `CLAUDE.md`. Don't change the code unless the person asks.

## Rules

1. **Ask before every step that writes to the reader.** Say what will be
   written, what is lost and how to go back. Then wait for a yes.
2. **Only use the build made for this exact reader.** Two readers with the
   same chip can be wired differently, and the wrong build can damage one. The
   chip name you read over USB does not tell you which reader it is.
3. **Never erase the whole flash, and never write eFuses.** Some readers keep
   factory calibration in the flash.
4. **Back up first** if nobody has tried Kaft on this reader.
5. **Stop when something doesn't match this page.** Tell the person what you
   saw. Don't force a write or try another reader's build.
6. **Don't say it works because it compiled.** Only the person can see the
   screen.

## 1. Find out which reader it is

Ask the person:

- The exact name of the reader, from the box, the back or the maker's page.
- What runs on it now: the maker's software, CrossPoint or Kaft.
- Whether anything on it has to be kept.

Kindle, Kobo, PocketBook, reMarkable and Android readers have their own files
and aren't covered here. Stop and follow
[their install steps](https://github.com/maxvoltar/kaft-koreader#install).

Then find the reader here. The build name is the PlatformIO environment.

| Reader | Build name | What to expect |
| --- | --- | --- |
| Metalio E-Ink 4 Plus | `metalio_eink4_plus` | Tested. Use the release file. |
| Xteink X4 Pro | `x4pro` | Tested. Use the release file. |
| Metalio E-Ink 4 | `metalio_eink4` | Never tried on a real one. |
| EEGO Reader A4 | `eego_a4` | Never tried on a real one. |
| M5Stack Paper Mono | `papermono` | Never tried on a real one. |
| BOOX Picco | `picco` | Never tried on a real one. |
| Seeed reTerminal Sticky | `sticky` | Never tried on a real one. |
| Xteink X4 Classic | `x4c` | Compile it. Never tried on a real one, and has no touch screen. |
| Waveshare ESP32-S3-ePaper-3.97 | `ws397` | Compile it. Never tried on a real one, and has no touch screen. |
| OnePage Reader | `onepage` | Compile it. Never tried on a real one, and has no touch screen. It has less memory than the others, so it may run out. |
| Xteink X3 and X4 | none | Can't run Kaft: they don't have the extra memory (PSRAM) it needs. Use [CrossPoint](https://crosspointreader.com). |

For any other reader, see [My reader isn't listed](#my-reader-isnt-listed).

If the table says "never tried", tell the person this before you go on, in your
own words:

> Nobody has run Kaft on this reader yet. The screen, touch, buttons or battery
> may not work, and it may not start at all. You do this at your own risk. We'll
> make a copy of what's on it first, but there is no promise that it can be put
> back.

Kaft is designed for a touch screen. On a reader with only buttons, some things
may be hard or impossible to reach. Say that too.

Go on only after a clear yes.

## 2. Choose the way to install

Look at the [latest release](https://github.com/maxvoltar/kaft-crosspoint/releases/latest).
Kaft's files are named `kaft-<version>-<build name>.bin`.

- **There is a file for this reader:** use it. Don't compile.
  - The reader runs Kaft: Settings > System > Check for updates, on the reader.
  - The reader runs CrossPoint: copy the file to the memory card, then on the
    reader Settings > System > SD card firmware update. It refuses a file for
    another reader. This doesn't work on the BOOX Picco.
  - Anything else: do step 3, then follow the
    [install steps in the README](../README.md#install). They use Chrome or
    Edge, so the person does the clicking.
- **There is no file for this reader, but it has a build name:** do steps 3
  to 6.

The memory card way also works for a file you compiled yourself, if the reader
already runs CrossPoint. Prefer it: nothing but the app is replaced. After
step 4, copy `.pio/build/<build name>/firmware.bin` to the card.

## 3. Connect and back up

Install [esptool](https://docs.espressif.com/projects/esptool/en/latest/) 5 or
newer in a Python virtual environment. Connect the reader with a USB-C cable
that carries data, wake it, and find its port:

```bash
esptool --port <port> flash-id
esptool --port <port> get-security-info
```

- **No port:** try another cable first. Then look up how this reader enters
  download mode (often: hold BOOT while you connect it). Some readers are sold
  with USB flashing turned off. Don't try to get around that here: CrossPoint
  has a page about [locked readers](https://crosspointreader.com/unlock).
- **Another chip than step 5 lists, or less than 16 MB of flash:** stop. It is
  not the reader you think it is.
- **Secure boot or flash encryption is on:** stop. Kaft can't be installed.

Copy the whole flash to the computer. This only reads, and can take up to half
an hour:

```bash
esptool --port <port> read-flash 0 ALL <reader>-backup.bin
```

Check that the file is as large as the flash. Tell the person where it is, that
it belongs to this one reader only, and that it can hold their Wi-Fi password,
so they shouldn't share it.

You can skip the backup on the Metalio E-Ink 4 Plus and the Xteink X4 Pro if
the person doesn't want the maker's software back.

## 4. Compile

You need Git and Python 3.13. Use the tag of the latest release:

```bash
git clone --recursive --branch <tag> https://github.com/maxvoltar/kaft-crosspoint.git
cd kaft-crosspoint
```

Keep the tools for this build in their own folder, so they can't mix with
another reader's:

```bash
export PLATFORMIO_CORE_DIR="$HOME/.platformio-kaft-<build name>"
```

Then do what the `build` job in
[kaft-release.yml](../.github/workflows/kaft-release.yml) does, from
"Install PlatformIO Core" up to "Build Kaft", in a virtual environment. That is
how Kaft's own files are made. Three things to watch:

- The version of PlatformIO Core matters: `6.1.19` for `sticky` and `onepage`,
  `6.2.0` for the others.
- `~/.platformio` in that file is your `PLATFORMIO_CORE_DIR`.
- Leave `KAFT_RELEASE` out. The reader then shows that this is your own build.

```bash
pio run -e <build name>
```

The first build downloads a few gigabytes of tools and takes 10 minutes or
more. If it fails, show the person the first error. Don't remove features or
change the reader's settings in `platformio.ini` to get past it.

## 5. Install over USB

Check these before you ask for the go-ahead:

- The backup exists and has the right size.
- The chip matches: ESP32-S31 for `metalio_eink4_plus`, ESP32-C61 for
  `onepage`, ESP32-S3 for all the others.
- The battery isn't nearly empty, and the cable can stay in.

```bash
pio run -e <build name> -t upload --upload-port <port>
```

This replaces the maker's software. Books on the memory card stay. On the BOOX
Picco it writes only the app and leaves the maker's recovery part in place, so
don't write that reader any other way.

The Waveshare board turns itself off a few seconds after a reset, which breaks
off a normal upload. Read "Flashing" in
`freeink-sdk/docs/waveshare-epaper-397-support.md` first.

While it writes, the screen doesn't change and the buttons do nothing. That is
normal.

## 6. Check it together

Ask the person to try these, one at a time:

- It starts, and the text is upright, sharp and not mirrored.
- Taps land where they tap, in all four corners. On a reader without a touch
  screen: every button does something sensible.
- A book from the memory card opens. Turn pages for ten minutes.
- It sleeps, wakes, and is still on the same page.
- It joins Wi-Fi, it charges, and the battery level looks right.

If the screen stays blank, wait a minute and restart it once. Then read what it
prints over USB with `pio device monitor -b 115200`.

## Go back

- **To the maker's software:** write the backup to the same reader. Never write
  a backup from another one.

  ```bash
  esptool --port <port> write-flash 0 <reader>-backup.bin
  ```

- **To CrossPoint:** use the
  [CrossPoint flash tools](https://crosspointreader.com/#flash-tools) if they
  list the reader.
- **It doesn't start and the computer doesn't see it:** try another cable, then
  download mode. Then ask for help, below.

## Tell us how it went

"It works" helps as much as "it doesn't": it's how a reader gets its own
release file. Offer to write the report, show it to the person, and post it
only if they say yes:
[open an issue](https://github.com/maxvoltar/kaft/issues/new/choose) with

- the reader's exact name and the build name
- the version from Settings > System > About
- what worked and what didn't in step 6
- a photo of the screen, if it helps

Leave out the backup, Wi-Fi names, passwords and serial numbers.

## Updates

A reader with its own file in Kaft's releases updates itself: Settings >
System > Check for updates. A reader without one won't find any. Get the new
tag, compile again and repeat step 5, or use the memory card.

## My reader isn't listed

Kaft needs an ESP32 reader with PSRAM, and is designed for a touch screen. If
the reader isn't in the table, Kaft has no build for it, even if CrossPoint
runs on it. The M5Paper v1.1, for example, can run CrossPoint, but Kaft
doesn't fit in its memory.

Tell the person that. Don't flash the build of a reader that looks alike.
Adding a reader is development work, for someone who has it in their hands and
accepts that it may break. If that's what they want, start with
"Building and testing on other devices" in
[touch-and-ui.md](contributing/touch-and-ui.md#building-and-testing-on-other-devices)
and the list of supported hardware in the
[FreeInk SDK](https://github.com/Free-Ink/freeink-sdk#supported-devices).
