#pragma once

#include <array>
#include <cstdint>

#include "components/UiAppHost.h"

class GfxRenderer;

// Kaft list screens (BaseTheme::hasRowList): the content area under the header, flush with it and
// running to the bottom bezel inset (the designs have no hint bar).
void setThemedListMargins(const GfxRenderer& renderer, UiAppHost::UiScreen& screen);

// Pages of designed rows (the Kaft paging rule): rows that don't fit go to the next page with the
// bottom pager, spread as evenly as their heights allow over the fewest pages. The owner keeps the
// rows; this keeps the split and the current page. Touch only: the pager has no button binding.
// The split lives in a fixed array, so the render task can recompute it while the loop task reads
// it (UiListActivity::bindRowPager turns pages under the render lock): a read is at worst one frame
// stale, never out of bounds. Screens whose row heights change with their values re-run layout()
// every build without reset() first (a tap read in between then still sees the old split); others
// lay out once after reset().
class RowPages {
 public:
  static constexpr int MAX_PAGES = 24;

  // Forget the split (the rows changed); the next layout() recomputes it. The page is kept.
  void reset() { pages_ = 0; }
  bool laidOut() const { return pages_ > 0; }

  // Splits `count` rows into pages of at most `available` height.
  void layout(const GfxRenderer& renderer, const freeink::ui::ListItem* items, int count, int available);

  int page() const { return page_; }
  int pageCount() const { return pages_ > 1 ? pages_ : 1; }
  // First row of the current page, and how many rows it has (all rows before layout()).
  int first() const { return pages_ > 0 ? starts_[page_ < pages_ ? page_ : 0] : 0; }
  int count(int total) const;
  void setPage(int page);
  // Moves by `delta` pages; false when there is no such page.
  bool step(int delta);

  // With more than one page: takes the pager band from the bottom of `screen`, draws it, and adds
  // touch targets at its ends that send `action` with value -1 or +1.
  void drawPager(const GfxRenderer& renderer, UiAppHost::UiScreen& screen, freeink::ui::ActionId action) const;

 private:
  // starts_[i] is the first row of page i; starts_[pages_] is one past the last row.
  std::array<uint16_t, MAX_PAGES + 1> starts_{};
  int pages_ = 0;
  int page_ = 0;
};
