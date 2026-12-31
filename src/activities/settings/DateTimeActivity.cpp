#include "DateTimeActivity.h"

#include <HalClock.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "components/StatusLine.h"
#include "components/ThemedRowList.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

namespace {
enum MenuItem { ITEM_DAY = 0, ITEM_MONTH, ITEM_YEAR, ITEM_HOUR, ITEM_MINUTE };

const StrId menuNames[DateTimeActivity::ITEM_COUNT] = {StrId::STR_DAY, StrId::STR_MONTH, StrId::STR_YEAR,
                                                       StrId::STR_HOUR, StrId::STR_MINUTE};

const StrId monthNames[12] = {StrId::STR_MONTH_1, StrId::STR_MONTH_2,  StrId::STR_MONTH_3,  StrId::STR_MONTH_4,
                              StrId::STR_MONTH_5, StrId::STR_MONTH_6,  StrId::STR_MONTH_7,  StrId::STR_MONTH_8,
                              StrId::STR_MONTH_9, StrId::STR_MONTH_10, StrId::STR_MONTH_11, StrId::STR_MONTH_12};

// The RTC chips count years 2000-2099; the list offers a range around today.
constexpr int FIRST_YEAR = 2024;
constexpr int LAST_YEAR = 2045;

int daysInMonth(const int year, const int month0) {
  static constexpr int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  return month0 == 1 && leap ? 29 : days[month0];
}

void formatHour(char* buf, const size_t size, const int hour) {
  if (SETTINGS.clockFormat == 1) {
    const int hour12 = hour % 12 == 0 ? 12 : hour % 12;
    snprintf(buf, size, "%d %s", hour12, hour >= 12 ? "PM" : "AM");
  } else {
    snprintf(buf, size, "%02d", hour);
  }
}
}  // namespace

DateTimeActivity::DateTimeActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("DateTime", renderer, mappedInput) {}

bool DateTimeActivity::formatDate(char* buf, const size_t bufSize) {
  struct tm local;
  if (!SETTINGS.clockHasBeenSynced || !halClock.localTime(local)) return false;
  return formatDate(buf, bufSize, local.tm_mday, local.tm_mon + 1, local.tm_year + 1900);
}

bool DateTimeActivity::formatDate(char* buf, const size_t bufSize, const int day, const int month, const int year) {
  if (month < 1 || month > 12) return false;
  snprintf(buf, bufSize, "%d %s %d", day, I18N.get(monthNames[month - 1]), year);
  return true;
}

const char* DateTimeActivity::headerTitle() const { return tr(STR_DATE_AND_TIME); }

void DateTimeActivity::readClock(struct tm& local) {
  // A clock that was never set starts the lists on 1 January of the first year.
  if (!SETTINGS.clockHasBeenSynced || !halClock.localTime(local) || local.tm_year + 1900 < FIRST_YEAR ||
      local.tm_year + 1900 > LAST_YEAR) {
    local = {};
    local.tm_year = FIRST_YEAR - 1900;
    local.tm_mday = 1;
  }
}

void DateTimeActivity::writeClock(struct tm local) {
  // A shorter month keeps its last day (31 March -> February gives the 28th or 29th).
  const int maxDay = daysInMonth(local.tm_year + 1900, local.tm_mon);
  if (local.tm_mday > maxDay) local.tm_mday = maxDay;
  local.tm_sec = 0;
  local.tm_isdst = -1;                // let the time zone's rule decide
  const time_t utc = mktime(&local);  // local -> UTC under the TZ set by timezones::applyToClock()
#ifdef SIMULATOR
  const bool written = false;  // the simulator's HalClock has no setUtc()
  (void)utc;
#else
  const bool written = utc != static_cast<time_t>(-1) && halClock.setUtc(utc);
#endif
  if (written) {
    // The clock now holds a real time: the header, Auto warmth and dates in clippings may use it.
    SETTINGS.clockHasBeenSynced = 1;
    SETTINGS.saveToFile();
  } else {
    statusline::set(tr(STR_CLOCK_SET_FAIL), statusline::Tone::Note, statusline::NOTE_MS);
  }
}

void DateTimeActivity::activateIndex(const int index) {
  nav.selected = index;
  app.clearTapFlash();

  struct tm local;
  readClock(local);
  std::vector<std::string> labels;
  int current = 0;
  // Sets the chosen field on a fresh reading, so minutes spent in the list are not lost.
  std::function<void(struct tm&, int)> apply;
  char buf[8];
  switch (index) {
    case ITEM_DAY: {
      const int count = daysInMonth(local.tm_year + 1900, local.tm_mon);
      for (int d = 1; d <= count; d++) labels.emplace_back(std::to_string(d));
      current = local.tm_mday - 1;
      apply = [](struct tm& t, const int i) { t.tm_mday = i + 1; };
      break;
    }
    case ITEM_MONTH:
      for (const StrId id : monthNames) labels.emplace_back(I18N.get(id));
      current = local.tm_mon;
      apply = [](struct tm& t, const int i) { t.tm_mon = i; };
      break;
    case ITEM_YEAR:
      for (int y = FIRST_YEAR; y <= LAST_YEAR; y++) labels.emplace_back(std::to_string(y));
      current = local.tm_year + 1900 - FIRST_YEAR;
      apply = [](struct tm& t, const int i) { t.tm_year = FIRST_YEAR + i - 1900; };
      break;
    case ITEM_HOUR:
      for (int h = 0; h < 24; h++) {
        formatHour(buf, sizeof(buf), h);
        labels.emplace_back(buf);
      }
      current = local.tm_hour;
      apply = [](struct tm& t, const int i) { t.tm_hour = i; };
      break;
    case ITEM_MINUTE:
      for (int m = 0; m < 60; m++) {
        snprintf(buf, sizeof(buf), "%02d", m);
        labels.emplace_back(buf);
      }
      current = local.tm_min;
      apply = [](struct tm& t, const int i) { t.tm_min = i; };
      break;
    default:
      return;
  }
  choice_ = makeUniqueNoThrow<ButtonChoiceActivity>(renderer, mappedInput, menuNames[index], std::move(labels), current,
                                                    [apply](const int i) {
                                                      struct tm now;
                                                      readClock(now);
                                                      apply(now, i);
                                                      writeClock(now);
                                                    });
  if (!choice_) {
    LOG_ERR("DATETIME", "OOM: choice list");
    return;
  }
  startActivityForResult(std::move(choice_), [this](const ActivityResult&) { requestUpdate(); });
}

void DateTimeActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  fui::ListProps props;
  const bool themed = prepareThemedRows(props);
  if (themed) {
    setThemedListMargins(renderer, screen);
  } else {
    screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                  static_cast<int16_t>(metrics.buttonHintsHeight), 0});
    screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  }

  struct tm local;
  readClock(local);
  for (int i = 0; i < ITEM_COUNT; i++) {
    rowItems_[i].label = I18N.get(menuNames[i]);
    rowItems_[i].actionValue = static_cast<int16_t>(i);
  }
  const bool set = SETTINGS.clockHasBeenSynced;
  snprintf(day_, sizeof(day_), "%d", local.tm_mday);
  snprintf(year_, sizeof(year_), "%d", local.tm_year + 1900);
  formatHour(hour_, sizeof(hour_), local.tm_hour);
  snprintf(minute_, sizeof(minute_), "%02d", local.tm_min);
  rowItems_[ITEM_DAY].value = set ? day_ : tr(STR_NOT_SET);
  rowItems_[ITEM_MONTH].value = set ? I18N.get(monthNames[local.tm_mon]) : tr(STR_NOT_SET);
  rowItems_[ITEM_YEAR].value = set ? year_ : tr(STR_NOT_SET);
  rowItems_[ITEM_HOUR].value = set ? hour_ : tr(STR_NOT_SET);
  rowItems_[ITEM_MINUTE].value = set ? minute_ : tr(STR_NOT_SET);

  props.items = rowItems_;
  props.count = ITEM_COUNT;
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  props.valueInset = 8;
  props.labelText = screen.theme().smallText;
  props.labelText.maxLines = 2;
  syncListViewport(screen, props);
  drawRows(screen, props, themed);
}
