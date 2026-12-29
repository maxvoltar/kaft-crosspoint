#pragma once

#include <DisplayLab.h>

#if CROSSPOINT_DISPLAY_LAB
#include <string>

#include "activities/UiListActivity.h"

// What each of the last redraws was and how long it took, newest first.
class LabLogActivity final : public UiListActivity {
 public:
  LabLogActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : UiListActivity("LabLog", renderer, mappedInput) {}
  void onEnter() override;

 private:
  int listCount() const override { return static_cast<int>(count_); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int) override {}
  const char* headerTitle() const override { return "Redraw log"; }
  static void row(void* self, uint16_t index, freeink::ui::ListItem& item);

  // Taken when the screen opens: its own redraws would push out the ones to look at.
  displaylab::Draw draws_[displaylab::LOG_SIZE]{};
  size_t count_ = 0;
  uint32_t openedMs_ = 0;
  // For the row being drawn; the theme draws a row before it asks for the next.
  char subtitle_[40]{};
  char value_[16]{};
};

// A long list to scroll.
class LabListActivity final : public UiListActivity {
 public:
  LabListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : UiListActivity("LabList", renderer, mappedInput) {}

 private:
  static constexpr int ROWS = 60;
  int listCount() const override { return ROWS; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override { return "Scrolling list"; }
  static void row(void* self, uint16_t index, freeink::ui::ListItem& item);

  uint64_t checked_ = 0;  // one bit per row
  char label_[16]{};
};

// Every gray as a flat area, with text. A tap changes the lower half only: small
// enough for a redraw without a flash, next to grays that were drawn before.
class LabGraysActivity final : public Activity {
 public:
  LabGraysActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("LabGrays", renderer, mappedInput) {}
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  bool reversed_ = false;
};

// Lines of black text. A tap puts gray buttons over them or takes them away, as a
// menu over a page does: what is left of the text in the gray is the thing to see.
class LabPlatesActivity final : public Activity {
 public:
  LabPlatesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("LabPlates", renderer, mappedInput) {}
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  bool plates_ = false;
};
#endif
