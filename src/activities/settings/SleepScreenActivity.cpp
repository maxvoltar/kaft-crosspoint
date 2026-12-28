#include "SleepScreenActivity.h"

#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <cstring>
#include <iterator>
#include <utility>

#include "activities/home/FileBrowserActivity.h"
#include "components/ThemedRowList.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "util/SleepClock.h"

namespace fui = freeink::ui;

namespace {
// What Your own picture shows now (SleepActivity::renderCustomSleepScreen): the file's name, or the
// sleep folder's. Empty when there is none.
std::string sleepPictureName() {
  const char* path = SETTINGS.sleepPicture;
  if (strcmp(path, CrossPointSettings::SLEEP_PICTURE_FOLDER) != 0) {
    if (path[0] == '\0' || !Storage.exists(path)) path = "/sleep.bmp";
    if (!Storage.exists(path)) path = CrossPointSettings::SLEEP_PICTURE_FOLDER;
  }
  if (!Storage.exists(path)) path = "/.sleep";
  return Storage.exists(path) ? strrchr(path, '/') + 1 : "";
}
}  // namespace

SleepScreenActivity::SleepScreenActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("SleepScreen", renderer, mappedInput) {}

StrId SleepScreenActivity::modeLabel(const uint8_t mode) {
  switch (mode) {
    case CrossPointSettings::CLOCK:
      return StrId::STR_SLEEP_CLOCK;
    case CrossPointSettings::CUSTOM:
    case CrossPointSettings::TRANSPARENT_CUSTOM:
      return StrId::STR_SLEEP_OWN_PICTURE;
    case CrossPointSettings::QUICK_RESUME:
      return StrId::STR_SLEEP_LEAVE_PAGE;
    default:
      return StrId::STR_SLEEP_BOOK_COVER;
  }
}

void SleepScreenActivity::onEnter() {
  UiListActivity::onEnter();
  enableRowParts();
  rebuildRows();
}

void SleepScreenActivity::rebuildRows() {
  // The clock only where the device wakes itself to redraw it (util/SleepClock.h).
  static constexpr uint8_t MODES[] = {CrossPointSettings::COVER, CrossPointSettings::CLOCK, CrossPointSettings::CUSTOM,
                                      CrossPointSettings::QUICK_RESUME};
  RenderLock lock(*this);
  pictureName_ = sleepPictureName();
  count_ = 0;
  const auto add = [this](const Row row, const uint8_t mode = 0) { entries_[count_++] = Entry{row, mode}; };
  for (const uint8_t mode : MODES) {
    if (mode == CrossPointSettings::CLOCK && !sleepclock::supported()) continue;
    add(Row::Mode, mode);
    if (mode != SETTINGS.sleepScreen) continue;
    if (mode == CrossPointSettings::COVER) {
      add(Row::CoverSize);
    } else if (mode == CrossPointSettings::CLOCK) {
      if (sleepclock::coverSupported()) add(Row::ClockCover);
      add(Row::ClockStyle);
    } else if (mode == CrossPointSettings::CUSTOM) {
      add(Row::Picture);
      add(Row::PictureSize);
    }
  }
}

bool SleepScreenActivity::segments(const Row row, const StrId*& labels, int& count,
                                   uint8_t CrossPointSettings::*& field, const uint8_t*& values) {
  static constexpr StrId COVER_LABELS[] = {StrId::STR_PICTURE_TILED, StrId::STR_PICTURE_FILL,
                                           StrId::STR_PICTURE_SHOW_ALL};
  static constexpr uint8_t COVER_VALUES[] = {CrossPointSettings::BOOK_COVER_TILED, CrossPointSettings::BOOK_COVER_FILL,
                                             CrossPointSettings::BOOK_COVER_FIT};
  static constexpr StrId STYLE_LABELS[] = {StrId::STR_LIGHT, StrId::STR_DARK};
  static constexpr uint8_t STYLE_VALUES[] = {0, 1};
  static constexpr StrId PICTURE_LABELS[] = {StrId::STR_PICTURE_FILL, StrId::STR_PICTURE_SHOW_ALL};
  static constexpr uint8_t PICTURE_VALUES[] = {CrossPointSettings::CROP, CrossPointSettings::FIT};
  switch (row) {
    case Row::CoverSize:
      labels = COVER_LABELS;
      values = COVER_VALUES;
      count = static_cast<int>(std::size(COVER_LABELS));
      field = &CrossPointSettings::sleepBookCoverSize;
      return true;
    case Row::ClockStyle:
      labels = STYLE_LABELS;
      values = STYLE_VALUES;
      count = static_cast<int>(std::size(STYLE_LABELS));
      field = &CrossPointSettings::sleepClockDark;
      return true;
    case Row::PictureSize:
      labels = PICTURE_LABELS;
      values = PICTURE_VALUES;
      count = static_cast<int>(std::size(PICTURE_LABELS));
      field = &CrossPointSettings::sleepScreenCoverMode;
      return true;
    default:
      return false;
  }
}

UIIcon SleepScreenActivity::rowIcon(const int index) const {
  if (index < 0 || index >= count_) return UIIcon::None;
  const Entry& entry = entries_[index];
  if (entry.row == Row::Mode) {
    return entry.mode == SETTINGS.sleepScreen ? UIIcon::RadioChecked : UIIcon::RadioUnchecked;
  }
  return UIIcon::BookInSeries;
}

void SleepScreenActivity::rowParts(const int index, BaseTheme::ListRowSpec& spec) const {
  const StrId* labels = nullptr;
  const uint8_t* values = nullptr;
  uint8_t CrossPointSettings::* field = nullptr;
  int count = 0;
  if (index < 0 || index >= count_ || !segments(entries_[index].row, labels, count, field, values)) return;
  spec.segmentCount = count;
  for (int i = 0; i < count; ++i) {
    spec.segments[i] = I18N.get(labels[i]);
    if (SETTINGS.*field == values[i]) spec.segmentCurrent = i;
  }
}

// The only row with parts is the segmented one of the chosen mode.
void SleepScreenActivity::onRowPart(const int value) {
  const StrId* labels = nullptr;
  const uint8_t* values = nullptr;
  uint8_t CrossPointSettings::* field = nullptr;
  int count = 0;
  for (int i = 0; i < count_; ++i) {
    if (!segments(entries_[i].row, labels, count, field, values)) continue;
    if (value < 0 || value >= count || SETTINGS.*field == values[value]) return;
    SETTINGS.*field = values[value];
    SETTINGS.saveToFile();
    requestUpdate();
    return;
  }
}

void SleepScreenActivity::activateIndex(const int index) {
  if (index < 0 || index >= count_) return;
  app.clearTapFlash();
  nav.selected = index;
  const Entry entry = entries_[index];
  switch (entry.row) {
    case Row::Mode:
      if (entry.mode == SETTINGS.sleepScreen) return;
      // With no picture yet, it is chosen once there is one.
      if (entry.mode == CrossPointSettings::CUSTOM && pictureName_.empty()) {
        openPicturePicker();
        return;
      }
      SETTINGS.sleepScreen = entry.mode;
      SETTINGS.saveToFile();
      rebuildRows();
      for (int i = 0; i < count_; ++i) {
        if (entries_[i].row == Row::Mode && entries_[i].mode == entry.mode) nav.selected = i;
      }
      break;
    case Row::ClockCover:
      SETTINGS.sleepClockCover = SETTINGS.sleepClockCover ? 0 : 1;
      SETTINGS.saveToFile();
      break;
    case Row::Picture:
      openPicturePicker();
      return;
    default: {  // a segmented row, by button: the next choice
      const StrId* labels = nullptr;
      const uint8_t* values = nullptr;
      uint8_t CrossPointSettings::* field = nullptr;
      int count = 0;
      if (!segments(entry.row, labels, count, field, values)) return;
      int current = 0;
      for (int i = 0; i < count; ++i) {
        if (SETTINGS.*field == values[i]) current = i;
      }
      onRowPart((current + 1) % count);
      return;
    }
  }
  requestUpdate();
}

// Your own picture: a picture anywhere on the card. One in the sleep folder stands for the whole
// folder, which shows a random picture each time.
void SleepScreenActivity::openPicturePicker() {
  const bool chosen = SETTINGS.sleepPicture[0] != '\0' && Storage.exists(SETTINGS.sleepPicture);
  auto picker = makeUniqueNoThrow<FileBrowserActivity>(renderer, mappedInput, chosen ? SETTINGS.sleepPicture : "/",
                                                       FileBrowserActivity::Mode::PickPicture);
  if (!picker) {
    LOG_ERR("SET", "OOM: picture picker");
    return;
  }
  startActivityForResult(std::move(picker), [this](const ActivityResult& result) {
    const auto* picked = result.isCancelled ? nullptr : std::get_if<FilePathResult>(&result.data);
    if (picked) {
      const std::string folder = FsHelpers::extractFolderPath(picked->path);
      // FAT names are case-insensitive.
      const bool random = strcasecmp(folder.c_str(), "/sleep") == 0 || strcasecmp(folder.c_str(), "/.sleep") == 0;
      const char* path = random ? CrossPointSettings::SLEEP_PICTURE_FOLDER : picked->path.c_str();
      if (strlen(path) < sizeof(SETTINGS.sleepPicture)) {
        snprintf(SETTINGS.sleepPicture, sizeof(SETTINGS.sleepPicture), "%s", path);
        SETTINGS.sleepScreen = CrossPointSettings::CUSTOM;
        SETTINGS.saveToFile();
      } else {
        LOG_ERR("SET", "picture path too long: %u", static_cast<unsigned>(strlen(path)));
      }
    }
    rebuildRows();
    requestUpdate();
  });
}

void SleepScreenActivity::buildScreen(UiScreen& screen) {
  fui::ListProps props;
  const bool themed = prepareThemedRows(props);
  setThemedListMargins(renderer, screen);
  for (int i = 0; i < count_; ++i) {
    const Entry& entry = entries_[i];
    fui::ListItem item;
    item.actionValue = static_cast<int16_t>(i);
    switch (entry.row) {
      case Row::Mode:
        item.label = I18N.get(modeLabel(entry.mode));
        // The clock wakes the device every minute.
        if (entry.mode == CrossPointSettings::CLOCK) item.subtitle = tr(STR_SLEEP_CLOCK_BATTERY);
        break;
      case Row::ClockCover:
        item.label = tr(STR_CLOCK_COVER);
        GUI.setCheckboxRow(item, SETTINGS.sleepClockCover != 0);
        break;
      case Row::Picture:
        item.label = tr(STR_CHOOSE_PICTURE);
        item.value = pictureName_.c_str();
        break;
      default:
        item.label = "";
        break;
    }
    items_[i] = item;
  }
  props.items = items_.data();
  props.count = static_cast<uint16_t>(count_);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  syncListViewport(screen, props);
  drawRows(screen, props, themed);
}
