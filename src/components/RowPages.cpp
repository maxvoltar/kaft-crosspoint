#include "components/RowPages.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "components/UITheme.h"

namespace fui = freeink::ui;

void setThemedListMargins(const GfxRenderer& renderer, UiAppHost::UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, false, false);
  screen.setContentMarginFromScreen(
      fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                  static_cast<int16_t>(renderer.getScreenHeight() - (safe.y + safe.height)), 0});
}

void RowPages::layout(const GfxRenderer& renderer, const fui::ListItem* items, const int count, const int available) {
  const int total = std::max(count, 0);
  const auto height = [&](const int i) {
    BaseTheme::ListRowSpec spec{items[i].label, items[i].subtitle, items[i].value};
    spec.toggle = items[i].toggle;
    return GUI.rowListHeight(renderer, spec, renderer.getScreenWidth());
  };
  // Greedy split into pages of `room` height and at most `perPage` rows (0 = no limit); returns the
  // page count, or MAX_PAGES + 1 when it does not fit the array. Writes starts_ when `write`.
  const auto fill = [&](const int room, const int perPage, const bool write) {
    int pages = 0, used = 0, rows = 0;
    if (write) starts_[0] = 0;
    for (int i = 0; i < total; ++i) {
      const int h = height(i);
      if (rows > 0 && (used + h > room || (perPage > 0 && rows >= perPage))) {
        if (++pages >= MAX_PAGES) return MAX_PAGES + 1;
        if (write) starts_[pages] = static_cast<uint16_t>(i);
        used = 0;
        rows = 0;
      }
      used += h;
      ++rows;
    }
    ++pages;
    if (write) starts_[pages] = static_cast<uint16_t>(total);
    return pages;
  };
  int pages = fill(available, 0, false);
  if (pages > 1) {
    const int room = available - GUI.rowListMinHeight(renderer);  // the pager takes one row
    const int greedy = fill(room, 0, false);
    const int perPage = (total + greedy - 1) / std::max(greedy, 1);
    // Spread evenly when that still fits the same number of pages, else keep the greedy split.
    pages = fill(room, fill(room, perPage, false) == greedy ? perPage : 0, true);
  } else {
    pages = fill(available, 0, true);
  }
  pages_ = std::min(pages, MAX_PAGES);
  starts_[pages_] = static_cast<uint16_t>(total);
  setPage(page_);
}

int RowPages::count(const int total) const {
  if (pages_ < 2) return total;
  const int p = page_ < pages_ ? page_ : 0;
  return std::max(0, std::min<int>(starts_[p + 1], total) - starts_[p]);
}

void RowPages::setPage(const int page) { page_ = std::clamp(page, 0, pageCount() - 1); }

bool RowPages::step(const int delta) {
  const int next = page_ + delta;
  if (next < 0 || next >= pageCount()) return false;
  page_ = next;
  return true;
}

void RowPages::drawPager(const GfxRenderer& renderer, UiAppHost::UiScreen& screen, const fui::ActionId action) const {
  if (pageCount() < 2) return;
  const int rowH = GUI.rowListMinHeight(renderer);
  const fui::Rect band = screen.takeBottom(static_cast<int16_t>(rowH));
  char text[32];
  snprintf(text, sizeof(text), tr(STR_PAGE_OF), page_ + 1, pageCount());
  GUI.drawRowPager(renderer, Rect{band.x, band.y, band.width, band.height}, text, page_ > 0, page_ + 1 < pageCount());
  // Touch targets: a row-wide square at each end.
  if (page_ > 0) {
    screen.frame().hit(fui::Rect{band.x, band.y, static_cast<int16_t>(rowH), band.height}, action, -1, fui::InputTouch);
  }
  if (page_ + 1 < pageCount()) {
    screen.frame().hit(
        fui::Rect{static_cast<int16_t>(band.x + band.width - rowH), band.y, static_cast<int16_t>(rowH), band.height},
        action, 1, fui::InputTouch);
  }
}
