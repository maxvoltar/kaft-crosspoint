#pragma once

#include <array>
#include <string>

#include "SettingsSection.h"
#include "activities/UiListActivity.h"

// Settings root (Figma "Settings"): Browse files, Plugins (while the plugin
// system is on), then one row per SettingsSection, each opening a
// SettingsActivity with that group's settings. The version sits at the bottom.
class SettingsListActivity final : public UiListActivity {
  // Section opened on the first loop pass (End = none), e.g. returning to
  // Network after the Wi-Fi rows' silent restart.
  SettingsSection pendingSection;
  bool pendingClock;  // then Clock too (General only), after the clock sync's silent restart

  enum class Row : uint8_t { Files, Plugins, Section };
  static constexpr size_t MAX_ROWS = SETTINGS_SECTION_COUNT + 2;

  std::array<freeink::ui::ListItem, MAX_ROWS> rowItems_{};
  std::array<Row, MAX_ROWS> rowKinds_{};
  std::array<SettingsSection, MAX_ROWS> rowSections_{};
  int rowCount_ = 0;
  std::string pluginCount_;

  void rebuildRows();
  void countPlugins();
  void openSection(SettingsSection section, bool openClock = false);
  int rowOf(SettingsSection section) const;

  int listCount() const override { return rowCount_; }
  UIIcon rowIcon(int index) const override;
  bool rowValueMedium(int) const override { return true; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onBackButton() override;
  void drawChrome() override;

 public:
  explicit SettingsListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                SettingsSection openSection = SettingsSection::End, bool openClock = false);
  void onEnter() override;
  NavTabBar::Tab navTab() const override { return NavTabBar::Tab::Settings; }
  void loop() override;
};
