// Kaft Library, Reading tab (Figma "Library - Reading"): the front book's cover
// with up to two covers peeking out behind it, a progress bar, and the title,
// author and progress text. Also the empty states of the Reading tab.
#include <FreeInkUIGfxRenderer.h>
#include <GfxRenderer.h>
#include <HalGPIO.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>
#include <string>

#include "KaftTheme.h"
#include "RecentBooksStore.h"
#include "components/MaskIcon.h"
#include "components/UITheme.h"
#include "components/icons/kaftIcons.h"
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
constexpr int VEIL = 350;     // covers behind the front: 35% gray veil (permille)
}  // namespace

// Thumbs are made at the front cover's full size; smaller slots scale them down.
int KaftTheme::readingShelfThumbHeight(const GfxRenderer& renderer) const { return D(renderer, COVER_H); }

void KaftTheme::drawReadingShelf(GfxRenderer& renderer, const Rect area, const ReadingShelfSpec& spec,
                                 ReadingShelfLayout& layout) const {
  layout = ReadingShelfLayout();
  namespace fui = freeink::ui;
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
  if (hasCaption) textH += textGap + lineSmall;

  // The cover gives way first when the area is short: it keeps its aspect.
  const int avail = area.height - 2 * pad;
  const int fixed = gap + barH + gap + textH;
  const int coverH = std::max(D(renderer, 60), std::min(D(renderer, COVER_H), avail - fixed));
  const int coverW = coverH * D(renderer, COVER_W) / D(renderer, COVER_H);
  const int scale = coverH * 1000 / D(renderer, COVER_H);  // permille of the design size
  const int stackH = coverH + fixed;
  const int frontX = area.x + (area.width - coverW) / 2;
  const int frontY = area.y + std::max(pad, (area.height - stackH) / 2);

  // A book without a thumb (not made yet, or no cover) gets the placeholder.
  // drawBitmap scales the full-size thumb down to fit a smaller slot.
  const int thumbHeight = readingShelfThumbHeight(renderer);
  const auto drawCover = [&](const RecentBook& book, const Rect& slot) {
    bool drawn = false;
    if (!book.coverBmpPath.empty()) {
      const std::string thumb = UITheme::getCoverThumbPath(book.coverBmpPath, thumbHeight);
      HalFile file;
      if (Storage.openFileForRead("LIB", thumb, file)) {
        Bitmap bitmap(file);
        if (bitmap.parseHeaders() == BmpReaderError::Ok) {
          drawn = slot.height >= renderer.bitmapHeight(bitmap)
                      ? drawCoverThumbFill(renderer, bitmap, slot)
                      : renderer.drawBitmap(bitmap, slot.x, slot.y, slot.width, slot.height);
        }
        file.close();
      }
    }
    if (!drawn) drawCoverPlaceholder(renderer, slot);
  };

  // Covers behind the front, scaled from the design: 162x243 at +53,+16 and
  // 141x211 at +106,+32. Drawn back to front so the front overlaps them.
  struct Behind {
    int dx, dy, w, h;
  };
  constexpr Behind BEHIND[2] = {{53, 16, 162, 243}, {106, 32, 141, 211}};
  for (int i = std::min(spec.behindCount, 2) - 1; i >= 0; --i) {
    const RecentBook* book = spec.behind[i];
    if (!book) continue;
    const Behind& b = BEHIND[i];
    const Rect slot(frontX + D(renderer, b.dx) * scale / 1000, frontY + D(renderer, b.dy) * scale / 1000,
                    D(renderer, b.w) * scale / 1000, D(renderer, b.h) * scale / 1000);
    drawCover(*book, slot);
    renderer.veilGray(slot.x, slot.y, slot.width, slot.height, VEIL);
  }
  drawCover(*spec.front, Rect(frontX, frontY, coverW, coverH));

  // Progress bar, the same thick bar as the cover grid's book card.
  const int barY = frontY + coverH + gap;
  {
    fui::GfxRendererFrame<1> ui(renderer, UI_10_FONT_ID);
    fui::ProgressBarProps bar;
    bar.value = std::max(0, spec.progress);
    bar.track = fui::Paint::dither(fui::Color::LightGray);
    fui::progressBar(ui.frame,
                     fui::Rect{static_cast<int16_t>(frontX), static_cast<int16_t>(barY),
                               static_cast<int16_t>(coverW), static_cast<int16_t>(barH)},
                     bar);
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
    centred(UI_10_FONT_ID, y, spec.progressText, EpdFontFamily::REGULAR, true);
    y += lineSmall;
  }
  layout.open = Rect(area.x, frontY, area.width, y - frontY);
}
