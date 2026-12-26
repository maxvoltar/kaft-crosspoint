#pragma once

// ESP.restart() with an RTC_NOINIT flag that survives the reboot, so setup()
// skips the boot splash and routes straight to a destination. Used to clear
// heap fragmentation accumulated during a wifi session. The live frontlight
// state rides along in the same flag so the reboot is invisible: the light
// comes back exactly as it was, regardless of the Restore Light on Wake
// preference.

// Set by the frontlight panel's sleep tile; main.cpp's loop() then sleeps.
extern bool deviceSleepRequested;

void silentRestart();                // home screen
void silentRestartToReader();        // currently-open EPUB (APP_STATE.openEpubPath)
// Settings > Network. networkSaved: the status row says so once the screen is back.
void silentRestartToSettings(bool networkSaved = false);
void silentRestartToSettingsList();   // Settings root list
void silentRestartToClockSettings();  // Settings > General > Clock
// Reboot into the File Transfer > Join Network flow on a pristine heap, so the
// WiFi + TLS working set has the contiguous RAM it needs on tight boards. A
// no-op on touch boards (a soft reset would cycle their externally-powered
// rails); the caller then proceeds without a reboot.
void silentRestartToJoinNetwork();

// Reboots immediately after an activity releases exclusive raw storage. The
// RTC target ensures setup() lands on Home instead of resuming a reader.
void restartToHomeAfterStorageHandoff();
