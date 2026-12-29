This version brings book series to the Library, a clock on the sleep screen, new ways to show covers, and a faster, sharper Xteink X4 Pro.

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

## Library

- **Series.** On Unread and Finished, the books of a series stand together as one stack of covers with a count. Tap it to see every book in order. Kaft finds the series in the book's details or in its title, like "(Series Book 3)".
- **Add to series.** Press and hold a book to put it in a series, or take it out.
- **Reading** shows which book of the series you're in.
- **Mark as unread** for books you're reading. Your place is kept.
- **Hide from library.** Hidden books are listed in Settings > Library > Hidden books.
- **Change a title.** In a book's details, tap Title to change how it's named on your reader, or Book in series to set its number. The book file itself stays as it is.
- Books in a series have their number in front of the title.
- **Books folder.** Choose the one folder the Library looks in, in Settings > Library.
- The Library refreshes after you add books in USB drive mode.
- A new scroll indicator, and solid black progress bars.

## Sleep screen

- **Clock.** The sleep screen can show the time, light or dark, with your book's cover inside the digits if you like. It uses a little more battery. Metalio E-Ink 4 Plus and Xteink X4 Pro only.
- **Your own picture** can be a JPG or PNG. Put several in a `sleep` folder to get a random one each time.
- **Tiled, Fill or Fit.** Tiled is new: it shows the whole cover and fills the edges with mirrored copies.
- Everything about the sleep screen is on one page now.

## Reading

- The end of a book shows the covers of what to read next.
- More font sizes, with half steps up to 16 pt, and simpler steps for margins, line height and word spacing.
- **Dictionary** pages use the font, size and spacing you chose for the book.
- The status bar shows one "Book progress": page numbers or a percentage, of the chapter or the book.
- The status bar's title can show the book and the chapter together.
- Holding one half of a word that's split over two lines selects the whole word.
- Go to % has its own screen with a keypad when you read in landscape.
- Auto warmth can turn on night mode at night.
- Swipe from the left edge to go back in the reader menu.
- A word that isn't in the dictionary gets its own page instead of a pop-up.
- Tap a clipping to go straight to its passage.
- Fixed: "Add bookmark" after holding a word no longer removes a bookmark the page already has.

## Getting around

- Swipe up from the bottom of any screen to go home. Swipe down from the top for the control panel.
- To pick a folder, tap its name. Tap the triangle to look inside.
- Menus no longer pile up. Open the control panel over a menu and the menu steps aside, then comes back when you close it.

## Settings

- Fewer settings with better defaults. Text and images are always smooth.
- Letter and word spacing are now with Font, line height with Spacing & layout.
- **Button mapping:** press a button on your reader to choose what it does.
- Wi-Fi, Bluetooth, Progress sync and Plugins each have their own place in Settings.
- Brightness has finer steps when the light is low. Warmth goes from 0 to 10.
- Keyboard layouts: use any single language you like.
- Online book catalogs (OPDS) are under + in the Library.

## Clock and Wi-Fi

- Set the date and time by hand in Settings > Clock.
- The clock corrects itself each time the reader joins Wi-Fi.
- The Wi-Fi icon shows how strong the signal is.
- After you add a network, the reader says "Network saved".
- Tick "Show password" to see what you type in a password field.

## Metalio E-Ink 4 Plus

- Typing reacts faster. A new key starts before the last one is done, and a few soft edges settle two seconds later.
- Picks up quick taps better, also after the reader has been lying still.
- Charges, and shows up on your computer, when you plug the cable in while it's awake.
- Icons have smooth edges, and text keeps an even weight after a menu closes.

## Xteink X4 Pro

- Much less flashing: most screens and key presses redraw only what changes. Some X4 Pros have a different screen inside, which we couldn't try. If yours still flashes a lot or shows leftovers of the last screen, tell us.
- Faster screens, and lists that scroll with a single flash.
- Sharper text and icons.
- Inverted colors look right: gray areas and smooth edges in menus, and dimming that darkens.
- Lines and light icons are darker, so they're easier to see.
- The sleep clock can show your book's cover inside the digits.

## Other readers

- **Bluetooth remotes:** pairing a second remote no longer makes the reader forget the first. This doesn't apply to the Metalio E-Ink 4 Plus, which kept both already.
- **BOOX Picco:** charging and touch fixes for newer units. We haven't tried them ourselves.

## Design

- The update and message screens have the Kaft logo, new icons and a progress bar.

## If you update from an earlier version

- Paragraph indentation is now on or off. If you had set a width, it turns on at a fixed one.
- Publisher fonts is now on or off. If you used "Headings and accents", it turns off.
- The dark, light and blank sleep screens are gone. If you used one, you get your book's cover.
- If the status bar showed both page numbers and a percentage, it keeps the page numbers.
- Your books, your place in them and your other settings stay. The Library reads your books again the first time, which can take a moment.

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

- **To Kaft 1.1.0** (Metalio E-Ink 4 Plus and Xteink X4 Pro): download it from https://github.com/maxvoltar/kaft-crosspoint/releases/tag/1.1.0 and install it in either way above.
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
