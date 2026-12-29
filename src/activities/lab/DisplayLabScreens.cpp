#include "DisplayLabScreens.h"

#if CROSSPOINT_DISPLAY_LAB
#include <Arduino.h>

#include <cstdio>
#include <cstring>

#include "MappedInputManager.h"
#include "components/MaskIcon.h"
#include "components/ThemedRowList.h"
#include "components/UITheme.h"
#include "components/themes/kaft/KaftTheme.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {
// The driver's names for the Metalio E-Ink4-Plus, in the words of the knobs.
const char* drawName(const char* kind) {
  static constexpr const char* NAMES[][2] = {
      {"tuned quick", "Quick"},
      {"tuned quick hold", "Quick, over a page"},
      {"tuned hold", "Smooth edges, or over a page"},
      {"tuned", "All changes at once"},
      {"tuned clean", "Full clean"},
      {"tuned clean from front", "Full clean"},
      {"joined", "Key joined the redraw"},
      {"failed", "Failed"},
  };
  for (const auto& name : NAMES) {
    if (strcmp(kind, name[0]) == 0) return name[1];
  }
  return kind;
}
}  // namespace

void LabLogActivity::onEnter() {
  count_ = displaylab::copyLog(draws_);
  openedMs_ = millis();
  UiListActivity::onEnter();
}

void LabLogActivity::row(void* self, const uint16_t index, fui::ListItem& item) {
  auto& me = *static_cast<LabLogActivity*>(self);
  const displaylab::Draw& draw = me.draws_[index];
  item.label = drawName(draw.kind);
  char amount[24];
  displaylab::formatAmount(draw, amount, sizeof(amount));
  const uint32_t ago = me.openedMs_ - draw.atMs;
  snprintf(me.subtitle_, sizeof(me.subtitle_), "%lu.%lu s ago%s%s", static_cast<unsigned long>(ago / 1000),
           static_cast<unsigned long>(ago % 1000 / 100), amount[0] ? ", " : "", amount);
  item.subtitle = me.subtitle_;
  if (draw.ms > 0) {
    snprintf(me.value_, sizeof(me.value_), "%lu ms", static_cast<unsigned long>(draw.ms));
    item.value = me.value_;
  }
  item.actionValue = static_cast<int16_t>(index);
}

void LabLogActivity::buildScreen(UiScreen& screen) {
  setThemedListMargins(renderer, screen);
  fui::ListProps props;
  const bool themed = prepareThemedRows(props);
  props.rowProvider = row;
  props.rowProviderCtx = this;
  props.count = static_cast<uint16_t>(count_);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  syncListViewport(screen, props);
  drawRows(screen, props, themed);
}

void LabListActivity::row(void* self, const uint16_t index, fui::ListItem& item) {
  auto& me = *static_cast<LabListActivity*>(self);
  snprintf(me.label_, sizeof(me.label_), "Row %d", index + 1);
  item.label = me.label_;
  if (index % 3 == 1) item.subtitle = "With a second line";
  if (index % 3 == 2) {
    item.value = "Value";
  } else {
    GUI.setCheckboxRow(item, (me.checked_ >> index) & 1);
  }
  item.actionValue = static_cast<int16_t>(index);
}

void LabListActivity::activateIndex(const int index) {
  app.clearTapFlash();
  checked_ ^= uint64_t{1} << index;
  requestUpdate();
}

void LabListActivity::buildScreen(UiScreen& screen) {
  setThemedListMargins(renderer, screen);
  fui::ListProps props;
  const bool themed = prepareThemedRows(props);
  props.rowProvider = row;
  props.rowProviderCtx = this;
  props.count = ROWS;
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  syncListViewport(screen, props);
  drawRows(screen, props, themed);
}

void LabGraysActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
}

void LabGraysActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  int x = 0, y = 0;
  if (mappedInput.wasScreenTapped(x, y) || mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    reversed_ = !reversed_;
    requestUpdate();
  }
}

void LabGraysActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int top = metrics.topPadding + metrics.headerHeight;
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight},
                 "Tap to swap the lower half", nullptr, true);
  const Rect area = UITheme::getContentArea(renderer);
  constexpr int SIDE = 4;
  const int width = area.width / SIDE;
  const int height = (area.y + area.height - top) / SIDE;
  for (int cell = 0; cell < SIDE * SIDE; ++cell) {
    const int row = cell / SIDE, column = cell % SIDE;
    // The four tones, or all 16 levels.
    int level = CROSSPOINT_GRAY_UI_4TONE ? (row + column) % 4 * 5 : cell;
    if (reversed_ && row >= SIDE / 2) level = 15 - level;
    const int x = area.x + column * width;
    const int y = top + row * height;
    if (level > 0) kaftGrayFill(renderer, x, y, width, height, level);
    char label[4];
    snprintf(label, sizeof(label), "%d", level);
    renderer.drawText(UI_12_FONT_ID, x + (width - renderer.getTextWidth(UI_12_FONT_ID, label)) / 2,
                      y + (height - renderer.getLineHeight(UI_12_FONT_ID)) / 2, label, level < 8);
  }
  renderer.displayBuffer();
}

void LabPlatesActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
}

void LabPlatesActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  int x = 0, y = 0;
  if (mappedInput.wasScreenTapped(x, y) || mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    plates_ = !plates_;
    requestUpdate();
  }
}

void LabPlatesActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight},
                 "Tap for gray over text", nullptr, true);
  const Rect area = UITheme::getContentArea(renderer);
  const int margin = designToLogical(renderer, 16);
  const int line = renderer.getLineHeight(UI_12_FONT_ID) + designToLogical(renderer, 6);
  int y = metrics.topPadding + metrics.headerHeight + margin;
  for (int i = 0; y + line <= area.y + area.height; ++i, y += line) {
    renderer.drawText(UI_12_FONT_ID, area.x + margin, y, "Page 123 of 456, 27% read");
    // Every other pair of lines stays bare, to compare with.
    if (plates_ && i % 4 == 1) {
      kaftPlate(renderer, Rect{area.x + margin, y - line, area.width - 2 * margin, 2 * line},
                designToLogical(renderer, 8), true, true, false);
    }
  }
  renderer.displayBuffer();
}
#endif
