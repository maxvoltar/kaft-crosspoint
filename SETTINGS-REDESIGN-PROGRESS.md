# Settings redesign: progress note (temporary, delete before merge)

Figma: file UqA1GqkJgcLfs31Yyye0Y7, section 328:73153. Coordinator session:
local_96f8be7a-49c7-4ab5-9088-421cf850f7ac. Nothing committed or flashed yet.

## Owner answers (2026-12-10)
1. Auto warmth: build it (schedule over the evening, RTC, 6-row screen). Report what a manual slider move does.
2a. Clear reading cache stays in System after About.
2b. Library: remove rows of the three old options if they no longer do anything visible; keep hidden (and report) if they still do something real.
2c. UI font opens a screen: Font, Size, Text weight (each a value row -> choice screen).
2d. Sleep screen opens a screen: Show, Cover fit, Cover filter.
3. Battery: value row with all 3 choices (radio screen), not a toggle.
4. Refresh library: plain row with secondary label "Tap to refresh".
5. Plugins count = installed plugins. 6. File browser frames in scope.
At the end: list every difference from the Figma frames.

## Done (uncommitted, in this worktree)
- Icons: settings-*.svg, file-*.svg in assets/kaft/icons, make_screen_art.py entries.
- Kaft rows: toggle support (ListRowSpec::toggle), wide button hook (drawWideButton),
  UiListActivity::rowValueMedium.
- SettingsListActivity: designed root (icons, Plugins count, version at bottom).
- SettingsActivity: themed rows, toggles, radio choice screens (ButtonChoiceActivity, now
  with string labels), paging, System "Check for updates" button, groups UiFont /
  SleepScreen / Haptic, values for every row.

- Owner answers 2b, 3, 4 applied. File browser icons + medium values. Auto warmth
  (src/util/AutoWarmth.*, main.cpp hooks, 6 keys, Display > Auto warmth screen).
- THEME-NOTES "Settings screens" section. Batch 1 builds (78.1% flash).
- 4 haiku reviews dispatched on scratchpad batch1.diff (packet.md).

- Review findings fixed (panel warmth save, quick-resume flags, update button predicate,
  am/pm strings, README/docs). Follow-up review clean. Build OK (78.1%).
- Batch 1 reported to coordinator; report in the shared notes folder
  (settings-redesign-batch1.md). Waiting for flash/commit go-ahead.

## To do
- Batch 2: restyle the remaining sub-screens (Clock, Keyboard layouts, Language, About,
  OTA, SD firmware, Clear cache, Bluetooth, CrossPoint sync, OPDS list, Time to sleep,
  Button options on/off rows -> toggles).
