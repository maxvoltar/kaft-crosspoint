#include "FrontlightPanelActivity.h"

#include <BlePageTurner.h>
#include <FreeInkUIIcon.h>
#include <GfxRenderer.h>
#include <HalFrontlight.h>
#include <HalGPIO.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>
#include <iterator>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "activities/settings/SettingsActivity.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/icons/customListIcons.h"
#include "components/icons/listIcons.h"
#include "components/icons/readerToolbarIcons.h"
#include "util/AutoWarmth.h"
#include "util/LightSteps.h"
#include "util/SlideSwitch.h"

namespace fui = freeink::ui;

namespace {
constexpr fui::ActionId ACTION_BRIGHTNESS = 1;
constexpr fui::ActionId ACTION_WARMTH = 2;
constexpr fui::ActionId ACTION_TOGGLE = 3;
constexpr fui::ActionId ACTION_BRIGHTNESS_STEP = 4;
constexpr fui::ActionId ACTION_WARMTH_STEP = 5;
constexpr fui::ActionId ACTION_TILE = 6;  // value = tile index
constexpr fui::ActionId ACTION_WARMTH_TOGGLE = 7;

// runTile() index of each themed tile.
// In BaseTheme::ControlCenterTile order: sleep, invert colors, Bluetooth.
constexpr int kThemedTile[BaseTheme::CC_TILES] = {5, 0, 4};

// The warmth button toggles between 0% and this (the last non-zero value); kept across panel opens.
uint8_t warmRestore = 50;

// iOS-style geometry. The panel is a card hanging from the top of the screen:
// a grabber, full-width slider pills, then a row of quick-setting icons. The chrome
// itself is fui::sheet / fui::sliderRow; these constants only
// size the bands, and computePanelBottom() mirrors them.
constexpr int16_t kPanelSideMargin = 16;
constexpr int16_t kGrabberHeight = 5;     // fui::SheetProps default, mirrored here
constexpr int16_t kSliderRowHeight = 56;  // the pill itself (finger-sized)
constexpr int16_t kQuickControlSize = kSliderRowHeight;
constexpr int16_t kQuickIconSize = 32;
// One step of util/LightSteps.h per press, on the -/+ buttons and on the physical
// Left/Right keys alike (both repeat while held). The sign is the direction.
constexpr int LIGHT_STEP = 1;

uint8_t warmthFromPermille(const int16_t permille) {
  constexpr int steps = 100 / lightsteps::WARMTH_STEP;
  return static_cast<uint8_t>(std::clamp((permille * steps + 500) / 1000, 0, steps) * lightsteps::WARMTH_STEP);
}
}  // namespace

FrontlightPanelActivity::FrontlightPanelActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("FrontlightPanel", renderer, mappedInput), UiAppHost(renderer) {}

void FrontlightPanelActivity::onEnter() {
  Activity::onEnter();

  // 0% is the light off, so a stored 0% (from the web settings) becomes the dimmest level, also when saved on exit.
  brightness = std::max(lightsteps::MIN_LIT, Frontlight.brightness());
  if (Frontlight.brightness() != brightness) Frontlight.setBrightness(brightness);
  warmth = Frontlight.warmth();
  enterWarmth = warmth;
  if (warmth > 0) warmRestore = warmth;
  veiled = false;
  lightOn = Frontlight.isOn();
  lightOnChanged = false;

  // Seed the touch tile's restore mode from the live setting, so toggling off
  // and back on within this session returns to the mode the user had.
  if (SETTINGS.touchReaderControls != CrossPointSettings::TOUCH_READER_OFF) {
    touchModeRestore = SETTINGS.touchReaderControls;
  }

  resetUi();
  app.on(ACTION_BRIGHTNESS, &FrontlightPanelActivity::onBrightnessEvent, this);
  app.on(ACTION_WARMTH, &FrontlightPanelActivity::onWarmthEvent, this);
  app.on(ACTION_TOGGLE, &FrontlightPanelActivity::onToggleEvent, this);
  app.on(ACTION_BRIGHTNESS_STEP, &FrontlightPanelActivity::onBrightnessStepEvent, this);
  app.on(ACTION_WARMTH_STEP, &FrontlightPanelActivity::onWarmthStepEvent, this);
  app.on(ACTION_TILE, &FrontlightPanelActivity::onTileEvent, this);
  if (GUI.hasControlCenter()) app.on(ACTION_WARMTH_TOGGLE, &FrontlightPanelActivity::onWarmthToggleEvent, this);
  if (app.handlerOverflowed()) LOG_ERR("FLP", "Action handler table full: raise UiApp handlers");
  app.setScreen(&FrontlightPanelActivity::panelScreen, this);
  requestUpdate();
}

void FrontlightPanelActivity::persistLightSettings() {
  if (!Frontlight.present()) return;
  // Brightness is always restored unconditionally on boot (see main.cpp), so
  // it never diverges from SETTINGS at onEnter() — comparing against SETTINGS
  // here only fires on a genuine user change. Warmth can (auto warmth), and
  // lightOn has no such guarantee (see lightOnChanged's declaration), so both
  // are gated on the user actually having changed them this session instead.
  const bool warmthChanged = warmth != enterWarmth && SETTINGS.frontlightWarmth != warmth;
  const bool changed = SETTINGS.frontlightBrightness != brightness || warmthChanged ||
                       (lightOnChanged && SETTINGS.frontlightOn != (lightOn ? 1 : 0));
  if (changed) {
    SETTINGS.frontlightBrightness = brightness;
    if (warmthChanged) SETTINGS.frontlightWarmth = warmth;
    if (lightOnChanged) SETTINGS.frontlightOn = lightOn ? 1 : 0;
    SETTINGS.saveToFile();
  }
}

void FrontlightPanelActivity::onExit() {
  persistLightSettings();
  Activity::onExit();
}

// X4 Pro: a slider redraws only when its value moves. A tap sends the same
// value on press and release, and each extra frame there is slow.
constexpr bool kSliderRedrawOnChange = CROSSPOINT_GRAY_UI_4TONE;

void FrontlightPanelActivity::onBrightnessEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<FrontlightPanelActivity*>(user);
  if (event.dragPermille < 0) return;
  if (!self->draggingSlider) self->restoreBrightness = self->brightness;
  const bool changed = self->applyBrightness(lightsteps::brightnessAt(event.dragPermille), self->restoreBrightness);
  if (kSliderRedrawOnChange && changed) self->requestUpdate();
}

// What the slider shows: 0% while the light is off, unless a slide switch turns it on and off.
uint8_t FrontlightPanelActivity::shownBrightness() const {
  return Frontlight.isOn() || slideSwitchOwnsLight() ? brightness : 0;
}

// 0% turns the light off and keeps `restore` for when it comes back on. Returns whether anything changed.
bool FrontlightPanelActivity::applyBrightness(uint8_t next, const uint8_t restore) {
  const bool switchOwned = slideSwitchOwnsLight();
  if (switchOwned) next = std::max(lightsteps::MIN_LIT, next);
  if (next == shownBrightness()) return false;
  brightness = next > 0 ? next : restore;
  if (switchOwned) {
    Frontlight.setBrightness(brightness);
    return true;
  }
  // The live state, not lightOn: a button may have toggled the light since the panel opened.
  if (Frontlight.isOn() != (next > 0)) lightOnChanged = true;
  lightOn = next > 0;
  // Off first: a light going out doesn't jump to the level it keeps.
  if (!lightOn) Frontlight.setOn(false);
  Frontlight.setBrightness(brightness);
  if (lightOn) Frontlight.setOn(true);
  return true;
}

void FrontlightPanelActivity::onWarmthEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<FrontlightPanelActivity*>(user);
  if (event.dragPermille < 0) return;
  const uint8_t next = warmthFromPermille(event.dragPermille);
  if (kSliderRedrawOnChange && next == self->warmth) return;
  self->warmth = next;
  if (self->warmth > 0) warmRestore = self->warmth;
  Frontlight.setWarmth(self->warmth);
  if (kSliderRedrawOnChange) self->requestUpdate();
}

void FrontlightPanelActivity::onToggleEvent(const fui::ActionEvent&, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->toggleLight();
}

void FrontlightPanelActivity::onBrightnessStepEvent(const fui::ActionEvent& event, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->adjustBrightness(event.value);
}

void FrontlightPanelActivity::onWarmthStepEvent(const fui::ActionEvent& event, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->adjustWarmth(event.value);
}

void FrontlightPanelActivity::onWarmthToggleEvent(const fui::ActionEvent&, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->toggleWarmth();
}

void FrontlightPanelActivity::onTileEvent(const fui::ActionEvent& event, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->runTile(event.value);
}

void FrontlightPanelActivity::runTile(const int idx) {
  switch (idx) {
    case 0:  // Invert colors (inverted output polarity, applied to the whole UI)
      SETTINGS.screenInverted = SETTINGS.screenInverted ? 0 : 1;
      SETTINGS.saveToFile();
      // Inversion rewrites every pixel; take the clean waveform so the panel
      // does not keep a ghost of the old polarity.
      cleanRefreshPending = true;
      requestUpdate();
      break;
    case 1:  // Ghost-cleanup refresh of the whole frame
      // Refreshing with the panel still up would clean a frame the user is
      // about to dismiss anyway: drop the panel first and let the repaint of
      // the screen underneath carry the clean waveform instead.
      renderer.promoteNextRefresh(HalDisplay::FULL_REFRESH);
      close();
      break;
    case 2:  // Cycle the reading orientation
      SETTINGS.orientation = static_cast<uint8_t>((SETTINGS.orientation + 1) % CrossPointSettings::ORIENTATION_COUNT);
      SETTINGS.saveToFile();
      // Only the setting changes: turning the renderer cropped the portrait-only
      // screens the panel opens over. The reader reflows on its next loop().
      requestUpdate();
      break;
    case 3:  // Touch reader controls (for reading with the palm on the glass)
      // Toggles the existing Settings -> Controls option, nothing lower-level:
      // that setting only governs the reader's tap/swipe handling, so the
      // panel's own gestures (including the swipe that reopens it) keep
      // working while it is off. Off remembers the mode (Tap/Swipe/Inverted
      // Tap) so toggling back does not stomp the user's choice.
      if (SETTINGS.touchReaderControls != CrossPointSettings::TOUCH_READER_OFF) {
        touchModeRestore = SETTINGS.touchReaderControls;
        SETTINGS.touchReaderControls = CrossPointSettings::TOUCH_READER_OFF;
      } else {
        SETTINGS.touchReaderControls = touchModeRestore;
      }
      SETTINGS.saveToFile();
      requestUpdate();
      break;
    case 4:  // Bluetooth page turner
      if (!bleturner::status().compiledIn) break;
      SETTINGS.ble.enabled = SETTINGS.ble.enabled ? 0 : 1;
      // The panel suspends the radio; tick() reconnects in an eligible screen.
      if (!SETTINGS.ble.enabled) bleturner::switchOff();
      SETTINGS.saveToFile();
      requestUpdate();
      break;
    case 5:  // Sleep now (the themed panel's zzz tile)
      persistLightSettings();
      deviceSleepRequested = true;
      break;
    default:
      break;
  }
}

void FrontlightPanelActivity::adjustBrightness(const int delta) {
  if (applyBrightness(lightsteps::nextBrightness(shownBrightness(), delta > 0), brightness)) requestUpdate();
}

void FrontlightPanelActivity::adjustWarmth(const int delta) {
  if (GUI.hasControlCenter() && warmthFollowsSchedule()) return;
  const uint8_t next = lightsteps::nextWarmth(warmth, delta > 0);
  if (next == warmth) return;
  warmth = next;
  if (warmth > 0) warmRestore = warmth;
  Frontlight.setWarmth(warmth);
  requestUpdate();
}

void FrontlightPanelActivity::toggleWarmth() {
  if (warmthFollowsSchedule()) {
    openAutoWarmthSettings();
    return;
  }
  if (warmth > 0) {
    warmRestore = warmth;
    warmth = 0;
  } else {
    warmth = warmRestore;
  }
  Frontlight.setWarmth(warmth);
  requestUpdate();
}

void FrontlightPanelActivity::toggleLight() {
  lightOn = !lightOn;
  lightOnChanged = true;
  Frontlight.setOn(lightOn);
  requestUpdate();
}

void FrontlightPanelActivity::close() { finish(); }

// While the schedule owns the warmth, its button opens Settings > Auto warmth.
// Back from there closes the panel too, so the screen below repaints whole.
void FrontlightPanelActivity::openAutoWarmthSettings() {
  persistLightSettings();
  auto activity =
      makeUniqueNoThrow<SettingsActivity>(renderer, mappedInput, SettingsSection::Display, SettingsGroup::AutoWarmth);
  if (!activity) {
    LOG_ERR("FLP", "OOM: auto warmth settings");
    return;
  }
  startActivityForResult(std::move(activity), [this](const ActivityResult&) { close(); });
}

bool FrontlightPanelActivity::handleHomeGesture() {
  // The Home key only closes the panel; the swipe goes home from any screen under it.
  if (mappedInput.wasHomeSwipe() && !activityManager.resetHomeBelow()) return false;
  close();
  return true;
}

void FrontlightPanelActivity::loop() {
  const auto touch = routeTouch(mappedInput, false, /*routeHeld=*/true);
  if (touch.routed) {
    // With kSliderRedrawOnChange, slider handlers request their own redraw.
    if (app.invalidated() && (!kSliderRedrawOnChange || touch.event.dragPermille < 0)) requestUpdate();
    if (touch) {
      if (touch.event.dragPermille >= 0) draggingSlider = true;
      return;
    }
    // Swipe up dismisses the sheet, the way it was pulled down from the top
    // edge. draggingSlider keeps a fast slider flick from closing it.
    if (!draggingSlider && mappedInput.wasSwipe() == MappedInputManager::SwipeDir::Up) {
      close();
      return;
    }
    // panelBottom > 0 guards the frame the sheet opens in: the release that
    // opened it (a status-bar tap) is still in the input snapshot when the panel
    // runs its first loop(), and panelBottom is only known once render() has
    // measured the layout — so at 0 that release read as "tapped below the
    // sheet" and closed it again before it was ever drawn.
    if (touch.snap.touchReleased && !draggingSlider && panelBottom > 0 && touch.snap.touchY >= panelBottom) {
      close();
      return;
    }
  }
  if (draggingSlider) {
    if (!touch.snap.touchHeld) {
      draggingSlider = false;
      // Kaft stays on the fast path: a gray frame already clears each changed
      // pixel, and the clean pass flashes the whole screen black. On the X4
      // Pro the drag already drew the final value, so Kaft has nothing to redraw.
      cleanRefreshPending = !UITheme::getInstance().isKaft();
      if (cleanRefreshPending || !kSliderRedrawOnChange) requestUpdate();
    }
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    close();
    return;
  }
  if (!Frontlight.present()) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (!slideSwitchOwnsLight()) toggleLight();
    return;
  }

  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Left}, [this] { adjustBrightness(-LIGHT_STEP); });
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Right}, [this] { adjustBrightness(LIGHT_STEP); });
}

int FrontlightPanelActivity::computePanelBottom() const {
  const auto tokens = uiThemeTokens(uiTarget);
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int16_t lineHeight = uiTarget.lineHeight(tokens.smallText.font);
  // Slim battery band + the air around it (mirrors buildPanelScreen).
  const int y0 = std::max<int>(metrics.batteryHeight, lineHeight);
  int y = tokens.spaceMd + y0 + tokens.spaceMd;
  if (Frontlight.present()) {
    // Screen::sliderRow reserves caption + spaceMd + control band, then a
    // spaceMd gap; addSliderRow() adds one more spaceMd of air after each row.
    y += lineHeight + tokens.spaceMd + kSliderRowHeight + 2 * tokens.spaceMd;  // brightness
    if (Frontlight.hasColorTemperature()) {
      y += lineHeight + tokens.spaceMd + kSliderRowHeight + 2 * tokens.spaceMd;  // warmth
    }
    y += tokens.spaceSm;
  }
  // Icons are touch targets, so a buttons-only board gets no row and the
  // sheet is exactly the frontlight controls.
  if (mappedInput.hasTouch()) y += kQuickControlSize;
  // The sheet's grabber band: content margin + grabber + air to the edge.
  // buildPanelScreen() feeds the same theme spacings into SheetProps.
  y += 2 * (tokens.spaceLg + tokens.spaceMd) + kGrabberHeight;
  return y;
}

void FrontlightPanelActivity::panelScreen(UiScreen& screen, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->buildPanelScreen(screen);
}

void FrontlightPanelActivity::addSliderRow(UiScreen& screen, const char* label, const uint8_t value,
                                           const fui::ActionId sliderAction, const fui::ActionId stepAction,
                                           const bool showToggle) {
  // Live percentage readout. The row draws before this call returns
  // (immediate mode), so borrowing a stack buffer is safe.
  char pct[8];
  snprintf(pct, sizeof(pct), "%u%%", static_cast<unsigned>(value));

  // rowProps is a member (fui::SliderRowProps embeds a 324-byte StyleSet, well
  // past the 256-byte budget a local gets — AGENTS.md). Every field that
  // varies between the two rows is reassigned here; the rest keep their
  // constructed defaults, which already match the panel's card language.
  rowProps.label = label;
  rowProps.value = pct;
  // Brightness steps are uneven, so its thumb sits at the step, where a drag would pick it.
  rowProps.sliderValue = sliderAction == ACTION_BRIGHTNESS ? lightsteps::brightnessPermille(value) / 10 : value;
  rowProps.sliderAction = sliderAction;
  rowProps.decrement = stepAction;
  rowProps.increment = stepAction;
  rowProps.decrementValue = -LIGHT_STEP;
  rowProps.incrementValue = LIGHT_STEP;
  if (showToggle) {
    // Lamp on/off after the +: the sliders set the level, this kills the light
    // outright. Filled glyph = on, outline = off.
    rowProps.toggleAction = ACTION_TOGGLE;
    rowProps.toggleIcon = fui::bitmapFromIcon(lightOn ? icon_sun_filled_32 : icon_sun_32);
  } else {
    rowProps.toggleAction = fui::NO_ACTION;
    rowProps.toggleIcon = fui::BitmapRef{};
  }
  screen.sliderRow(rowProps, kSliderRowHeight);
  // The wrapper's own trailing gap is one spaceMd; double it so the rows
  // breathe — a control band this tall reads cramped at the list cadence.
  screen.spacer(screen.theme().spaceMd);
}

// Auto warmth is on and able to run (warm light, clock set): the schedule owns the warmth.
bool FrontlightPanelActivity::warmthFollowsSchedule() const { return autowarmth::target() >= 0; }

BaseTheme::ControlCenterSpec FrontlightPanelActivity::controlCenterSpec() const {
  BaseTheme::ControlCenterSpec spec;
  spec.brightness = Frontlight.present();
  spec.warmth = spec.brightness && Frontlight.hasColorTemperature();
  spec.lamp = !slideSwitchOwnsLight();
  if (mappedInput.hasTouch()) {
    spec.tileCount = bleturner::status().compiledIn ? BaseTheme::CC_TILES : BaseTheme::CC_TILES - 1;
    for (int i = 0; i < spec.tileCount; ++i) spec.tileTap[i] = true;
    // A tile whose function the slide switch owns shows its state but takes no tap.
    if (slideSwitchOwns(CrossPointSettings::SLIDE_SWITCH_NIGHT_MODE)) {
      spec.tileTap[BaseTheme::CC_TILE_INVERTED] = false;
    }
  }
  return spec;
}

void FrontlightPanelActivity::buildThemedPanel(UiScreen& screen) {
  const auto spec = controlCenterSpec();
  auto& frame = screen.frame();
  const auto fr = [](const Rect& r) {
    return fui::Rect{static_cast<int16_t>(r.x), static_cast<int16_t>(r.y), static_cast<int16_t>(r.width),
                     static_cast<int16_t>(r.height)};
  };
  constexpr uint16_t kTouch = fui::InputTouch;
  const int steps[2] = {ACTION_BRIGHTNESS_STEP, ACTION_WARMTH_STEP};
  const int sliders[2] = {ACTION_BRIGHTNESS, ACTION_WARMTH};
  const int toggles[2] = {ACTION_TOGGLE, ACTION_WARMTH_TOGGLE};
  BaseTheme::ControlCenterState state;
  state.percent[0] = shownBrightness();
  state.percent[1] = warmth;
  state.toggleOn[0] = lightOn;
  state.toggleOn[1] = warmth > 0;
  state.autoWarmth = warmthFollowsSchedule();
  // The schedule moves the live warmth; show that, not the value from when the panel opened.
  if (state.autoWarmth) state.percent[1] = Frontlight.warmth();
  for (int i = 0; i < 2; ++i) {
    if (ccLayout.track[i].width <= 0) continue;
    // The warmth row is drawn disabled while auto warmth runs: only its button, which opens
    // the auto warmth settings, takes input.
    if (i == 1 && state.autoWarmth) {
      if (ccLayout.toggle[i].width > 0) frame.hit(fr(ccLayout.toggle[i]), ACTION_WARMTH_TOGGLE, 0, kTouch);
      continue;
    }
    frame.hit(fr(ccLayout.track[i]), static_cast<fui::ActionId>(sliders[i]), 0, kTouch | fui::InputDrag);
    frame.hit(fr(ccLayout.minus[i]), static_cast<fui::ActionId>(steps[i]), -LIGHT_STEP, kTouch);
    frame.hit(fr(ccLayout.plus[i]), static_cast<fui::ActionId>(steps[i]), LIGHT_STEP, kTouch);
    if (ccLayout.toggle[i].width > 0) {
      frame.hit(fr(ccLayout.toggle[i]), static_cast<fui::ActionId>(toggles[i]), 0, kTouch);
    }
  }
  state.tileOn[BaseTheme::CC_TILE_INVERTED] = SETTINGS.screenInverted != 0;
  state.tileOn[BaseTheme::CC_TILE_BLUETOOTH] = SETTINGS.ble.enabled != 0;
  for (int i = 0; i < spec.tileCount; ++i) {
    if (!spec.tileTap[i]) continue;
    frame.hit(fr(ccLayout.tile[i]), ACTION_TILE, static_cast<int16_t>(kThemedTile[i]), kTouch);
  }
  GUI.drawControlCenter(renderer, spec, ccLayout, state, !veiled);
#if CROSSPOINT_GRAY_UI
  // The veil lives in the gray ink, which a non-gray frame discards.
  veiled = renderer.isGrayFrame();
#else
  // The dots stay in the frame. Drawing them again after Invert colors would wipe the page.
  veiled = true;
#endif
}

void FrontlightPanelActivity::buildPanelScreen(UiScreen& screen) {
  if (GUI.hasControlCenter()) {
    buildThemedPanel(screen);
    return;
  }
  const auto& theme = screen.theme();

  // Sheet chrome first: the card body, the 2px rule along its bottom edge, and
  // the grabber on the edge the sheet is dragged from. Screen::sheet() also
  // clamps the content area to the sheet, so every band below lays out inside
  // it. (No header: the panel is a floating card, and its own grabber says
  // what it is.)
  fui::SheetProps sheetProps;
  // Keep equal padding above and below the grabber.
  sheetProps.grabberMargin = static_cast<int16_t>(theme.spaceLg + theme.spaceMd);
  sheetProps.grabberInset = sheetProps.grabberMargin;
  screen.sheet(sheetProps, static_cast<int16_t>(panelBottom));
  screen.insetContent(fui::Insets{0, kPanelSideMargin, 0, kPanelSideMargin});

  // Reuse the exact battery renderer and header rectangle used by Home. Call
  // the base implementation directly because RoundedRaff suppresses its
  // untitled Home header.
  {
    const auto& metrics = UITheme::getInstance().getMetrics();
    screen.spacer(theme.spaceMd);
    const int16_t bandH = std::max<int16_t>(static_cast<int16_t>(metrics.batteryHeight),
                                            screen.target().lineHeight(theme.smallText.font));
    screen.takeTop(bandH, theme.spaceMd);
    UITheme::getInstance().getTheme().BaseTheme::drawHeader(
        renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.homeTopPadding - metrics.topPadding},
        nullptr);
  }

  if (Frontlight.present()) {
    addSliderRow(screen, tr(STR_BRIGHTNESS), shownBrightness(), ACTION_BRIGHTNESS, ACTION_BRIGHTNESS_STEP,
                 /*showToggle=*/!slideSwitchOwnsLight());
    if (Frontlight.hasColorTemperature()) {
      addSliderRow(screen, tr(STR_WARMTH), warmth, ACTION_WARMTH, ACTION_WARMTH_STEP, /*showToggle=*/false);
    }
    screen.spacer(theme.spaceSm);
  }

  // Match the reader toolbar's equal icon slots; the full slot is the touch target.
  if (mappedInput.hasTouch()) {
    const int tileCount = bleturner::status().compiledIn ? kTileCount : kTileCount - 1;
    const fui::BitmapRef icons[kTileCount] = {
        fui::bitmapFromIcon(icon_moon_32), fui::bitmapFromIcon(icon_refresh_cw_32),
        fui::bitmapFromIcon(icon_reader_text_24), fui::bitmapFromIcon(icon_pointer_32),
        fui::bitmapFromIcon(SETTINGS.ble.enabled ? icon_bluetooth_32 : icon_bluetooth_off_32)};
    const bool enabled[kTileCount] = {SETTINGS.screenInverted != 0, false, false,
                                      SETTINGS.touchReaderControls != CrossPointSettings::TOUCH_READER_OFF,
                                      SETTINGS.ble.enabled != 0};
    static constexpr fui::Rotation rotations[] = {fui::Rotation::None, fui::Rotation::CCW90, fui::Rotation::R180,
                                                  fui::Rotation::CW90};
    // The underline rotates around the same 32px square as the toolbar's T.
    static constexpr fui::Rect underlines[] = {{4, 29, 24, 3}, {29, 4, 3, 24}, {4, 0, 24, 3}, {0, 4, 3, 24}};
    // The panel inherits the current screen rotation until the reader resumes.
    constexpr int orientationCount = CrossPointSettings::ORIENTATION_COUNT;
    const int preview = (SETTINGS.orientation + orientationCount - renderer.getOrientation()) % orientationCount;
    const fui::Rect row = screen.takeTop(kQuickControlSize);
    const fui::Paint ink = fui::Paint::solid(fui::Color::Black);
    for (int id = 0; id < tileCount; ++id) {
      const int16_t left = static_cast<int16_t>(row.x + row.width * id / tileCount);
      const int16_t right = static_cast<int16_t>(row.x + row.width * (id + 1) / tileCount);
      const fui::Rect slot{left, row.y, static_cast<int16_t>(right - left), row.height};
      const fui::Rect control{static_cast<int16_t>(slot.x + (slot.width - kQuickControlSize) / 2), row.y,
                              kQuickControlSize, kQuickControlSize};
      if (enabled[id]) {
        screen.target().fill(control, ink, theme.controlRadius);
      } else {
        screen.target().stroke(control, ink, 2, theme.controlRadius);
      }
      const fui::Rect iconRect{static_cast<int16_t>(control.x + (control.width - kQuickIconSize) / 2),
                               static_cast<int16_t>(control.y + (control.height - kQuickIconSize) / 2), kQuickIconSize,
                               kQuickIconSize};
      const fui::Paint foreground = fui::Paint::solid(enabled[id] ? fui::Color::White : fui::Color::Black);
      screen.target().bitmap(iconRect, icons[id], fui::BitmapMode::Center, foreground,
                             id == 2 ? rotations[preview] : fui::Rotation::None);
      if (id == 2) {
        const auto& line = underlines[preview];
        screen.target().fill(fui::Rect{static_cast<int16_t>(iconRect.x + line.x),
                                       static_cast<int16_t>(iconRect.y + line.y), line.width, line.height},
                             ink);
      }
      // A tile whose function the slide switch owns shows its state but takes no tap.
      const bool switchOwned = (id == 0 && slideSwitchOwns(CrossPointSettings::SLIDE_SWITCH_NIGHT_MODE)) ||
                               (id == 3 && slideSwitchOwns(CrossPointSettings::SLIDE_SWITCH_TOUCH_CONTROLS));
      if (!switchOwned) screen.frame().hit(slot, ACTION_TILE, static_cast<int16_t>(id), fui::InputTouch);
    }
  }
}

void FrontlightPanelActivity::render(RenderLock&&) {
  if (GUI.hasControlCenter()) {
    GUI.layoutControlCenter(renderer, controlCenterSpec(), ccLayout);
    panelBottom = ccLayout.bottom;
  } else {
    panelBottom = computePanelBottom();
  }

  // fui::sheet draws the card body, its bottom rule, and the grabber during
  // renderUi(); the battery band at the card's top is part of the screen build.
  renderUi();

  // A tile that rewrote the whole frame (night mode) re-drives every pixel
  // once; ordinary repaints stay on the fast path. HALF: strong enough to
  // flip the whole frame's polarity without the FULL waveform's blackout
  // flash. Any faint residue clears with the next scheduled clean refresh
  // (or the generic panel's refresh tile).
  renderer.displayBuffer(cleanRefreshPending ? HalDisplay::HALF_REFRESH : HalDisplay::FAST_REFRESH);
  cleanRefreshPending = false;
}
