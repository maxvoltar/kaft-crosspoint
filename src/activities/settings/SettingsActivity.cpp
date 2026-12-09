#include "SettingsActivity.h"

#include <BlePageTurner.h>
#include <BoardConfig.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalDisplay.h>
#include <LibraryBuilder.h>
#include <Logging.h>
#include <Memory.h>
#include <WiFi.h>

#include <KOReaderCredentialStore.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "AboutActivity.h"
#include "BleSettingsActivity.h"
#include "ButtonChoiceActivity.h"
#include "ButtonMappingActivity.h"
#include "ClearCacheActivity.h"
#include "ClockSettingsActivity.h"
#include "CrossPointSettings.h"
#include "KOReaderSettingsActivity.h"
#include "KeyboardLayoutsActivity.h"
#include "LanguageSelectActivity.h"
#include "MappedInputManager.h"
#include "OpdsServerListActivity.h"
#include "OpdsServerStore.h"
#include "OtaUpdateActivity.h"
#include "SdCardFontSystem.h"
#include "SdFirmwareUpdateActivity.h"
#include "SettingsList.h"
#include "SilentRestart.h"
#include "activities/network/WifiSelectionActivity.h"
#include "activities/util/IntervalSelectionActivity.h"
#include "activities/util/KeyboardLayoutSet.h"
#include "components/MaskIcon.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#include "util/AutoWarmth.h"
#include "util/PluginEvents.h"

namespace {
// Shown for "no UI font chosen" while the bundled Allo font is in use.
constexpr const char* kBundledUiFontLabel = "Allo";
constexpr int FOOTER_BAND = 72;  // design px: the Check for updates button with 16 px around it
constexpr int FOOTER_PAD = 16;
}  // namespace

namespace fui = freeink::ui;

namespace {
// Shared-list filtering for this board; false drops the row from the device UI
// (it stays in the shared list for the web settings API).
SettingsSection sectionFor(const SettingInfo& setting);

bool showOnDevice(const SettingInfo& setting) {
  if (sectionFor(setting) == SettingsSection::End || home_button::isSetting(setting.valuePtr)) return false;
  if (setting.valuePtr == &CrossPointSettings::fadingFix && !CrossPointSettings::fadingFixSupported()) return false;
  // The reader menu owns the text settings, orientation and tap targets; the
  // control panel owns invert colors. They stay in the shared list so they
  // keep loading, saving and showing on the web settings page.
  if (setting.category == StrId::STR_CAT_READER && setting.inTextSettings) return false;
  if (setting.deviceHidden) return false;
  // Haptic intensity only matters while haptic feedback is on (the value is kept).
  if (setting.valuePtr == &CrossPointSettings::hapticIntensity &&
      SETTINGS.vibration == CrossPointSettings::VIBRATION_OFF) {
    return false;
  }
  if (setting.valuePtr == &CrossPointSettings::pwrBtnFootnoteBack &&
      SETTINGS.shortPwrBtn != CrossPointSettings::SHORT_PWRBTN::FOOTNOTES &&
      !(CrossPointSettings::hasPowerDoubleClick() && SETTINGS.doublePwrBtn == CrossPointSettings::FOOTNOTES)) {
    return false;
  }
  return true;
}

// End = not a row here: other categories (KOReader Sync, Status Bar, ...)
// only group the web UI; their rows live on their own sub-screens.
SettingsSection sectionFor(const SettingInfo& setting) {
  if (setting.valuePtr == &CrossPointSettings::libraryView ||
      setting.valuePtr == &CrossPointSettings::libraryUseMetadata ||
      setting.valuePtr == &CrossPointSettings::libraryRecentOpenedOnly ||
      setting.valuePtr == &CrossPointSettings::removeReadBooksFromRecents ||
      setting.valuePtr == &CrossPointSettings::moveFinishedToReadFolder) {
    return SettingsSection::Library;
  }
  if (setting.valuePtr == &CrossPointSettings::sleepTimeoutMinutes) return SettingsSection::Display;
  if (setting.category == StrId::STR_CAT_DISPLAY) return SettingsSection::Display;
  if (setting.category == StrId::STR_CAT_CONTROLS) return SettingsSection::Controls;
  if (setting.category == StrId::STR_CAT_SYSTEM) return SettingsSection::General;
  return SettingsSection::End;
}

// Controls rows that Button mapping owns (its own screens), and the haptic pair.
bool isButtonMappingSetting(const SettingInfo& setting) {
  const auto field = setting.valuePtr;
  const bool power =
      setting.key && (std::strcmp(setting.key, "shortPwrBtn") == 0 || std::strcmp(setting.key, "doublePwrBtn") == 0);
  return power || field == &CrossPointSettings::pwrBtnFootnoteBack ||
         field == &CrossPointSettings::longPressButtonBehavior || field == &CrossPointSettings::sideButtonLayout ||
         field == &CrossPointSettings::sideButtonFollowOrientation || shortcut_button::isSetting(field);
}

bool isHapticSetting(const SettingInfo& setting) {
  return setting.valuePtr == &CrossPointSettings::vibration || setting.valuePtr == &CrossPointSettings::hapticIntensity;
}

bool isAutoWarmthHour(const SettingInfo& s) {
  return s.valuePtr == &CrossPointSettings::autoWarmthStartHour || s.valuePtr == &CrossPointSettings::autoWarmthPeakHour ||
         s.valuePtr == &CrossPointSettings::autoWarmthResetHour;
}

bool isAutoWarmthLevel(const SettingInfo& s) {
  return s.valuePtr == &CrossPointSettings::autoWarmthDayLevel || s.valuePtr == &CrossPointSettings::autoWarmthPeakLevel;
}

bool isCoverSleepScreen() {
  return SETTINGS.sleepScreen == CrossPointSettings::COVER || SETTINGS.sleepScreen == CrossPointSettings::COVER_CUSTOM ||
         SETTINGS.sleepScreen == CrossPointSettings::COVER_TRANSPARENT;
}

// "Low" after another value reads "low": a leading capital followed by a
// lower-case letter is lowered, so "KOReader" stays as it is.
void appendLower(std::string& out, const char* text) {
  std::string part = text;
  if (part.size() > 1 && part[0] >= 'A' && part[0] <= 'Z' && part[1] >= 'a' && part[1] <= 'z') part[0] += 'a' - 'A';
  out += ", ";
  out += part;
}

const char* enumLabel(const SettingInfo& setting, const uint8_t value) {
  const auto labels = setting.enumLabels();
  return value < labels.size() ? I18N.get(labels[value]) : "";
}

// On/Off enums draw as a toggle.
bool isToggle(const SettingInfo& setting) {
  if (setting.type == SettingType::TOGGLE) return true;
  const auto labels = setting.enumLabels();
  return setting.type == SettingType::ENUM && setting.enumStringValues.empty() && labels.size() == 2 &&
         labels[0] == StrId::STR_STATE_OFF && labels[1] == StrId::STR_STATE_ON;
}

// Quick resume follows the sleep screen choice (syncQuickResumeTimeoutForSleepScreen). Shared by
// Display and its Sleep screen page, which are separate instances; set when Display opens.
bool preserveQuickResumeTimeoutOn = false;
bool quickResumeTimeoutAutoEnabled = false;

// Check for updates: the button under the System list where the designed rows are drawn on a touch
// screen, a list row everywhere else.
bool updatesAsButton(const MappedInputManager& input) {
  return !BoardConfig::isPicco() && input.hasTouch() && GUI.hasRowList();
}

// Device-only action rows added per section, beyond the shared list.
constexpr size_t EXTRA_ROWS_PER_SECTION = 8;
}  // namespace

void SettingsActivity::rebuildSettings() {
  // Pick up any fonts uploaded/deleted over the web server since the last
  // reader activity ran — otherwise the font-family picker shows stale list.
  sdFontSystem.refreshIfDirty();

  // The dictionary choice lives in the reader menu, so no folder scan is needed here.
  std::vector<DictionaryEntry> dictionaries;
  auto all = getSettingsList(&sdFontSystem.registry(), &dictionaries);
  std::vector<bool> used(all.size(), false);

  const auto inSection = [this](const SettingInfo& setting) {
    return sectionFor(setting) == section && showOnDevice(setting);
  };
  settings.clear();
  settings.reserve(EXTRA_ROWS_PER_SECTION + 8);

  const auto addAction = [this](const StrId name, const SettingAction action) {
    settings.push_back(SettingInfo::Action(name, action));
  };
  // Moves the shared-list row for `field` here (when this board shows it), optionally renamed.
  const auto take = [&](uint8_t CrossPointSettings::* field, const StrId rename = StrId::STR_NONE_OPT) {
    for (size_t i = 0; i < all.size(); ++i) {
      if (used[i] || all[i].valuePtr != field) continue;
      used[i] = true;
      if (!inSection(all[i])) return;
      if (rename != StrId::STR_NONE_OPT) all[i].nameId = rename;
      settings.push_back(std::move(all[i]));
      return;
    }
  };
  // Same for a row with no Settings section (its screen is reached through an action row).
  const auto takeAny = [&](uint8_t CrossPointSettings::* field) {
    for (size_t i = 0; i < all.size(); ++i) {
      if (used[i] || all[i].valuePtr != field) continue;
      used[i] = true;
      settings.push_back(std::move(all[i]));
      return;
    }
  };
  // Marks rows another screen owns, so the leftovers below skip them.
  const auto skip = [&](const auto& owned) {
    for (size_t i = 0; i < all.size(); ++i) {
      if (!used[i] && owned(all[i])) used[i] = true;
    }
  };
  // Any other shared-list row of this section, after the designed ones. Kaft shows only the
  // designed rows: a new shared setting needs a design first (it is logged here).
  const auto takeRest = [&]() {
    for (size_t i = 0; i < all.size(); ++i) {
      if (used[i] || !inSection(all[i])) continue;
      used[i] = true;
      if (GUI.hasRowList()) {
        LOG_DBG("SET", "no designed row for setting %s", all[i].key ? all[i].key : "?");
        continue;
      }
      settings.push_back(std::move(all[i]));
    }
  };

  switch (section) {
    case SettingsSection::General:
      // Language leads so a user stuck in an unfamiliar language finds it first.
      addAction(StrId::STR_LANGUAGE, SettingAction::Language);
      addAction(StrId::STR_KEYBOARD_LAYOUTS, SettingAction::KeyboardLayouts);
      take(&CrossPointSettings::showHiddenFiles);
      take(&CrossPointSettings::showFileExtensions);
      // Clock configuration only exists where the RTC probe found hardware.
      if (halClock.isAvailable()) addAction(StrId::STR_CLOCK, SettingAction::ClockSettings);
      // The Picco's stock layout has one app slot (partitions_picco.csv), so it cannot update itself.
      if (!BoardConfig::isPicco()) addAction(StrId::STR_SD_FIRMWARE_UPDATE, SettingAction::SdFirmwareUpdate);
      addAction(StrId::STR_ABOUT, SettingAction::About);
      addAction(StrId::STR_CLEAR_READING_CACHE, SettingAction::ClearCache);
      if (!BoardConfig::isPicco() && !updatesAsButton(mappedInput)) {
        addAction(StrId::STR_CHECK_UPDATES, SettingAction::CheckForUpdates);
      }
      takeRest();
      break;

    case SettingsSection::Display:
      switch (group) {
        case SettingsGroup::UiFont:
          addAction(StrId::STR_FONT, SettingAction::UiFont);
          addAction(StrId::STR_UI_SIZE, SettingAction::UiFontScale);
          take(&CrossPointSettings::uiTextWeight, StrId::STR_READER_TEXT_WEIGHT);
          break;
        case SettingsGroup::AutoWarmth:
          takeAny(&CrossPointSettings::autoWarmthEnabled);
          takeAny(&CrossPointSettings::autoWarmthDayLevel);
          takeAny(&CrossPointSettings::autoWarmthStartHour);
          takeAny(&CrossPointSettings::autoWarmthPeakHour);
          takeAny(&CrossPointSettings::autoWarmthPeakLevel);
          takeAny(&CrossPointSettings::autoWarmthResetHour);
          break;
        case SettingsGroup::SleepScreen:
          take(&CrossPointSettings::sleepScreen, StrId::STR_SHOW);
          // Fit and filter only change a cover sleep screen.
          if (isCoverSleepScreen()) {
            take(&CrossPointSettings::sleepScreenCoverMode, StrId::STR_SLEEP_COVER_FIT);
            take(&CrossPointSettings::sleepScreenCoverFilter, StrId::STR_SLEEP_COVER_FILTER_SHORT);
          }
          break;
        default: {
          if (autowarmth::available()) addAction(StrId::STR_AUTO_WARMTH, SettingAction::OpenAutoWarmth);
          addAction(StrId::STR_UI_FONT, SettingAction::OpenUiFont);
          take(&CrossPointSettings::hideBatteryPercentage, StrId::STR_SHOW_BATTERY);
          // Shown as "Show battery %": the stored order (hide never / in reader / always) reads
          // as Always / Hidden in reader / Never.
          if (!settings.empty() && settings.back().valuePtr == &CrossPointSettings::hideBatteryPercentage) {
            settings.back().staticEnumValues = {};
            settings.back().enumValues = {StrId::STR_ALWAYS, StrId::STR_HIDDEN_IN_READER, StrId::STR_NEVER};
          }
          // sleepScreen is a StaticEnum: the span points at a static table and outlives `all`.
          for (const auto& s : all) {
            if (s.valuePtr == &CrossPointSettings::sleepScreen) sleepScreenLabels_ = s.enumLabels();
          }
          addAction(StrId::STR_SLEEP_SCREEN, SettingAction::OpenSleepScreen);
          take(&CrossPointSettings::sleepTimeoutMinutes);
          take(&CrossPointSettings::frontlightRestoreOnWake);
          take(&CrossPointSettings::quickResumeSleepScreen);
          take(&CrossPointSettings::refreshFrequency);
          skip([](const SettingInfo& s) {
            return s.valuePtr == &CrossPointSettings::uiTextWeight || s.valuePtr == &CrossPointSettings::sleepScreen ||
                   s.valuePtr == &CrossPointSettings::sleepScreenCoverMode ||
                   s.valuePtr == &CrossPointSettings::sleepScreenCoverFilter;
          });
          takeRest();
          break;
        }
      }
      break;

    case SettingsSection::Controls:
      if (group == SettingsGroup::Haptic) {
        take(&CrossPointSettings::vibration, StrId::STR_HAPTIC_WHEN);
        take(&CrossPointSettings::hapticIntensity, StrId::STR_HAPTIC_STRENGTH);
        break;
      }
      if (std::any_of(all.begin(), all.end(),
                      [&](const SettingInfo& s) { return inSection(s) && isButtonMappingSetting(s); })) {
        addAction(StrId::STR_BUTTON_MAPPING, SettingAction::ControlsSide);
      }
      if (std::any_of(all.begin(), all.end(), [&](const SettingInfo& s) { return inSection(s) && isHapticSetting(s); })) {
        addAction(StrId::STR_VIBRATION, SettingAction::ControlsHaptic);
      }
      skip([](const SettingInfo& s) { return isButtonMappingSetting(s) || isHapticSetting(s); });
      takeRest();
      break;

    case SettingsSection::Library:
      take(&CrossPointSettings::libraryUseMetadata);
      addAction(StrId::STR_LIBRARY_REBUILD, SettingAction::RefreshLibrary);
      // No rows on Kaft (still saved and on the web page): the Library shelves ignore the two recent-list
      // options, and moving finished books to /read is hidden until the owner decides on it.
      skip([](const SettingInfo& s) {
        return s.valuePtr == &CrossPointSettings::libraryRecentOpenedOnly ||
               s.valuePtr == &CrossPointSettings::removeReadBooksFromRecents ||
               s.valuePtr == &CrossPointSettings::moveFinishedToReadFolder;
      });
      takeRest();
      break;

    case SettingsSection::Network:
      addAction(StrId::STR_WIFI_NETWORKS, SettingAction::Network);
      if (bleturner::status().compiledIn) addAction(StrId::STR_BT_PAGE_TURNER, SettingAction::Bluetooth);
      addAction(StrId::STR_KOREADER_SYNC, SettingAction::KOReaderSync);
      addAction(StrId::STR_OPDS_SERVERS, SettingAction::OPDSBrowser);
      addAction(StrId::STR_PLUGINS, SettingAction::Plugins);
      break;

    case SettingsSection::End:
      break;
  }
  rebuildRowItems();
}

SettingsActivity::SettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                   const SettingsSection section, const SettingsGroup group)
    : UiListActivity("Settings", renderer, mappedInput), section(section), group(group) {}

void SettingsActivity::onEnter() {
  UiListActivity::onEnter();
  app.on(ACTION_PAGE, [](const fui::ActionEvent& event, void* user) {
    auto* self = static_cast<SettingsActivity*>(user);
    self->app.clearTapFlash();
    const int next = self->page_ + event.value;
    if (next < 0 || next >= self->pageCount()) return;
    self->page_ = next;
    self->activeNav().reset();
    self->requestUpdate();
  }, this);
  app.on(ACTION_FOOTER, [](const fui::ActionEvent&, void* user) {
    auto* self = static_cast<SettingsActivity*>(user);
    self->app.clearTapFlash();
    self->startActivityForResult(std::make_unique<OtaUpdateActivity>(self->renderer, self->mappedInput),
                                 [](const ActivityResult&) { SETTINGS.saveToFile(); });
  }, this);

  if (group == SettingsGroup::Root) {
    preserveQuickResumeTimeoutOn =
        SETTINGS.quickResumeSleepScreen == CrossPointSettings::QUICK_RESUME_SLEEP_SCREEN::QUICK_RESUME_AFTER_TIMEOUT;
    quickResumeTimeoutAutoEnabled = false;
    syncQuickResumeTimeoutForSleepScreen(/*sleepScreenChanged=*/true, /*quickResumeTimeoutChanged=*/false);
  }

  rebuildSettings();
}

// Rebuilds rowValues_/rowItems_ (label + actionValue) for settings.
// Structural — call only when the setting list changes, never from
// buildScreen(), which only refreshes rowValues_ content and rowItems_[].value
// pointers in place.
void SettingsActivity::rebuildRowItems() {
  rowValues_.assign(settings.size(), std::string());
  rowItems_.clear();
  rowItems_.reserve(settings.size());
  for (size_t i = 0; i < settings.size(); i++) {
    fui::ListItem item;
    item.label = I18N.get(settings[i].nameId);
    // Row index on its page; buildScreen() renumbers.
    item.actionValue = static_cast<int16_t>(i);
    if (settings[i].valuePtr == &CrossPointSettings::quickResumeSleepScreen) item.subtitle = tr(STR_QUICK_RESUME_DESC);
    rowItems_.push_back(item);
  }
  pageStarts_.clear();
}

int SettingsActivity::listCount() const {
  if (pageStarts_.size() < 2) return static_cast<int>(rowItems_.size());
  return pageStarts_[page_ + 1] - pageStarts_[page_];
}

const char* SettingsActivity::headerTitle() const {
  switch (group) {
    case SettingsGroup::Haptic:
      return tr(STR_VIBRATION);
    case SettingsGroup::UiFont:
      return tr(STR_UI_FONT);
    case SettingsGroup::SleepScreen:
      return tr(STR_SLEEP_SCREEN);
    case SettingsGroup::AutoWarmth:
      return tr(STR_AUTO_WARMTH);
    case SettingsGroup::Root:
      break;
  }
  return I18N.get(SETTINGS_SECTION_TITLES[static_cast<size_t>(section)]);
}

bool SettingsActivity::hasFooterButton() const {
  return section == SettingsSection::General && group == SettingsGroup::Root && updatesAsButton(mappedInput);
}

void SettingsActivity::activateIndex(const int index) {
  if (optionPopup.isActive()) return;
  // Most rows repaint a different surface (sub-activity, new value); a
  // lingering tap flash would gray an unrelated element.
  app.clearTapFlash();
  nav.selected = index;
  activateSetting(pageFirst() + index);
  requestUpdate();
}

bool SettingsActivity::handleCustomInput() {
  return optionPopup.handleInput(mappedInput, [this] { requestUpdate(); });
}

// A full-screen radio list; `apply` runs when a choice is made, then the rows rebuild.
void SettingsActivity::openChoice(const StrId title, std::vector<StrId> labels, const int current,
                                  std::function<void(int)> apply) {
  auto activity = makeUniqueNoThrow<ButtonChoiceActivity>(renderer, mappedInput, title, std::move(labels), current,
                                                          std::move(apply));
  if (!activity) {
    LOG_ERR("SET", "OOM: choice list");
    return;
  }
  startActivityForResult(std::move(activity), [this](const ActivityResult&) {
    SETTINGS.saveToFile();
    rebuildSettings();
    requestUpdate();
  });
}

void SettingsActivity::openGroup(const SettingsGroup target) {
  // The activity stack owns the child until Back returns to this menu.
  auto activity = makeUniqueNoThrow<SettingsActivity>(renderer, mappedInput, section, target);
  if (!activity) {
    LOG_ERR("SET", "OOM: settings group (%u bytes)", static_cast<unsigned>(sizeof(SettingsActivity)));
    return;
  }
  startActivityForResult(std::move(activity), [this](const ActivityResult&) {
    rebuildSettings();
    requestUpdate();
  });
}

void SettingsActivity::activateSetting(const int selectedSetting) {
  mappedInput.resetHomeButtonInput();
  if (selectedSetting < 0 || selectedSetting >= static_cast<int>(settings.size())) {
    return;
  }

  const auto& setting = settings[selectedSetting];
  const bool sleepScreenChanged = setting.valuePtr == &CrossPointSettings::sleepScreen;
  const bool quickResumeTimeoutChanged = setting.valuePtr == &CrossPointSettings::quickResumeSleepScreen;

  if (setting.nameId == StrId::STR_TIME_TO_SLEEP) {
    openSleepTimeoutPicker();
    return;
  }

  if (isAutoWarmthHour(setting) || isAutoWarmthLevel(setting)) {
    openValueChoice(setting);
    return;
  }

  if (setting.type == SettingType::TOGGLE && setting.valuePtr != nullptr) {
    SETTINGS.*(setting.valuePtr) = !(SETTINGS.*(setting.valuePtr));
    if (setting.valuePtr == &CrossPointSettings::autoWarmthEnabled) autowarmth::onSettingsChanged();
  } else if (setting.type == SettingType::ENUM && setting.valuePtr != nullptr) {
    const uint8_t currentValue = SETTINGS.*(setting.valuePtr);
    const auto enumLabels = setting.enumLabels();
    if (!isToggle(setting)) {
      const auto valuePtr = setting.valuePtr;
      openChoice(setting.nameId, std::vector<StrId>(enumLabels.begin(), enumLabels.end()), currentValue,
                 [this, valuePtr, sleepScreenChanged, quickResumeTimeoutChanged](const int idx) {
                   SETTINGS.*valuePtr = static_cast<uint8_t>(idx);
                   syncQuickResumeTimeoutForSleepScreen(sleepScreenChanged, quickResumeTimeoutChanged);
                 });
      return;
    }
    SETTINGS.*(setting.valuePtr) = (currentValue + 1) % static_cast<uint8_t>(enumLabels.size());
  } else if (setting.type == SettingType::ENUM && setting.valueGetter && setting.valueSetter) {
    const uint8_t cur = setting.valueGetter();
    if (!isToggle(setting)) {
      const auto valueSetter = setting.valueSetter;
      std::vector<StrId> labels(setting.enumLabels().begin(), setting.enumLabels().end());
      openChoice(setting.nameId, std::move(labels), cur, [valueSetter](const int idx) { valueSetter(idx); });
      return;
    }
    setting.valueSetter(cur ? 0 : 1);
  } else if (setting.type == SettingType::VALUE && setting.valuePtr != nullptr) {
    const int8_t currentValue = SETTINGS.*(setting.valuePtr);
    if (currentValue + setting.valueRange.step > setting.valueRange.max) {
      SETTINGS.*(setting.valuePtr) = setting.valueRange.min;
    } else {
      SETTINGS.*(setting.valuePtr) = currentValue + setting.valueRange.step;
    }
  } else if (setting.type == SettingType::ACTION) {
    auto resultHandler = [this](const ActivityResult&) {
      SETTINGS.saveToFile();
      rebuildSettings();
      requestUpdate();
    };

    switch (setting.action) {
      case SettingAction::ControlsSide: {
        // Button mapping: the device drawing and one row per button.
        auto activity = makeUniqueNoThrow<ButtonMappingActivity>(renderer, mappedInput);
        if (!activity) {
          LOG_ERR("SET", "OOM: Button mapping");
          return;
        }
        startActivityForResult(std::move(activity), [this](const ActivityResult&) { requestUpdate(); });
        return;
      }
      case SettingAction::ControlsHaptic:
        openGroup(SettingsGroup::Haptic);
        return;
      case SettingAction::OpenUiFont:
        openGroup(SettingsGroup::UiFont);
        return;
      case SettingAction::OpenSleepScreen:
        openGroup(SettingsGroup::SleepScreen);
        return;
      case SettingAction::OpenAutoWarmth:
        openGroup(SettingsGroup::AutoWarmth);
        return;
      case SettingAction::ClockSettings:
        if (auto activity = makeUniqueNoThrow<ClockSettingsActivity>(renderer, mappedInput)) {
          startActivityForResult(std::move(activity), resultHandler);
        } else {
          LOG_ERR("SETTINGS", "OOM: ClockSettingsActivity");
        }
        break;
      case SettingAction::KOReaderSync:
        startActivityForResult(std::make_unique<KOReaderSettingsActivity>(renderer, mappedInput), resultHandler);
        break;
      case SettingAction::OPDSBrowser:
        startActivityForResult(std::make_unique<OpdsServerListActivity>(renderer, mappedInput), resultHandler);
        break;
      case SettingAction::Network: {
        auto activity = makeUniqueNoThrow<WifiSelectionActivity>(renderer, mappedInput, false);
        if (!activity) {
          LOG_ERR("SETTINGS", "OOM: WifiSelectionActivity");
          return;
        }
        startActivityForResult(std::move(activity), [](const ActivityResult&) {
          SETTINGS.saveToFile();
          // Every other WiFi consumer hands the radio to a session it owns;
          // these rows only save credentials, so nothing here would ever
          // release the driver's heap. The scan alone brings it up, so tear
          // down whether or not the user joined a network.
          if (WiFi.getMode() == WIFI_MODE_NULL) return;
          WiFi.disconnect(false);
          delay(30);
          // Unlike the onExit() teardowns, this runs from the loop task with
          // no lock held; the restart popup paints straight to the panel.
          RenderLock lock;
          silentRestartToSettings();
        });
        break;
      }
      case SettingAction::Bluetooth: {
        auto activity = makeUniqueNoThrow<BleSettingsActivity>(renderer, mappedInput);
        if (!activity) {
          LOG_ERR("SETTINGS", "OOM: BleSettingsActivity");
          return;
        }
        startActivityForResult(std::move(activity), resultHandler);
        break;
      }
      case SettingAction::ClearCache:
        startActivityForResult(std::make_unique<ClearCacheActivity>(renderer, mappedInput), resultHandler);
        break;
      case SettingAction::RefreshLibrary: {
        // Blocking, like the Library screen's own rebuild: the walk needs the
        // card to itself, so the render task stays locked out.
        RenderLock lock;
        GUI.drawPopup(renderer, tr(STR_LIBRARY_REBUILDING));
        library::BuildStats stats;
        const bool ok = library::buildLibraryIndex("/", stats, SETTINGS.libraryUseMetadata != 0);
        if (!ok) LOG_ERR("SET", "library index build failed");
        GUI.drawPopup(renderer, ok ? tr(STR_LIBRARY_REBUILD_DONE) : tr(STR_LIBRARY_REBUILD_FAILED));
        delay(1000);
        requestUpdate();
        break;
      }
      case SettingAction::CheckForUpdates:
        startActivityForResult(std::make_unique<OtaUpdateActivity>(renderer, mappedInput), resultHandler);
        break;
      case SettingAction::SdFirmwareUpdate:
        startActivityForResult(std::make_unique<SdFirmwareUpdateActivity>(renderer, mappedInput), resultHandler);
        break;
      case SettingAction::Language:
        // Row labels are translated once in rebuildRowItems() and don't
        // re-run on Pop (see ActivityManager::loop()), so a language switch
        // needs the rebuild in resultHandler.
        startActivityForResult(std::make_unique<LanguageSelectActivity>(renderer, mappedInput), resultHandler);
        break;
      case SettingAction::UiFont: {
        const auto& families = sdFontSystem.registry().getFamilies();
        fontChoices_.clear();
        fontChoices_.reserve(families.size() + 1);
        fontChoices_.emplace_back(sdFontSystem.usingBundledUiFont() ? kBundledUiFontLabel : tr(STR_DEFAULT_VALUE));
        int current = 0;
        for (const auto& fam : families) {
          if (!SdCardFontSystem::supportsUiFont(fam)) continue;
          if (fam.name == sdFontSystem.activeUiFontName()) current = static_cast<int>(fontChoices_.size());
          fontChoices_.push_back(fam.name);
        }
        pendingChoice_ = -1;
        auto activity = makeUniqueNoThrow<ButtonChoiceActivity>(renderer, mappedInput, StrId::STR_UI_FONT,
                                                                fontChoices_, current,
                                                                [this](const int idx) { pendingChoice_ = idx; });
        if (!activity) return;
        // The font is applied here, after the list has closed, so this screen redraws in it.
        startActivityForResult(std::move(activity), [this](const ActivityResult&) {
          if (pendingChoice_ >= 0) applyUiFont(pendingChoice_);
          pendingChoice_ = -1;
          fontChoices_.clear();
          fontChoices_.shrink_to_fit();
          requestUpdate();
        });
        return;
      }
      case SettingAction::UiFontScale: {
        std::vector<std::string> options;
        for (int pct = 75; pct <= 125; pct += 5) options.push_back(std::to_string(pct) + "%");
        pendingChoice_ = -1;
        auto activity = makeUniqueNoThrow<ButtonChoiceActivity>(renderer, mappedInput, StrId::STR_UI_FONT_SIZE,
                                                                std::move(options), (SETTINGS.uiFontScale - 75) / 5,
                                                                [this](const int idx) { pendingChoice_ = idx; });
        if (!activity) return;
        startActivityForResult(std::move(activity), [this](const ActivityResult&) {
          if (pendingChoice_ >= 0) applyUiFontScale(pendingChoice_);
          pendingChoice_ = -1;
          requestUpdate();
        });
        return;
      }
      case SettingAction::Plugins:
        openChoice(StrId::STR_PLUGINS, {StrId::STR_ENABLED, StrId::STR_DISABLED}, SETTINGS.pluginsEnabled ? 0 : 1,
                   [](const int idx) {
                     SETTINGS.pluginsEnabled = idx == 0 ? 1 : 0;
                     // Turning plugins on brings back a dismissed Plugin Hub install row.
                     if (SETTINGS.pluginsEnabled) SETTINGS.pluginHubPromptHidden = 0;
                     // Applies to event delivery now, not after a reboot.
                     pluginevents::refreshSubscriptions();
                   });
        return;
      case SettingAction::KeyboardLayouts:
        if (auto activity = makeUniqueNoThrow<KeyboardLayoutsActivity>(renderer, mappedInput)) {
          startActivityForResult(std::move(activity), resultHandler);
        } else {
          LOG_ERR("SETTINGS", "OOM: KeyboardLayoutsActivity");
        }
        break;
      case SettingAction::About:
        if (auto activity = makeUniqueNoThrow<AboutActivity>(renderer, mappedInput)) {
          startActivityForResult(std::move(activity), nullptr);
        } else {
          LOG_ERR("SETTINGS", "OOM: AboutActivity");
        }
        break;
      case SettingAction::None:
        break;
    }
    return;  // Results are handled in the result handler.
  } else {
    return;
  }

  syncQuickResumeTimeoutForSleepScreen(sleepScreenChanged, quickResumeTimeoutChanged);
  SETTINGS.saveToFile();
  // Rows can appear or disappear with a change (e.g. the footnote-back toggle).
  const int keep = nav.selected;
  const int keepPage = page_;
  rebuildSettings();
  page_ = keepPage;
  nav.selected = keep;
}

// Auto warmth hours and levels: a radio list of every hour, or of levels in 10% steps.
void SettingsActivity::openValueChoice(const SettingInfo& setting) {
  const auto field = setting.valuePtr;
  const bool hour = isAutoWarmthHour(setting);
  std::vector<std::string> options;
  char buf[16];
  for (int v = setting.valueRange.min; v <= setting.valueRange.max; v += setting.valueRange.step) {
    if (hour) {
      autowarmth::formatHour(static_cast<uint8_t>(v), buf, sizeof(buf));
    } else {
      snprintf(buf, sizeof(buf), "%d%%", v);
    }
    options.emplace_back(buf);
  }
  const int step = setting.valueRange.step > 0 ? setting.valueRange.step : 1;
  const int min = setting.valueRange.min;
  pendingChoice_ = -1;
  auto activity = makeUniqueNoThrow<ButtonChoiceActivity>(renderer, mappedInput, setting.nameId, std::move(options),
                                                          (SETTINGS.*field - min + step / 2) / step,
                                                          [this](const int idx) { pendingChoice_ = idx; });
  if (!activity) return;
  startActivityForResult(std::move(activity), [this, field, min, step](const ActivityResult&) {
    if (pendingChoice_ >= 0) {
      SETTINGS.*field = static_cast<uint8_t>(min + pendingChoice_ * step);
      SETTINGS.saveToFile();
      autowarmth::onSettingsChanged();
    }
    pendingChoice_ = -1;
    rebuildSettings();
    requestUpdate();
  });
}

void SettingsActivity::applyUiFont(const int choice) {
  if (choice < 0 || choice >= static_cast<int>(fontChoices_.size())) return;
  const char* name = choice == 0 ? "" : fontChoices_[choice].c_str();
  bool applied;
  {
    RenderLock lock;
    if (strcmp(name, sdFontSystem.activeUiFontName()) == 0 && strcmp(name, SETTINGS.uiFontFamilyName) == 0) return;
    char previous[sizeof(SETTINGS.uiFontFamilyName)];
    snprintf(previous, sizeof(previous), "%s", sdFontSystem.activeUiFontName());
    applied = sdFontSystem.applyUiFont(renderer, name);
    if (!applied && previous[0] != '\0') sdFontSystem.applyUiFont(renderer, previous);
    resetUi();
    if (!applied) {
      const char* const errorOptions[] = {tr(STR_OK_BUTTON)};
      optionPopup.showMessage("", tr(STR_UI_FONT_LOAD_FAILED), errorOptions, 1, 0, nullptr);
      redrawFontPopupBackground = true;
    }
  }
  if (!applied) return;
  if (strcmp(name, SETTINGS.uiFontFamilyName) != 0) {
    snprintf(SETTINGS.uiFontFamilyName, sizeof(SETTINGS.uiFontFamilyName), "%s", name);
    SETTINGS.saveToFile();
  }
  rebuildSettings();
}

void SettingsActivity::applyUiFontScale(const int choice) {
  const auto pct = static_cast<uint8_t>(75 + choice * 5);
  const uint8_t previous = SETTINGS.uiFontScale;
  if (pct == previous || pct > 125) return;
  SETTINGS.uiFontScale = pct;
  {
    RenderLock lock;
    char active[sizeof(SETTINGS.uiFontFamilyName)];
    snprintf(active, sizeof(active), "%s", sdFontSystem.activeUiFontName());
    if (!sdFontSystem.applyUiFont(renderer, active)) {
      SETTINGS.uiFontScale = previous;
      sdFontSystem.applyUiFont(renderer, active);
      resetUi();
      const char* const errorOptions[] = {tr(STR_OK_BUTTON)};
      optionPopup.showMessage("", tr(STR_UI_FONT_LOAD_FAILED), errorOptions, 1, 0, nullptr);
      redrawFontPopupBackground = true;
      return;
    }
    resetUi();
  }
  SETTINGS.saveToFile();
  rebuildSettings();
}

void SettingsActivity::syncQuickResumeTimeoutForSleepScreen(bool sleepScreenChanged, bool quickResumeTimeoutChanged) {
  if (quickResumeTimeoutChanged) {
    preserveQuickResumeTimeoutOn =
        SETTINGS.quickResumeSleepScreen == CrossPointSettings::QUICK_RESUME_SLEEP_SCREEN::QUICK_RESUME_AFTER_TIMEOUT;
    quickResumeTimeoutAutoEnabled = false;
  }

  if (SETTINGS.sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::QUICK_RESUME) {
    if (SETTINGS.quickResumeSleepScreen != CrossPointSettings::QUICK_RESUME_SLEEP_SCREEN::QUICK_RESUME_AFTER_TIMEOUT) {
      SETTINGS.quickResumeSleepScreen = CrossPointSettings::QUICK_RESUME_SLEEP_SCREEN::QUICK_RESUME_AFTER_TIMEOUT;
      quickResumeTimeoutAutoEnabled = !preserveQuickResumeTimeoutOn;
    } else if (sleepScreenChanged && !preserveQuickResumeTimeoutOn) {
      quickResumeTimeoutAutoEnabled = true;
    }
    return;
  }

  if (sleepScreenChanged && quickResumeTimeoutAutoEnabled && !preserveQuickResumeTimeoutOn) {
    SETTINGS.quickResumeSleepScreen = CrossPointSettings::QUICK_RESUME_SLEEP_SCREEN::QUICK_RESUME_NEVER;
    quickResumeTimeoutAutoEnabled = false;
  }
}

void SettingsActivity::openSleepTimeoutPicker() {
  startActivityForResult(
      std::make_unique<IntervalSelectionActivity>(
          renderer, mappedInput, "SleepTimeoutInterval", StrId::STR_TIME_TO_SLEEP, SETTINGS.sleepTimeoutMinutes,
          CrossPointSettings::MIN_SLEEP_TIMEOUT_MINUTES, CrossPointSettings::MAX_SLEEP_TIMEOUT_MINUTES, 1, 5,
          StrId::STR_SLEEP_TIMER_VALUE_FORMAT, false, StrId::STR_SLEEP_NEVER),
      [this](const ActivityResult& result) {
        if (!result.isCancelled) {
          SETTINGS.sleepTimeoutMinutes = static_cast<uint8_t>(std::get<IntervalResult>(result.data).value);
          SETTINGS.saveToFile();
        }
        requestUpdate();
      });
}

std::string SettingsActivity::settingValueText(const SettingInfo& setting) const {
  char buf[48];
  switch (setting.action) {
    case SettingAction::UiFont:
    case SettingAction::OpenUiFont: {
      const char* name = sdFontSystem.activeUiFontName();
      if (name[0] != '\0') return name;
      return sdFontSystem.usingBundledUiFont() ? kBundledUiFontLabel : tr(STR_DEFAULT_VALUE);
    }
    case SettingAction::UiFontScale:
      return std::to_string(SETTINGS.uiFontScale) + "%";
    case SettingAction::RefreshLibrary:
      return tr(STR_TAP_TO_REFRESH);
    case SettingAction::OpenAutoWarmth: {
      if (!SETTINGS.autoWarmthEnabled) return tr(STR_STATE_OFF);
      char from[12], to[12];
      autowarmth::formatHour(SETTINGS.autoWarmthStartHour, from, sizeof(from));
      autowarmth::formatHour(SETTINGS.autoWarmthPeakHour, to, sizeof(to));
      snprintf(buf, sizeof(buf), "%s \xe2\x80\x93 %s", from, to);  // en dash
      return buf;
    }
    case SettingAction::Plugins:
      return SETTINGS.pluginsEnabled ? tr(STR_ENABLED) : tr(STR_DISABLED);
    case SettingAction::Language:
      return I18N.getLanguageName(I18N.getLanguage());
    case SettingAction::KeyboardLayouts: {
      std::string list;
      const uint16_t mask = keyboard_layouts::enabled();
      for (uint8_t i = 0; i < keyboard_layouts::COUNT; ++i) {
        if (!(mask & keyboard_layouts::bitAt(i))) continue;
        if (!list.empty()) list += ", ";
        list += I18N.getLanguageName(keyboard_layouts::ALL[i].language);
      }
      return list;
    }
    case SettingAction::ClockSettings:
      snprintf(buf, sizeof(buf), tr(STR_N_OPTIONS), ClockSettingsActivity::ITEM_COUNT);
      return buf;
    case SettingAction::ControlsSide:
      snprintf(buf, sizeof(buf), tr(STR_N_OPTIONS), ButtonMappingActivity::buttonCount());
      return buf;
    case SettingAction::ControlsHaptic: {
      if (SETTINGS.vibration == CrossPointSettings::VIBRATION_OFF) return tr(STR_STATE_OFF);
      static constexpr StrId WHEN[] = {StrId::STR_VIBRATION_TOUCH, StrId::STR_VIBRATION_TOUCH_PAGE};
      static constexpr StrId STRENGTH[] = {StrId::STR_HAPTIC_LOW, StrId::STR_HAPTIC_MEDIUM, StrId::STR_HAPTIC_HIGH};
      std::string text = I18N.get(WHEN[std::min<uint8_t>(SETTINGS.vibration, 1)]);
      appendLower(text, I18N.get(STRENGTH[std::min<uint8_t>(SETTINGS.hapticIntensity, 2)]));
      return text;
    }
    case SettingAction::OpenSleepScreen: {
      const auto labels = sleepScreenLabels_;
      std::string text = SETTINGS.sleepScreen < labels.size() ? I18N.get(labels[SETTINGS.sleepScreen]) : "";
      if (isCoverSleepScreen()) {
        appendLower(text, I18N.get(SETTINGS.sleepScreenCoverMode ? StrId::STR_CROP : StrId::STR_FIT));
      }
      return text;
    }
    case SettingAction::Bluetooth:
      if (!SETTINGS.ble.enabled) return tr(STR_STATE_OFF);
      if (bleturner::status().connected && SETTINGS.ble.peerName[0]) return SETTINGS.ble.peerName;
      return tr(STR_STATE_ON);
    case SettingAction::KOReaderSync:
      return KOREADER_STORE.getUsername();
    case SettingAction::OPDSBrowser: {
      const int count = static_cast<int>(OPDS_STORE.getCount());
      if (count == 1) return tr(STR_ONE_SERVER);
      snprintf(buf, sizeof(buf), tr(STR_N_SERVERS), count);
      return buf;
    }
    default:
      break;
  }
  if (setting.type == SettingType::ENUM && setting.valuePtr != nullptr) {
    // A corrupt/migrated settings byte must not index past the enum table.
    return enumLabel(setting, SETTINGS.*(setting.valuePtr));
  }
  if (setting.type == SettingType::ENUM && setting.valueGetter) {
    const uint8_t value = setting.valueGetter();
    if (!setting.enumStringValues.empty() && value < setting.enumStringValues.size()) {
      return setting.enumStringValues[value];
    }
    return enumLabel(setting, value);
  }
  if (setting.type == SettingType::VALUE && setting.valuePtr != nullptr) {
    if (isAutoWarmthHour(setting)) {
      autowarmth::formatHour(SETTINGS.*(setting.valuePtr), buf, sizeof(buf));
      return buf;
    }
    if (isAutoWarmthLevel(setting)) {
      snprintf(buf, sizeof(buf), "%u%%", static_cast<unsigned>(SETTINGS.*(setting.valuePtr)));
      return buf;
    }
    if (setting.nameId == StrId::STR_TIME_TO_SLEEP) {
      if (SETTINGS.sleepTimeoutMinutes >= CrossPointSettings::SLEEP_TIMEOUT_NEVER_MINUTES) {
        return tr(STR_SLEEP_NEVER);
      }
      snprintf(buf, sizeof(buf), tr(STR_SLEEP_TIMER_VALUE_FORMAT),
               static_cast<unsigned int>(SETTINGS.*(setting.valuePtr)));
      return buf;
    }
    return std::to_string(SETTINGS.*(setting.valuePtr));
  }
  return "";
}

// Splits the rows into the fewest pages that fit `available` (less a pager row
// when there is more than one page), spread as evenly as the row heights allow.
void SettingsActivity::paginate(const int available) {
  const int n = static_cast<int>(rowItems_.size());
  std::vector<int> heights(n);
  for (int i = 0; i < n; ++i) {
    BaseTheme::ListRowSpec spec{rowItems_[i].label, rowItems_[i].subtitle, rowItems_[i].value};
    spec.toggle = rowItems_[i].toggle;
    heights[i] = GUI.rowListHeight(renderer, spec, renderer.getScreenWidth());
  }
  const auto fill = [&](const int room, const int perPage) {
    std::vector<uint16_t> starts{0};
    int used = 0, count = 0;
    for (int i = 0; i < n; ++i) {
      if (count > 0 && (used + heights[i] > room || (perPage > 0 && count >= perPage))) {
        starts.push_back(static_cast<uint16_t>(i));
        used = 0;
        count = 0;
      }
      used += heights[i];
      ++count;
    }
    starts.push_back(static_cast<uint16_t>(n));
    return starts;
  };
  pageStarts_ = fill(available, 0);
  if (pageStarts_.size() > 2) {
    const int room = available - GUI.rowListMinHeight(renderer);  // the pager takes one row
    const auto greedy = fill(room, 0);
    const int pages = static_cast<int>(greedy.size()) - 1;
    const auto even = fill(room, (n + pages - 1) / pages);
    pageStarts_ = even.size() == greedy.size() ? even : greedy;
  }
  if (page_ >= pageCount()) page_ = pageCount() - 1;
}

void SettingsActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  fui::ListProps props;
  const bool themed = prepareThemedRows(props);

  // rowItems_ (label/actionValue) was built by rebuildRowItems(); only the
  // live value text needs refreshing here, by assigning into the existing
  // rowValues_ strings (no vector growth).
  for (size_t i = 0; i < settings.size(); i++) {
    const auto& setting = settings[i];
    if (isToggle(setting) && (setting.valuePtr || setting.valueGetter)) {
      const bool checked = setting.valuePtr ? SETTINGS.*(setting.valuePtr) != 0 : setting.valueGetter() != 0;
      rowValues_[i].clear();
      GUI.setCheckboxRow(rowItems_[i], checked);
    } else {
      rowValues_[i] = settingValueText(setting);
      rowItems_[i].value = rowValues_[i].empty() ? nullptr : rowValues_[i].c_str();
    }
  }

  if (!themed) {
    // Content below the GUI.drawHeader band, above the button hints.
    screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                  static_cast<int16_t>(metrics.buttonHintsHeight), 0});
    screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
    pageStarts_.clear();
    page_ = 0;
    props.items = rowItems_.data();
    props.count = static_cast<uint16_t>(rowItems_.size());
    props.action = ACTION_ROW;
    props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
    props.valueInset = 8;
    props.labelText = mappedInput.hasTouch() ? screen.theme().bodyText : screen.theme().smallText;
    props.labelText.maxLines = 2;
    syncListViewport(screen, props);
    screen.list(props);
    return;
  }

  // Rows start right under the header and run to the bottom, above the bezel inset only.
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, false, false);
  screen.setContentMarginFromScreen(
      fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                  static_cast<int16_t>(renderer.getScreenHeight() - (safe.y + safe.height)), 0});

  if (hasFooterButton()) {
    const fui::Rect band = screen.takeBottom(static_cast<int16_t>(designToLogical(renderer, FOOTER_BAND)));
    const int pad = designToLogical(renderer, FOOTER_PAD);
    const fui::Rect button{static_cast<int16_t>(band.x + pad), static_cast<int16_t>(band.y + pad),
                           static_cast<int16_t>(band.width - 2 * pad), static_cast<int16_t>(band.height - 2 * pad)};
    fui::State state = fui::StateNormal;
    screen.frame().hit(button, ACTION_FOOTER, 0, fui::InputTouch, state);
    state = screen.frame().stateFor(ACTION_FOOTER, 0, state);
    const bool pressed = fui::hasState(state, fui::StateActive) || fui::hasState(state, fui::StateFocused);
    GUI.drawWideButton(renderer, Rect{button.x, button.y, button.width, button.height}, tr(STR_CHECK_UPDATES),
                       pressed);
  }

  if (pageStarts_.empty()) paginate(screen.body().height);
  if (pageCount() > 1) {
    const int rowH = GUI.rowListMinHeight(renderer);
    const fui::Rect band = screen.takeBottom(static_cast<int16_t>(rowH));
    char text[32];
    snprintf(text, sizeof(text), tr(STR_PAGE_OF), page_ + 1, pageCount());
    GUI.drawRowPager(renderer, Rect{band.x, band.y, band.width, band.height}, text, page_ > 0,
                     page_ + 1 < pageCount());
    // Touch targets: a row-wide square at each end.
    if (page_ > 0) {
      screen.frame().hit(fui::Rect{band.x, band.y, static_cast<int16_t>(rowH), band.height}, ACTION_PAGE, -1,
                         fui::InputTouch);
    }
    if (page_ + 1 < pageCount()) {
      screen.frame().hit(fui::Rect{static_cast<int16_t>(band.x + band.width - rowH), band.y,
                                   static_cast<int16_t>(rowH), band.height},
                         ACTION_PAGE, 1, fui::InputTouch);
    }
  }

  const int first = pageFirst();
  const int count = listCount();
  for (int i = 0; i < count; ++i) rowItems_[first + i].actionValue = static_cast<int16_t>(i);
  props.items = rowItems_.data() + first;
  props.count = static_cast<uint16_t>(count);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  // The last row keeps its line, as in the design.
  syncListViewport(screen, props);
  drawRows(screen, props, themed);
}

void SettingsActivity::drawFooter() {
  const int selected = pageFirst() + nav.selected;
  const bool picker =
      selected >= 0 && selected < static_cast<int>(settings.size()) && !isToggle(settings[selected]);
  const auto labels =
      mappedInput.mapLabels(tr(STR_BACK), picker ? tr(STR_SELECT) : tr(STR_TOGGLE), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}

void SettingsActivity::render(RenderLock&& lock) {
  if (std::exchange(redrawFontPopupBackground, false) && optionPopup.isActive()) {
    renderer.clearScreen();
    drawChrome();
    renderUi();
  }
  if (optionPopup.processRender(renderer, mappedInput)) return;
  UiListActivity::render(std::move(lock));
}
