#include "UsbDiag.h"

#if FREEINK_DEVICE_METALIO_EINK4_PLUS

#include <Arduino.h>
#include <HWCDC.h>
#include <HalGPIO.h>
#include <HalStorage.h>
#include <I2cBusLock.h>
#include <Logging.h>
#include <MetalioEInk4PlusBoard.h>
#include <Wire.h>
#include <esp_system.h>
#include <hal/usb_serial_jtag_ll.h>

namespace {
constexpr uint8_t CHARGER = 0x6B;
constexpr uint8_t GAUGE = 0x55;
constexpr uint8_t FIRST_REG = 0x14;
constexpr int REG_COUNT = 12;  // 0x14..0x1F: settings, then status and fault
constexpr unsigned long HEARTBEAT_MS = 60000;
constexpr const char* LOG_FILE = "/usb-log.txt";

bool readBytes(uint8_t addr, uint8_t reg, uint8_t* out, int count) {
  const freeink::I2cBusLock lock;
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(addr, static_cast<uint8_t>(count), static_cast<uint8_t>(true)) != count) return false;
  for (int i = 0; i < count; ++i) out[i] = static_cast<uint8_t>(Wire.read());
  return true;
}

bool writeByte(uint8_t addr, uint8_t reg, uint8_t value) {
  const freeink::I2cBusLock lock;
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

// Takes the USB data lines off the port, or puts them back. A running board pulls D+ up to 3.3 V even
// with no cable; through the port's protection diodes that can put voltage on the power line, and a
// USB-C source only switches its power on when that line is empty.
void connectUsbLines(bool on) {
  if (on) {
    usb_serial_jtag_ll_phy_disable_pull_override();
    usb_serial_jtag_ll_phy_enable_pad(true);
    return;
  }
  const usb_serial_jtag_pull_override_vals_t noPulls = {.dp_pu = 0, .dm_pu = 0, .dp_pd = 0, .dm_pd = 0};
  usb_serial_jtag_ll_phy_enable_pull_override(&noPulls);
  usb_serial_jtag_ll_phy_enable_pad(false);
}

void append(const char* line) {
  LOG_INF("USBDIAG", "%s", line);
  HalFile file = Storage.open(LOG_FILE, O_WRONLY | O_CREAT | O_APPEND);
  if (!file) return;
  file.write(reinterpret_cast<const uint8_t*>(line), strlen(line));
  file.close();
}
}  // namespace

void usbdiag::tick() {
  static unsigned long lastRead = 0;
  static unsigned long lastLine = 0;
  static uint32_t lastState = UINT32_MAX;
  static bool linesOn = true;
  static unsigned long noPowerSince = 0;
  static int extraLines = 0;  // logged each second for a while after a switch
  const unsigned long now = millis();
  if (lastState != UINT32_MAX && now - lastRead < 1000) return;
  lastRead = now;

  char line[256];
  if (lastState == UINT32_MAX) {
    // Only USB drive mode drives the USB switch, so this shows where the board leaves it.
    pinMode(freeink::metalioplus::USB_SWITCH_GPIO, INPUT);
    snprintf(line, sizeof(line), "\n# start %s: reset %d\n", CROSSPOINT_VERSION, static_cast<int>(esp_reset_reason()));
    append(line);
  }

  uint8_t reg[REG_COUNT] = {};
  uint8_t cur[2] = {};
  const bool chargerOk = readBytes(CHARGER, FIRST_REG, reg, REG_COUNT);
  const bool gaugeOk = readBytes(GAUGE, 0x0C, cur, 2);
  const int current = static_cast<int16_t>(cur[0] | (cur[1] << 8));
  const uint8_t status = reg[0x1E - FIRST_REG];
  const uint8_t fault = reg[0x1F - FIRST_REG];
  // The port's voltage, as on the BQ25620 this charger's registers match: the last one-shot
  // measurement (bits 14:2, 3.97 mV each), then start the next one.
  uint8_t adc[2] = {};
  const bool adcOk = readBytes(CHARGER, 0x2C, adc, 2) && writeByte(CHARGER, 0x26, 0xC0);
  const unsigned adcRaw = adc[0] | (adc[1] << 8);
  const unsigned portMv = ((adcRaw >> 2) & 0x1FFF) * 397 / 100;

  // The candidate fix: no power for 5 s takes the data lines off the port, power puts them back.
  const char* did = "";
  const bool power = !chargerOk || (fault & 0x80) == 0;  // an unread charger changes nothing for good
  if (power) {
    noPowerSince = 0;
    if (!linesOn || lastState == UINT32_MAX) {
      connectUsbLines(true);
      if (!linesOn) did = " -> USB lines on";
      linesOn = true;
    }
  } else if (noPowerSince == 0) {
    noPowerSince = now;
  } else if (linesOn && now - noPowerSince >= 5000) {
    connectUsbLines(false);
    linesOn = false;
    did = " -> USB lines off";
  }
  if (*did != 0) extraLines = 10;
  const bool host = HWCDC::isPlugged();
  const bool shown = gpio.isUsbConnected();

  const bool toSerial = digitalRead(freeink::metalioplus::USB_SWITCH_GPIO) == HIGH;

  const uint32_t state = (toSerial ? 32u : 0) | (chargerOk ? 1u : 0) | (gaugeOk ? 2u : 0) | (host ? 4u : 0) | (shown ? 8u : 0) |
                         (current > 0 ? 16u : 0) | (static_cast<uint32_t>(status) << 8) |
                         (static_cast<uint32_t>(fault) << 16);
  const bool extra = extraLines > 0;
  if (extra) --extraLines;
  if (state == lastState && !extra && now - lastLine < HEARTBEAT_MS) return;
  lastState = state;
  lastLine = now;
  int n = snprintf(line, sizeof(line), "%lus bolt %d, mac %d, switch %d, charger %s", now / 1000, shown, host, toSerial,
                   chargerOk ? "" : "no answer ");
  for (int i = 0; i < REG_COUNT; ++i) n += snprintf(line + n, sizeof(line) - n, "%02X ", reg[i]);
  snprintf(line + n, sizeof(line) - n, "current %d%s, port %u mV (%04X%s), lines %d, cpu %lu%s\n", current,
           gaugeOk ? "" : "?", portMv, adcRaw, adcOk ? "" : "?", linesOn,
           static_cast<unsigned long>(getCpuFrequencyMhz()), did);
  append(line);
}

void usbdiag::dump() {
  HalFile file = Storage.open(LOG_FILE, O_RDONLY);
  logSerial.print("USBLOG_START\n");
  uint8_t buf[64];  // small pieces: a full serial buffer drops what does not fit
  int n = 0;
  while (file && (n = file.read(buf, sizeof(buf))) > 0) {
    logSerial.write(buf, n);
    logSerial.flush();
    delay(5);
  }
  logSerial.print("\nUSBLOG_END\n");
}

#else

void usbdiag::tick() {}
void usbdiag::dump() {}

#endif
