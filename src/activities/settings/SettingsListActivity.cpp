#include "SettingsListActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <utility>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "SettingsActivity.h"
#include "activities/home/FileBrowserActivity.h"
#include "activities/plugins/PluginCatalogActivity.h"
#include "components/MaskIcon.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#include "util/PluginLocations.h"

namespace fui = freeink::ui;

namespace {
constexpr int16_t ICON_SIZE = 32;
// Fallback list icons (themes without designed rows), indexed by SettingsSection.
constexpr const freeink::Icon* SECTION_ICONS[SETTINGS_SECTION_COUNT] = {
    &icon_settings_32, &icon_smartphone_32, &icon_pointer_32, &icon_library_32, &icon_wifi_32,
};
// Designed row icons, indexed by SettingsSection.
constexpr UIIcon SECTION_UI_ICONS[SETTINGS_SECTION_COUNT] = {
    UIIcon::SettingsSystem, UIIcon::SettingsDisplay, UIIcon::SettingsControls, UIIcon::SettingsLibrary,
    UIIcon::SettingsWifi,
};
constexpr int VERSION_BAND = 52;  // design px: the version row under the list
}  // namespace

SettingsListActivity::SettingsListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                           const SettingsSection openSection, const bool openClock)
    : UiListActivity("SettingsList", renderer, mappedInput), pendingSection(openSection), pendingClock(openClock) {}

void SettingsListActivity::onEnter() {
  UiListActivity::onEnter();
  countPlugins();
  rebuildRows();
}

// One plugin directory scan; on entering and after Connectivity (where plugins are switched on or off).
void SettingsListActivity::countPlugins() {
  pluginCount_ = std::to_string(PluginLocations::scanPlugins().size());
}

void SettingsListActivity::loop() {
  if (pendingSection != SettingsSection::End) {
    const SettingsSection section = pendingSection;
    pendingSection = SettingsSection::End;
    openSection(section, std::exchange(pendingClock, false));
    return;
  }
  UiListActivity::loop();
}

UIIcon SettingsListActivity::rowIcon(const int index) const {
  if (index < 0 || index >= rowCount_) return UIIcon::None;
  switch (rowKinds_[index]) {
    case Row::Files:
      return UIIcon::SettingsFiles;
    case Row::Plugins:
      return UIIcon::SettingsPlugins;
    case Row::Section:
      return SECTION_UI_ICONS[static_cast<size_t>(rowSections_[index])];
  }
  return UIIcon::None;
}

int SettingsListActivity::rowOf(const SettingsSection section) const {
  for (int i = 0; i < rowCount_; ++i) {
    if (rowKinds_[i] == Row::Section && rowSections_[i] == section) return i;
  }
  return 0;
}

// Rebuilds rows; call when entering and after a child returns (the UI
// language or the plugin switch may have changed).
void SettingsListActivity::rebuildRows() {
  static_assert(MAX_ROWS == SETTINGS_SECTION_COUNT + 2, "Files, Plugins and one row per section");
  rowCount_ = 0;
  const auto add = [this](const Row kind, const char* label, const freeink::Icon& icon) -> fui::ListItem& {
    const int i = rowCount_++;
    auto& item = rowItems_[i];
    item = {};
    item.label = label;
    item.icon = fui::bitmapFromIcon(icon);
    item.actionValue = static_cast<int16_t>(i);
    rowKinds_[i] = kind;
    rowSections_[i] = SettingsSection::End;
    return item;
  };
  // Browse files is the only way into the file browser on touch.
  add(Row::Files, tr(STR_BROWSE_FILES), icon_folder_32);
  // Kaft has no Home menu, so this row is the only way into Plugins.
  if (SETTINGS.pluginsEnabled) {
    auto& plugins = add(Row::Plugins, tr(STR_PLUGINS), icon_blocks_32);
    plugins.value = pluginCount_.c_str();
  }
  for (size_t s = 0; s < SETTINGS_SECTION_COUNT; ++s) {
    add(Row::Section, I18N.get(SETTINGS_SECTION_TITLES[s]), *SECTION_ICONS[s]);
    rowSections_[rowCount_ - 1] = static_cast<SettingsSection>(s);
  }
}

void SettingsListActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  fui::ListProps props;
  const bool themed = prepareThemedRows(props);
  if (themed) {
    // Rows start right under the header; the version row sits at the bottom, above the bezel inset only.
    const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, false, false);
    screen.setContentMarginFromScreen(
        fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                    static_cast<int16_t>(renderer.getScreenHeight() - (safe.y + safe.height)), 0});
    const fui::Rect band = screen.takeBottom(static_cast<int16_t>(designToLogical(renderer, VERSION_BAND)));
    char version[64];
    snprintf(version, sizeof(version), "%s %s", tr(STR_VERSION), CROSSPOINT_VERSION);
    const int lineH = renderer.getLineHeight(UI_10_FONT_ID);
    renderer.drawCenteredText(UI_10_FONT_ID, band.y + (band.height - lineH) / 2, version);
  } else {
    // Content below the GUI.drawHeader band, above the button hints.
    screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                  static_cast<int16_t>(listBottomInset()), 0});
    screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
    // Rows are as tall as a label plus a small second line, giving the icons air.
    const auto& theme = screen.theme();
    const int16_t textHeight = static_cast<int16_t>(screen.target().lineHeight(theme.bodyText.font) +
                                                    screen.target().lineHeight(theme.smallText.font));
    const int16_t paddingY = mappedInput.hasTouch() ? theme.listTouchRowPaddingY : theme.listRowPaddingY;
    props.rowHeight = static_cast<int16_t>(std::max<int16_t>(textHeight, ICON_SIZE) + 2 * paddingY);
  }

  props.items = rowItems_.data();
  props.count = static_cast<uint16_t>(rowCount_);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  syncListViewport(screen, props);
  drawRows(screen, props, themed);
}

void SettingsListActivity::activateIndex(const int index) {
  if (index < 0 || index >= rowCount_) return;
  // The next screen replaces this one; a lingering flash would gray an
  // unrelated element on return.
  app.clearTapFlash();
  nav.selected = index;
  switch (rowKinds_[index]) {
    case Row::Files:
      // A child of Settings: Back returns here.
      if (auto activity = makeUniqueNoThrow<FileBrowserActivity>(renderer, mappedInput, "/",
                                                                 FileBrowserActivity::Mode::Books,
                                                                 /*closeToCaller=*/true)) {
        startActivityForResult(std::move(activity), [this](const ActivityResult&) { requestUpdate(); });
      } else {
        LOG_ERR("SETTINGS", "OOM: FileBrowserActivity");
      }
      return;
    case Row::Plugins:
      // A child of Settings too: Back on the plugin list returns here, not home.
      if (auto activity = makeUniqueNoThrow<PluginCatalogActivity>(renderer, mappedInput, /*rootMode=*/false)) {
        startActivityForResult(std::move(activity), [this](const ActivityResult&) {
          countPlugins();  // A plugin may have been uninstalled.
          rebuildRows();
          requestUpdate();
        });
      } else {
        LOG_ERR("SETTINGS", "OOM: PluginCatalogActivity");
      }
      return;
    case Row::Section:
      openSection(rowSections_[index]);
      return;
  }
}

void SettingsListActivity::openSection(const SettingsSection section, const bool openClock) {
  nav.selected = rowOf(section);
  auto activity = makeUniqueNoThrow<SettingsActivity>(renderer, mappedInput, section, SettingsGroup::Root, openClock);
  if (!activity) {
    LOG_ERR("SETTINGS", "OOM: SettingsActivity");
    return;
  }
  startActivityForResult(std::move(activity), [this, section](const ActivityResult&) {
    if (section == SettingsSection::Network) countPlugins();
    rebuildRows();
    nav.selected = rowOf(section);  // The Plugins row may have come or gone.
    // A theme change inside the section must restyle this screen too.
    resetUi();
    requestUpdate();
  });
}

void SettingsListActivity::onBackButton() { onGoHome(); }

void SettingsListActivity::drawChrome() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  // Without the designed rows the version rides in the header's trailing label, as before.
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight},
                 tr(STR_SETTINGS_TITLE), GUI.hasRowList() ? nullptr : CROSSPOINT_VERSION, headerBackButton());
}
