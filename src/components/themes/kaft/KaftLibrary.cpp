// Kaft Library, Reading tab (Figma "Library - Reading"): the front book's cover
// with up to two covers peeking out behind it, a progress bar, and the title,
// author and progress text. Also the empty states of the Reading tab.
#include <GfxRenderer.h>
#include <HalGPIO.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>
#include <cmath>
#include <string>

#include "KaftTheme.h"
#include "RecentBooksStore.h"
#include "components/MaskIcon.h"
#include "components/UITheme.h"
#include "components/icons/kaftIcons.h"
#include "UiFontIds.h"
#include "fontIds.h"

namespace {
int D(const GfxRenderer& r, const int px) { return designToLogical(r, px); }

constexpr int COVER_W = 183;  // front cover, design px; the others are scaled from it
constexpr int COVER_H = 275;
constexpr int PAD = 32;       // design px above and below the stack
constexpr int GAP = 16;       // cover to bar, bar to text
constexpr int BAR_H = 8;      // thick progress bar
constexpr int TEXT_W = 278;   // text block width
constexpr int TEXT_GAP = 4;
constexpr int GRAY_TEXT_LEVEL = 10;  // #5c5b59, the list rows' value gray
constexpr int COVER_RADIUS = 8;
constexpr int BAR_TRACK_LEVEL = 2;  // #c4c3bf, Figma track 77% gray
constexpr int BAR_FILL_LEVEL = 13;  // as the reader status bar's fill on gray frames
// Cover art reads darker on the panel than on screen: a tone curve
// (level^1.5, 0 white .. 15 black) lifts the mid-tones and keeps black and
// paper. Neighbours then fade toward paper as in Figma ("Faded 1" 25%,
// "Faded 2" 50%). One table per look, built once.
constexpr int FADE_PERMILLE[3] = {0, 250, 500};
struct CoverLuts {
  uint8_t lut[3][16];
  CoverLuts() {
    for (int f = 0; f < 3; ++f) {
      for (int level = 0; level < 16; ++level) {
        const float t = static_cast<float>(level) / 15.0f;
        const int toned = static_cast<int>(15.0f * t * sqrtf(t) + 0.5f);
        lut[f][level] = static_cast<uint8_t>(toned - (toned * FADE_PERMILLE[f] + 500) / 1000);
      }
    }
  }
};
const CoverLuts& coverLuts() {
  static const CoverLuts luts;
  return luts;
}
}  // namespace

const uint8_t* kaftCoverToneLut() { return coverLuts().lut[0]; }

// Thumb generation fits the art in a box 0.6 x the requested height, so ask for
// enough height that a 2:3 cover is as wide as the front slot; smaller slots
// scale the art down.
int KaftTheme::readingShelfThumbHeight(const GfxRenderer& renderer) const {
  return (D(renderer, COVER_W) * 5 + 2) / 3;
}

void KaftTheme::drawReadingShelf(GfxRenderer& renderer, const Rect area, const ReadingShelfSpec& spec,
                                 ReadingShelfLayout& layout) const {
  layout = ReadingShelfLayout();
  const int lineTitle = renderer.getLineHeight(UI_12_FONT_ID);
  const int lineSmall = renderer.getLineHeight(UI_10_FONT_ID);
  const int textW = D(renderer, TEXT_W);
  const int textGap = D(renderer, TEXT_GAP);

  // Centred line of text in the area, `y` from its top.
  // Secondary text is drawn in ink, then tinted to the list's value gray.
  const auto centred = [&](const int fontId, const int y, const char* text, const EpdFontFamily::Style style,
                           const bool gray = false) {
    const int w = renderer.getTextWidth(fontId, text, style);
    const int x = area.x + (area.width - w) / 2;
    renderer.drawText(fontId, x, y, text, true, style);
#if CROSSPOINT_GRAY_UI
    if (gray) renderer.tintGray(x, y, w, renderer.getLineHeight(fontId), GRAY_TEXT_LEVEL);
#else
    (void)gray;
#endif
  };

  if (spec.mode == ReadingShelfSpec::Mode::NothingReading) {
    const auto lines = renderer.wrappedText(UI_10_FONT_ID, tr(STR_LIBRARY_NOTHING_READING), textW, 3);
    int y = area.y + (area.height - static_cast<int>(lines.size()) * lineSmall) / 2;
    for (const auto& line : lines) {
      centred(UI_10_FONT_ID, y, line.c_str(), EpdFontFamily::REGULAR, true);
      y += lineSmall;
    }
    return;
  }

  if (spec.mode == ReadingShelfSpec::Mode::Welcome) {
    const auto body = renderer.wrappedText(UI_10_FONT_ID, tr(STR_KAFT_WELCOME_BODY), textW, 6);
    const int iconSize = D(renderer, 18);
    const int textH = lineTitle + textGap + static_cast<int>(body.size()) * lineSmall;
    const int blockH = textH + D(renderer, 32) + std::max(iconSize, lineSmall);
    int y = area.y + (area.height - blockH) / 2;
    centred(UI_12_FONT_ID, y, tr(STR_KAFT_WELCOME_TITLE), EpdFontFamily::BOLD);
    y += lineTitle + textGap;
    for (const auto& line : body) {
      centred(UI_10_FONT_ID, y, line.c_str(), EpdFontFamily::REGULAR, true);
      y += lineSmall;
    }
    // "Tap [+] to start adding books": the whole line is the tap target.
    y += D(renderer, 32);
    const char* tap = tr(STR_KAFT_TAP);
    const char* rest = tr(STR_KAFT_TO_ADD_BOOKS);
    const int gap = D(renderer, 4);
    const int lineW = renderer.getTextWidth(UI_10_FONT_ID, tap) + gap + iconSize + gap +
                      renderer.getTextWidth(UI_10_FONT_ID, rest);
    int x = area.x + (area.width - lineW) / 2;
    const int rowH = std::max(iconSize, lineSmall);
    renderer.drawText(UI_10_FONT_ID, x, y + (rowH - lineSmall) / 2, tap, true);
    x += renderer.getTextWidth(UI_10_FONT_ID, tap) + gap;
    drawMaskArt(renderer, icon_k_add, KAFT_ICON_SRC, x, y + (rowH - iconSize) / 2, iconSize, true);
    x += iconSize + gap;
    renderer.drawText(UI_10_FONT_ID, x, y + (rowH - lineSmall) / 2, rest, true);
    layout.addLine = Rect(area.x + (area.width - lineW) / 2, y, lineW, rowH);
    return;
  }

  // --- Stack -----------------------------------------------------------------
  if (!spec.front) return;
  const int pad = D(renderer, PAD);
  const int gap = D(renderer, GAP);
  const int barH = D(renderer, BAR_H);

  // Text block height: title (up to two lines), author, progress caption.
  const auto titleLines = renderer.wrappedText(UI_12_FONT_ID, spec.front->title.c_str(), textW, 2, EpdFontFamily::BOLD);
  const bool hasAuthor = !spec.front->author.empty();
  const bool hasCaption = spec.progressText && spec.progressText[0];
  int textH = static_cast<int>(titleLines.size()) * lineTitle;
  if (hasAuthor) textH += textGap + lineSmall;
  const int lineCaption = renderer.getLineHeight(UI_CAPTION_FONT_ID);
  if (hasCaption) textH += textGap + lineCaption;

  // The cover gives way first when the area is short: it keeps its aspect.
  const int avail = area.height - 2 * pad;
  const int fixed = gap + barH + gap + textH;
  const int coverH = std::max(D(renderer, 60), std::min(D(renderer, COVER_H), avail - fixed));
  const int coverW = coverH * D(renderer, COVER_W) / D(renderer, COVER_H);
  const int scale = coverH * 1000 / D(renderer, COVER_H);  // permille of the design size
  const int stackH = coverH + fixed;
  const int frontX = area.x + (area.width - coverW) / 2;
  const int frontY = area.y + std::max(pad, (area.height - stackH) / 2);

  // Each cover is fitted into its box with the art's own aspect, so the rounded
  // frame hugs the art. `h` aligns it in the box (-1 left, 0 centre, 1 right),
  // `bottom` sits it on the box's bottom edge, else it is centred. A book
  // without a thumb (not made yet, or no cover) gets the placeholder box.
  const int thumbHeight = readingShelfThumbHeight(renderer);
  const auto drawCover = [&](const RecentBook& book, const Rect& box, const int h, const bool bottom) {
    if (!book.coverBmpPath.empty()) {
      const std::string thumb = UITheme::getCoverThumbPath(book.coverBmpPath, thumbHeight);
      HalFile file;
      if (Storage.openFileForRead("LIB", thumb, file)) {
        Bitmap bitmap(file);
        const int bw = bitmap.parseHeaders() == BmpReaderError::Ok ? renderer.bitmapWidth(bitmap) : 0;
        const int bh = bw > 0 ? renderer.bitmapHeight(bitmap) : 0;
        if (bw > 0 && bh > 0) {
          // Down only: drawBitmap does not enlarge.
          int w = bw;
          int ht = bh;
          if (w > box.width) {
            ht = ht * box.width / w;
            w = box.width;
          }
          if (ht > box.height) {
            w = w * box.height / ht;
            ht = box.height;
          }
          const int x = h < 0 ? box.x : h > 0 ? box.x + box.width - w : box.x + (box.width - w) / 2;
          const int y = bottom ? box.y + box.height - ht : box.y + (box.height - ht) / 2;
          const Rect art(x, y, w, ht);
          const bool drawn = renderer.drawBitmap(bitmap, art.x, art.y, art.width, art.height);
          file.close();
          if (drawn) return art;
        } else {
          file.close();
        }
      }
    }
    drawCoverPlaceholder(renderer, box);
    return box;
  };

  // Neighbours behind the front, scaled from the design: 162x243 at +53,+16
  // and 141x211 at +106,+32 on the right (later books), mirrored on the left
  // (earlier books), each kept against its outer edge so it peeks out the
  // same. Farthest first so nearer covers overlap them; each gets its corners
  // rounded after its tone pass. A near neighbour's outer corners can paint a
  // small paper notch over the far one behind it (accepted; it is 50% faded).
  const int radius = D(renderer, COVER_RADIUS);
  struct Behind {
    int dx, dy, w, h;
  };
  constexpr Behind BEHIND[2] = {{53, 16, 162, 243}, {106, 32, 141, 211}};
  const auto drawNeighbour = [&](const RecentBook* book, const int i, const bool onRight) {
    if (!book) return;
    const Behind& b = BEHIND[i];
    const int w = D(renderer, b.w) * scale / 1000;
    const int dx = D(renderer, b.dx) * scale / 1000;
    const int x = onRight ? frontX + dx : frontX + coverW - dx - w;
    const Rect box(x, frontY + D(renderer, b.dy) * scale / 1000, w, D(renderer, b.h) * scale / 1000);
    const Rect art = drawCover(*book, box, onRight ? 1 : -1, false);
#if CROSSPOINT_GRAY_UI
    renderer.remapGray(art.x, art.y, art.width, art.height, coverLuts().lut[i + 1]);
#endif
    renderer.maskRoundedRectOutsideCorners(art.x, art.y, art.width, art.height, radius);
  };
  for (int i = 1; i >= 0; --i) {
    if (i < spec.rightCount) drawNeighbour(spec.right[i], i, true);
    if (i < spec.leftCount) drawNeighbour(spec.left[i], i, false);
  }
  // The front sits on the bar's gap, centred.
  const Rect front = drawCover(*spec.front, Rect(frontX, frontY, coverW, coverH), 0, true);
#if CROSSPOINT_GRAY_UI
  renderer.remapGray(front.x, front.y, front.width, front.height, coverLuts().lut[0]);
#endif
  renderer.maskRoundedRectOutsideCorners(front.x, front.y, front.width, front.height, radius);
  layout.front = front;

  // Progress bar: a fully rounded track with a rounded fill (Figma "Progress
  // Bar", Thick). Gray frames draw ink for smooth ends, then tint it.
  const int barY = frontY + coverH + gap;
  const int fillW = coverW * std::clamp(spec.progress, 0, 100) / 100;
  const int barR = barH / 2;
#if CROSSPOINT_GRAY_UI
  if (renderer.isGrayFrame()) {
    renderer.fillRoundedRect(frontX, barY, coverW, barH, barR, Color::Black);
    renderer.tintGray(frontX, barY, coverW, barH, BAR_TRACK_LEVEL);
    if (fillW > 0) {
      // The fill keeps its round ends, so a small value still shows a full dot.
      const int w = std::max(fillW, barH);
      renderer.fillRoundedRect(frontX, barY, w, barH, barR, Color::Black);
      renderer.tintGray(frontX, barY, w, barH, BAR_FILL_LEVEL);
    }
  } else
#endif
  {
    renderer.fillRoundedRect(frontX, barY, coverW, barH, barR, Color::LightGray);
    if (fillW > 0) renderer.fillRoundedRect(frontX, barY, std::max(fillW, barH), barH, barR, Color::Black);
  }

  // Title, author, caption: centred under the bar.
  int y = barY + barH + gap;
  for (const auto& line : titleLines) {
    centred(UI_12_FONT_ID, y, line.c_str(), EpdFontFamily::BOLD);
    y += lineTitle;
  }
  if (hasAuthor) {
    y += textGap;
    const std::string author = renderer.truncatedText(UI_10_FONT_ID, spec.front->author.c_str(), textW);
    centred(UI_10_FONT_ID, y, author.c_str(), EpdFontFamily::REGULAR, true);
    y += lineSmall;
  }
  if (hasCaption) {
    y += textGap;
    centred(UI_CAPTION_FONT_ID, y, spec.progressText, EpdFontFamily::BOLD, true);  // Allo Medium (wght 600)
    y += lineCaption;
  }
  layout.open = area;
}

// --- Grid view (Figma 338:60307) ----------------------------------------------
// Unread and Finished as covers in three columns, 16 px apart and from the
// edges; under each 2:3 cover the title (Semibold) and author, centred on one
// line each. As many rows as fit make a page.
namespace {
constexpr int GRID_COLUMNS = 3;
constexpr int GRID_PAD = 16;        // sides and top
constexpr int GRID_GAP = 16;        // between cells, both ways
constexpr int GRID_LABEL_GAP = 8;   // cover to title
constexpr int GRID_LINE = 20;       // title and author lines
constexpr int GRID_FOCUS_PAD = 8;   // focus plate around a cell (button navigation)

int gridCellWidth(const GfxRenderer& r, const Rect& area) {
  return (area.width - 2 * D(r, GRID_PAD) - (GRID_COLUMNS - 1) * D(r, GRID_GAP)) / GRID_COLUMNS;
}
int gridCoverHeight(const int cellWidth) { return cellWidth * 3 / 2; }
int gridCellHeight(const GfxRenderer& r, const int cellWidth) {
  return gridCoverHeight(cellWidth) + D(r, GRID_LABEL_GAP + 2 * GRID_LINE);
}
}  // namespace

int KaftTheme::bookGridPageSize(const GfxRenderer& r, const Rect& area) const {
  const int w = gridCellWidth(r, area);
  if (w <= 0) return 0;
  const int rows = (area.height - D(r, GRID_PAD) + D(r, GRID_GAP)) / (gridCellHeight(r, w) + D(r, GRID_GAP));
  return std::max(1, rows) * GRID_COLUMNS;
}

Rect KaftTheme::bookGridCell(const GfxRenderer& r, const Rect& area, const int slot) const {
  const int w = gridCellWidth(r, area);
  const int h = gridCellHeight(r, w);
  const int col = slot % GRID_COLUMNS;
  const int row = slot / GRID_COLUMNS;
  return Rect(area.x + D(r, GRID_PAD) + col * (w + D(r, GRID_GAP)), area.y + D(r, GRID_PAD) + row * (h + D(r, GRID_GAP)),
              w, h);
}

// As listCoverThumbHeight: 5/3 of the cover width makes thumbs at least the cover's size.
int KaftTheme::bookGridThumbHeight(const GfxRenderer& r, const Rect& area) const {
  return (gridCellWidth(r, area) * 5 + 2) / 3;
}

void KaftTheme::drawBookGridCell(const GfxRenderer& r, const Rect& cell, const ListRowSpec& spec,
                                 const bool highlight) const {
  if (highlight) {
    const int pad = D(r, GRID_FOCUS_PAD);
    kaftPlate(r, Rect(cell.x - pad, cell.y - pad, cell.width + 2 * pad, cell.height + 2 * pad), D(r, GRID_FOCUS_PAD),
              true, true, false);
  }
  const int coverH = gridCoverHeight(cell.width);
  kaftBookCover(r, Rect(cell.x, cell.y, cell.width, coverH), spec.cover, spec.coverPath);
  const int lineH = r.getLineHeight(UI_10_FONT_ID);
  int y = cell.y + coverH + D(r, GRID_LABEL_GAP);
  const auto line = [&](const char* text, const EpdFontFamily::Style style) {
    if (text && text[0]) {
      const std::string shown = r.truncatedText(UI_10_FONT_ID, text, cell.width, style);
      const int w = r.getTextWidth(UI_10_FONT_ID, shown.c_str(), style);
      r.drawText(UI_10_FONT_ID, cell.x + (cell.width - w) / 2, y + (D(r, GRID_LINE) - lineH) / 2, shown.c_str(), true,
                 style);
    }
    y += D(r, GRID_LINE);
  };
  line(spec.title, EpdFontFamily::BOLD);
  line(spec.description, EpdFontFamily::REGULAR);
}
