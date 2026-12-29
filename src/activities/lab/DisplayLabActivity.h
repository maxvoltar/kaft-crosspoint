#pragma once

#include <DisplayLab.h>

#if CROSSPOINT_DISPLAY_LAB
#include "activities/UiListActivity.h"
#include "components/OptionPopup.h"

// Test builds only: a tab with switches and steps for how frames are drawn, and a
// tab with the things that are hardest on the screen (typing, scrolling, overlays,
// grays) to try them on. Its texts are not translated: nobody else sees them.
class DisplayLabActivity final : public UiListActivity {
 public:
  DisplayLabActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : UiListActivity("DisplayLab", renderer, mappedInput) {}

  void onEnter() override;
  void render(RenderLock&&) override;

 private:
  enum Tab { KNOBS, PLAYGROUND, TAB_COUNT };
  enum Extra { LOG, SAVE, RESET, EXTRA_COUNT };
  enum Play { KEYBOARD, LIST, GRAYS, PLATES, MENU, LONG_MENU, MESSAGE, PANEL, PLAY_COUNT };
  static constexpr int MAX_ROWS = displaylab::KNOB_COUNT + EXTRA_COUNT;
  static_assert(PLAY_COUNT <= MAX_ROWS);

  int listCount() const override { return tab_ == KNOBS ? knobCount_ + EXTRA_COUNT : PLAY_COUNT; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  bool handleCustomInput() override;
  freeink::ui::ListNav& activeNav() override { return navs_[tab_]; }
  const char* headerTitle() const override { return "Display lab"; }
  void drawChrome() override;
  bool rowValueMedium(int) const override { return true; }

  void buildKnobRows();
  void buildPlayRows();
  void openMenu(int options);
  void open(std::unique_ptr<Activity> activity);

  OptionPopup popup_;
  // Changed by loop() under the render lock.
  Tab tab_ = KNOBS;
  freeink::ui::ListNav navs_[TAB_COUNT];
  BaseTheme::SegmentedHeaderLayout tabHits_;
  displaylab::Knob knobs_[displaylab::KNOB_COUNT]{};  // those this reader uses
  int knobCount_ = 0;
  freeink::ui::ListItem rows_[MAX_ROWS]{};
};
#endif
