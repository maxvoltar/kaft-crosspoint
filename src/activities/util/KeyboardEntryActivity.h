#pragma once
#include <FreeInkUIGfxRenderer.h>
#include <GfxRenderer.h>

#include <atomic>
#include <cstdint>
#include <string>
#include <utility>

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

// Credential: shown as typed, but like Password and Url it always offers a Latin layout.
enum class InputType { Text, Credential, Password, Url };

// Text entry on the FreeInkUI keyboard component: the SDK layout tables and
// keyboard() do the key rendering and hit-rect registration, InteractionBuffer
// routes taps/long-presses, and this activity owns the text field, cursor
// editing, and the URL snippet layouts.
class KeyboardEntryActivity : public Activity {
 public:
  explicit KeyboardEntryActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                 std::string title = "Enter text", std::string initialText = "",
                                 const size_t maxLength = 0, InputType inputType = InputType::Text)
      : Activity("KeyboardEntry", renderer, mappedInput),
        title(std::move(title)),
        text(std::move(initialText)),
        maxLength(maxLength),
        inputType(inputType) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  // The control panel is about to cover the keys: the next frame is a complete one.
  void hideOverlay(const RenderLock&) override { redrawKeys = true; }
  bool preventAutoSleep() override { return true; }

  // A secondary value at the right of the header, e.g. the quoted name being renamed.
  void setHeaderValue(std::string value) { headerValue = std::move(value); }

 private:
  std::string title;
  std::string headerValue;
  std::string text;
  size_t maxLength;
  InputType inputType;
  bool passwordVisible = false;

  ButtonNavigator buttonNavigator;

  // Keyboard layers. The letter/symbol layers come from the SDK's builtin
  // layouts (with the always-visible number row); the URL layers are
  // app-defined tables in the .cpp.
  freeink::ui::KeyboardLayoutId layoutId = freeink::ui::KeyboardLayoutId::QwertyEn;
  // Asks the SDK for a layout variant with the language key. Only the Latin
  // layouts honour it; the Cyrillic, Hebrew and Arabic tables carry the key
  // either way.
  // Resolved once in onEnter(): the set cannot change while a keyboard is on
  // screen, and currentLayout() runs on every loop pass.
  bool showLangKey = false;
  bool shifted = false;
  bool symbols = false;
  bool urlPanel = false;  // URL snippet panel replaces the letter layer

  // Key hit rects registered by the keyboard component during render(); loop()
  // routes touch snapshots against them. The 5-row EN layout registers 41 keys,
  // Cyrillic's wider rows (12/11/11 against 10/9/9) exactly 48, so 56 restores
  // the headroom. Two generations of 16-byte entries: 256 bytes for the eight
  // extra slots, no heap.
  freeink::ui::InteractionBuffer<56> interactions;

  // GPIO selection over the current layout grid (row/col in layout terms;
  // the bottom action row is just the last row).
  int selRow = 0;
  int selCol = 0;

  // Long-press variant row for Kaft English letters, drawn above the panel.
  // Eight keys at most (the longest set); the text buffer holds one UTF-8
  // character each, so the row adds about 250 bytes and no heap.
  static constexpr uint8_t ACCENT_MAX = 8;
  static constexpr int16_t ACCENT_VALUE_BASE = 3000;
  bool accentOpen = false;
  // Touch: the release that ends the long-press that opened the row.
  bool accentSwallowRelease = false;
  uint8_t accentCount = 0;
  int accentSel = 0;       // button focus over the variants
  int16_t accentBase = 0;  // letter key that opened the row
  freeink::ui::KeyboardKey accentKeys[ACCENT_MAX];
  char accentText[ACCENT_MAX][5];
  freeink::ui::KeyboardRow accentRow;
  freeink::ui::KeyboardLayout accentLayout;

  bool confirmHeld = false;
  bool confirmLongHandled = false;

  bool cursorMode = false;
  bool togglePos = false;
  size_t cursorPos = 0;  // byte offset into text (always on a code point boundary)
  bool upHeld = false;
  bool upLongHandled = false;
  bool downHeld = false;
  bool downLongHandled = false;
  bool rightHeld = false;
  bool rightLongHandled = false;
  size_t savedCursorPos = 0;
  size_t rightStartCursorPos = 0;

  // Tap/hold routing (threshold long-press, release swallow, slide re-arm)
  // lives in the SDK; loop() feeds it the level-triggered touch state.
  freeink::ui::TouchHoldRouter touchRouter;

  // loop() runs on the main task while render() rebuilds the interaction
  // table on the render task; render() opts `interactions` into the SDK's
  // double-buffered publish cycle (beginPublishCycle()/publish()) so
  // TouchHoldRouter's routePublished()-based reads in loop() always see a
  // complete, previously-published table, never one mid-rebuild — no taps
  // dropped for that reason anymore. interactionsReady itself gates only
  // before the very first publish (nothing registered yet). Do not clear it
  // for later renders: the point of retaining the published generation is
  // that loop() can keep routing a release while the next frame is built.
  // atomic (not volatile) so the flag also orders the first table publication
  // on dual-core targets.
  std::atomic<bool> interactionsReady{false};

  // Tap feedback: loop() stores the accepted tap's key; the next render draws
  // it pressed (exchange clears it). A tap is shorter than the press dwell, so
  // the router's active state never reaches the screen. INT16_MIN, not -1:
  // -1 is the shift key.
  static constexpr int16_t NO_FLASH_KEY = INT16_MIN;
  // int32 because Xtensa has no 16-bit compare-and-swap; the value still holds an int16 key.
  std::atomic<int32_t> flashKey{NO_FLASH_KEY};
  // The key still drawn pressed. Render task only; a rendered frame keeps it
  // until the clear frame, so unrelated redraws do not drop it.
  int16_t flashShown = NO_FLASH_KEY;
  // The keys on the glass. Render task only.
  const freeink::ui::KeyboardLayout* shownLayout = nullptr;
  bool shownAccent = false;
  std::atomic<bool> redrawKeys{false};  // something else has been on the glass since
  // Set by render() after a flashed frame is on the panel; loop() turns it into
  // flashClearDue once no tap has arrived for FLASH_IDLE_MS.
  std::atomic<bool> flashPending{false};
  std::atomic<unsigned long> flashShownAt{0};
  std::atomic<bool> flashClearDue{false};

  int delPressCount = 0;
  bool hintVisible = false;
  unsigned long hintShowTime = 0;

  void onComplete(std::string text);
  void onCancel();
  bool cursorPositionFromPoint(int x, int y, size_t& position) const;
  std::string displayTextForCurrentState() const;
  // Advance of s[start, end) measured in place by temporarily null-terminating
  // at `end` — avoids a substr temporary per measurement.
  int measureRange(std::string& s, int start, int end) const;
  bool rangeIsRtl(std::string& s, int start, int end) const;
  // Largest line end in (start, s.length()] whose advance fits maxWidth.
  // Binary search over the monotonic prefix advance; always advances at least
  // one byte so an oversized glyph cannot stall the wrap loop.
  int lineBreakEnd(std::string& s, int start, int maxWidth) const;

  const freeink::ui::KeyboardLayout& currentLayout() const;
  const freeink::ui::KeyboardKey* selectedKey() const;
  int selectedLogicalIndex() const;
  void clampSelection();
  void moveSelectionRow(int delta);
  void moveSelectionCol(int delta);
  // Grid walk in reading order, for boards with no Left/Right keys.
  void moveSelectionLinear(int delta);
  bool syncSelectionToValue(int16_t value);
  // Handles one key activation (by stable key id). Returns true when the
  // screen needs a repaint; OK/cancel finish the activity instead.
  bool activateValue(int16_t value, bool longPress);
  bool clearAllOrAltOnSelected();

  // Kaft's field has a clear button (Figma "Rename"): shown while there is text.
  bool showsClearButton() const;
  // Kaft's one-line field (Figma "Rename file"): geometry shared by drawing and hit testing.
  struct KaftField {
    freeink::ui::Rect box;
    freeink::ui::Rect clear;
    freeink::ui::Rect showPassword;  // checkbox row; empty without a password or room
    int textLeft = 0;
    int textRight = 0;
  };
  struct KaftView {
    int start = 0;
    int end = 0;
    int width = 0;
    bool rtl = false;
  };
  KaftField kaftField() const;
  KaftView kaftView(std::string& s, const KaftField& g) const;
  bool kaftCursorFromPoint(int x, int y, size_t& position) const;
  void drawKaftField(std::string& displayText);
  // True when Kaft draws the English tables of this activity (see currentLayout()).
  bool usesKaftEnglish() const;
  int keysHeightFor(int rows, bool hasTouch) const;
  // Opens the variant row for a letter. False when the key has no variants.
  bool openAccent(int16_t value);
  void closeAccent();
  // Inserts variant `index` (or nothing when out of range) and closes the row.
  void insertAccent(int index);

  void insertUtf8(const char* out);
  bool backspaceUtf8();
  static size_t utf8Prev(const std::string& s, size_t pos);
  static size_t utf8Next(const std::string& s, size_t pos);

  freeink::ui::Rect keyboardRect() const;

  static constexpr uint16_t LONG_PRESS_MS = 500;
  static constexpr uint16_t DEL_LONG_PRESS_MS = 1500;
  // Contact time; the router counts from the touch-down report, which arrives
  // MappedInputManager::TOUCH_DOWN_SELECT_DELAY_MS into the contact.
  static constexpr uint16_t TOUCH_LONG_PRESS_MS = 440;
  static constexpr uint16_t TOUCH_DEL_LONG_PRESS_MS = 990;
  // Quiet time after a flashed frame before the key is drawn normal again. Each
  // e-ink refresh takes about a second, so a clear frame between taps would double the wait.
  static constexpr uint16_t FLASH_IDLE_MS = 600;

  // App-specific key id: toggles the URL snippet panel (URL fields only).
  static constexpr int16_t URL_PANEL_KEY = -3;
};
