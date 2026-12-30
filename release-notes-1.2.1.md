This version adds swipes along the sides of the page for brightness and warmth, and fixes what we found in 1.2.0.

The files here are for the seven readers below. Do you have a Kindle, Kobo, PocketBook, reMarkable or something else? [Find your reader here](https://github.com/maxvoltar/kaft#downloads).

| Reader | File ends in | Tried on a real one |
|---|---|---|
| Metalio E-Ink 4 Plus | `metalio_eink4_plus.bin` | Yes |
| Xteink X4 Pro | `x4pro.bin` | Yes |
| Metalio E-Ink 4 | `metalio_eink4.bin` | Not yet |
| EEGO Reader A4 | `eego_a4.bin` | Not yet |
| M5Stack Paper Mono | `papermono.bin` | Not yet |
| BOOX Picco | `picco.bin` | Not yet |
| Seeed reTerminal Sticky | `sticky.bin` | Not yet |

**Already on Kaft 1.0.0 or newer?** Open Settings > System > Check for updates.

**Before you install on a reader marked "Not yet":** nobody has run Kaft on a real device. The screen, touch or battery may not work as they should. Only install it if you're comfortable putting other software back over USB.

How to install, go back and report a problem is at the bottom of this page.

## New

- **Side swipes.** In a book, swipe up or down on the left side of the page for brightness, or on the right side for warmth. This works on readers with a light and a touch screen. You can turn it off in the book's menu, under Advanced settings > Side swipes.
- **Brightness goes down to 0%**, which turns the light off. The light button brings back the level you had before.
- **Book covers fill the sleep screen** on a new install. If you already chose a size, it stays.
- Opening a book for the first time says "Opening book…".
- After you fill in a detail of an online book catalog (OPDS), the reader says "Server saved", and the page shows the catalog's name.
- In Advanced settings, descriptions run the full width of the row.

## Fixed

- **Progress sync finds the same book on all your readers**, also when the file names differ. It now looks at the file's contents, as Kaft on Kindle and Kobo does.
- **Metalio E-Ink 4 Plus:** thin light lines around the digits of the sleep screen clock.
- **Xteink X4 Pro:** the light part of the progress bar in a book was too dark. It now has the same gray as in the Library.
- Wi-Fi turns off again if you cancel joining a network while the end date of a borrowed library book is being checked.

## If you update from an earlier version

- Progress sync's Document matching changes to Binary once. If one of your readers runs other software, set Document matching to Binary there too. If you prefer Filename, you can change it back.
- Your books, your place in them and your other settings stay.
- Coming from 1.1.0 or older? Read [what changed in 1.2.0](https://github.com/maxvoltar/kaft-crosspoint/releases/tag/1.2.0) too.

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

- **To Kaft 1.2.0:** download it from https://github.com/maxvoltar/kaft-crosspoint/releases/tag/1.2.0 and install it in either way above.
- **To CrossPoint:** open the same install page, choose your reader and install CrossPoint.
- **It doesn't start any more?** Use the USB way. If the computer doesn't see the reader, try another cable first.

## Later versions

Look for new versions in Settings > System > Check for updates. The reader picks the file for its own model.

## What to try on a reader nobody has tried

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
