#include "ButtonOptionsActivity.h"

#include <utility>

#include "components/UITheme.h"

namespace fui = freeink::ui;

namespace {
// Side button layout, in the order of CrossPointSettings::SIDE_BUTTON_LAYOUT: full labels for the
// sheet, short ones for the row.
constexpr StrId SIDE_LAYOUT[] = {StrId::STR_SIDE_PREV_NEXT, StrId::STR_SIDE_NEXT_PREV, StrId::STR_DISABLED,
                                 StrId::STR_SIDE_NEXT_NEXT, StrId::STR_SIDE_PREV_PREV};
constexpr StrId SIDE_LAYOUT_SHORT[] = {StrId::STR_PREV_NEXT, StrId::STR_NEXT_PREV, StrId::STR_DISABLED,
                                       StrId::STR_NEXT_NEXT, StrId::STR_PREV_PREV};
constexpr StrId LONG_PRESS[] = {StrId::STR_LONG_PRESS_BEHAVIOR_OFF, StrId::STR_LONG_PRESS_BEHAVIOR_SKIP,
                                StrId::STR_LONG_PRESS_BEHAVIOR_ORIENTATION};
}  // namespace

ButtonOptionsActivity::ButtonOptionsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const Kind kind)
    : UiListActivity("ButtonOptions", renderer, mappedInput), kind(kind) {
  if (kind == Kind::Volume) {
    defs_[0] = {StrId::STR_SIDE_BUTTONS, StrId::STR_SIDE_BUTTONS_DESC, &CrossPointSettings::sideButtonLayout,
                SIDE_LAYOUT, SIDE_LAYOUT_SHORT};
    defs_[1] = {StrId::STR_SIDE_BTN_FOLLOW_ORIENTATION, StrId::STR_ORIENT_SIDE_BUTTONS_DESC,
                &CrossPointSettings::sideButtonFollowOrientation, {}, {}};
    defs_[2] = {StrId::STR_PAGE_TURN_LONG_PRESS, StrId::STR_PAGE_TURN_LONG_PRESS_DESC,
                &CrossPointSettings::longPressButtonBehavior, LONG_PRESS, {}};
    rowCount_ = 3;
    return;
  }
  const bool shortcut = kind == Kind::Shortcut;
  for (int i = 0; i < 3; ++i) {
    defs_[i] = {home_button::GESTURE_LABELS[i], StrId::STR_NONE_OPT,
                shortcut ? shortcut_button::FIELDS[i] : home_button::FIELDS[i], home_button::ACTION_LABELS, {}};
  }
  rowCount_ = 3;
}

const char* ButtonOptionsActivity::headerTitle() const {
  switch (kind) {
    case Kind::Shortcut:
      return tr(STR_SHORTCUT_BUTTON);
    case Kind::Home:
      return tr(STR_BTN_HOME);
    case Kind::Volume:
      return tr(STR_VOLUME_BUTTONS);
  }
  return nullptr;
}

const char* ButtonOptionsActivity::valueText(const RowDef& def) const {
  const uint8_t value = SETTINGS.*def.field;
  if (def.choices.empty()) return I18N.get(value ? StrId::STR_STATE_ON : StrId::STR_STATE_OFF);
  const auto labels = def.valueLabels.empty() ? def.choices : def.valueLabels;
  return I18N.get(labels[value < labels.size() ? value : 0]);
}

bool ButtonOptionsActivity::handleCustomInput() {
  return optionPopup.handleInput(mappedInput, [this] { requestUpdate(); });
}

void ButtonOptionsActivity::activateIndex(const int index) {
  if (index < 0 || index >= rowCount_ || optionPopup.isActive()) return;
  mappedInput.resetHomeButtonInput();
  app.clearTapFlash();
  nav.selected = index;
  const auto& def = defs_[index];
  const auto field = def.field;
  if (def.choices.empty()) {
    SETTINGS.*field = SETTINGS.*field ? 0 : 1;
    SETTINGS.saveToFile();
  } else {
    const uint8_t value = SETTINGS.*field;
    optionPopup.show(def.title, def.choices.data(), static_cast<int>(def.choices.size()),
                     value < def.choices.size() ? value : 0, [field](const int selected) {
                       SETTINGS.*field = static_cast<uint8_t>(selected);
                       SETTINGS.saveToFile();
                     });
  }
  requestUpdate();
}

void ButtonOptionsActivity::render(RenderLock&& lock) {
  if (optionPopup.processRender(renderer, mappedInput)) return;
  UiListActivity::render(std::move(lock));
}

void ButtonOptionsActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(listBottomInset()), 0});
  fui::ListProps props;
  const bool themed = prepareThemedRows(props);
  if (!themed) screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  for (int i = 0; i < rowCount_; ++i) {
    rows_[i] = fui::ListItem{};
    rows_[i].label = I18N.get(defs_[i].title);
    rows_[i].subtitle = defs_[i].description == StrId::STR_NONE_OPT ? nullptr : I18N.get(defs_[i].description);
    rows_[i].value = valueText(defs_[i]);
    rows_[i].actionValue = static_cast<int16_t>(i);
  }
  props.items = rows_;
  props.count = static_cast<uint16_t>(rowCount_);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  props.valueInset = 8;
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.maxLines = 2;
  syncListViewport(screen, props);
  drawRows(screen, props, themed);
}
