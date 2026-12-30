#pragma once

#include <array>
#include <string>

#include "SettingsSection.h"
#include "activities/UiListActivity.h"

// Settings root (Figma "Settings"). Rows run from books (Browse files, Plugins, Library)
// to connections (Wi-Fi, Bluetooth, Progress sync) to the reader itself (Display, Controls,
// System). A SettingsSection row opens a SettingsActivity with that group's settings.
class SettingsListActivity final : public UiListActivity {
  // Section opened on the first loop pass (End = none).
  SettingsSection pendingSection;
  bool pendingClock;  // then Clock too (General only), after the clock sync's silent restart

  enum class Row : uint8_t { Files, Plugins, Wifi, Bluetooth, Sync, Section };
  static constexpr size_t MAX_ROWS = SETTINGS_SECTION_COUNT + 5;

  std::array<freeink::ui::ListItem, MAX_ROWS> rowItems_{};
  std::array<Row, MAX_ROWS> rowKinds_{};
  std::array<SettingsSection, MAX_ROWS> rowSections_{};
  int rowCount_ = 0;
  std::string pluginCount_;
  std::string syncUser_;
  std::string version_;

  void rebuildRows();
  void countPlugins();
  void openWifi();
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
