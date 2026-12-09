// Kaft list rows, from the Figma "List Item" component. Sizes are design px
// (designToLogical); 1 design px = 2 panel px.
#include <GfxRenderer.h>

#include <algorithm>
#include <cmath>

#include "KaftTheme.h"
#include "components/MaskIcon.h"
#include "components/icons/kaftIcons.h"
#include "UiFontIds.h"
#include "fontIds.h"

namespace {
constexpr int FONT = UI_10_FONT_ID;
constexpr auto BOLD = EpdFontFamily::BOLD;
constexpr int VALUE_LEVEL = 10;    // #5c5b59
constexpr int DIVIDER_LEVEL = 3;   // #b8b6b2
int D(const GfxRenderer& r, const int px) { return designToLogical(r, px); }

constexpr int ROW = 56;       // single-line row, without its divider
constexpr int PAD = 16;       // around the row's content
constexpr int ICON = 24;
constexpr int ICON_GAP = 12;  // icon to text, title to value
constexpr int TITLE_BOX = 24;  // title line of a row with a description
constexpr int DESC_LINE = 20;
constexpr int DESC_MIN_ROW = 80;
constexpr int HEADING_BAND = 32;  // section label above a row, then its divider

const MaskArt* iconArt(const UIIcon icon) {
  switch (icon) {
    case UIIcon::None:
      return nullptr;
    case UIIcon::Folder:
      return &icon_k_folder;
    case UIIcon::Wifi:
      return &icon_k_wifi;
    case UIIcon::Library:
      return &icon_k_library;
    case UIIcon::Hotspot:
      return &icon_k_hotspot;
    case UIIcon::Usb:
      return &icon_k_usb;
    case UIIcon::WifiSignal100:
      return &icon_k_wifiSignal100;
    case UIIcon::WifiSignal66:
      return &icon_k_wifiSignal66;
    case UIIcon::WifiSignal33:
      return &icon_k_wifiSignal33;
    case UIIcon::Lock:
      return &icon_k_lock;
    case UIIcon::Next:
      return &icon_k_play;
    default:  // files of any kind
      return &icon_k_book;
  }
}

// Draws a row icon at its design size. Folder, book and the like keep the
// list's secondary gray; the Wi-Fi signal icons, lock and triangle draw their
// own Figma colors.
bool ownColors(const UIIcon icon) {
  return icon == UIIcon::WifiSignal100 || icon == UIIcon::WifiSignal66 || icon == UIIcon::WifiSignal33 ||
         icon == UIIcon::Lock || icon == UIIcon::Next;
}

void drawRowIcon(const GfxRenderer& r, const UIIcon icon, const MaskArt& art, const int x, const int y,
                 const int size) {
  if (!ownColors(icon) && art.ink) {
    drawMaskIcon(r, art.ink, KAFT_ICON_SRC, KAFT_ICON_SRC, true, x, y, size, size, true, MASK_SECONDARY_LEVEL);
    return;
  }
  drawMaskArt(r, art, KAFT_ICON_SRC, x, y, size, true);
}

// The icon text starts at: the row's content left plus icon and gap.
int textInset(const GfxRenderer& r, const bool hasIcon) { return D(r, PAD) + (hasIcon ? D(r, ICON + ICON_GAP) : 0); }

void drawFit(const GfxRenderer& r, const int x, const int y, const char* text, const int maxW,
             const EpdFontFamily::Style style) {
  if (maxW <= 0) return;
  if (r.getTextWidth(FONT, text, style) <= maxW) {
    r.drawText(FONT, x, y, text, true, style);
  } else {
    r.drawText(FONT, x, y, r.truncatedText(FONT, text, maxW, style).c_str(), true, style);
  }
}

int descriptionLines(const GfxRenderer& r, const char* text, const int maxW, const int maxLines) {
  if (maxLines <= 1) return 1;
  return std::clamp(static_cast<int>(r.wrappedText(FONT, text, maxW, maxLines).size()), 1, maxLines);
}
}  // namespace

void kaftGrayFill(const GfxRenderer& r, int x, int y, int w, int h, const int level) {
  // In panel pixels, with the height in whole design pixels (2 panel px each):
  // a 1 design px line would otherwise round to 1 or 2 rows by position.
  const int designH = std::max(1, static_cast<int>(lroundf(h * r.uiScale() / 2)));
  r.physicalRect(x, y, w, h);
  h = designH * 2;
  const GfxRenderer::PhysicalScope physical(r);
#if CROSSPOINT_GRAY_UI
  if (r.isGrayFrame()) {
    r.fillRect(x, y, w, h, true);
    r.tintGray(x, y, w, h, level);
    return;
  }
#endif
  r.fillRectDither(x, y, w, h, Color::LightGray);
}

int KaftTheme::rowListMinHeight(const GfxRenderer& r) const { return D(r, ROW) + D(r, 1); }

// Band plus divider, summed the way drawRowListRow draws them.
int KaftTheme::rowListHeadingHeight(const GfxRenderer& r) const { return D(r, HEADING_BAND) + D(r, 1); }

int KaftTheme::rowListHeight(const GfxRenderer& r, const ListRowSpec& spec, const int width) const {
  const int heading = spec.heading ? rowListHeadingHeight(r) : 0;
  if (!spec.description) return heading + rowListMinHeight(r);
  const int textW = width - textInset(r, spec.icon != UIIcon::None) - D(r, PAD);
  const int lines = descriptionLines(r, spec.description, textW, spec.descriptionLines);
  return heading + std::max(D(r, DESC_MIN_ROW), D(r, 2 * PAD + TITLE_BOX + DESC_LINE * lines)) + D(r, 1);
}

int KaftTheme::rowListRevealWidth(const GfxRenderer& r) const { return D(r, ROW); }

void KaftTheme::drawRowListRow(const GfxRenderer& r, const Rect& full, const ListRowSpec& spec, const bool highlight,
                               const int revealWidth) const {
  const int pad = D(r, PAD);
  const int divider = D(r, 1);
  const int lineH = r.getLineHeight(FONT);
  const bool twoLine = spec.description != nullptr;

  // Heading band: bold label in the value gray, divider below.
  Rect row = full;
  if (spec.heading) {
    const int band = D(r, HEADING_BAND);
    const int x = full.x + pad;
    const int y = full.y + (band - lineH) / 2;
    drawFit(r, x, y, spec.heading, full.width - 2 * pad, BOLD);
#if CROSSPOINT_GRAY_UI
    r.tintGray(x, y, std::min(full.width - 2 * pad, r.getTextWidth(FONT, spec.heading, BOLD)), lineH, VALUE_LEVEL);
#endif
    kaftGrayFill(r, full.x, full.y + band, full.width, divider, DIVIDER_LEVEL);
    row = Rect(full.x, full.y + band + divider, full.width, full.height - band - divider);
  }
  const int body = row.height - divider;

  if (highlight) kaftPlate(r, Rect(row.x, row.y, row.width - revealWidth, body), 0, false, false, false);

  // Icon, #92908d. A row with a description aligns it to the title line.
  const MaskArt* art = iconArt(spec.icon);
  if (art) {
    const int size = D(r, ICON);
    drawRowIcon(r, spec.icon, *art, row.x + pad, row.y + (twoLine ? pad : (body - size) / 2), size);
  }

  const int textX = row.x + textInset(r, art != nullptr);
  int textRight = row.x + row.width - revealWidth - pad;
  // Trailing icon at the right edge, the value (if any) to its left.
  if (const MaskArt* trailing = iconArt(spec.trailingIcon)) {
    const int size = D(r, ICON);
    const int x = textRight - size;
    drawRowIcon(r, spec.trailingIcon, *trailing, x, row.y + (twoLine ? pad : (body - size) / 2), size);
    textRight = x - D(r, ICON_GAP);
  }
  if (spec.value && spec.value[0]) {
    // Regular by default; Medium (label/medium) where the design asks for it.
    const int font = spec.valueMedium ? UI_VALUE_FONT_ID : FONT;
    const auto style = spec.valueMedium ? BOLD : EpdFontFamily::REGULAR;
    const int valueH = r.getLineHeight(font);
    const int w = r.getTextWidth(font, spec.value, style);
    const int x = textRight - w;
    const int y = row.y + (body - valueH) / 2;
    r.drawText(font, x, y, spec.value, true, style);
#if CROSSPOINT_GRAY_UI
    r.tintGray(x, y, w, valueH, VALUE_LEVEL);
#endif
    textRight = x - D(r, ICON_GAP);
  }

  if (twoLine) {
    drawFit(r, textX, row.y + pad + (D(r, TITLE_BOX) - lineH) / 2, spec.title, textRight - textX, BOLD);
    const auto lines = r.wrappedText(FONT, spec.description, textRight - textX, spec.descriptionLines);
    int y = row.y + pad + D(r, TITLE_BOX);
    for (const auto& line : lines) {
      r.drawText(FONT, textX, y + (D(r, DESC_LINE) - lineH) / 2, line.c_str());
      y += D(r, DESC_LINE);
    }
  } else {
    drawFit(r, textX, row.y + (body - lineH) / 2, spec.title, textRight - textX, BOLD);
  }

  if (revealWidth > 0) {
    const Rect cell(row.x + row.width - revealWidth, row.y, revealWidth, body);
    kaftPlate(r, cell, 0, false, false, false);
    const int size = D(r, ICON);
    drawMaskArt(r, icon_k_trash, KAFT_ICON_SRC, cell.x + (cell.width - size) / 2, cell.y + (cell.height - size) / 2,
                size);
  }

  kaftGrayFill(r, row.x, row.y + body, row.width, divider, DIVIDER_LEVEL);
}
