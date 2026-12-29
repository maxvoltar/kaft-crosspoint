#include "SleepClock.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalDisplay.h>
#include <Logging.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <vector>

#include "CrossPointSettings.h"

// The book's cover inside the digits: 16 levels on the Plus, four dithered tones on the X4 Pro.
#if CROSSPOINT_GRAY_UI && (FREEINK_DEVICE_X4PRO || (FREEINK_DEVICE_METALIO_EINK4_PLUS && !defined(SIMULATOR)))
#include <BitmapHelpers.h>
#include <HalStorage.h>
#include <esp_heap_caps.h>
#define SLEEP_CLOCK_COVER 1
#else
#define SLEEP_CLOCK_COVER 0
#endif

#if KAFT_SLEEP_CLOCK && !defined(SIMULATOR)
#include <BoardConfig.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <XteinkDetect.h>
#include <esp_sleep.h>
#if FREEINK_DEVICE_METALIO_EINK4_PLUS
#include <MetalioEInk4PlusBoard.h>
namespace freeink {
// EpdiyDriver.cpp
void epdiyGc16AreaNextFrame(int x, int y, int width, int height);
void epdiyGlassGray16(const uint8_t* levels);
}  // namespace freeink
#endif
#define SLEEP_CLOCK_WAKES 1
#else
#define SLEEP_CLOCK_WAKES 0
#endif

#if SLEEP_CLOCK_WAKES
extern GfxRenderer renderer;  // main.cpp
#endif

namespace sleepclock {
namespace {

constexpr uint32_t MAGIC = 0x4B434C33;  // "KCL3"

// What is on the glass, for the wakes. Kept in RTC memory through deep sleep.
struct State {
  uint32_t magic;
  uint8_t shown[4];  // digits: hours (tens, ones), minutes (tens, ones)
  uint8_t dark;
  uint8_t twelveHour;
  uint8_t orientation;
  uint8_t cover;      // the book's cover inside the digits (a copy of it is on the card)
  uint8_t insets[4];  // Screen offset at bedtime, panel px: top, right, bottom, left
  int8_t fullHour;    // hour of the last full refresh: once an hour, against ghosting
  char tz[48];
};
#if SLEEP_CLOCK_WAKES
RTC_DATA_ATTR State state;
#else
State state;
#endif

// --- The digits --------------------------------------------------------------------------------
// The same shapes as Kaft for KOReader's clockdigits.lua, on a grid three units wide, with
// strokes STROKE units thick (KOReader: 1). In the design a digit is seven units tall; any other
// height stretches the line a stroke follows, while its thickness and its round corners stay the
// same.

struct Corner {
  float x, y, r;  // r: corner radius in units
};
using Outline = std::vector<Corner>;
struct Pt {
  float x, y;
};

constexpr float S = 0.25f, L = 1.0f;  // corner radii: small and large
constexpr float kPi = 3.14159265f;
constexpr float STROKE = 1.1f;
constexpr float IN_L = STROKE, IN_R = 3 - STROKE;  // the inner edges of the left and right strokes

// The waist of 3 and 8 as three curves: how deep, how far along
constexpr float WAIST[3][8] = {
    {0, 0, 0, 0.1309f, 0.0259f, 0.2556f, 0.0721f, 0.3699f},
    {0.0721f, 0.3699f, 0.1057f, 0.4530f, 0.1057f, 0.5470f, 0.0721f, 0.6301f},
    {0.0721f, 0.6301f, 0.0259f, 0.7444f, 0, 0.8691f, 0, 1},
};

void waist(Outline& points, float x, float side, float from, float to) {
  constexpr int STEPS = 8;
  for (int c = 0; c < 3; ++c) {
    const float* k = WAIST[c];
    for (int i = c == 0 ? 0 : 1; i <= STEPS; ++i) {
      const float t = static_cast<float>(i) / STEPS;
      const float a = (1 - t) * (1 - t) * (1 - t), b = 3 * t * (1 - t) * (1 - t), d = 3 * t * t * (1 - t),
                  e = t * t * t;
      const float depth = a * k[0] + b * k[2] + d * k[4] + e * k[6];
      const float along = a * k[1] + b * k[3] + d * k[5] + e * k[7];
      points.push_back({x - side * depth, from + (to - from) * along, 0});
    }
  }
}

// Outlines of a digit h units tall.
std::vector<Outline> outlines(int digit, float h) {
  // Where a point on the stroke's line ends up
  const auto line = [h](float y) { return STROKE / 2 + (y - 0.5f) * (h - STROKE) / 6; };
  const float top = STROKE, bottom = h - STROKE;
  const float up = line(3.5f) - STROKE / 2, down = line(3.5f) + STROKE / 2;  // the bar in the middle
  const float high = line(2), low = line(5);                     // where hooks end
  // A slanted stroke from (x1, y1) to (x2, y2): the height of its right (+) and left (-) edge at x
  struct Slant {
    float x1, y1, slope, offset;
    float outer(float x) const { return y1 + (x - x1) * slope + offset; }
    float inner(float x) const { return y1 + (x - x1) * slope - offset; }
  };
  const auto slant = [](float x1, float y1, float x2, float y2) {
    const float slope = (y2 - y1) / (x2 - x1);
    return Slant{x1, y1, slope, STROKE / 2 * std::sqrt(1 + slope * slope)};
  };

  switch (digit) {
    case 0:
      return {{{0, 0, L}, {3, 0, L}, {3, h, L}, {0, h, L}},
              {{IN_L, top, S}, {IN_R, top, S}, {IN_R, bottom, S}, {IN_L, bottom, S}}};
    case 1:
      return {{{0, 0, S},
               {1.5f + STROKE / 2, 0, 0.5f},
               {1.5f + STROKE / 2, bottom, S},
               {3, bottom, S},
               {3, h, S},
               {0, h, S},
               {0, bottom, S},
               {1.5f - STROKE / 2, bottom, S},
               {1.5f - STROKE / 2, top, S},
               {0, top, S}}};
    case 2: {
      const Slant s = slant(3 - STROKE / 2, line(3), STROKE / 2, line(4.5f));
      return {{{0, 0, L},
               {3, 0, L},
               {3, s.outer(3), L},
               {IN_L, s.outer(IN_L), S},
               {IN_L, bottom, S},
               {3, bottom, S},
               {3, h, S},
               {0, h, 0.5f},
               {0, s.inner(0), L},
               {IN_R, s.inner(IN_R), S},
               {IN_R, top, S},
               {IN_L, top, S},
               {IN_L, high, S},
               {0, high, S}}};
    }
    case 3: {
      Outline points = {{0, 0, L}, {3, 0, L}};
      waist(points, 3, 1, up, down);
      for (const Corner& p : {Corner{3, h, L}, Corner{0, h, L}, Corner{0, low, S}, Corner{IN_L, low, S},
                              Corner{IN_L, bottom, S}, Corner{IN_R, bottom, S}, Corner{IN_R, down, S},
                              Corner{IN_L, down, S}, Corner{IN_L, up, S}, Corner{IN_R, up, S}, Corner{IN_R, top, S},
                              Corner{IN_L, top, S}, Corner{IN_L, high, S}, Corner{0, high, S}}) {
        points.push_back(p);
      }
      return {points};
    }
    case 4:
      return {{{0, 0, S},
               {IN_L, 0, S},
               {IN_L, up, S},
               {IN_R, up, S},
               {IN_R, 0, S},
               {3, 0, S},
               {3, h, S},
               {IN_R, h, S},
               {IN_R, down, S},
               {0, down, 0.5f}}};
    case 5:
      return {{{0, 0, 0.5f},
               {3, 0, S},
               {3, top, S},
               {IN_L, top, S},
               {IN_L, up, S},
               {3, up, L},
               {3, h, L},
               {0, h, L},
               {0, low, S},
               {IN_L, low, S},
               {IN_L, bottom, S},
               {IN_R, bottom, S},
               {IN_R, down, S},
               {0, down, 0.5f}}};
    case 6:
      return {{{0, 0, L},
               {3, 0, L},
               {3, high, S},
               {IN_R, high, S},
               {IN_R, top, S},
               {IN_L, top, S},
               {IN_L, up, S},
               {3, up, L},
               {3, h, L},
               {0, h, L}},
              {{IN_L, down, S}, {IN_R, down, S}, {IN_R, bottom, S}, {IN_L, bottom, S}}};
    case 7: {
      const Slant s = slant(3 - STROKE / 2, line(2), 1, line(5.5f));
      return {{{0, 0, S},
               {3, 0, 0.5f},
               {3, s.outer(3), L},
               {1 + STROKE / 2, s.outer(1 + STROKE / 2), S},
               {1 + STROKE / 2, h, S},
               {1 - STROKE / 2, h, S},
               {1 - STROKE / 2, s.inner(1 - STROKE / 2), L},
               {IN_R, s.inner(IN_R), S},
               {IN_R, top, S},
               {0, top, S}}};
    }
    case 8: {
      Outline points = {{0, 0, L}, {3, 0, L}};
      waist(points, 3, 1, up, down);
      points.push_back({3, h, L});
      points.push_back({0, h, L});
      waist(points, 0, -1, down, up);
      return {points,
              {{IN_L, top, S}, {IN_R, top, S}, {IN_R, up, S}, {IN_L, up, S}},
              {{IN_L, down, S}, {IN_R, down, S}, {IN_R, bottom, S}, {IN_L, bottom, S}}};
    }
    default:
      return {{{0, 0, L},
               {3, 0, L},
               {3, h, L},
               {0, h, L},
               {0, low, S},
               {IN_L, low, S},
               {IN_L, bottom, S},
               {IN_R, bottom, S},
               {IN_R, down, S},
               {0, down, L}},
              {{IN_L, top, S}, {IN_R, top, S}, {IN_R, up, S}, {IN_L, up, S}}};
  }
}

// Turns corners into arcs. Two corners that don't both fit on an edge shrink to share it.
std::vector<Pt> roundCorners(const Outline& points) {
  const size_t n = points.size();
  struct Info {
    float ax, ay, bx, by, next, turn, cut, after = 1, before = 1;
  };
  std::vector<Info> corners(n);
  for (size_t i = 0; i < n; ++i) {
    const Corner& p = points[i];
    const Corner& a = points[(i + n - 1) % n];
    const Corner& b = points[(i + 1) % n];
    float ax = a.x - p.x, ay = a.y - p.y, bx = b.x - p.x, by = b.y - p.y;
    const float la = std::sqrt(ax * ax + ay * ay), lb = std::sqrt(bx * bx + by * by);
    ax /= la;
    ay /= la;
    bx /= lb;
    by /= lb;
    const float turn = kPi - std::acos(std::max(-1.0f, std::min(1.0f, ax * bx + ay * by)));
    corners[i] = {ax, ay, bx, by, lb, turn, p.r * std::tan(turn / 2)};
  }
  for (size_t i = 0; i < n; ++i) {
    Info& c = corners[i];
    Info& d = corners[(i + 1) % n];
    const float share = c.cut + d.cut > c.next ? c.next / (c.cut + d.cut) : 1;
    c.after = share;
    d.before = share;
  }
  std::vector<Pt> out;
  out.reserve(n * 25);
  for (size_t i = 0; i < n; ++i) {
    const Info& c = corners[i];
    const float x = points[i].x, y = points[i].y;
    const float cut = c.cut * std::min(c.after, c.before);
    if (cut < 1e-6f) {
      out.push_back({x, y});
      continue;
    }
    const float radius = cut / std::tan(c.turn / 2);
    const float mx = c.ax + c.bx, my = c.ay + c.by;
    const float m = std::sqrt(mx * mx + my * my);
    const float far = radius / std::cos(c.turn / 2);
    const float cx = x + mx / m * far, cy = y + my / m * far;
    const float from = std::atan2(y + c.ay * cut - cy, x + c.ax * cut - cx);
    float sweep = std::atan2(y + c.by * cut - cy, x + c.bx * cut - cx) - from;
    if (sweep > kPi) {
      sweep -= 2 * kPi;
    } else if (sweep < -kPi) {
      sweep += 2 * kPi;
    }
    constexpr int STEPS = 24;
    for (int s = 0; s <= STEPS; ++s) {
      const float angle = from + sweep * s / STEPS;
      out.push_back({cx + radius * std::cos(angle), cy + radius * std::sin(angle)});
    }
  }
  return out;
}

// One edge of an outline in pixels: from y0 to y1, x at y0 and its change per row.
struct Edge {
  float y0, y1, x0, dx;
};

// The edges of a digit w by h pixels.
std::vector<Edge> digitEdges(int digit, int w, int h) {
  const float unit = static_cast<float>(w) / 3;
  std::vector<Edge> edges;
  for (const Outline& outline : outlines(digit, h / unit)) {
    const std::vector<Pt> points = roundCorners(outline);
    for (size_t i = 0; i < points.size(); ++i) {
      Pt a = points[i], b = points[(i + 1) % points.size()];
      if (a.y == b.y) continue;
      if (a.y > b.y) std::swap(a, b);
      edges.push_back({a.y * unit, b.y * unit, a.x * unit, (b.x - a.x) / (b.y - a.y)});
    }
  }
  return edges;
}

// --- The screen --------------------------------------------------------------------------------

// The design: 32 around and between the digits on a screen 556 wide. The digits sit in the part
// the case leaves visible (Screen offset); the paper still reaches the panel's edges.
struct Layout {
  int left, top, gap, digitW, digitH;
  int x(int i) const { return left + gap + (i % 2) * (digitW + gap); }
  int y(int i) const { return top + gap + (i / 2) * (digitH + gap); }
};

Layout layoutFor(int w, int h, const uint8_t insets[4]) {
  Layout l;
  l.top = insets[0];
  l.left = insets[3];
  w -= insets[1] + insets[3];
  h -= insets[0] + insets[2];
  l.gap = static_cast<int>(std::lround(w * 32.0 / 556));
  l.digitW = (w - 3 * l.gap) / 2;
  l.digitH = (h - 3 * l.gap) / 2;
  return l;
}

// The Screen offset in the current orientation, in panel px. Call inside a PhysicalScope.
void readInsets(const GfxRenderer& r, uint8_t insets[4]) {
  int v[4];
  r.getOrientedViewableTRBL(&v[0], &v[1], &v[2], &v[3]);
  for (int i = 0; i < 4; ++i) insets[i] = static_cast<uint8_t>(std::clamp(v[i], 0, 255));
}

// The panel's four tones, darkest first.
enum Tone : uint8_t { BLACK, DARK, LIGHT, WHITE };

// The lightness (0-255) from which a pixel takes each tone: halfway between how light the tones
// look on this panel. Without a gray pass every pixel is black or white.
struct Tones {
  int dark, light, white;
  bool grays;
};

Tones tonesFor(const GfxRenderer& r) {
#if FREEINK_DEVICE_METALIO_EINK4_PLUS
  // Black and white only on the Plus for now: a minute update rebuilds what the glass shows, and
  // EPDiy takes that as black and white.
  (void)r;
  return {128, 128, 128, false};
#endif
  if (!r.grayscaleCapabilities(HalDisplay::GrayscaleMode::Overlay).supported()) return {128, 128, 128, false};
  uint8_t level[4];
  display.imageGrayLevels(level);
  return {(level[0] + level[1]) / 2, (level[1] + level[2]) / 2, (level[2] + level[3]) / 2, true};
}

// A digit as rows of tones: its edge pixels get a gray by how much of them it covers.
class DigitRows {
 public:
  DigitRows(int digit, const Layout& l, const Tones& tones)
      : edges_(digitEdges(digit, l.digitW, l.digitH)), tones_(tones), covered_(l.digitW), width_(l.digitW) {}

  void row(int y, uint8_t* out) {
    ink(y, out);
    for (int x = 0; x < width_; ++x) {
      const int lightness = state.dark ? out[x] : 255 - out[x];
      out[x] = lightness < tones_.dark    ? BLACK
               : lightness < tones_.light ? DARK
               : lightness < tones_.white ? LIGHT
                                          : WHITE;
    }
  }

  // How much of each pixel the digit covers, 0-255.
  void ink(int y, uint8_t* out) {
    near_.clear();
    for (const Edge& e : edges_) {
      if (e.y1 > y && e.y0 < y + 1) near_.push_back(e);
    }
    std::fill(covered_.begin(), covered_.end(), 0);
    for (int line = 0; line < LINES; ++line) {
      const float at = y + (line + 0.5f) / LINES;
      cuts_.clear();
      for (const Edge& e : near_) {
        if (at >= e.y0 && at < e.y1) cuts_.push_back(e.x0 + (at - e.y0) * e.dx);
      }
      std::sort(cuts_.begin(), cuts_.end());
      for (size_t i = 0; i + 1 < cuts_.size(); i += 2) cover(cuts_[i], cuts_[i + 1]);
    }
    for (int x = 0; x < width_; ++x) out[x] = static_cast<uint8_t>(covered_[x] * 255 / (LINES * PART));
  }

 private:
  static constexpr int LINES = 4;  // samples down a pixel; across it the cover is exact to 1/PART
  static constexpr int PART = 64;

  void cover(float left, float right) {
    const int from = std::max(0, static_cast<int>(std::lround(left * PART)));
    const int to = std::min(width_ * PART, static_cast<int>(std::lround(right * PART)));
    for (int at = from; at < to;) {
      const int next = std::min(to, (at / PART + 1) * PART);
      covered_[at / PART] += next - at;
      at = next;
    }
  }

  std::vector<Edge> edges_, near_;
  std::vector<float> cuts_;
  Tones tones_;
  std::vector<uint16_t> covered_;
  int width_;
};

#if SLEEP_CLOCK_COVER
// --- The cover inside the digits -----------------------------------------------------------------
// The cover fills digitsArea() and shows only inside the strokes, on paper (white, or black when
// dark). Images are the panel's 16-level layout: 4 bpp, 0 = white, left pixel in the high nibble.

constexpr char COVER_FILE[] = "/.crosspoint/sleep-clock-cover.bin";
uint8_t* coverLevels = nullptr;  // PSRAM; the wakes read it back from COVER_FILE

size_t imageBytes(const GfxRenderer& r) { return static_cast<size_t>(r.getDisplayWidth() / 2) * r.getDisplayHeight(); }

uint8_t levelAt(const uint8_t* image, int stride, int px, int py) {
  return (image[py * stride + (px >> 1)] >> ((px & 1) ? 0 : 4)) & 0x0F;
}

bool allocCover(const GfxRenderer& r) {
  if (!coverLevels) coverLevels = static_cast<uint8_t*>(heap_caps_malloc(imageBytes(r), MALLOC_CAP_SPIRAM));
  return coverLevels != nullptr;
}

// Keeps the cover drawn in r.gray16Image() for the wakes.
bool keepCover(const GfxRenderer& r) {
  if (!r.gray16Image() || !allocCover(r)) return false;
  memcpy(coverLevels, r.gray16Image(), imageBytes(r));
  // Tones close to the paper move away from it, so the digits keep their edges (as on KOReader).
  uint8_t lut[16];
  for (int level = 0; level < 16; ++level) {
    int v = 255 - level * 17;
#if CROSSPOINT_GRAY_UI_4TONE
    // The paper's own tone stays out of the dither, or the edges would break up into dots.
    if (state.dark ? v < 128 : v > 128) {
      const int limit = g_panelGrayLevels[state.dark ? 1 : 2];
      v = state.dark ? limit + v * (128 - limit) / 128 : 128 + (v - 128) * (limit - 128) / 127;
    }
    // Rounded away from the paper, for the same reason.
    lut[level] = static_cast<uint8_t>((255 - v + (state.dark ? 0 : 16)) / 17);
#else
    if (state.dark ? v < 96 : v > 160) v = state.dark ? 48 + v / 2 : 160 + (v - 160) / 2;
    lut[level] = static_cast<uint8_t>((255 - v + 8) / 17);
#endif
  }
  for (size_t i = 0; i < imageBytes(r); ++i) {
    const uint8_t byte = coverLevels[i];
    coverLevels[i] = static_cast<uint8_t>(lut[byte >> 4] << 4 | lut[byte & 0x0F]);
  }
  HalFile file;
  if (!Storage.openFileForWrite("CLK", COVER_FILE, file)) return false;
  const bool written = file.write(coverLevels, imageBytes(r)) == imageBytes(r);
  file.close();
  return written;
}

// A wake: the cover from the card. The card is shut again before sleep.
bool loadCover(const GfxRenderer& r) {
  if (!allocCover(r) || !Storage.begin()) return false;
  HalFile file;
  bool read = false;
  if (Storage.openFileForRead("CLK", COVER_FILE, file)) {
    size_t got = 0;
    for (int n = 1; got < imageBytes(r) && n > 0; got += n) n = file.read(coverLevels + got, imageBytes(r) - got);
    read = got == imageBytes(r);
    file.close();
  }
  Storage.prepareForDeepSleep();
  return read;
}

#if CROSSPOINT_GRAY_UI_4TONE
// One row of a digit in the panel's tones, the cover showing through its strokes.
void coverRow(const GfxRenderer& r, const Layout& l, DigitRows& rows, int slot, int y, uint8_t* out) {
  rows.ink(y, out);
  const int stride = r.getDisplayWidth() / 2;
  const int paper = state.dark ? 0 : 255;
  for (int x = 0; x < l.digitW; ++x) {
    if (out[x] == 0) {
      out[x] = state.dark ? BLACK : WHITE;
      continue;
    }
    int px, py;
    r.panelPoint(l.x(slot) + x, l.y(slot) + y, px, py);
    const int cover = 255 - levelAt(coverLevels, stride, px, py) * 17;
    out[x] = ditherPanelLevel(paper + (cover - paper) * out[x] / 255, px, py);
  }
}
#endif
#endif

// One row of the digit in `slot`, as tones.
void toneRow([[maybe_unused]] const GfxRenderer& r, [[maybe_unused]] const Layout& l, DigitRows& rows,
             [[maybe_unused]] int slot, int y, uint8_t* out) {
#if SLEEP_CLOCK_COVER && CROSSPOINT_GRAY_UI_4TONE
  if (state.cover) return coverRow(r, l, rows, slot, y, out);
#endif
  rows.row(y, out);
}

// The frames an update is made of. BASE: the black-and-white frame, every gray in black. LSB and
// MSB: the masks of the gray pass, which then lightens the dark grays (both) and light grays (MSB).
enum class Plane : uint8_t { BASE, LSB, MSB };

bool isBlack(Tone tone, Plane plane) {
  switch (plane) {
    case Plane::LSB:
      return tone != DARK;  // a set bit marks the pixel, and white is a set bit
    case Plane::MSB:
      return tone != DARK && tone != LIGHT;
    default:
      return tone != WHITE;
  }
}

void drawRow(const GfxRenderer& r, int x, int y, const std::vector<uint8_t>& black) {
  const int w = static_cast<int>(black.size());
  for (int from = 0; from < w;) {
    int to = from + 1;
    while (to < w && black[to] == black[from]) ++to;
    r.fillRect(x + from, y, to - from, 1, black[from] != 0);
    from = to;
  }
}

void drawDigit(const GfxRenderer& r, const Layout& l, const Tones& tones, int slot, int digit, Plane plane,
               bool inverted = false) {
  DigitRows rows(digit, l, tones);
  std::vector<uint8_t> row(l.digitW);
  for (int y = 0; y < l.digitH; ++y) {
    toneRow(r, l, rows, slot, y, row.data());
    for (uint8_t& px : row) px = isBlack(static_cast<Tone>(px), plane) != inverted;
    drawRow(r, l.x(slot), l.y(slot) + y, row);
  }
}

// The gray pass over the base just shown. Only the digits in `which` get it: on the others the
// grays are already on the glass, and a second pass would make them lighter.
void showGrays(const GfxRenderer& r, const Layout& l, const Tones& tones, const uint8_t digits[4],
               const bool which[4]) {
  if (!tones.grays) return;
  for (const Plane plane : {Plane::LSB, Plane::MSB}) {
    r.clearScreen(0x00);
    for (int i = 0; i < 4; ++i) {
      if (which[i]) drawDigit(r, l, tones, i, digits[i], plane);
    }
    if (plane == Plane::LSB) {
      r.copyGrayscaleLsbBuffers();
    } else {
      r.copyGrayscaleMsbBuffers();
    }
  }
  r.displayGrayBuffer();
}

#if FREEINK_DEVICE_METALIO_EINK4_PLUS && SLEEP_CLOCK_WAKES
// The next frame drives every pixel in the boxes of the digits that change, from what the glass
// shows: the table's clearing pulses reach the pixels that stay the same too. Driving only the
// changed pixels, or giving the glass as the opposite of the new frame, left an outline of the old
// digit.
void cleanChangedNextFrame(const GfxRenderer& r, const Layout& l, const uint8_t digits[4]) {
  int left = r.getDisplayWidth(), top = r.getDisplayHeight(), right = 0, bottom = 0;
  for (int i = 0; i < 4; ++i) {
    if (digits[i] == state.shown[i]) continue;
    for (const int dx : {0, l.digitW - 1}) {
      for (const int dy : {0, l.digitH - 1}) {
        int px, py;
        r.panelPoint(l.x(i) + dx, l.y(i) + dy, px, py);
        left = std::min(left, px);
        top = std::min(top, py);
        right = std::max(right, px + 1);
        bottom = std::max(bottom, py + 1);
      }
    }
  }
  if (right > left) freeink::epdiyGc16AreaNextFrame(left, top, right - left, bottom - top);
}
#endif

#if SLEEP_CLOCK_COVER && FREEINK_DEVICE_METALIO_EINK4_PLUS
void setLevel(uint8_t* image, int stride, int px, int py, uint8_t level) {
  uint8_t& byte = image[py * stride + (px >> 1)];
  const int shift = (px & 1) ? 0 : 4;
  byte = static_cast<uint8_t>((byte & ~(0x0F << shift)) | (level << shift));
}

void composeDigit(const GfxRenderer& r, const Layout& l, int slot, int digit, uint8_t* image) {
  DigitRows rows(digit, l, tonesFor(r));
  std::vector<uint8_t> ink(l.digitW);
  const int stride = r.getDisplayWidth() / 2;
  const int paper = state.dark ? 15 : 0;
  for (int y = 0; y < l.digitH; ++y) {
    rows.ink(y, ink.data());
    for (int x = 0; x < l.digitW; ++x) {
      int px, py;
      r.panelPoint(l.x(slot) + x, l.y(slot) + y, px, py);
      const int cover = levelAt(coverLevels, stride, px, py);
      setLevel(image, stride, px, py, static_cast<uint8_t>(paper + ((cover - paper) * ink[x] + 127) / 255));
    }
  }
}

void composeAll(const GfxRenderer& r, const Layout& l, const uint8_t digits[4], uint8_t* image) {
  memset(image, state.dark ? 0xFF : 0x00, imageBytes(r));
  for (int i = 0; i < 4; ++i) composeDigit(r, l, i, digits[i], image);
}

// The panel lost its memory in deep sleep: it is given what the glass shows (the digits shown),
// then the new digits.
void showChangedCover(const GfxRenderer& r, const Layout& l, const uint8_t digits[4]) {
  uint8_t* image = r.gray16Image();
  if (!image) return;
  composeAll(r, l, state.shown, image);
  freeink::epdiyGlassGray16(image);
  for (int i = 0; i < 4; ++i) {
    if (digits[i] != state.shown[i]) composeDigit(r, l, i, digits[i], image);
  }
  cleanChangedNextFrame(r, l, digits);
  r.showGray16Image(true);
}
#endif

#if !FREEINK_DEVICE_METALIO_EINK4_PLUS
void drawBase(const GfxRenderer& r, const Layout& l, const Tones& tones, const uint8_t digits[4]) {
  r.clearScreen(state.dark ? 0x00 : 0xFF);
  for (int i = 0; i < 4; ++i) drawDigit(r, l, tones, i, digits[i], Plane::BASE);
}
#endif

// The whole clock with a clean refresh.
void showAll(const GfxRenderer& r, const Layout& l, const uint8_t digits[4]) {
  static constexpr bool ALL[4] = {true, true, true, true};
#if SLEEP_CLOCK_COVER && FREEINK_DEVICE_METALIO_EINK4_PLUS
  if (state.cover && r.gray16Image()) {
    composeAll(r, l, digits, r.gray16Image());
    r.showGray16Image(false);
    return;
  }
#endif
  const Tones tones = tonesFor(r);
#if !FREEINK_DEVICE_METALIO_EINK4_PLUS
  if (tones.grays) {
    // The clean refresh shows the opposite. Every pixel then takes the same way to its tone as in a
    // minute update: grays lifted straight from the clean refresh come out darker than the next digit.
    drawBase(r, l, tones, digits);
    r.invertScreen();
    r.displayBuffer(HalDisplay::HALF_REFRESH);
    r.invertScreen();
    r.displayWindow(0, 0, r.getScreenWidth(), r.getScreenHeight());
    showGrays(r, l, tones, digits, ALL);
    return;
  }
#endif
  r.clearScreen(state.dark ? 0x00 : 0xFF);
  for (int i = 0; i < 4; ++i) drawDigit(r, l, tones, i, digits[i], Plane::BASE);
  r.displayBuffer(HalDisplay::HALF_REFRESH);
}

void digitsFor(const tm& t, bool twelveHour, uint8_t out[4]) {
  int hour = t.tm_hour;
  if (twelveHour) hour = (hour + 11) % 12 + 1;
  out[0] = hour / 10;
  out[1] = hour % 10;
  out[2] = t.tm_min / 10;
  out[3] = t.tm_min % 10;
}

#if SLEEP_CLOCK_WAKES
// Only the digits that changed; the rest of the screen stays still. The panel lost its memory in deep
// sleep, so it is given what the glass shows first.
void showChanged(const GfxRenderer& r, const Layout& l, const uint8_t digits[4]) {
#if SLEEP_CLOCK_COVER && FREEINK_DEVICE_METALIO_EINK4_PLUS
  if (state.cover) return showChangedCover(r, l, digits);
#endif
  const Tones tones = tonesFor(r);
#if FREEINK_DEVICE_METALIO_EINK4_PLUS
  // EPDiy draws from the glass frame: the digits shown.
  r.clearScreen(state.dark ? 0x00 : 0xFF);
  for (int i = 0; i < 4; ++i) drawDigit(r, l, tones, i, state.shown[i], Plane::BASE);
  display.setGlassFrame(r.getFrameBuffer());
  display.skipResync();
  cleanChangedNextFrame(r, l, digits);
  r.clearScreen(state.dark ? 0x00 : 0xFF);
  for (int i = 0; i < 4; ++i) drawDigit(r, l, tones, i, digits[i], Plane::BASE);
  r.displayBuffer(HalDisplay::FAST_REFRESH);
  return;
#endif
#if !FREEINK_DEVICE_METALIO_EINK4_PLUS
  // The boxes of the changed digits go to the opposite of the new frame first, then to the new frame.
  // Driven straight from the old digit, its strokes stayed visible in the black, and a gray came out
  // lighter or darker depending on what was there before.
  bool changed[4];
  int left = r.getScreenWidth(), top = r.getScreenHeight(), right = 0, bottom = 0;
  drawBase(r, l, tones, digits);
  // Not setGlassFrame(): the X4 Pro's panel drivers ignore it, and would flash the whole screen.
  r.cleanupGrayscaleWithFrameBuffer();
  for (int i = 0; i < 4; ++i) {
    changed[i] = digits[i] != state.shown[i];
    if (!changed[i]) continue;
    drawDigit(r, l, tones, i, digits[i], Plane::BASE, true);
    left = std::min(left, l.x(i));
    top = std::min(top, l.y(i));
    right = std::max(right, l.x(i) + l.digitW);
    bottom = std::max(bottom, l.y(i) + l.digitH);
  }
  // A window refresh leaves the pixels that stay the same alone, the other digits' grays included.
  r.displayWindow(left, top, right - left, bottom - top);
  for (int i = 0; i < 4; ++i) {
    if (changed[i]) drawDigit(r, l, tones, i, digits[i], Plane::BASE);
  }
  r.displayWindow(left, top, right - left, bottom - top);
  showGrays(r, l, tones, digits, changed);
#endif
}

// Wake again at the start of the next minute. The sleep timer runs on an RC clock that can be a few
// percent off, so aim a second past the minute; a wake that comes early just sleeps the rest.
void armTimer() {
  time_t utc;
  int second = 0;
  if (halClock.utcNow(utc)) {
    struct tm t;
    localtime_r(&utc, &t);
    second = t.tm_sec;
    // The minute can pass while the last one is drawn: wake at once for the new one.
    uint8_t now[4];
    digitsFor(t, state.twelveHour, now);
    if (memcmp(now, state.shown, sizeof(now)) != 0) second = 60;
  }
  esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(60 - second + 1) * 1000000ULL);
#if FREEINK_DEVICE_METALIO_EINK4_PLUS
  powerManager.setTimerWake();
#endif
}

[[noreturn]] void sleepAgain() {
  // A power key press during the redraw: start up properly, as a wake does.
#if FREEINK_DEVICE_METALIO_EINK4_PLUS
  if (freeink::metalioplus::powerKeyHeld()) {
    state.magic = 0;
    esp_restart();
  }
  powerManager.sleepWithRailsOn();
#else
  const auto& input = BoardConfig::ACTIVE.input;
  if (input.power >= 0) {
    pinMode(input.power, input.powerActiveHigh ? INPUT_PULLDOWN : INPUT_PULLUP);
    if (digitalRead(input.power) == (input.powerActiveHigh ? HIGH : LOW)) {
      state.magic = 0;
      esp_restart();
    }
  }
  powerManager.startDeepSleep(gpio);
#endif
  esp_restart();  // not reached
}
#endif

}  // namespace

bool supported() { return KAFT_SLEEP_CLOCK && halClock.isAvailable(); }

void digitsArea(const GfxRenderer& r, int& x, int& y, int& width, int& height) {
  uint8_t insets[4];
  readInsets(r, insets);
  const Layout l = layoutFor(r.getScreenWidth(), r.getScreenHeight(), insets);
  x = l.x(0);
  y = l.y(0);
  width = l.x(1) + l.digitW - x;
  height = l.y(2) + l.digitH - y;
}

bool coverSupported() {
#if SLEEP_CLOCK_COVER && CROSSPOINT_GRAY_UI_4TONE
  return supported();
#elif SLEEP_CLOCK_COVER
  return supported() && display.supportsGray16Image();
#else
  return false;
#endif
}

bool drawForSleep(const GfxRenderer& r, const bool withCover) {
  stop();
  struct tm t;
  // A clock that was never set has no time to show.
  if (!supported() || !SETTINGS.clockHasBeenSynced || !halClock.localTime(t)) return false;

  const GfxRenderer::PhysicalScope physical(r);
  readInsets(r, state.insets);
  const Layout l = layoutFor(r.getScreenWidth(), r.getScreenHeight(), state.insets);
  state.dark = SETTINGS.sleepClockDark ? 1 : 0;
  state.twelveHour = SETTINGS.clockFormat == 1 ? 1 : 0;
  state.orientation = static_cast<uint8_t>(r.getOrientation());
  state.cover = 0;
#if SLEEP_CLOCK_COVER
  if (withCover) {
    state.cover = keepCover(r) ? 1 : 0;
    if (!state.cover) LOG_ERR("CLK", "Cover not kept: plain digits");
  }
#else
  (void)withCover;
#endif
  const char* tz = getenv("TZ");
  snprintf(state.tz, sizeof(state.tz), "%s", tz ? tz : "UTC0");

  digitsFor(t, state.twelveHour, state.shown);
  showAll(r, l, state.shown);
  state.fullHour = static_cast<int8_t>(t.tm_hour);
  state.magic = MAGIC;
  LOG_INF("CLK", "Sleep clock %d%d:%d%d", state.shown[0], state.shown[1], state.shown[2], state.shown[3]);
  return true;
}

void armWake() {
#if SLEEP_CLOCK_WAKES
  if (state.magic == MAGIC) armTimer();
#endif
}

void wakeIfDue() {
#if SLEEP_CLOCK_WAKES
  if (state.magic != MAGIC || esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_TIMER) return;

  halClock.begin();
  halClock.setTimezone(state.tz);
  struct tm t;
  if (!halClock.localTime(t)) {
    // No time to show: keep the last one and sleep until the power key, as other sleep screens do.
    state.magic = 0;
    sleepAgain();
  }
  uint8_t digits[4];
  digitsFor(t, state.twelveHour, digits);
  if (memcmp(digits, state.shown, sizeof(digits)) == 0) {
    armTimer();
    sleepAgain();
  }

#if FREEINK_DEVICE_METALIO_EINK4_PLUS
  setCpuFrequencyMhz(320);  // EPDiy's line producers keep up only at 320 MHz
#else
  freeink::applyXteinkDisplayController();
#endif
  display.begin(/*seamless=*/true);
  renderer.begin();
  renderer.setOrientation(static_cast<GfxRenderer::Orientation>(state.orientation));
  // Panel pixels, as drawForSleep() drew them: begin() turns the UI scale on.
  const GfxRenderer::PhysicalScope physical(renderer);
  const Layout l = layoutFor(renderer.getScreenWidth(), renderer.getScreenHeight(), state.insets);

  bool full = t.tm_hour != state.fullHour;
#if SLEEP_CLOCK_COVER
#if CROSSPOINT_GRAY_UI_4TONE
  // Setup has not run: the dither needs the panel's tones.
  uint8_t panelLevels[4];
  display.imageGrayLevels(panelLevels);
  setPanelGrayLevels(panelLevels);
#endif
  if (state.cover && !loadCover(renderer)) {
    state.cover = 0;  // plain digits from now on, drawn whole
    full = true;
  }
#endif
  if (full) {
    showAll(renderer, l, digits);
  } else {
    showChanged(renderer, l, digits);
  }
  memcpy(state.shown, digits, sizeof(digits));
  if (full) state.fullHour = static_cast<int8_t>(t.tm_hour);

  display.deepSleep();
  armTimer();
  sleepAgain();
#endif
}

void resleepIfActive() {
#if SLEEP_CLOCK_WAKES
  if (state.magic != MAGIC) return;
  armTimer();
  sleepAgain();
#endif
}

void stop() { state.magic = 0; }

}  // namespace sleepclock
