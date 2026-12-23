// Gray UI frames on a four-tone panel (X4 Pro): each 16-level gray frame is
// shown in the panel's four tones, by one pass or a Direct frame. Kept apart
// from GfxRenderer.cpp so the X4 Pro's display work and the 16-level panels'
// (Metalio E-Ink4-Plus) do not touch the same file.
#include <cstring>

#include "GfxRenderer.h"

#if CROSSPOINT_GRAY_UI
namespace {
// Nearest of white, light gray, dark gray, black (inks 0, 5, 10, 15). Kaft's
// lightest grays (inks 1, 2) round to white; set the first threshold to 1 to
// show them as light gray.
constexpr int gray4Tone(const int ink) { return ink < 3 ? 0 : ink < 8 ? 1 : ink < 13 ? 2 : 3; }
// Absolute plane bits (LSB, MSB) of a tone: black 00, dark 10, light 01, white 11.
constexpr bool gray4AbsoluteLsb(const int tone) { return tone == 0 || tone == 2; }
constexpr bool gray4AbsoluteMsb(const int tone) { return tone == 0 || tone == 1; }
// Each ink level's absolute plane bits: bit 0 LSB, bit 1 MSB. A pixel that
// follows the framebuffer has none: it takes the framebuffer's bit instead.
struct Gray4Bits {
  uint8_t bits[256] = {};
  constexpr Gray4Bits() {
    for (int level = 0; level < 256; ++level) {
      if (level == 0xFF) continue;  // GRAY_FOLLOWS_FB
      const int tone = gray4Tone(level);
      bits[level] = static_cast<uint8_t>((gray4AbsoluteLsb(tone) ? 1 : 0) | (gray4AbsoluteMsb(tone) ? 2 : 0));
    }
  }
};
constexpr Gray4Bits kGray4Bits;
}  // namespace

void GfxRenderer::writeGray4Planes(Gray4Change* const change) const {
  uint8_t* const lsbPlane = grayImage_ + frameBufferSize;
  uint8_t* const msbPlane = lsbPlane + frameBufferSize;
  if (change) *change = {};
  static constexpr uint64_t kAllFollow = 0x0101010101010101ULL * GRAY_FOLLOWS_FB;
  static_assert(GRAY_FOLLOWS_FB == 0xFF, "kGray4Bits leaves 0xFF empty");
  for (int py = 0; py < panelHeight; ++py) {
    const uint8_t* inkRow = grayInk_ + static_cast<size_t>(py) * panelWidth;
    const size_t rowByte = static_cast<size_t>(py) * panelWidthBytes;
    for (int px = 0; px < panelWidth; px += 8) {
      const size_t index = rowByte + (px >> 3);
      const uint8_t fb = frameBuffer[index];
      uint64_t ink;
      memcpy(&ink, inkRow + px, 8);
      // Plain black and white: white is 11 and black 00, so both planes equal
      // the framebuffer byte.
      uint8_t lsb = fb;
      uint8_t msb = fb;
      if (ink != kAllFollow) {
        // As grayUnder: a pixel that follows the framebuffer is white or black.
        // Kaft's lightest grays round to white: see gray4Tone.
        unsigned grayLsb = 0, grayMsb = 0, follow = 0;
        for (int k = 0; k < 8; ++k) {
          const uint8_t level = inkRow[px + k];
          const unsigned bits = kGray4Bits.bits[level];
          grayLsb = (grayLsb << 1) | (bits & 1);
          grayMsb = (grayMsb << 1) | (bits >> 1);
          follow = (follow << 1) | (level == GRAY_FOLLOWS_FB ? 1 : 0);
        }
        lsb = static_cast<uint8_t>(grayLsb | (fb & follow));
        msb = static_cast<uint8_t>(grayMsb | (fb & follow));
      }
      if (change) {
        // The S3 has no popcount instruction: count only bytes that changed.
        const unsigned diff = static_cast<unsigned>((lsb ^ lsbPlane[index]) | (msb ^ msbPlane[index]));
        if (diff != 0) {
          change->changed += __builtin_popcount(diff);
          // MSB clear is black or dark gray; set is white or light gray.
          const unsigned light = static_cast<unsigned>(msb & ~msbPlane[index]);
          if (light != 0) change->lightened += __builtin_popcount(light);
        }
      }
      lsbPlane[index] = lsb;
      msbPlane[index] = msb;
    }
  }
}

#if CROSSPOINT_GRAY_UI_4TONE
bool GfxRenderer::scrollSettleDue(const unsigned long now) const {
  // Tune here: how long after the last scroll step the clean-up frame comes.
  static constexpr unsigned long kScrollSettleMs = 1200;
  return scrollGhost_ && !settleFrame_ && now - lastScrollFrameMs_ >= kScrollSettleMs;
}
#endif

bool GfxRenderer::displayGray4Frame(const HalDisplay::RefreshMode refreshMode) const {
  // grayImage_ (panel pixels / 2 bytes) holds the saved framebuffer and both
  // gray planes: 3 x 1/8 byte per pixel.
  const bool grays = display.grayscaleCapabilities(HalDisplay::GrayscaleMode::Overlay).supported();
  // Direct paints all four tones in one clean pass from whatever was on screen,
  // but drives every pixel through black and white: a full-screen flash. The
  // overlay path lightens grays over a differential B/W base: no flash, but a
  // large change leaves a ghost of the old screen in gray areas. So Direct is
  // for a new screen, the overlay path for a small change on the same one.
  // Where the panel has a one-pass waveform (X4 Pro), it takes the overlay
  // path's place for every change, and ghostDebt_ decides when to take Direct.
  bool direct = grays && display.grayscaleCapabilities(HalDisplay::GrayscaleMode::Direct).supported();
  uint8_t* const saved = grayImage_;
  uint8_t* const lsb = saved + frameBufferSize;
  uint8_t* const msb = lsb + frameBufferSize;
#if CROSSPOINT_GRAY_UI_4TONE
  // A scroll mark belongs to this frame only, whichever way it is shown.
  const bool scroll = scrollFrame_.exchange(false);
  const bool hadFrame = gray4FrameValid_;
  // Only a fast refresh can take the overlay path, so only it needs the compare.
  const bool compare = direct && hadFrame && refreshMode == HalDisplay::FAST_REFRESH;
  Gray4Change change;
  writeGray4Planes(compare ? &change : nullptr);
  if (direct) {
    // The overlay path takes a change on few enough pixels.
    static constexpr uint32_t kDirectChangedPixelsPercent = 26;
    const uint32_t panelPixels = static_cast<uint32_t>(panelWidth) * panelHeight;
    const bool small = compare && change.changed <= panelPixels * kDirectChangedPixelsPercent / 100;
    const bool unchanged = compare && change.changed == 0;
    // One pass changes any fast frame without a flash, but leaves a faint ghost
    // where black or dark gray turns light. Once enough has built up, a Direct
    // frame (a full flash) clears it all, as e-readers flash every few pages.
    static constexpr uint32_t kGhostDebtPercent = 20;
    const uint32_t maxGhostDebt = panelPixels * kGhostDebtPercent / 100;
    const uint32_t ghostBudget = maxGhostDebt > ghostDebt_ ? maxGhostDebt - ghostDebt_ : 0;
    const bool onePass =
        display.grayscaleCapabilities(HalDisplay::GrayscaleMode::Overlay).base == HalDisplay::GrayscaleBase::Combined;
    if (settleFrame_.exchange(false)) {
      // Clean up after scrolling: one Direct frame.
    } else if (refreshMode == HalDisplay::FAST_REFRESH &&
               (onePass ? compare && (change.lightened <= ghostBudget || scroll) : small || (scroll && hadFrame))) {
      direct = false;
      if (onePass) ghostDebt_ += change.lightened;
    }
    if (direct) {
      scrollGhost_ = false;
      ghostDebt_ = 0;
    } else if (onePass) {
      // A scroll step never flashes: past the ghost limit, one Direct frame
      // follows once scrolling stops (scrollSettleDue).
      if (scroll && ghostDebt_ > maxGhostDebt) {
        lastScrollFrameMs_ = millis();  // before the flag: scrollSettleDue reads both
        scrollGhost_ = true;
      }
    } else if (scroll) {
      lastScrollFrameMs_ = millis();
      scrollGhost_ = true;
    }
    // The panel already shows this frame, which the planes still hold.
    if (!direct && unchanged) return true;
  }
#else
  writeGray4Planes(nullptr);
#endif
  memcpy(saved, frameBuffer, frameBufferSize);
  for (uint32_t i = 0; i < frameBufferSize; ++i) {
    const uint8_t l = lsb[i];
    const uint8_t m = msb[i];
    // The base: white (11); without a gray pass (night mode), light gray (01)
    // goes to white and dark gray to black. A one-pass frame also shows dark
    // gray as black (SDK setUiOnePassGray).
    frameBuffer[i] = grays ? static_cast<uint8_t>(l & m) : m;
    if (!direct) {
      // Overlay encoding: dark gray is LSB and MSB, light gray MSB only.
      lsb[i] = static_cast<uint8_t>(l & ~m);
      msb[i] = static_cast<uint8_t>(l ^ m);
    }
  }
  if (direct) {
    // The planes are in the absolute encoding, which the overlay pass would misread.
    if (display.displayGrayscaleBase(HalDisplay::GrayscaleMode::Direct, refreshMode)) {
      display.copyGrayscaleLsbBuffers(lsb);
      display.copyGrayscaleMsbBuffers(msb);
      display.displayGrayBuffer(fadingFix);
#if CROSSPOINT_GRAY_UI_4TONE
      gray4FrameValid_ = true;
#endif
    } else {
      forgetGray4Frame();
      display.displayBuffer(refreshMode, fadingFix);
    }
  } else if (grays) {
    // Overlay encoding: the base shows every gray as black, then the pass
    // lightens dark gray (LSB and MSB) and light gray (MSB only).
    display.displayGrayscaleBase(refreshMode);
    display.copyGrayscaleLsbBuffers(lsb);
    display.copyGrayscaleMsbBuffers(msb);
    display.displayGrayBuffer(fadingFix);
    display.cleanupGrayscaleBuffers(frameBuffer);
#if CROSSPOINT_GRAY_UI_4TONE
    // Keep a canonical absolute copy for the next changed-area comparison.
    for (uint32_t i = 0; i < frameBufferSize; ++i) {
      const uint8_t overlayLsb = lsb[i];
      lsb[i] = static_cast<uint8_t>(frameBuffer[i] | overlayLsb);
      msb[i] = static_cast<uint8_t>(frameBuffer[i] | (msb[i] & ~overlayLsb));
    }
    gray4FrameValid_ = true;
#endif
  } else {
    forgetGray4Frame();
    display.displayBuffer(refreshMode, fadingFix);
  }
  memcpy(frameBuffer, saved, frameBufferSize);
  return true;
}
#endif  // CROSSPOINT_GRAY_UI

bool GfxRenderer::cleanGray4ToWhite() const {
#if CROSSPOINT_GRAY_UI_4TONE
  if (!frameBuffer || !grayImage_ || !display.grayscaleCapabilities(HalDisplay::GrayscaleMode::Direct).supported()) {
    return false;
  }
  uint8_t* const saved = grayImage_;
  uint8_t* const lsb = saved + frameBufferSize;
  uint8_t* const msb = lsb + frameBufferSize;
  memcpy(saved, frameBuffer, frameBufferSize);
  // White is 11 in both absolute planes and the base.
  memset(frameBuffer, 0xFF, frameBufferSize);
  memset(lsb, 0xFF, frameBufferSize);
  memset(msb, 0xFF, frameBufferSize);
  const bool shown = display.displayGrayscaleBase(HalDisplay::GrayscaleMode::Direct, HalDisplay::FULL_REFRESH);
  if (shown) {
    display.copyGrayscaleLsbBuffers(lsb);
    display.copyGrayscaleMsbBuffers(msb);
    display.displayGrayBuffer(fadingFix);
  }
  memcpy(frameBuffer, saved, frameBufferSize);
  forgetGray4Frame();
  return shown;
#else
  return false;
#endif
}
