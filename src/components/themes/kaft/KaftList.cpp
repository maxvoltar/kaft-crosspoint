// Kaft list rows, from the Figma "List Item" component. Sizes are design px
// (designToLogical); 1 design px = 2 panel px.
#include <Bitmap.h>
#include <GfxRenderer.h>
#include <HalStorage.h>

#include <algorithm>
#include <cmath>
#include <string>

#if CROSSPOINT_GRAY_UI_4TONE
#include <esp_heap_caps.h>
#endif

#include "CrossPointSettings.h"
#include "KaftReaderMenu.h"
#include "KaftTheme.h"
#include "UiFontIds.h"
#include "components/MaskIcon.h"
#include "components/icons/kaftIcons.h"
#include "fontIds.h"

namespace {
constexpr int FONT = UI_10_FONT_ID;
constexpr auto BOLD = EpdFontFamily::BOLD;
constexpr int VALUE_LEVEL = KaftShade::SECONDARY;  // text/secondary
int D(const GfxRenderer& r, const int px) { return designToLogical(r, px); }

constexpr int ROW = 56;       // single-line row, without its divider
constexpr int PAD = 16;       // around the row's content
constexpr int ICON = 24;
constexpr int ICON_GAP = 12;  // icon to text, title to value
constexpr int TITLE_BOX = 24;  // title line of a row with a description
constexpr int DESC_LINE = 20;
constexpr int DESC_MIN_ROW = 80;
constexpr int HEADING_BAND = 32;  // section label above a row, then its divider
constexpr int TOGGLE_W = 40;      // Figma "Toggle", as in the reader menu
constexpr int SEGMENTS_ROW = 72;  // 40 with 16 above and below, without its divider
constexpr int INTO_W = 57;        // Figma 679:29857: the cell that goes into a folder, with its line
constexpr int COVER_W = 32;       // book cover in place of the icon (Figma "List Item", Cover)
constexpr int LIST_STACK_STEP = 4;  // a series' covers in that box, across (kaftRowCover)
constexpr int COVER_H = 48;
constexpr int COVER_RADIUS = 4;
constexpr int COVER_ICON = 18;                          // placeholder icon
constexpr int SHELF_COVER_ICON = 48;                    // the same on the Reading shelf's large cover
constexpr int ICON_LEVEL = KaftShade::SECONDARY;        // icon/secondary: row and cover placeholder icons
constexpr int HIGHLIGHT_ICON_LEVEL = KaftShade::INK;  // icon/primary: row icons on the highlight

const IconArt* iconArt(const UIIcon icon) {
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
    case UIIcon::Globe:
      return &icon_k_online;
    case UIIcon::Cloud:
      return &icon_k_cloud;
    case UIIcon::WifiSignal100:
      return &icon_k_wifiSignal100;
    case UIIcon::WifiSignal66:
      return &icon_k_wifiSignal66;
    case UIIcon::WifiSignal33:
      return &icon_k_wifiSignal33;
    case UIIcon::WifiSignal00:
      return &icon_k_wifiSignal00;
    case UIIcon::Lock:
      return &icon_k_lock;
    case UIIcon::Next:
    case UIIcon::NextTertiary:
      return &icon_k_play;
    case UIIcon::Badge1:
      return &icon_k_badge1;
    case UIIcon::Badge2:
      return &icon_k_badge2;
    case UIIcon::Badge3:
      return &icon_k_badge3;
    case UIIcon::Badge4:
      return &icon_k_badge4;
    case UIIcon::Step1:
      return &icon_k_deviceBadge1;
    case UIIcon::Step2:
      return &icon_k_deviceBadge2;
    case UIIcon::Step3:
      return &icon_k_deviceBadge3;
    case UIIcon::Step4:
      return &icon_k_deviceBadge4;
    case UIIcon::Step5:
      return &icon_k_deviceBadge5;
    case UIIcon::Bookmark:
      return &icon_k_bookmarks;
    case UIIcon::ClippingRow:
      return &icon_k_clippings;
    case UIIcon::Device:
      return &icon_k_device;
    case UIIcon::KaftMark:
      return &icon_k_logo;
    case UIIcon::BookInSeries:
      return &icon_k_childTertiary;
    case UIIcon::RadioChecked:
      return &icon_k_radioChecked;
    case UIIcon::RadioUnchecked:
      return &icon_k_radioUnchecked;
    case UIIcon::SettingsFiles:
      return &icon_k_settingsFiles;
    case UIIcon::SettingsPlugins:
      return &icon_k_plugins;
    case UIIcon::SettingsSystem:
      return &icon_k_advanced;
    case UIIcon::SettingsDisplay:
      return &icon_k_settingsDisplay;
    case UIIcon::SettingsControls:
      return &icon_k_settingsControls;
    case UIIcon::SettingsLibrary:
      return &icon_k_settingsLibrary;
    case UIIcon::SettingsWifi:
      return &icon_k_settingsWifi;
    case UIIcon::SettingsBluetooth:
      return &icon_bluetooth;
    case UIIcon::SettingsSync:
      return &icon_k_refresh;
    case UIIcon::FileFolder:
      return &icon_k_fileFolder;
    case UIIcon::FileBook:
      return &icon_k_fileBook;
    case UIIcon::FileImage:
      return &icon_k_fileImage;
    case UIIcon::FileFont:
      return &icon_k_fileFont;
    case UIIcon::FileOther:
      return &icon_k_fileOther;
    default:  // files of any kind
      return &icon_k_book;
  }
}

bool isStep(const UIIcon icon) { return icon >= UIIcon::Step1 && icon <= UIIcon::Step5; }

// Draws a row icon at its design size. Folder, book and the like keep the
// list's secondary gray; the Wi-Fi signal icons, lock and triangle draw their
// own Figma colors.
bool ownColors(const UIIcon icon) {
  return icon == UIIcon::WifiSignal100 || icon == UIIcon::WifiSignal66 || icon == UIIcon::WifiSignal33 ||
         icon == UIIcon::WifiSignal00 || icon == UIIcon::Lock || icon == UIIcon::Next || icon == UIIcon::Badge1 ||
         icon == UIIcon::Badge2 || icon == UIIcon::Badge3 || icon == UIIcon::Badge4 || icon == UIIcon::RadioChecked ||
         icon == UIIcon::RadioUnchecked || icon == UIIcon::BookInSeries;
}

void drawRowIcon(const GfxRenderer& r, const UIIcon icon, const IconArt& art, const int x, const int y, const int size,
                 const bool highlighted) {
  if (icon == UIIcon::NextTertiary) {
    drawIconGlyph(r, art.dark, x, y, size, true, ICON_GRAY_LEVEL);
    return;
  }
  if (!ownColors(icon) && art.ink) {
    drawIconGlyph(r, art.ink, x, y, size, true, highlighted ? HIGHLIGHT_ICON_LEVEL : ICON_LEVEL);
    return;
  }
  drawIconArt(r, art, x, y, size, true);
}

// The icon text starts at: the row's content left plus icon (or cover) and gap.
int textInset(const GfxRenderer& r, const bool hasIcon, const bool hasCover = false) {
  return D(r, PAD) + (hasCover ? D(r, COVER_W + ICON_GAP) : hasIcon ? D(r, ICON + ICON_GAP) : 0);
}

// The toggle's column on the title line; a description runs under it.
int toggleColumn(const GfxRenderer& r, const bool toggle) { return toggle ? D(r, TOGGLE_W + ICON_GAP) : 0; }

// Flat gray box (dither where the frame has no grays).
void coverFill(const GfxRenderer& r, const int x, const int y, const int w, const int h) {
  if (w <= 0 || h <= 0) return;
#if CROSSPOINT_GRAY_UI
  if (r.isGrayFrame()) {
    r.fillRect(x, y, w, h, true);
    r.tintGray(x, y, w, h, KaftShade::placeholder());
    return;
  }
#endif
  r.fillRectDither(x, y, w, h, Color::LightGray);
}

#if CROSSPOINT_GRAY_UI_4TONE
// Covers as drawn (placeholder, art and tones), kept in PSRAM until reboot:
// reading and decoding a thumb from the card each frame costs about 15 ms a
// row. A list cover is about 10 KB; a larger box costs more, up to 32 boxes.
// X4 Pro only for now: not yet tested on the Metalio.
struct RowCover {
  std::string path;
  int width = 0;  // the box, logical
  int height = 0;
  bool inverted = false;  // the levels are stored for this polarity
  // The levels are in panel order for this orientation.
  GfxRenderer::Orientation orientation = GfxRenderer::Portrait;
  uint8_t* levels = nullptr;
  size_t pixels = 0;
  uint32_t lastUse = 0;
};
constexpr int ROW_COVER_SLOTS = 32;  // a screen of rows or a grid with a few series, plus a scroll step
RowCover rowCovers[ROW_COVER_SLOTS];
uint32_t rowCoverUse = 0;

// Pastes the cover kept for this path and box size. False when there is none
// or the box is not wholly on screen.
bool pasteRowCover(const GfxRenderer& r, const char* path, const Rect& box) {
  const bool inverted = SETTINGS.screenInverted != 0;
  const size_t pixels = r.grayRectPixels(box.x, box.y, box.width, box.height);
  if (pixels == 0) return false;
  for (RowCover& slot : rowCovers) {
    if (slot.levels && slot.pixels == pixels && slot.width == box.width && slot.height == box.height &&
        slot.inverted == inverted && slot.orientation == r.getOrientation() && slot.path == path) {
      slot.lastUse = ++rowCoverUse;
      return r.pasteGrayRect(box.x, box.y, box.width, box.height, slot.levels);
    }
  }
  return false;
}

// Keeps the cover just drawn in the box, in the slot used longest ago.
void keepRowCover(const GfxRenderer& r, const char* path, const Rect& box) {
  const size_t pixels = r.grayRectPixels(box.x, box.y, box.width, box.height);
  if (pixels == 0) return;
  auto* levels = static_cast<uint8_t*>(heap_caps_malloc(pixels, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!levels) return;  // drawn from the card again next time
  // A box cut off by the list's edge is not kept; nothing is evicted for it.
  if (!r.copyGrayRect(box.x, box.y, box.width, box.height, levels)) {
    heap_caps_free(levels);
    return;
  }
  RowCover* oldest = &rowCovers[0];
  for (RowCover& slot : rowCovers) {
    if (slot.lastUse < oldest->lastUse) oldest = &slot;
  }
  heap_caps_free(oldest->levels);
  const bool inverted = SETTINGS.screenInverted != 0;
  *oldest = RowCover{path, box.width, box.height, inverted, r.getOrientation(), levels, pixels, ++rowCoverUse};
}
#endif

// A 1 design px edge that darkens what is under it by 10% (Figma overlay/tertiary).
void coverEdge(const GfxRenderer& r, const Rect& box) {
#if CROSSPOINT_GRAY_UI
  if (r.isGrayFrame()) {
    static const struct EdgeLut {
      uint8_t lut[16];
      EdgeLut() {
        for (int level = 0; level < 16; ++level) lut[level] = static_cast<uint8_t>(level + (15 - level + 5) / 10);
      }
    } edge;
    const int b = D(r, 1);
    r.remapGray(box.x, box.y, box.width, b, edge.lut);
    r.remapGray(box.x, box.y + box.height - b, box.width, b, edge.lut);
    r.remapGray(box.x, box.y + b, b, box.height - 2 * b, edge.lut);
    r.remapGray(box.x + box.width - b, box.y + b, b, box.height - 2 * b, edge.lut);
  }
#endif
}

// The placeholder's clock or Kaft logo, in the middle of `box`. Placed in panel pixels: rounding from
// UI units put it up to a pixel to one side. An odd remainder across takes a pixel off the icon.
void coverIcon(const GfxRenderer& r, const Rect& box, const BaseTheme::ListRowSpec::Cover cover,
               const int designSize = COVER_ICON) {
  int x = box.x, y = box.y, w = box.width, h = box.height;
  int originX = 0, originY = 0, size = D(r, designSize), sizeH = size;
  r.physicalRect(x, y, w, h);
  r.physicalRect(originX, originY, size, sizeH);
  size -= (w - size) & 1;
  const IconArt& icon = cover == BaseTheme::ListRowSpec::Cover::Pending ? icon_k_time : icon_k_logo;
  const GfxRenderer::PhysicalScope physical(r);
  drawIconGlyph(r, icon.ink, x + (w - size) / 2, y + (h - size) / 2, size, true, ICON_LEVEL);
}

}  // namespace

void kaftStar(const GfxRenderer& r, const Rect& box, const int size, const int star, const int halves) {
  const IconArt& art = halves >= 2 * star + 2   ? icon_k_starFilled
                       : halves == 2 * star + 1 ? icon_k_starHalf
                                                : icon_k_star;
  drawIconArt(r, art, box.x + (box.width - size) / 2, box.y + (box.height - size) / 2, size);
}

void kaftGrayFill(const GfxRenderer& r, int x, int y, int w, int h, const int level, const int extraPx) {
  // In panel pixels, with the thickness in whole design pixels (2 panel px each
  // on the 4 Plus): a 1 design px line would otherwise round to 1 or 2 panel px
  // by position. A vertical line's thickness is its width.
  const float panelPerDesign = 2.0f * r.uiScale() / KAFT_REFERENCE_UI_SCALE;
  int& thickness = w <= designToLogical(r, 1) ? w : h;
  const int design = std::max(1, static_cast<int>(lroundf(thickness * r.uiScale() / panelPerDesign)));
  r.physicalRect(x, y, w, h);
  thickness = std::max(1, static_cast<int>(lroundf(design * panelPerDesign))) + extraPx;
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

void kaftScrollThumb(const GfxRenderer& r, const int right, const int top, const int height, const int count,
                     const int visible, const int first) {
  if (visible <= 0 || visible >= count) return;
  const float panelPerDesign = 2.0f * r.uiScale() / KAFT_REFERENCE_UI_SCALE;
  const auto px = [&](const int design) { return std::max(1, static_cast<int>(lroundf(design * panelPerDesign))); };
  // In panel pixels, so the thumb is equally wide wherever it stands.
  int x = 0, y = top, w = right, h = height;
  r.physicalRect(x, y, w, h);
  const GfxRenderer::PhysicalScope physical(r);
  const int thumbW = px(4);
  const int thumbH = std::min(std::max(px(24), h * visible / count), h);
  const int thumbX = x + w - px(4) - thumbW;
  const int hidden = count - visible;
  const int thumbY = y + (h - thumbH) * std::clamp(first, 0, hidden) / hidden;
  r.fillRoundedRect(thumbX, thumbY, thumbW, thumbH, thumbW / 2, Color::Black);
}

void KaftTheme::drawRowListScroll(const GfxRenderer& renderer, const Rect& area, const int count, const int visible,
                                  const int first) const {
  const int inset = D(renderer, 4);
  kaftScrollThumb(renderer, area.x + area.width, area.y + inset, area.height - 2 * inset, count, visible, first);
}

// Figma "Book Cover" (list rows and the grid): the thumb filling the box in the shelf's
// tones, else a gray placeholder with a clock (cover still being made) or
// the Kaft logo (no cover). A 1 design px edge darkens what is under it by 10%
// (Figma overlay/tertiary), then the corners round off.
void kaftBookCover(const GfxRenderer& r, const Rect& box, const BaseTheme::ListRowSpec::Cover cover,
                   const char* coverPath, const bool overCover, const Rect* iconBox) {
  using Cover = BaseTheme::ListRowSpec::Cover;
  const int radius = D(r, COVER_RADIUS);
  const auto under = overCover ? r.copyCorners(box.x, box.y, box.width, box.height, radius) : nullptr;
  // Placeholder gray first, under the art.
  coverFill(r, box.x, box.y, box.width, box.height);
  bool art = false;
#if CROSSPOINT_GRAY_UI_4TONE
  if (cover == Cover::Art && coverPath && r.isGrayFrame() && pasteRowCover(r, coverPath, box)) {
    art = true;
    coverPath = nullptr;  // drawn: skip the card
  }
#endif
  if (cover == Cover::Art && coverPath) {
    HalFile file;
    if (Storage.openFileForRead("LIB", coverPath, file)) {
      Bitmap bitmap(file);
      if (bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() > 0 && bitmap.getHeight() > 0) {
        // Zoom to fill: crop the art to the box's 2:3 around its centre, then
        // scale it down to the box. Thumbs are made at least as large as the
        // box (cover-scaled), so the art always fills it; drawBitmap does not
        // enlarge, so a smaller thumb (GIF, XTC) is centred on the gray.
        const float bw = static_cast<float>(bitmap.getWidth());
        const float bh = static_cast<float>(bitmap.getHeight());
        const float boxAspect = static_cast<float>(box.width) / static_cast<float>(box.height);
        float cropX = 0.0f;
        float cropY = 0.0f;
        if (bw / bh > boxAspect) {
          cropX = 1.0f - bh * boxAspect / bw;
        } else {
          cropY = 1.0f - bw / boxAspect / bh;
        }
        // Under a pixel a side: no crop, so a 2:3 thumb keeps the fast 1-bit path.
        if (cropX * bw < 2.0f) cropX = 0.0f;
        if (cropY * bh < 2.0f) cropY = 0.0f;
        const float cw = static_cast<float>(r.bitmapWidth(bitmap)) * (1.0f - cropX);
        const float scale = std::min(1.0f, static_cast<float>(box.width) / cw);
        const int w = std::min(box.width, static_cast<int>(lroundf(cw * scale)));
        const int h = std::min(box.height, static_cast<int>(lroundf(cw * scale / boxAspect)));
        const int x = box.x + (box.width - w) / 2;
        const int y = box.y + (box.height - h) / 2;
        // Clipped to the box: rounding can leave the scaled art a pixel larger.
        const auto clip = r.getClipRect();
        const int left = std::max(box.x, clip[0]);
        const int top = std::max(box.y, clip[1]);
        r.setClipRect(left, top, std::max(0, std::min(box.x + box.width, clip[0] + clip[2]) - left),
                      std::max(0, std::min(box.y + box.height, clip[1] + clip[3]) - top));
        art = r.drawBitmap(bitmap, x, y, w, h, cropX, cropY);
        r.setClipRect(clip[0], clip[1], clip[2], clip[3]);
#if CROSSPOINT_GRAY_UI
        if (art) r.remapGray(x, y, w, h, kaftCoverToneLut());
#endif
      }
      file.close();
    }
#if CROSSPOINT_GRAY_UI_4TONE
    if (art && r.isGrayFrame()) keepRowCover(r, coverPath, box);
#endif
  }
  coverEdge(r, box);
  r.maskRoundedRectOutsideCorners(box.x, box.y, box.width, box.height, radius, Color::White, under.get());
  if (!art) coverIcon(r, iconBox ? *iconBox : box, cover);
}

void kaftLargePlaceholder(const GfxRenderer& r, const Rect& box, const BaseTheme::ListRowSpec::Cover cover,
                          const int radius, const uint8_t* under, const bool icon) {
  coverFill(r, box.x, box.y, box.width, box.height);
  coverEdge(r, box);
  r.maskRoundedRectOutsideCorners(box.x, box.y, box.width, box.height, radius, Color::White, under);
  if (icon) coverIcon(r, box, cover, SHELF_COVER_ICON);
}

void KaftTheme::drawCoverPlaceholder(const GfxRenderer& renderer, const Rect rect) const {
  if (rect.width <= 0 || rect.height <= 0) return;
  kaftLargePlaceholder(renderer, rect, ListRowSpec::Cover::Missing, D(renderer, 8), nullptr, true);
}

void kaftRowCover(const GfxRenderer& r, const Rect& box, const BaseTheme::ListRowSpec& spec, const int step) {
  if (!spec.stacked) {
    kaftBookCover(r, box, spec.cover, spec.coverPath);
    return;
  }
  constexpr int BEHIND = BaseTheme::ListRowSpec::STACK_BEHIND;
  const int across = D(r, step);
  const int down = D(r, step * 3 / 2);
  const int w = box.width - BEHIND * across;
  const int h = box.height - BEHIND * down;
  bool over = false;
  bool art = false;
  Rect stack = box;  // what is drawn: a series of two leaves the back place empty
  for (int k = BEHIND; k > 0; k--) {
    const auto& cover = spec.behind[k - 1];
    if (cover.cover == BaseTheme::ListRowSpec::Cover::None) continue;
    const Rect place(box.x + (BEHIND - k) * across, box.y + (BEHIND - k) * down, w, h);
    if (!over) stack = Rect(place.x, place.y, box.x + box.width - place.x, box.y + box.height - place.y);
    kaftBookCover(r, place, cover.cover, cover.path, over);
    over = true;
    art = art || cover.cover == BaseTheme::ListRowSpec::Cover::Art;
  }
  // Four tones (or none) have no level for the covers' edges: without art behind it the stack is one gray
  // shape, and the front's icon goes in the middle of that.
  constexpr bool EDGES_SHOW = CROSSPOINT_GRAY_UI && !CROSSPOINT_GRAY_UI_4TONE;
  kaftBookCover(r, Rect(box.x + BEHIND * across, box.y + BEHIND * down, w, h), spec.cover, spec.coverPath, over,
                !EDGES_SHOW && over && !art ? &stack : nullptr);
}

int kaftCountBadgeWidth(const GfxRenderer& r, const int count) {
  char text[12];
  snprintf(text, sizeof(text), "%d", count);
  return std::max(D(r, 20), r.getTextWidth(UI_CAPTION_FONT_ID, text, BOLD) + D(r, 10));
}

void kaftCountBadge(const GfxRenderer& r, const int count, const int x, const int cy) {
  char text[12];
  snprintf(text, sizeof(text), "%d", count);
  const int w = kaftCountBadgeWidth(r, count);
  const int h = D(r, 20);
  r.fillRoundedRect(x, cy - h / 2, w, h, h / 2, Color::Black);
  r.drawText(UI_CAPTION_FONT_ID, x + (w - r.getTextWidth(UI_CAPTION_FONT_ID, text, BOLD)) / 2,
             cy - r.getLineHeight(UI_CAPTION_FONT_ID) / 2, text, false, BOLD);
}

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

// A Welcome row's title may take a second line, at a large Scale or in a longer language.
int titleLines(const GfxRenderer& r, const BaseTheme::ListRowSpec& spec, const int maxW) {
  if (!isStep(spec.icon)) return 1;
  return std::clamp(static_cast<int>(r.wrappedText(FONT, spec.title, maxW, 2, BOLD).size()), 1, 2);
}

int KaftTheme::rowListMinHeight(const GfxRenderer& r) const { return D(r, ROW) + D(r, 1); }

void KaftTheme::drawRowPager(const GfxRenderer& r, const Rect& rect, const char* text, const bool prevEnabled,
                             const bool nextEnabled) const {
  kaftGrayFill(r, rect.x, rect.y, rect.width, D(r, 1), KaftShade::DIVIDER);
  kaftReaderPager(r, Rect(rect.x, rect.y + D(r, 1), rect.width, rect.height - D(r, 1)), text, prevEnabled,
                  nextEnabled);
}

// Band plus divider, summed the way drawRowListRow draws them.
int KaftTheme::rowListHeadingHeight(const GfxRenderer& r) const { return D(r, HEADING_BAND) + D(r, 1); }

int KaftTheme::rowListHeight(const GfxRenderer& r, const ListRowSpec& spec, const int width) const {
  const int heading = spec.heading ? rowListHeadingHeight(r) : 0;
  const int noDivider = spec.divider ? 0 : D(r, 1);
  if (spec.segmentCount > 0) return heading + D(r, SEGMENTS_ROW) + D(r, 1) - noDivider;
  const bool cover = spec.cover != ListRowSpec::Cover::None;
  // A cover row keeps the two-line height when the author is missing.
  if (!spec.description && !cover) return heading + rowListMinHeight(r) - noDivider;
  const int trailing = spec.trailingIcon != UIIcon::None ? D(r, ICON + ICON_GAP) : 0;  // as drawRowListRow wraps
  const int textW = width - textInset(r, spec.icon != UIIcon::None, cover) - D(r, PAD) - trailing;
  const int lines = spec.description ? descriptionLines(r, spec.description, textW, spec.descriptionLines) : 1;
  // A cover row hugs its text (Figma: 76 + divider); the cover fits inside.
  const int body = D(r, 2 * PAD + TITLE_BOX + DESC_LINE * (lines + titleLines(r, spec, textW) - 1));
  return heading + (cover ? body : std::max(D(r, DESC_MIN_ROW), body)) + D(r, 1) - noDivider;
}

// As readingShelfThumbHeight: JPEG and PNG thumbs cover a box 0.6 x this
// height wide, so 5/3 of the box width makes them at least the box's size.
int KaftTheme::listCoverThumbHeight(const GfxRenderer& r) const { return (D(r, COVER_W) * 5 + 2) / 3; }

// Sync "Progress found" (Figma 484:30359): a block of an icon, a bold title, up to three description
// lines, then a 274 px secondary button under the text, closed by `divider`. Returns the block's height;
// `button` is its tap rect.
int kaftSyncBlock(const GfxRenderer& r, const Rect& area, const UIIcon icon, const char* title,
                  const char* const* lines, const int lineCount, const char* buttonLabel, const bool focused,
                  const bool divider, Rect& button) {
  const int pad = D(r, PAD);
  const int textX = area.x + textInset(r, true);
  const int lineH = r.getLineHeight(FONT);
  if (const IconArt* art = iconArt(icon)) drawRowIcon(r, icon, *art, area.x + pad, area.y + pad, D(r, ICON), false);
  drawFit(r, textX, area.y + pad + (D(r, TITLE_BOX) - lineH) / 2, title, area.x + area.width - pad - textX, BOLD);
  int y = area.y + pad + D(r, TITLE_BOX);
  for (int i = 0; i < lineCount; ++i) {
    drawFit(r, textX, y + (D(r, DESC_LINE) - lineH) / 2, lines[i], area.x + area.width - pad - textX,
            EpdFontFamily::REGULAR);
    y += D(r, DESC_LINE);
  }
  y += pad;
  button = Rect(textX, y, area.x + area.width - pad - textX, D(r, 40));
  kaftPlate(r, button, D(r, 8), true, true, false);
  const std::string text = r.truncatedText(UI_SMALL_FONT_ID, buttonLabel, button.width - 2 * D(r, 8), BOLD);
  r.drawText(UI_SMALL_FONT_ID, button.x + (button.width - r.getTextWidth(UI_SMALL_FONT_ID, text.c_str(), BOLD)) / 2,
             button.y + (button.height - r.getLineHeight(UI_SMALL_FONT_ID)) / 2, text.c_str(), true, BOLD);
  if (focused) {
    const int ring = D(r, 3);
    r.drawRoundedRect(button.x - ring, button.y - ring, button.width + 2 * ring, button.height + 2 * ring, 2,
                      D(r, 8) + ring, true);
  }
  y += button.height + pad;
  if (divider) kaftGrayFill(r, area.x, y, area.width, D(r, 1), KaftShade::DIVIDER);
  return y + D(r, 1) - area.y;
}

void KaftTheme::drawRowListRow(const GfxRenderer& r, const Rect& full, const ListRowSpec& spec,
                               const bool highlight) const {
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
    kaftGrayFill(r, full.x, full.y + band, full.width, divider, KaftShade::DIVIDER);
    row = Rect(full.x, full.y + band + divider, full.width, full.height - band - divider);
  }
  const int body = row.height - (spec.divider ? divider : 0);
  if (spec.segmentCount > 0) {
    if (highlight) kaftPlate(r, Rect(row.x, row.y, row.width, body), 0, false, false, false);
    if (const IconArt* art = iconArt(spec.icon)) {
      const int size = D(r, ICON);
      drawRowIcon(r, spec.icon, *art, row.x + pad, row.y + (body - size) / 2, size, highlight);
    }
    for (int i = 0; i < spec.segmentCount; ++i) {
      kaftReaderSegment(r, rowListSegmentRect(r, row, i, spec.segmentCount), spec.segments[i], i == spec.segmentCurrent,
                        i == 0, i == spec.segmentCount - 1, nullptr);
    }
    if (spec.divider) kaftGrayFill(r, row.x, row.y + body, row.width, divider, KaftShade::DIVIDER);
    return;
  }

  if (highlight) kaftPlate(r, Rect(row.x, row.y, row.width, body), 0, false, false, false);

  // Book cover, centred in the row; it takes the icon's place.
  const bool cover = spec.cover != ListRowSpec::Cover::None;
  if (cover) {
    const int h = D(r, COVER_H);
    kaftRowCover(r, Rect(row.x + pad, row.y + (body - h) / 2, D(r, COVER_W), h), spec, LIST_STACK_STEP);
  }

  // Icon. A row with a description aligns it to the title line.
  const IconArt* art = cover ? nullptr : iconArt(spec.icon);
  if (art) {
    const int size = D(r, ICON);
    drawRowIcon(r, spec.icon, *art, row.x + pad, row.y + (twoLine ? pad : (body - size) / 2), size, highlight);
  }

  const int textX = row.x + textInset(r, art != nullptr, cover);
  int textRight = row.x + row.width - pad;
  if (spec.into) {
    const Rect cell = rowListIntoRect(r, row);
    const int size = D(r, ICON);
    kaftGrayFill(r, cell.x, row.y, divider, body, KaftShade::DIVIDER);
    drawRowIcon(r, UIIcon::Next, *iconArt(UIIcon::Next), cell.x + (cell.width - size) / 2, row.y + (body - size) / 2,
                size, highlight);
    textRight = cell.x - D(r, ICON_GAP);
  }
  if (spec.toggle) {
    // Centred on the title line: the whole row, or the first line of a row with a description.
    const Rect line =
        twoLine ? Rect(row.x, row.y + pad, row.width, D(r, TITLE_BOX)) : Rect(row.x, row.y, row.width, body);
    kaftReaderToggle(r, kaftReaderToggleRect(r, line), spec.toggleOn);
    textRight -= toggleColumn(r, true);
  }
  if (spec.rating >= 0) {
    for (int i = 0; i < ListRowSpec::STARS; ++i) kaftStar(r, rowListStarRect(r, row, i), D(r, ICON), i, spec.rating);
    textRight = rowListStarRect(r, row, 0).x - D(r, ICON_GAP);
  }
  // Trailing icon at the right edge, the value (if any) to its left.
  if (const IconArt* trailing = iconArt(spec.trailingIcon)) {
    const int size = D(r, ICON);
    const int x = textRight - size;
    drawRowIcon(r, spec.trailingIcon, *trailing, x, row.y + (twoLine ? pad : (body - size) / 2), size, highlight);
    textRight = x - D(r, ICON_GAP);
  }
  // The description runs under the title and the value, also under a toggle, up to any trailing icon.
  const int descriptionRight = textRight + toggleColumn(r, spec.toggle);
  if (spec.count > 0) {
    // In a 24 px box at the end of the title line, like a trailing icon.
    const int w = kaftCountBadgeWidth(r, spec.count);
    const int cy = twoLine ? row.y + pad + D(r, TITLE_BOX) / 2 : row.y + body / 2;
    kaftCountBadge(r, spec.count, textRight - D(r, 2) - w, cy);
    textRight -= std::max(D(r, ICON), w + D(r, 4)) + D(r, ICON_GAP);
  }
  if (spec.value && spec.value[0]) {
    // Regular by default; Medium (label/medium) where the design asks for it.
    const int font = spec.valueMedium ? UI_VALUE_FONT_ID : FONT;
    const auto style = spec.valueMedium ? BOLD : EpdFontFamily::REGULAR;
    const int valueH = r.getLineHeight(font);
    // A long value gives way to the title, but keeps a third of the row, so a long title cannot
    // squeeze away a file's extension or a book's status.
    const int room = textRight - textX - r.getTextWidth(FONT, spec.title, BOLD) - D(r, ICON_GAP);
    const std::string shown = r.truncatedText(font, spec.value, std::max(room, (textRight - textX) / 3), style);
    const int w = r.getTextWidth(font, shown.c_str(), style);
    const int x = textRight - w;
    // On the title line: the whole row, or the first line of a row with a description.
    const int y = twoLine ? row.y + pad + (D(r, TITLE_BOX) - valueH) / 2 : row.y + (body - valueH) / 2;
    r.drawText(font, x, y, shown.c_str(), true, style);
#if CROSSPOINT_GRAY_UI
    r.tintGray(x, y, w, valueH, VALUE_LEVEL);
#endif
    textRight = x - D(r, ICON_GAP);
  }

  const int titleY = row.y + (twoLine ? pad + (D(r, TITLE_BOX) - lineH) / 2 : (body - lineH) / 2);
  const int titles = titleLines(r, spec, textRight - textX);
  if (titles > 1) {
    const auto lines = r.wrappedText(FONT, spec.title, textRight - textX, titles, BOLD);
    for (size_t i = 0; i < lines.size(); ++i) {
      r.drawText(FONT, textX, titleY + static_cast<int>(i) * D(r, DESC_LINE), lines[i].c_str(), true, BOLD);
    }
  } else {
    drawFit(r, textX, titleY, spec.title, textRight - textX, BOLD);
  }
#if CROSSPOINT_GRAY_UI
  // A muted row's title takes the value's gray.
  if (spec.muted)
    r.tintGray(textX, titleY, std::min(textRight - textX, r.getTextWidth(FONT, spec.title, BOLD)), lineH, VALUE_LEVEL);
#endif
  if (twoLine) {
    const auto lines = r.wrappedText(FONT, spec.description, descriptionRight - textX, spec.descriptionLines);
    int y = row.y + pad + D(r, TITLE_BOX + DESC_LINE * (titles - 1));
    // Figma "Welcome to Kaft": a single line stands in the middle of a 24 px box.
    if (isStep(spec.icon) && lines.size() == 1) y += D(r, TITLE_BOX - DESC_LINE) / 2;
    for (const auto& line : lines) {
      r.drawText(FONT, textX, y + (D(r, DESC_LINE) - lineH) / 2, line.c_str());
      y += D(r, DESC_LINE);
    }
  }

  if (spec.divider) kaftGrayFill(r, row.x, row.y + body, row.width, divider, KaftShade::DIVIDER);
}

Rect KaftTheme::rowListSegmentRect(const GfxRenderer& r, const Rect& row, const int index, const int count) const {
  const int pad = D(r, PAD);
  const int left = textInset(r, true);  // after the row's icon, like the other rows' titles
  const int gap = std::max(1, D(r, 2));
  const int span = row.width - left - pad + gap;
  const int x0 = span * index / count;
  const int x1 = span * (index + 1) / count - gap;
  return Rect(row.x + left + x0, row.y + pad, x1 - x0, D(r, SEGMENTS_ROW) - 2 * pad);
}

Rect KaftTheme::rowListIntoRect(const GfxRenderer& r, const Rect& row) const {
  const int w = D(r, INTO_W);
  return Rect(row.x + row.width - w, row.y, w, row.height);
}

// 24 px stars, 8 px apart (Figma 739:8729): the last one ends where the other rows' values do.
Rect KaftTheme::rowListStarRect(const GfxRenderer& r, const Rect& row, const int star) const {
  const int pitch = D(r, ICON + 8);
  const int right = row.x + row.width - D(r, PAD) + (pitch - D(r, ICON)) / 2;
  return Rect(right - (ListRowSpec::STARS - star) * pitch, row.y, pitch, row.height);
}

// Figma "Check for updates" button: the #d0cec9 plate, 8 px corners, label/status (14 px Medium) centred.
void KaftTheme::drawWideButton(const GfxRenderer& r, const Rect& rect, const char* label, const bool pressed) const {
  kaftPlate(r, rect, D(r, 8), true, true, pressed);
  const int w = r.getTextWidth(UI_SMALL_FONT_ID, label, BOLD);
  const int h = r.getLineHeight(UI_SMALL_FONT_ID);
  r.drawText(UI_SMALL_FONT_ID, rect.x + (rect.width - w) / 2, rect.y + (rect.height - h) / 2, label, !pressed, BOLD);
}

// Figma message screen button (e.g. "Retry"): fill/strong plate (black), 8 px corners, label/status
// (14 px Medium) in the inverted text colour.
void KaftTheme::drawStrongButton(const GfxRenderer& r, const Rect& rect, const char* label) const {
  drawWideButton(r, rect, label, true);
}

#if FREEINK_DEVICE_METALIO_EINK4_PLUS || FREEINK_DEVICE_X4PRO
namespace {
// One badge by a button: on the art's right or left, its centre at a fraction of the art's height.
struct DeviceBadge {
  const IconArt* art;
  bool right;
  float fraction;
};
// Figma "Button mapping": the device drawing at its natural size in design px, its gap to the area
// edge, the badge gaps to the art, and the badges.
struct DeviceArt {
  const IconArt* art;
  float artW, artH;
  float padY;
  float leftGap, rightGap;
  DeviceBadge badges[4];
};
#if FREEINK_DEVICE_X4PRO
// 293:9695 in 338:59534: 1 power (top right), 2 left key, 3 right key, 4 home (left of the button).
constexpr DeviceArt kDeviceArt = {&icon_device_x4pro,
                                  131.5f,
                                  204.8f,
                                  41.7f,
                                  7.9f,
                                  8.6f,
                                  {{&icon_k_deviceBadge1, true, 0.117f},
                                   {&icon_k_deviceBadge3, true, 0.297f},
                                   {&icon_k_deviceBadge2, false, 0.297f},
                                   {&icon_k_deviceBadge4, false, 0.937f}}};
#else
// 293:9696: 1 shortcut, 2 volume, 3 power (right side), 4 home (left of the button).
constexpr DeviceArt kDeviceArt = {&icon_device_plus,
                                  123.4f,
                                  205.6f,
                                  41.7f,
                                  9.5f,
                                  7.1f,
                                  {{&icon_k_deviceBadge1, true, 0.235f},
                                   {&icon_k_deviceBadge2, true, 0.459f},
                                   {&icon_k_deviceBadge3, true, 0.658f},
                                   {&icon_k_deviceBadge4, false, 0.930f}}};
#endif
}  // namespace

// Button mapping: the device drawing with a badge by each button and the words under it (or the
// words alone), centred in `area`, then the 1 design px divider above the rows at the bottom of
// `area`. The drawing scales to fill the area (within the width); the badges keep their size and
// gap to the art, at the same fraction of its height, so they follow the buttons.
void KaftTheme::drawButtonDevice(GfxRenderer& r, const Rect& area, const char* title, const char* body) const {
  const DeviceArt& d = kDeviceArt;
  const float k = static_cast<float>(D(r, 1000)) / 1000.0f;  // logical px per design px
  const auto L = [k](const float px) { return static_cast<int>(lroundf(px * k)); };
  constexpr float BADGE = ICON;
  constexpr float SIDE_PAD = 16.0f;
  const float leftExtra = BADGE + d.leftGap;
  const float rightExtra = d.rightGap + BADGE;
  kaftGrayFill(r, area.x, area.y + area.height - D(r, 1), area.width, D(r, 1), KaftShade::DIVIDER);
  // The words (drawEmptyState: a title of up to two 24 px lines, 4 px gap, 18 px line) sit 16 px under
  // the drawing, which then keeps less space around it than the design's drawing alone.
  constexpr int WORDS_H = 2 * 24 + 4 + 18;
  constexpr float WORDS_PAD_Y = 24.0f;
  const float padY = title ? WORDS_PAD_Y : d.padY;
  const int wordsH = title ? D(r, 16 + WORDS_H) : 0;
  const float availH = static_cast<float>(area.height - D(r, 1) - wordsH);
  float f = (availH / k - 2 * padY) / d.artH;
  const float fWidth = (static_cast<float>(area.width) / k - 2 * SIDE_PAD - leftExtra - rightExtra) / d.artW;
  if (fWidth < f) f = fWidth;
  // Too little room for the drawing (a large Scale): the words alone, if they fit.
  if (f < 0.4f) {
    if (title && area.height >= D(r, WORDS_H + 2 * 8)) {
      drawEmptyState(r, Rect(area.x, area.y + D(r, 4), area.width, area.height), EmptyIcon::None, title, body);
    }
    return;
  }
  const int artW = L(d.artW * f);
  const int artH = L(d.artH * f);
  const int blockW = artW + L(leftExtra + rightExtra);
  const int artX = area.x + (area.width - blockW) / 2 + L(leftExtra);
  const int artY = area.y + (static_cast<int>(availH) - artH) / 2;
  drawIconArt(r, *d.art, artX, artY, artH);
  const int size = D(r, ICON);
  for (const DeviceBadge& b : d.badges) {
    const int x = b.right ? artX + artW + L(d.rightGap) : artX - L(d.leftGap) - size;
    const int y = artY + static_cast<int>(lroundf(b.fraction * artH)) - size / 2;
    drawIconArt(r, *b.art, x, y, size);
  }
  // drawEmptyState lifts its text 4 design px above centre.
  if (title) {
    drawEmptyState(r, Rect(area.x, artY + artH + D(r, 16 + 4), area.width, D(r, WORDS_H)), EmptyIcon::None, title,
                   body);
  }
}
#else
// Boards without a drawing: the button icon and the words. Too little room for the icon drops it, then the words.
void KaftTheme::drawButtonDevice(GfxRenderer& r, const Rect& area, const char* title, const char* body) const {
  if (!title || area.height < D(r, 80)) return;
  const EmptyIcon icon = area.height < D(r, 200) ? EmptyIcon::None : EmptyIcon::Button;
  drawEmptyState(r, Rect(area.x, area.y, area.width, area.height - D(r, 1)), icon, title, body);
  kaftGrayFill(r, area.x, area.y + area.height - D(r, 1), area.width, D(r, 1), KaftShade::DIVIDER);
}
#endif
