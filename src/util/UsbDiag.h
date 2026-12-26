#pragma once

// TEST BUILD ONLY: writes what the Plus sees of the USB cable to /usb-log.txt.
namespace usbdiag {
void tick();
// Sends /usb-log.txt over serial (CMD:USBLOG).
void dump();
}
