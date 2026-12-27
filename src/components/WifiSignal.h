#pragma once

#include <cstdint>

// Strength of a Wi-Fi signal as the Wi-Fi icon shows it: each step down turns one more part of the
// icon gray (Figma wifi-100, -66, -33, -00).
enum class WifiSignal : uint8_t { Full, TwoParts, OnePart, None };

constexpr WifiSignal wifiSignal(const int32_t rssiDbm) {
  if (rssiDbm >= -60) return WifiSignal::Full;
  if (rssiDbm >= -70) return WifiSignal::TwoParts;
  if (rssiDbm >= -80) return WifiSignal::OnePart;
  return WifiSignal::None;
}
