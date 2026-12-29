#include "DisplayLabActivity.h"

#if CROSSPOINT_DISPLAY_LAB
#include <Logging.h>
#include <Memory.h>

#include "DisplayLabScreens.h"
#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "activities/ActivityManager.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/ThemedRowList.h"
#include "components/UITheme.h"
#include "util/DisplayLabFile.h"

namespace fui = freeink::ui;

namespace {
constexpr const char* MENU_OPTIONS[] = {"Mark as finished", "Add to series",  "Rename",        "Hide",
                                        "Delete",           "Book details",   "Go to page",    "Bookmarks",
                                        "Contents",         "Search in book", "Text settings", "Orientation",
                                        "Sync progress",    "Reading stats",  "Dictionary",    "Footnotes",
                                        "Highlights",       "Auto page turn", "Screenshot",    "Close book"};
constexpr int SHORT_MENU = 5;
constexpr int LONG_MENU_OPTIONS = sizeof(MENU_OPTIONS) / sizeof(MENU_OPTIONS[0]);
constexpr const char* OK_OPTION[] = {"OK"};

bool contains(const Rect& r, const int x, const int y) {
  return r.width > 0 && x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}
}  // namespace

void DisplayLabActivity::onEnter() {
  knobCount_ = 0;
  for (int i = 0; i < displaylab::KNOB_COUNT; ++i) {
    const auto knob = static_cast<displaylab::Knob>(i);
    if (displaylab::available(knob)) knobs_[knobCount_++] = knob;
  }
  UiListActivity::onEnter();
}

void DisplayLabActivity::drawChrome() {
  UiListActivity::drawChrome();
  static constexpr const char* LABELS[TAB_COUNT] = {"Knobs", "Playground"};
  BaseTheme::SegmentedHeaderSpec spec;
  spec.labels = LABELS;
  spec.count = TAB_COUNT;
  spec.selected = tab_;
  spec.topDivider = true;
  const Rect content = UITheme::getContentArea(renderer);
  const int height = GUI.segmentedFooterHeight(renderer);
  GUI.drawSegmentedFooter(renderer, Rect{0, content.y + content.height - height, renderer.getScreenWidth(), height},
                          spec, tabHits_);
}

void DisplayLabActivity::buildKnobRows() {
  for (int i = 0; i < knobCount_; ++i) {
    const displaylab::KnobInfo& knob = displaylab::info(knobs_[i]);
    rows_[i].label = knob.label;
    rows_[i].subtitle = knob.subtitle;
    if (knob.names) {
      rows_[i].value = displaylab::valueName(knobs_[i]);
    } else {
      GUI.setCheckboxRow(rows_[i], displaylab::on(knobs_[i]));
    }
  }
  fui::ListItem* const extra = rows_ + knobCount_;
  extra[LOG].label = "Redraw log";
  extra[SAVE].label = "Save settings and log";
  extra[SAVE].subtitle = "To display-lab.json on the card";
  extra[RESET].label = "Back to normal";
  extra[RESET].subtitle = "Save again to keep it after a restart";
}

void DisplayLabActivity::buildPlayRows() {
  static constexpr const char* LABELS[PLAY_COUNT] = {"Keyboard", "Scrolling list", "Grays",   "Gray over text",
                                                     "Menu",     "Long menu",      "Message", "Control panel"};
  for (int i = 0; i < PLAY_COUNT; ++i) rows_[i].label = LABELS[i];
  rows_[MENU].sectionHeading = "Overlays";
}

void DisplayLabActivity::buildScreen(UiScreen& screen) {
  for (int i = 0; i < MAX_ROWS; ++i) {
    rows_[i] = fui::ListItem{};
    rows_[i].actionValue = static_cast<int16_t>(i);
  }
  if (tab_ == KNOBS) {
    buildKnobRows();
  } else {
    buildPlayRows();
  }
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect content = UITheme::getContentArea(renderer);
  const int bottom = renderer.getScreenHeight() - content.y - content.height + GUI.segmentedFooterHeight(renderer);
  screen.setContentMarginFromScreen(
      fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0, static_cast<int16_t>(bottom), 0});
  fui::ListProps props;
  const bool themed = prepareThemedRows(props);
  props.items = rows_;
  props.count = static_cast<uint16_t>(listCount());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  syncListViewport(screen, props);
  drawRows(screen, props, themed);
}

bool DisplayLabActivity::handleCustomInput() {
  if (popup_.handleInput(mappedInput, [this] { requestUpdate(); })) return true;
  int x = 0, y = 0;
  if (!mappedInput.wasScreenTapped(x, y)) return false;
  RenderLock lock(*this);
  for (int i = 0; i < tabHits_.count; ++i) {
    if (!contains(tabHits_.segment[i], x, y)) continue;
    app.clearTapFlash();
    haptic_feedback::touchAction();
    if (i != tab_) {
      tab_ = static_cast<Tab>(i);
      closeRouting();  // the other tab's rows take no taps
      requestUpdate();
    }
    return true;
  }
  return false;
}

void DisplayLabActivity::openMenu(const int options) {
  popup_.show("Menu", MENU_OPTIONS, options, -1, [](int) {});
}

void DisplayLabActivity::open(std::unique_ptr<Activity> activity) {
  if (!activity) {
    LOG_ERR("LAB", "OOM: screen");
    return;
  }
  startActivityForResult(std::move(activity), [this](const ActivityResult&) { requestUpdate(); });
}

void DisplayLabActivity::activateIndex(const int index) {
  app.clearTapFlash();
  if (tab_ == KNOBS) {
    if (index < knobCount_) {
      displaylab::next(knobs_[index]);
      requestUpdate();
      return;
    }
    switch (index - knobCount_) {
      case LOG:
        open(makeUniqueNoThrow<LabLogActivity>(renderer, mappedInput));
        return;
      case SAVE:
        if (displaylab::saveToCard()) {
          popup_.showMessage("Saved", "display-lab.json is on the card.", OK_OPTION, 1, -1, [](int) {});
        } else {
          popup_.showMessage("Not saved", "The card could not be written.", OK_OPTION, 1, -1, [](int) {});
        }
        break;
      case RESET:
        displaylab::reset();
        break;
      default:
        return;
    }
    requestUpdate();
    return;
  }
  switch (index) {
    case KEYBOARD:
      open(makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, "Keyboard"));
      return;
    case LIST:
      open(makeUniqueNoThrow<LabListActivity>(renderer, mappedInput));
      return;
    case MENU:
      openMenu(SHORT_MENU);
      break;
    case LONG_MENU:
      openMenu(LONG_MENU_OPTIONS);
      break;
    case MESSAGE:
      popup_.showMessage("Message", "A few lines of text over the screen, as when a book cannot be opened.", OK_OPTION,
                         1, -1, [](int) {});
      break;
    case PANEL:
      activityManager.openControlPanel();
      return;
    case GRAYS:
      open(makeUniqueNoThrow<LabGraysActivity>(renderer, mappedInput));
      return;
    case PLATES:
      open(makeUniqueNoThrow<LabPlatesActivity>(renderer, mappedInput));
      return;
    default:
      return;
  }
  requestUpdate();
}

void DisplayLabActivity::render(RenderLock&& lock) {
  if (popup_.processRender(renderer, mappedInput)) return;
  UiListActivity::render(std::move(lock));
}
#endif
