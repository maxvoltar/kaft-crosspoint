# Kaft guide

Kaft is reading software for the Metalio E-Ink 4 Plus. This guide covers the
basics. To install or update Kaft, see the [README](README.md#install).

## Your library

The device opens on your library. It has three parts, chosen at the bottom of
the screen:

- **Reading** shows the books you are reading, the most recent in front. Tap
  the cover to open it. Tap left or right of the cover to see the others.
- **Unread** lists the books you have not started.
- **Finished** lists the books you have read.

Unread and Finished show covers as a list or a grid: Settings > Library.

The books of a series stand together as one stack. The number next to the name
says how many are on that shelf. Tap it to see every book of the series in order.

Press and hold a book to mark it as finished or unread, add it to a series,
hide it, see its details or remove it from the device. Hidden books are listed
in Settings > Library > Hidden books.

In the details, tap Title to change how the book is named on this device, or
Book in series to set its number. An empty title brings back the book's own.

You can rate a book when you finish it, or in its details. Tap a star to give
that many, and tap it again for half a star less. To remove a rating, tap the
first star until it is empty.

The icons at the top open the light controls, Add books and Settings.

## Adding books

Copy `.epub` files to the memory card with a computer, or use Add books to send
them over Wi-Fi from a browser, from Calibre, or from an OPDS catalog. New
books show up under Unread. Hold an OPDS server in the list to change it.

## Reading

Tap the edges of the page to turn pages, or use the buttons. Swipe to turn
pages too.

You choose which part of the screen turns forward, turns back or opens the
menu: reader menu > Advanced settings > Page turning > Tap targets. There are
four layouts: Columns, Rows, Menu on top and Menu in the middle.

The bar at the bottom shows how far you are in the book. Its small marks are
the chapter breaks.

## The reader menu

Open the menu to change how the book looks or to move around in it. Settings
that change the page, like the font, text size or margins, open over the book,
so you see the result as you change it.

- **Font** has the typeface, size, weight, word and letter spacing, and focus
  reading. Weight only works with `.ttf` and `.otf` fonts.
- **Spacing & layout** has line height, paragraph spacing, indents, alignment and
  margins.
- **Navigation** has the chapters and Go to %.
- **Advanced settings** has the status bar, page turning, side swipes and the
  dictionary.

## Fonts

Kaft uses the Allo typeface. To read in another font, copy `.ttf` or `.otf`
files to a `fonts` folder on the memory card. Variable fonts work too. See
[SD card fonts](docs/sd-card-fonts.md).

## Light

Tap the sun to open the light controls for brightness and warmth. At 0%
brightness the light is off. Auto warmth
makes the light warmer in the evening on a schedule you set: Settings >
Display > Auto warmth. It needs the clock, which is set when the device
connects to Wi-Fi, or by hand in Settings > System > Clock > Date and time.

In a book and on the Reading screen, swipe up or down on the left side for
brightness, or on the right side for warmth if auto warmth is off. To turn this off: reader
menu > Advanced settings > Side swipes.

## Sleep

The device sleeps after a while without use, or when you press the power
button. It shows the cover of your book while it sleeps. In Settings >
Display > Sleep screen you can choose a clock, your own picture or the page you
were on instead. The clock uses a little more battery. For your own picture, tap
Choose picture and pick a BMP, JPG or PNG on the memory card. Pick one in a folder
called `sleep` to see a random picture from that folder each time.

## Settings

- **Library**: how books are shown, the folder your books are in, hidden books
  and refreshing the library. When you pick a folder, tap its name to choose it
  or the triangle to look inside.
- **Wi-Fi**, **Bluetooth**, **Progress sync** and **Plugins** each have their own
  row in Settings.
- **Display**: auto warmth, scale, interface font and text size, battery, sleep,
  screen refresh and screen offset. Scale (Metalio E-Ink 4 Plus and Xteink X4
  Pro), from XS to XL, sizes the whole interface; the text of your books keeps
  its size. Use Screen offset when the screen is not centered in its case: move
  each edge until it lines up.
- **Controls**: what each button does, including the power button, and
  vibration.
- **System**: language, keyboards, clock, updates and about.

## Updates

Settings > System > Check for updates looks for a new Kaft release over Wi-Fi.
If there is one, you see what's new before you install it.

## When something goes wrong

After a crash, Kaft saves a report called `crash_report.txt` to the memory
card.
If the device keeps restarting, install Kaft again from a computer, as in the
[README](README.md#install). Your books stay on the card.

More help is in [troubleshooting](docs/troubleshooting.md). Kaft is an early,
personal project: report problems on
[GitHub](https://github.com/maxvoltar/kaft-crosspoint/issues), with the crash
report if there is one.
