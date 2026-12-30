This version puts Settings in a clearer order, fixes the screen you see during an update, and brings gray menus to five more readers.

The files here are for the seven readers below. Do you have a Kindle, Kobo, PocketBook, reMarkable or something else? [Find your reader here](https://github.com/maxvoltar/kaft#downloads).

| Reader | File ends in | Tried by us |
|---|---|---|
| Metalio E-Ink 4 Plus | `metalio_eink4_plus.bin` | Yes |
| Xteink X4 Pro | `x4pro.bin` | Yes |
| Metalio E-Ink 4 | `metalio_eink4.bin` | Not yet |
| EEGO Reader A4 | `eego_a4.bin` | Not yet |
| M5Stack Paper Mono | `papermono.bin` | Not yet |
| BOOX Picco | `picco.bin` | Not yet |
| Seeed reTerminal Sticky | `sticky.bin` | Not yet |

**Already on Kaft 1.0.0 or newer?** Open Settings > System > Check for updates.

**Before you install on a reader marked "Not yet":** we haven't run Kaft on one ourselves. The screen, touch or battery may not work as they should. Only install it if you're comfortable putting other software back over USB.

How to install, go back and report a problem is at the bottom of this page.

## New

- **Settings are in a new order.** Your books come first, then connections, then the reader itself.
- **Menus use real grays** instead of patterns of dots on the Metalio E-Ink 4, EEGO Reader A4, M5Stack Paper Mono, BOOX Picco and Seeed reTerminal Sticky. We haven't seen this on a real one yet. If you have one of these, please send us a photo of a menu and tell us how it looks. If the grays don't look good on your reader, we'll bring the dots back.
- **Metalio E-Ink 4 Plus and E-Ink 4:** holding a word in a book or in the dictionary gives a short vibration, like a tap does.

## Fixed

- **Metalio E-Ink 4 Plus:** the screen could look broken while an update was downloading. You'll see the difference from the next update on, because this update is still installed by your current version.
- When you select a word near the side of the page, the handles point at the word again.
- Tapping outside a selection to close it vibrates, like other taps.
- The update screen shows the size in megabytes, such as "0.53 / 5.34 MB".

## If you update from an earlier version

- Your books, your place in them and your settings stay.
- On the five readers with new grays, book covers are made again once, so the Library opens more slowly the first time.
- Coming from 1.2.0 or older? Read [what changed in 1.2.1](https://github.com/maxvoltar/kaft-crosspoint/releases/tag/1.2.1) too.

---

# How to install

Your books stay on the memory card, but copy anything you can't lose to a computer first.

## Over Wi-Fi: your reader runs Kaft 1.0.0 or newer

On the reader, open Settings > System > Check for updates. Keep it charged and don't turn it off.

## From the memory card: your reader runs Kaft or CrossPoint

Not for the BOOX Picco.

1. Download the file for your reader. The name ends in your reader's name.
2. Copy it to the memory card.
3. On the reader, open Settings > System > SD card firmware update and pick the file.
4. Keep it charged and don't turn it off. It restarts into Kaft.

If you pick a file for another reader, it is refused and nothing changes.

## Over USB

You need a computer with Chrome or Edge, and a USB-C cable that carries data.

1. Download the file for your reader.
2. Connect the reader and wake it.
3. Open the install page, https://crosspointreader.com/#flash-tools, and choose your reader. It belongs to CrossPoint, the software Kaft is built on, and it works for Kaft too.
4. Choose "Custom .bin" and give it the file. Check the name twice: this way there is no check for the wrong reader.
5. Wait until it says it's done. The reader restarts into Kaft.

While this runs, the screen stays frozen and buttons do nothing. That's normal.

Does your reader still have its maker's own software, and might you want that back? Save it first: https://crosspointreader.com/debug has "Back up full flash". It takes about 25 minutes. That page can put such a copy back on the Xteink X4 Pro. For other readers, ask the maker how to restore the original software before you install.

## Go back

- **To Kaft 1.2.1:** download it from https://github.com/maxvoltar/kaft-crosspoint/releases/tag/1.2.1 and install it in either way above.
- **To CrossPoint:** open the same install page, choose your reader and install CrossPoint.
- **It doesn't start any more?** Use the USB way. If the computer doesn't see the reader, try another cable first.

## Later versions

Look for new versions in Settings > System > Check for updates. The reader picks the file for its own model.

## What to try on a reader marked "Not yet"

- Open a few of your own books and turn pages for ten minutes.
- Tap in all four corners. Does the reader respond where you tap?
- Change the font and its size.
- Let it sleep, wake it, and check that you're on the same page.
- Join Wi-Fi and set the clock.
- Charge it, and note how the battery does over a day or two.

## Report a problem

Open https://github.com/maxvoltar/kaft/issues/new/choose and choose "Something is wrong". Tell us:

- your reader's exact name
- the version (Settings > System > About)
- what you did, what you saw and what you expected
- a photo of the screen, if it helps

"It works fine" helps too: report that the same way, with your reader's name.
