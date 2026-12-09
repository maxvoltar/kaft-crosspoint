#pragma once

#include <array>

#include "SettingsSection.h"
#include "activities/UiListActivity.h"

// Settings root: one row per SettingsSection, each opening a
// SettingsActivity with that group's settings.
class SettingsListActivity final : public UiListActivity {
  // Section opened on the first loop pass (End = none), e.g. returning to
  // Network after the Wi-Fi rows' silent restart.
  SettingsSection pendingSection;

  // One row per section, then Browse files (the only way into the file browser on
  // touch), plus a trailing Plugins row when the plugin system is on
  // (Home no longer lists it on the Kaft tab bar layout).
  std::array<freeink::ui::ListItem, SETTINGS_SECTION_COUNT + 2> rowItems_{};
  bool hasPluginsRow_ = false;

  void rebuildRows();
  void openSection(SettingsSection section);

  int listCount() const override { return static_cast<int>(SETTINGS_SECTION_COUNT) + 1 + (hasPluginsRow_ ? 1 : 0); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onBackButton() override;
  void drawChrome() override;

 public:
  explicit SettingsListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                SettingsSection openSection = SettingsSection::End);
  void onEnter() override;
  NavTabBar::Tab navTab() const override { return NavTabBar::Tab::Settings; }
  void loop() override;
};
