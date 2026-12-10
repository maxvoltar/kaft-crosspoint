#include "ButtonChoiceActivity.h"

#include <algorithm>
#include <cstdio>
#include <utility>

#include "components/UITheme.h"

namespace fui = freeink::ui;

namespace {
std::vector<std::string> translated(const std::vector<StrId>& ids) {
  std::vector<std::string> out;
  out.reserve(ids.size());
  for (const StrId id : ids) out.emplace_back(I18N.get(id));
  return out;
}
}  // namespace

ButtonChoiceActivity::ButtonChoiceActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const StrId title,
                                           std::vector<StrId> labels, const int current,
                                           std::function<void(int)> onSelect)
    : ButtonChoiceActivity(renderer, mappedInput, title, translated(labels), current, std::move(onSelect)) {}

ButtonChoiceActivity::ButtonChoiceActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const StrId title,
                                           std::vector<std::string> labels, const int current,
                                           std::function<void(int)> onSelect)
    : UiListActivity("ButtonChoice", renderer, mappedInput),
      title(title),
      labels(std::move(labels)),
      current(current),
      onSelect(std::move(onSelect)),
      pageRows_(static_cast<int>(this->labels.size())) {}

void ButtonChoiceActivity::onEnter() {
  UiListActivity::onEnter();
  app.on(ACTION_PAGE, [](const fui::ActionEvent& event, void* user) {
    static_cast<ButtonChoiceActivity*>(user)->onPageAction(event);
  }, this);
}

UIIcon ButtonChoiceActivity::rowIcon(const int index) const {
  return page_ * perPage_ + index == current ? UIIcon::RadioChecked : UIIcon::RadioUnchecked;
}

UIIcon ButtonChoiceActivity::rowTrailingIcon(const int index) const {
  const int row = page_ * perPage_ + index;
  return row < static_cast<int>(trailingIcons.size()) ? trailingIcons[row] : UIIcon::None;
}

void ButtonChoiceActivity::changePage(const int delta) {
  {
    // The render task reads and clamps the page while it builds the screen.
    RenderLock lock(*this);
    const int next = page_ + delta;
    if (next < 0 || next >= pages_) return;
    page_ = next;
    activeNav().reset();
  }
  requestUpdate();
}

void ButtonChoiceActivity::onPageAction(const fui::ActionEvent& event) {
  app.clearTapFlash();
  changePage(event.value);
}

void ButtonChoiceActivity::activateIndex(const int index) {
  const int choice = page_ * perPage_ + index;
  if (index < 0 || choice >= static_cast<int>(labels.size())) return;
  app.clearTapFlash();
  onSelect(choice);
  finish();
}

void ButtonChoiceActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(listBottomInset()), 0});
  fui::ListProps props;
  const bool themed = prepareThemedRows(props);
  if (!themed) screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  const int total = static_cast<int>(labels.size());
  const int rowH = themed ? GUI.rowListMinHeight(renderer) : 0;
  int fit = total;
  if (rowH > 0) {
    fit = screen.body().height / rowH;
    if (fit < total) {
      fit = (screen.body().height - rowH) / rowH;  // the pager takes one row
    }
    if (fit < 1) fit = 1;
  }
  // Fewest pages, spread evenly.
  pages_ = (total + fit - 1) / fit;
  perPage_ = (total + pages_ - 1) / pages_;
  if (!startPageSet_) {  // open on the page of the current choice
    startPageSet_ = true;
    page_ = current >= 0 ? current / perPage_ : 0;
  }
  if (page_ >= pages_) page_ = pages_ - 1;
  const int first = page_ * perPage_;
  pageRows_ = std::min(perPage_, total - first);
  if (!cursorSet_) {  // the cursor starts on the current choice, so Confirm keeps it
    cursorSet_ = true;
    if (current >= first && current < first + pageRows_) activeNav().selected = current - first;
  }

  if (pages_ > 1 && themed) {
    const fui::Rect band = screen.takeBottom(static_cast<int16_t>(rowH));
    char text[32];
    snprintf(text, sizeof(text), tr(STR_PAGE_OF), page_ + 1, pages_);
    const Rect rect{band.x, band.y, band.width, band.height};
    GUI.drawRowPager(renderer, rect, text, page_ > 0, page_ + 1 < pages_);
    const int chevron = rowH;  // touch targets: the outer thirds
    const auto hit = [&](const int x, const int w, const int delta) {
      screen.frame().hit(fui::Rect{static_cast<int16_t>(x), band.y, static_cast<int16_t>(w), band.height}, ACTION_PAGE,
                         delta, fui::InputTouch);
    };
    if (page_ > 0) hit(band.x, chevron, -1);
    if (page_ + 1 < pages_) hit(band.x + band.width - chevron, chevron, 1);
  }

  items_.assign(pageRows_, fui::ListItem{});
  for (int i = 0; i < pageRows_; ++i) {
    items_[i].label = labels[first + i].c_str();
    if (first + i < static_cast<int>(values.size())) items_[i].value = values[first + i].c_str();
    items_[i].actionValue = static_cast<int16_t>(i);
  }
  props.items = items_.data();
  props.count = static_cast<uint16_t>(pageRows_);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  props.labelText = screen.theme().smallText;
  props.labelText.maxLines = 2;
  syncListViewport(screen, props);
  drawRows(screen, props, themed);
}
