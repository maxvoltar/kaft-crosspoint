// Kaft status bars, from the Figma "Status Bar" component. Figma pixels are 4/3
// logical pixels (1 Figma px = 2 panel px at the 1.5 UI scale).
#include <BlePageTurner.h>
#include <BoardConfig.h>
#include <FreeInkUICore.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <WiFi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "CrossPointSettings.h"
#include "KaftTheme.h"
#include "components/MaskIcon.h"
#include "components/StatusLine.h"
#include "components/UITheme.h"
#include "components/WifiSignal.h"
#include "components/icons/controlCenterIcons.h"
#include "components/icons/statusBarIcons.h"
#include "fontIds.h"
#include "util/BookChapterTitle.h"

namespace {
constexpr int PAD = 11;        // 8 Figma px, around the bar
constexpr int ROW = 24;        // 18
constexpr int ROW_BAR_GAP = 5; // 4, text row to progress bar
constexpr int ICON_BOX = 24;   // 18, an icon's artboard (its glyph is smaller)
constexpr int ITEM_GAP = 11;   // 8
constexpr int ICON_GAP = 8;    // 6, battery to its percentage
constexpr int SLASH_GAP = 3;   // 2, around the "/" of the page count
constexpr int LABEL_INSET = 3;  // 2, icons and labels in from the progress bar's ends
constexpr int MARK_PX = 2;     // chapter mark: 2 panel px (1 design px)
// UI status bar (Figma "Status Bar", Variant=UI): 50 Figma px tall, 16 padding on
// every side around the 18 px row. The band starts at HEADER_STATUS_TOP, so its
// strip is what is left of the 50 below that.
constexpr int HEADER_PAD = 21;  // 16
constexpr int HEADER_SIDE = HEADER_PAD + LABEL_INSET;
constexpr int HEADER_BAR = 67;  // 50
constexpr int HEADER_STRIP = HEADER_BAR - BaseTheme::HEADER_STATUS_TOP;
constexpr int FONT = UI_10_FONT_ID;
constexpr auto BOLD = EpdFontFamily::BOLD;
constexpr int SLASH_LEVEL = KaftShade::TERTIARY;  // text/tertiary
constexpr int TRACK_LEVEL = KaftShade::TRACK;     // fill/track

// Thin, Medium, Thick (progressBarHeightPx 2, 4, 6) are 4, 6, 8 Figma px.
int barThickness(const int barPx) { return ((barPx + 2) * 4 + 1) / 3; }

// Ink bounds of a status icon, in mask pixels: the union of all layers.
struct InkBox {
  int left, right, top, bottom;
};

InkBox inkBox(const MaskArt& art) {
  InkBox box{STATUS_ICON_SRC, -1, STATUS_ICON_SRC, -1};
  for (int y = 0; y < STATUS_ICON_SRC; ++y) {
    for (int x = 0; x < STATUS_ICON_SRC; ++x) {
      const int i = y * STATUS_ICON_SRC + x;
      const int bit = 0x80 >> (i & 7);
      const auto has = [&](const uint8_t* layer) { return layer && !(layer[i >> 3] & bit); };
      const bool inked = has(art.ink) || has(art.gray) || has(art.dark);
      if (!inked) continue;
      box.left = std::min(box.left, x);
      box.right = std::max(box.right, x);
      box.top = std::min(box.top, y);
      box.bottom = std::max(box.bottom, y);
    }
  }
  if (box.right < 0) box = {0, STATUS_ICON_SRC - 1, 0, STATUS_ICON_SRC - 1};
  return box;
}

// Draws an icon at its design size with its glyph's left edge on `x` (or its
// right edge on `x` when `alignRight`), centred on the text row. Returns the
// glyph's width.
int drawIcon(const GfxRenderer& renderer, const MaskArt& art, const int x, const int rowY,
             const bool alignRight = false) {
  const InkBox box = inkBox(art);
  const auto scaled = [](const int v) { return (v * ICON_BOX + STATUS_ICON_SRC / 2) / STATUS_ICON_SRC; };
  const int glyphW = scaled(box.right + 1) - scaled(box.left);
  const int glyphLeft = alignRight ? x - glyphW : x;
  const int iconX = glyphLeft - scaled(box.left);
  const int iconY = rowY + ROW / 2 - (scaled(box.top) + scaled(box.bottom + 1)) / 2;
  drawMaskArt(renderer, art, STATUS_ICON_SRC, iconX, iconY, ICON_BOX);
  return glyphW;
}

const MaskArt& batteryIcon(const int percent, const bool charging) {
  if (charging) return icon_batteryCharging;
  if (percent >= 88) return icon_battery100;
  if (percent >= 63) return icon_battery75;
  if (percent >= 38) return icon_battery50;
  if (percent >= 13) return icon_battery25;
  return icon_battery00;
}

// The arcs and dot show the signal, read each time the row is drawn: a change of strength alone never
// redraws it. A radio on without a network, so also while it looks for one or joins, is all gray. Off is
// crossed out. The reader's own hotspot is full.
const MaskArt& wifiIcon() {
  const wifi_mode_t mode = WiFi.getMode();
  if (mode == WIFI_MODE_AP || mode == WIFI_MODE_APSTA) return icon_wifi100;
  if (mode == WIFI_MODE_NULL) return icon_wifiOff;
  if (WiFi.status() != WL_CONNECTED) return icon_wifi00;
  const int32_t rssi = WiFi.RSSI();
  if (rssi == 0) return icon_wifi00;  // the connection dropped just now
  switch (wifiSignal(rssi)) {
    case WifiSignal::Full:
      return icon_wifi100;
    case WifiSignal::TwoParts:
      return icon_wifi66;
    case WifiSignal::OnePart:
      return icon_wifi33;
    case WifiSignal::None:
      break;
  }
  return icon_wifi00;
}

// Top of a text line that puts the digits' ink on `centerY`.
int textTop(const GfxRenderer& renderer, const int centerY) {
  const auto font = renderer.getFontMap().find(FONT);
  if (font != renderer.getFontMap().end()) {
    if (const auto glyph = font->second.getGlyph('0', BOLD)) {
      const float scale = renderer.uiScale();
      const int glyphTop = static_cast<int>(lroundf(glyph->top / scale));
      const int glyphH = static_cast<int>(lroundf(glyph->height / scale));
      return centerY - (renderer.getFontAscenderSize(FONT) - glyphTop) - glyphH / 2;
    }
  }
  return centerY - renderer.getLineHeight(FONT) / 2;
}

int textWidth(const GfxRenderer& renderer, const char* text) { return renderer.getTextWidth(FONT, text, BOLD); }

// Draws `text` at x and returns its width.
int drawText(const GfxRenderer& renderer, const int x, const int top, const char* text) {
  renderer.drawText(FONT, x, top, text, true, BOLD);
  return textWidth(renderer, text);
}

// "[book] - [chapter]" in at most `width`. A long book name is cut short on its own, so the chapter keeps its share.
std::string bookAndChapter(const GfxRenderer& renderer, const std::string& book, const std::string& chapter,
                           const int width) {
  std::string joined = book + bookchapter::SEPARATOR + chapter;
  if (textWidth(renderer, joined.c_str()) <= width) return joined;
  constexpr int SLACK = 4;  // widths are of the ink: the space after the book's "…" is not in them
  const int room = width - renderer.getTextAdvanceX(FONT, bookchapter::SEPARATOR, BOLD) - SLACK;
  if (room < 6 * ITEM_GAP) return renderer.truncatedText(FONT, book.c_str(), width, BOLD);  // too narrow for both
  const int bookWidth = bookchapter::bookRoom(room, textWidth(renderer, chapter.c_str()));
  joined = renderer.truncatedText(FONT, book.c_str(), bookWidth, BOLD) + bookchapter::SEPARATOR + chapter;
  return renderer.truncatedText(FONT, joined.c_str(), width, BOLD);  // the chapter's end
}

}  // namespace

void kaftProgressBar(const GfxRenderer& r, const Rect& bar, int fillW, const bool straightEnd) {
  const int radius = bar.height / 2;
  if (!straightEnd && fillW > 0) fillW = std::max(fillW, bar.height);  // room for both round ends
#if CROSSPOINT_GRAY_UI
  if (r.isGrayFrame()) {
    // One black bar for its smooth ends, of which only the track is tinted. A round end is drawn over the track.
    const int trackX = straightEnd ? fillW : std::max(0, fillW - radius - 1);
    r.fillRoundedRect(bar.x, bar.y, bar.width, bar.height, radius, Color::Black);
    r.tintGray(bar.x + trackX, bar.y, bar.width - trackX, bar.height, TRACK_LEVEL);
    if (!straightEnd && fillW > 0) r.fillRoundedRect(bar.x, bar.y, fillW, bar.height, radius, Color::Black);
    return;
  }
#endif
  r.fillRoundedRect(bar.x, bar.y, bar.width, bar.height, radius, Color::LightGray);
  const bool round = !straightEnd || fillW >= bar.width;
  if (fillW > 0) {
    r.fillRoundedRect(bar.x, bar.y, fillW, bar.height, radius, true, round, true, round, Color::Black);
  }
}

int KaftTheme::statusBarReserve(const bool textLane, const int barPx) const {
  if (!textLane && barPx <= 0) return 0;
  // Every thickness reserves the Medium bar, so a new thickness keeps the page
  // area and the book is not laid out again. Thick takes 3 px of the gap above.
  const int bar = barPx > 0 ? barThickness((CrossPointSettings::PROGRESS_BAR_NORMAL + 1) * 2) : 0;
  return PAD + (textLane ? ROW : 0) + (textLane && barPx > 0 ? ROW_BAR_GAP : 0) + bar + PAD;
}

namespace {
// Folded page corner (Figma "Bookmark", 32 design px), flush with the top-right
// viewable edge. Normal colours: a 2 px outline (left and bottom edges with a
// rounded bottom-left corner, plus the fold line) around paper, and the
// folded-away triangle filled with ink. Inverted colours (Figma 269:61712): only the lower-left
// triangle under the diagonal, filled, with the rounded corner; the output is
// inverted, so it shows light on the dark page.
// In a page's gray pass (`grayPass`) every pixel is cleared, so the page's gray does not show through.
void drawBookmarkCorner(const GfxRenderer& renderer, const int insetTop, const int insetRight, const bool grayPass) {
  const int s = designToLogical(renderer, 32);
  const float u = 32.0f / static_cast<float>(s);  // design px per logical px
  const int x0 = renderer.getScreenWidth() - insetRight - s;
  const int y0 = insetTop;
  const bool inverted = SETTINGS.screenInverted != 0;
  for (int py = 0; py < s; ++py) {
    for (int px = 0; px < s; ++px) {
      const float x = (static_cast<float>(px) + 0.5f) * u;
      const float y = (static_cast<float>(py) + 0.5f) * u;
      // Outer bottom-left corner, radius 4.
      if (x < 4.0f && y > 28.0f) {
        const float dx = 4.0f - x, dy = y - 28.0f;
        if (dx * dx + dy * dy > 16.0f) continue;
      }
      if (inverted) {
        if (y >= x) renderer.drawPixel(x0 + px, y0 + py, true);  // the triangle under the diagonal
        continue;
      }
      // Inside the lower-left triangle (x >= 2, y <= 30, below the fold y >= x - 2): paper,
      // except its rounded inner corner (radius 2 at 4,28).
      bool inside = x >= 2.0f && y <= 30.0f && y >= x - 2.0f;
      if (inside && x < 4.0f && y > 28.0f) {
        const float dx = 4.0f - x, dy = y - 28.0f;
        inside = dx * dx + dy * dy <= 4.0f;
      }
      if (inside) {
        renderer.drawPixel(x0 + px, y0 + py, grayPass);  // paper over the page's text
        continue;
      }
      // Above the fold: the ink triangle.
      renderer.drawPixel(x0 + px, y0 + py, true);
    }
  }
}
}  // namespace

void KaftTheme::drawStatusBar(GfxRenderer& renderer, const float bookProgress, const int currentPage,
                              const int pageCount, std::string title, const int paddingBottom, const int, const bool,
                              const bool isPageBookmarked, const bool, const StatusBarExtras* extras) const {
  const auto sb = SETTINGS.statusBarSpec();
  const bool clockOn = sb.showsClock() && halClock.isAvailable();
  const bool bar = sb.showsProgressBar();
  const int thickness = bar ? barThickness(sb.progressBarHeightPx) : 0;
  const int corner = BoardConfig::ACTIVE.bottomCornerRadius != 0 ? BoardConfig::ACTIVE.bottomCornerRadius
                                                                 : BoardConfig::ACTIVE.cornerRadius;
  int orientedTop, orientedRight, orientedBottom, orientedLeft;
  renderer.getOrientedViewableTRBL(&orientedTop, &orientedRight, &orientedBottom, &orientedLeft);
  const int x0 = std::max(orientedLeft, corner) + PAD;
  const int x1 = renderer.getScreenWidth() - std::max(orientedRight, corner) - PAD;
  // The reader's bar (no padding) is measured from the glass edge like the nav
  // bar: the board's bottom inset would lift it above the design's 8 px
  // padding. Callers that place it themselves (XTC top bar, settings preview)
  // count from the inset.
  const int bottom = renderer.getScreenHeight() - paddingBottom - (paddingBottom > 0 ? orientedBottom : 0);

  const int barY = bottom - PAD - thickness;
  const int rowY = (bar ? barY - ROW_BAR_GAP : bottom - PAD) - ROW;
  const int top = textTop(renderer, rowY + ROW / 2);

  // The progress bar. On a four-tone reader page (overlayGrayTrack) the B/W
  // pass draws the whole bar black and the page's gray pass lightens the
  // track: no dither, and no gray frame needed.
  const bool overlayTrack = bar && extras && extras->overlayGrayTrack;
  const bool grayPass = renderer.getRenderMode() != GfxRenderer::BW;
  // A bookmarked reader page shows a folded corner at its top right instead of a status-bar icon.
  if (isPageBookmarked && paddingBottom == 0) {
    drawBookmarkCorner(renderer, orientedTop, orientedRight, grayPass && extras && extras->overlayGrayTrack);
  }
  const auto drawProgress = [&]() {
    if (!bar) return;
    size_t progress;
    if (sb.progressBarMode == CrossPointSettings::STATUS_BAR_PROGRESS_BAR::BOOK_PROGRESS) {
      progress = static_cast<size_t>(bookProgress);
    } else {
      progress = (pageCount > 0) ? (static_cast<float>(currentPage) / pageCount) * 100 : 0;
    }
    const int barW = x1 - x0;
    // The black part ends straight between chapter marks, else round.
    const bool marked = sb.progressBarMode == CrossPointSettings::STATUS_BAR_PROGRESS_BAR::BOOK_PROGRESS && extras &&
                        extras->chapterMarks && !extras->chapterMarks->empty();
    int fillW = barW * static_cast<int>(std::min<size_t>(progress, 100)) / 100;
    if (!marked && fillW > 0) fillW = std::max(fillW, thickness);  // room for both round ends
    const int radius = thickness / 2;
#if CROSSPOINT_GRAY_UI
    if (renderer.isGrayFrame()) {
      kaftProgressBar(renderer, Rect(x0, barY, barW, thickness), fillW, marked);
    } else
#endif
        if (overlayTrack) {
      if (grayPass) {
        // Light gray from the fill's end; the bar's round end stays round. A round fill end is cleared from the
        // gray again, so it keeps the black below.
        const int trackX = marked ? fillW : std::max(0, fillW - radius - 1);
        if (fillW < barW) {
          renderer.fillRoundedOverlayGray(x0 + trackX, barY, barW - trackX, thickness, radius, trackX == 0, true,
                                          extras->overlayFlatGray ? GfxRenderer::OverlayGray::Flat
                                                                  : GfxRenderer::OverlayGray::Light);
          if (!marked && fillW > 0) renderer.fillRoundedRect(x0, barY, fillW, thickness, radius, Color::Black);
        }
      } else {
        renderer.fillRoundedRect(x0, barY, barW, thickness, radius, Color::Black);
      }
    } else {
      // B/W without a gray pass (pages with images):
      // the bar is never dithered, so the track is a thin black line through
      // the middle and the filled part is solid.
      const int line = std::max(1, thickness / 4);
      renderer.fillRect(x0, barY + (thickness - line) / 2, barW, line, true);
      const bool roundEnd = !marked || fillW >= barW;
      if (fillW > 0) {
        renderer.fillRoundedRect(x0, barY, fillW, thickness, radius, true, roundEnd, true, roundEnd, Color::Black);
      }
    }
    if (marked) {
      // No segment narrower than the bar is thick: a short first or last
      // chapter would otherwise cut into the round ends, and close marks into
      // slivers. Marks are drawn in physical pixels so every one is as wide.
      // In a gray pass a gap clears the planes (black), so it stays paper.
      int px = x0, py = barY, pw = barW, ph = thickness;
      renderer.physicalRect(px, py, pw, ph);
      const int minSegment = ph;
      const GfxRenderer::PhysicalScope physical(renderer);
      int lastEdge = px;
      for (const uint16_t mark : *extras->chapterMarks) {
        const int gapX = px + pw * mark / 1000 - MARK_PX / 2;
        if (gapX - lastEdge < minSegment || px + pw - (gapX + MARK_PX) < minSegment) continue;
        renderer.fillRect(gapX, py, MARK_PX, ph, grayPass);
        lastEdge = gapX + MARK_PX;
      }
    }
  };
  if (overlayTrack && grayPass) {
    drawProgress();  // the gray pass adds nothing else
    return;
  }

  // Left: battery, its percentage, clock. Items that are off leave no gap.
  const int textLeft = x0 + LABEL_INSET;
  const int textRight = x1 - LABEL_INSET;
  int left = textLeft;
  if (sb.showBattery) {
    left += drawIcon(renderer, batteryIcon(powerManager.getBatteryPercentage(), gpio.isUsbConnected()), left, rowY);
    if (sb.showBatteryPercent) {
      char text[8];
      const auto percent = std::min<uint16_t>(powerManager.getBatteryPercentage(), 100);
      snprintf(text, sizeof(text), "%u%%", static_cast<unsigned>(percent));
      left += ICON_GAP;
      left += drawText(renderer, left, top, text);
    }
    left += ITEM_GAP;
  }
  char clock[9];
  const bool clockLeft = clockOn && sb.clockMode == CrossPointSettings::STATUS_BAR_CLOCK_LEFT &&
                         halClock.formatTime(clock, sizeof(clock), sb.clock12h);
  if (clockLeft) left += drawText(renderer, left, top, clock) + ITEM_GAP;

  // Right: clock, then page numbers or a percentage, laid out right to left.
  const bool showPages = sb.showChapterPageCount;
  const bool bookPages = sb.bookPageNumbers && extras && extras->bookPageCount > 0;
  // Book estimate not ready yet: show "…/…" rather than hiding the slot.
  const bool bookPending = sb.bookPageNumbers && extras && extras->bookPageCount <= 0;
  int right = textRight;
  if (showPages) {
    char cur[16];
    char total[12];
    if (bookPending) {
      strcpy(cur, "\u2026");
      strcpy(total, "\u2026");
    } else {
      const int shownPage = bookPages ? extras->bookPage : currentPage;
      const int shownCount = bookPages ? extras->bookPageCount : pageCount;
      snprintf(cur, sizeof(cur), "%d", shownPage);
      snprintf(total, sizeof(total), "%d", shownCount);
    }
    const int totalW = textWidth(renderer, total);
    const int slashW = textWidth(renderer, "/");
    const int curW = textWidth(renderer, cur);
    drawText(renderer, right - totalW, top, total);
    const int slashX = right - totalW - SLASH_GAP - slashW;
    drawText(renderer, slashX, top, "/");
#if CROSSPOINT_GRAY_UI
    renderer.tintGray(slashX, rowY, slashW, ROW, SLASH_LEVEL);
#endif
    drawText(renderer, slashX - SLASH_GAP - curW, top, cur);
    right = slashX - SLASH_GAP - curW - ITEM_GAP;
  }
  if (sb.showProgressPercent) {
    char text[8];
    // Not "%.0f": newlib keeps a float conversion's buffers, which fragment the heap.
    snprintf(text, sizeof(text), "%d%%", statusBarPercent(sb.chapterPercent, bookProgress, currentPage, pageCount));
    const int w = textWidth(renderer, text);
    drawText(renderer, right - w, top, text);
    right -= w + ITEM_GAP;
  }
  if (clockOn && sb.clockMode == CrossPointSettings::STATUS_BAR_CLOCK_RIGHT &&
      halClock.formatTime(clock, sizeof(clock), sb.clock12h)) {
    const int w = textWidth(renderer, clock);
    drawText(renderer, right - w, top, clock);
    right -= w + ITEM_GAP;
  }

  // The reader's status line falls back to this lane when its top margin is too small.
  if (paddingBottom == 0) {
    statusline::setReaderTitleLane(sb.textLaneVisible(halClock.isAvailable()) && right - left > ITEM_GAP
                                       ? Rect(left, rowY, right - left, ROW)
                                       : Rect{});
  }
  // Title: against an empty side; centred on the bar when both sides match.
  const int titleWidth = right - left;
  if (!title.empty() && titleWidth > ITEM_GAP) {
    const std::string shown = extras && extras->titleChapter
                                  ? bookAndChapter(renderer, title, *extras->titleChapter, titleWidth)
                                  : renderer.truncatedText(FONT, title.c_str(), titleWidth, BOLD);
    const int w = textWidth(renderer, shown.c_str());
    const bool leftItems = left > textLeft;
    const bool rightItems = right < textRight;
    int x = left;
    if (leftItems == rightItems) {
      x = std::max(left, std::min((x0 + x1 - w) / 2, right - w));
    } else if (leftItems) {
      x = right - w;
    }
    if (w <= titleWidth) drawText(renderer, x, top, shown.c_str());  // even "…" may not fit
  }

  drawProgress();
}

int KaftTheme::headerStatusRowStrip() const { return HEADER_STRIP; }

// Kaft has no bottom tab bar: the Library is the home screen and the
// header back arrow reaches it from Settings, Transfer and Files.
int KaftTheme::navBarHeight(const GfxRenderer&) const { return 0; }

namespace {
// Width of an icon's glyph at its design size (drawIcon's measure, without drawing).
int iconWidth(const MaskArt& art) {
  const InkBox box = inkBox(art);
  const auto scaled = [](const int v) { return (v * ICON_BOX + STATUS_ICON_SRC / 2) / STATUS_ICON_SRC; };
  return scaled(box.right + 1) - scaled(box.left);
}

// The header status row's status line slot, as last drawn (statusLineSlot before any header).
Rect lastStatusLineSlot;
// That row's Wi-Fi icon box, wide enough for each of them. Empty before any header.
Rect lastWifiIcon;

// Centre strip of the header status row: as wide as fits evenly between the battery (with "100%")
// and the widest set of radio icons, so the text never moves when an icon comes or goes. Its top is
// the clock's text top and its height one line, so the text sits exactly where the clock does.
Rect headerStatusLineSlot(const GfxRenderer& renderer, const int x0, const int x1, const int rowY) {
  int left = x0 + iconWidth(icon_battery100);
  if (SETTINGS.hideBatteryPercentage != CrossPointSettings::HIDE_BATTERY_PERCENTAGE::HIDE_ALWAYS) {
    left += ICON_GAP + textWidth(renderer, "100%");
  }
  int right = x1 - iconWidth(icon_wifi66) - ITEM_GAP - iconWidth(icon_cc_moon) - ITEM_GAP;
  if (bleturner::status().compiledIn) right -= iconWidth(icon_bluetooth) + ITEM_GAP;
  const int centre = (x0 + x1) / 2;
  const int half = std::max(0, std::min(centre - left, right - centre) - ITEM_GAP);
  return Rect(centre - half, textTop(renderer, rowY + ROW / 2), 2 * half, renderer.getLineHeight(FONT));
}
}  // namespace

Rect KaftTheme::statusLineSlot(const GfxRenderer& renderer) const {
  if (lastStatusLineSlot.width > 0) return lastStatusLineSlot;
  int t, r, b, l;
  renderer.getOrientedViewableTRBL(&t, &r, &b, &l);
  const int rowY = BoardConfig::ACTIVE.headerOffsetY + HEADER_PAD;
  return headerStatusLineSlot(renderer, l + HEADER_SIDE, renderer.getScreenWidth() - r - HEADER_SIDE, rowY);
}

int KaftTheme::statusLineFont() const { return FONT; }

void KaftTheme::redrawStatusLineIcon(const GfxRenderer& renderer) const {
  const Rect& rc = lastWifiIcon;
  if (rc.width <= 0) return;
  renderer.fillRect(rc.x - 1, rc.y, rc.width + 2, rc.height, false);  // 1 px more for rounding
  drawIcon(renderer, wifiIcon(), rc.x + rc.width, rc.y, true);
}

void KaftTheme::drawHeaderStatusRow(const GfxRenderer& renderer, const freeink::ui::Rect& band) const {
  const int corner = BoardConfig::ACTIVE.cornerRadius;
  int t, r, b, l;
  renderer.getOrientedViewableTRBL(&t, &r, &b, &l);
  const int cornerInset = std::max(0, corner - std::min(l, r));
  const int x0 = band.x + HEADER_SIDE + cornerInset;
  const int x1 = band.x + band.width - HEADER_SIDE - cornerInset;
  const int rowY = band.y + HEADER_PAD - BaseTheme::HEADER_STATUS_TOP;
  const int top = textTop(renderer, rowY + ROW / 2);

  int left = x0;
  const uint16_t percentage = powerManager.getBatteryPercentage();
  left += drawIcon(renderer, batteryIcon(percentage, gpio.isUsbConnected()), left, rowY);
  if (SETTINGS.hideBatteryPercentage != CrossPointSettings::HIDE_BATTERY_PERCENTAGE::HIDE_ALWAYS) {
    char text[8];
    snprintf(text, sizeof(text), "%u%%", static_cast<unsigned>(std::min<uint16_t>(percentage, 100)));
    drawText(renderer, left + ICON_GAP, top, text);
  }

  // A status line message (components/StatusLine.h) takes the clock's place while it lasts.
  lastStatusLineSlot = headerStatusLineSlot(renderer, x0, x1, rowY);
  statusline::headerRowDrawn(renderer);
  if (const char* message = statusline::text()) {
    statusline::drawText(renderer, lastStatusLineSlot, FONT, message, statusline::tone());
    statusline::markDrawn();
  } else {
    char clock[10];
    if (SETTINGS.clockShowInHeader && halClock.isAvailable() &&
        halClock.formatTime(clock, sizeof(clock), SETTINGS.clockFormat == 1)) {
      drawText(renderer, band.x + (band.width - textWidth(renderer, clock)) / 2, top, clock);
    }
  }

  // From the right edge: night mode (only while on), Bluetooth (page turner),
  // then Wi-Fi. The radios show an off glyph while off. Bluetooth follows the
  // setting: its radio only runs while a remote may link.
  int right = x1;
  if (SETTINGS.screenInverted) {
    right -= drawIcon(renderer, icon_cc_moon, right, rowY, true);
    right -= ITEM_GAP;
  }
  const auto ble = bleturner::status();
  if (ble.compiledIn) {
    const MaskArt& bleIcon = !SETTINGS.ble.enabled ? icon_bluetoothOff
                             : ble.connected       ? icon_bluetooth
                                                   : icon_bluetoothDisconnected;
    right -= drawIcon(renderer, bleIcon, right, rowY, true);
    right -= ITEM_GAP;
  }
  drawIcon(renderer, wifiIcon(), right, rowY, true);
  const int wifiWidth = std::max(iconWidth(icon_wifi66), iconWidth(icon_wifiOff));
  lastWifiIcon = Rect(right - wifiWidth, rowY, wifiWidth, ROW);
}
