#include "KeyboardEntryActivity.h"

#include <BidiUtils.h>
#include <BoardConfig.h>
#include <HalGPIO.h>
#include <I18n.h>

#include <algorithm>
#include <cstring>
#include <utility>

#include "HapticFeedback.h"
#include "KeyboardLayoutSet.h"
#include "MappedInputManager.h"
#include "UiFontIds.h"
#include "components/MaskIcon.h"
#include "components/UITheme.h"
#include "components/icons/kaftIcons.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {

constexpr fui::ActionId ACTION_KEY = 1;
constexpr int KEYBOARD_MIN_GAP = 6;
constexpr int KEYBOARD_PANEL_PADDING = 4;
constexpr int BUTTON_KEY_HEIGHT = 42;
constexpr int BUTTON_KEYBOARD_HINT_GAP = 4;

int keyboardGap(const ThemeMetrics& metrics) { return std::max(metrics.keyboardKeySpacing, KEYBOARD_MIN_GAP); }

int keyboardKeysHeight(const ThemeMetrics& metrics, const int rows, const bool hasTouch) {
  const int keyHeight = hasTouch ? metrics.keyboardKeyHeight : BUTTON_KEY_HEIGHT;
  return rows * keyHeight + (rows > 1 ? (rows - 1) * keyboardGap(metrics) : 0) + KEYBOARD_PANEL_PADDING * 2;
}

// ---------------------------------------------------------------------------
// URL layers. The SDK builtin layouts have no URL variant (":", "/", ".", the
// snippet panel), so these are app-defined tables over the same public
// KeyboardLayout structs. URLs are ASCII, so the letter rows are EN-arranged
// regardless of UI language.
// ---------------------------------------------------------------------------

constexpr uint8_t URL_KEY_WIDTH = 2;
constexpr uint8_t URL_WIDE_CONTROL_WIDTH = 3;

#define UK(label, output, value) \
  fui::KeyboardKey { label, output, fui::KeyKind::Normal, fui::StateNormal, value, URL_KEY_WIDTH, true, nullptr }
#define UKA(label, output, value, alt) \
  fui::KeyboardKey { label, output, fui::KeyKind::Normal, fui::StateNormal, value, URL_KEY_WIDTH, true, alt }
#define UKW(label, output, value, units) \
  fui::KeyboardKey { label, output, fui::KeyKind::Normal, fui::StateNormal, value, units *URL_KEY_WIDTH, true, nullptr }
#define UKS(label, kind, value, units) \
  fui::KeyboardKey { label, nullptr, kind, fui::StateNormal, value, units *URL_KEY_WIDTH, true, nullptr }
#define UK15(label, kind, value) \
  fui::KeyboardKey { label, nullptr, kind, fui::StateNormal, value, URL_WIDE_CONTROL_WIDTH, true, nullptr }

constexpr int16_t URL_PANEL_VALUE = -3;  // mirrors KeyboardEntryActivity::URL_PANEL_KEY

const fui::KeyboardKey URL_NUM_ROW[] = {UKA("1", "1", '1', "!"), UKA("2", "2", '2', "@"), UKA("3", "3", '3', "#"),
                                        UKA("4", "4", '4', "$"), UKA("5", "5", '5', "%"), UKA("6", "6", '6', "^"),
                                        UKA("7", "7", '7', "&"), UKA("8", "8", '8', "*"), UKA("9", "9", '9', "("),
                                        UKA("0", "0", '0', ")")};

const fui::KeyboardKey URL_ROW1[] = {UK("q", "q", 'q'), UK("w", "w", 'w'), UK("e", "e", 'e'), UK("r", "r", 'r'),
                                     UK("t", "t", 't'), UK("y", "y", 'y'), UK("u", "u", 'u'), UK("i", "i", 'i'),
                                     UK("o", "o", 'o'), UK("p", "p", 'p')};
const fui::KeyboardKey URL_ROW2[] = {UK("a", "a", 'a'), UK("s", "s", 's'), UK("d", "d", 'd'),
                                     UK("f", "f", 'f'), UK("g", "g", 'g'), UK("h", "h", 'h'),
                                     UK("j", "j", 'j'), UK("k", "k", 'k'), UK("l", "l", 'l')};
const fui::KeyboardKey URL_ROW3[] = {UK15(nullptr, fui::KeyKind::Shift, fui::QWERTY_KEY_SHIFT),
                                     UK("z", "z", 'z'),
                                     UK("x", "x", 'x'),
                                     UK("c", "c", 'c'),
                                     UK("v", "v", 'v'),
                                     UK("b", "b", 'b'),
                                     UK("n", "n", 'n'),
                                     UK("m", "m", 'm'),
                                     UK15("Del", fui::KeyKind::Delete, fui::QWERTY_KEY_BACKSPACE)};
// URLs have no spaces, so the URL bottom row spends the space slot on ":",
// "/", "." and the snippet-panel toggle instead (the legacy keyboard did the
// same with its "URL" key).
const fui::KeyboardKey URL_BOTTOM[] = {UKS("?123", fui::KeyKind::Mode, fui::QWERTY_KEY_MODE, 2),
                                       UK(":", ":", ':'),
                                       UK("/", "/", '/'),
                                       UK(".", ".", '.'),
                                       UKW("URL", nullptr, URL_PANEL_VALUE, 3),
                                       UKS("OK", fui::KeyKind::Ok, fui::QWERTY_KEY_ENTER, 2)};

const fui::KeyboardKey URL_SHIFT_ROW1[] = {UK("Q", "Q", 'Q'), UK("W", "W", 'W'), UK("E", "E", 'E'), UK("R", "R", 'R'),
                                           UK("T", "T", 'T'), UK("Y", "Y", 'Y'), UK("U", "U", 'U'), UK("I", "I", 'I'),
                                           UK("O", "O", 'O'), UK("P", "P", 'P')};
const fui::KeyboardKey URL_SHIFT_ROW2[] = {UK("A", "A", 'A'), UK("S", "S", 'S'), UK("D", "D", 'D'),
                                           UK("F", "F", 'F'), UK("G", "G", 'G'), UK("H", "H", 'H'),
                                           UK("J", "J", 'J'), UK("K", "K", 'K'), UK("L", "L", 'L')};
const fui::KeyboardKey URL_SHIFT_ROW3[] = {UK15(nullptr, fui::KeyKind::Shift, fui::QWERTY_KEY_SHIFT),
                                           UK("Z", "Z", 'Z'),
                                           UK("X", "X", 'X'),
                                           UK("C", "C", 'C'),
                                           UK("V", "V", 'V'),
                                           UK("B", "B", 'B'),
                                           UK("N", "N", 'N'),
                                           UK("M", "M", 'M'),
                                           UK15("Del", fui::KeyKind::Delete, fui::QWERTY_KEY_BACKSPACE)};

// Snippet keys: multi-character outputs, stable ids above the localized-key
// range so they never collide with layout key ids.
const fui::KeyboardKey URL_SNIP_ROW1[] = {UK("https://", "https://", 2001), UK("www.", "www.", 2002),
                                          UK(".com", ".com", 2003)};
const fui::KeyboardKey URL_SNIP_ROW2[] = {UK("http://", "http://", 2004), UK("192.168.", "192.168.", 2005),
                                          UK(".org", ".org", 2006)};
const fui::KeyboardKey URL_SNIP_ROW3[] = {UK("/opds", "/opds", 2007), UK(":8080", ":8080", 2008),
                                          UK(".net", ".net", 2009)};
const fui::KeyboardKey URL_SNIP_BOTTOM[] = {UKS("abc", fui::KeyKind::Mode, fui::QWERTY_KEY_MODE, 2),
                                            UKW("URL", nullptr, URL_PANEL_VALUE, 3),
                                            UK15("Del", fui::KeyKind::Delete, fui::QWERTY_KEY_BACKSPACE),
                                            UKS("OK", fui::KeyKind::Ok, fui::QWERTY_KEY_ENTER, 2)};

#undef UK
#undef UKA
#undef UKW
#undef UKS
#undef UK15

const fui::KeyboardRow URL_ROWS[] = {
    {URL_NUM_ROW, 10, 0}, {URL_ROW1, 10, 0}, {URL_ROW2, 9, 1}, {URL_ROW3, 9, 0}, {URL_BOTTOM, 6, 0}};
const fui::KeyboardRow URL_SHIFT_ROWS[] = {
    {URL_NUM_ROW, 10, 0}, {URL_SHIFT_ROW1, 10, 0}, {URL_SHIFT_ROW2, 9, 1}, {URL_SHIFT_ROW3, 9, 0}, {URL_BOTTOM, 6, 0}};
const fui::KeyboardRow URL_SNIP_ROWS[] = {
    {URL_SNIP_ROW1, 3, 0}, {URL_SNIP_ROW2, 3, 0}, {URL_SNIP_ROW3, 3, 0}, {URL_SNIP_BOTTOM, 4, 0}};

const fui::KeyboardLayout URL_LAYOUT{URL_ROWS, 5};
const fui::KeyboardLayout URL_SHIFT_LAYOUT{URL_SHIFT_ROWS, 5};
const fui::KeyboardLayout URL_SNIPPET_LAYOUT{URL_SNIP_ROWS, 4};

// ---------------------------------------------------------------------------
// Kaft English layers, from the Figma keyboard: no number row, on a 20-column
// grid. A row's insetUnits are its empty leading columns, and each key spans
// widthUnits. The bottom row is shared by every layer.
// ---------------------------------------------------------------------------

constexpr int KAFT_COLUMNS = 20;

#define KC(label, value) \
  fui::KeyboardKey { label, label, fui::KeyKind::Normal, fui::StateNormal, value, 2, true, nullptr }
#define KCTL(label, kind, value, units) \
  fui::KeyboardKey { label, nullptr, kind, fui::StateNormal, value, units, true, nullptr }

const fui::KeyboardKey KAFT_LOWER_R1[] = {KC("q", 'q'), KC("w", 'w'), KC("e", 'e'), KC("r", 'r'), KC("t", 't'),
                                          KC("y", 'y'), KC("u", 'u'), KC("i", 'i'), KC("o", 'o'), KC("p", 'p')};
const fui::KeyboardKey KAFT_LOWER_R2[] = {KC("a", 'a'), KC("s", 's'), KC("d", 'd'), KC("f", 'f'), KC("g", 'g'),
                                          KC("h", 'h'), KC("j", 'j'), KC("k", 'k'), KC("l", 'l')};
const fui::KeyboardKey KAFT_LOWER_R3[] = {KCTL(nullptr, fui::KeyKind::Shift, fui::QWERTY_KEY_SHIFT, 3),
                                          KC("z", 'z'), KC("x", 'x'), KC("c", 'c'), KC("v", 'v'), KC("b", 'b'),
                                          KC("n", 'n'), KC("m", 'm'),
                                          KCTL(nullptr, fui::KeyKind::Delete, fui::QWERTY_KEY_BACKSPACE, 3)};

const fui::KeyboardKey KAFT_CAPS_R1[] = {KC("Q", 'Q'), KC("W", 'W'), KC("E", 'E'), KC("R", 'R'), KC("T", 'T'),
                                         KC("Y", 'Y'), KC("U", 'U'), KC("I", 'I'), KC("O", 'O'), KC("P", 'P')};
const fui::KeyboardKey KAFT_CAPS_R2[] = {KC("A", 'A'), KC("S", 'S'), KC("D", 'D'), KC("F", 'F'), KC("G", 'G'),
                                         KC("H", 'H'), KC("J", 'J'), KC("K", 'K'), KC("L", 'L')};
const fui::KeyboardKey KAFT_CAPS_R3[] = {KCTL(nullptr, fui::KeyKind::Shift, fui::QWERTY_KEY_SHIFT, 3),
                                         KC("Z", 'Z'), KC("X", 'X'), KC("C", 'C'), KC("V", 'V'), KC("B", 'B'),
                                         KC("N", 'N'), KC("M", 'M'),
                                         KCTL(nullptr, fui::KeyKind::Delete, fui::QWERTY_KEY_BACKSPACE, 3)};

const fui::KeyboardKey KAFT_SYM1_R1[] = {KC("1", '1'), KC("2", '2'), KC("3", '3'), KC("4", '4'), KC("5", '5'),
                                         KC("6", '6'), KC("7", '7'), KC("8", '8'), KC("9", '9'), KC("0", '0')};
const fui::KeyboardKey KAFT_SYM1_R2[] = {KC("@", '@'), KC("#", '#'), KC("$", '$'), KC("%", '%'), KC("&", '&'),
                                         KC("*", '*'), KC("-", '-'), KC("+", '+'), KC("=", '=')};
const fui::KeyboardKey KAFT_SYM1_R3[] = {KCTL("#+=", fui::KeyKind::Shift, fui::QWERTY_KEY_SHIFT, 3),
                                         KC(".", '.'), KC("_", '_'), KC("/", '/'), KC(":", ':'), KC("!", '!'),
                                         KC("?", '?'), KC("~", '~'),
                                         KCTL(nullptr, fui::KeyKind::Delete, fui::QWERTY_KEY_BACKSPACE, 3)};

const fui::KeyboardKey KAFT_SYM2_R1[] = {KC("1", '1'), KC("2", '2'), KC("3", '3'), KC("4", '4'), KC("5", '5'),
                                         KC("6", '6'), KC("7", '7'), KC("8", '8'), KC("9", '9'), KC("0", '0')};
const fui::KeyboardKey KAFT_SYM2_R2[] = {KC("(", '('), KC(")", ')'), KC("[", '['), KC("]", ']'), KC("{", '{'),
                                         KC("}", '}'), KC("<", '<'), KC(">", '>'), KC("/", '/')};
const fui::KeyboardKey KAFT_SYM2_R3[] = {KCTL("#+=", fui::KeyKind::Shift, fui::QWERTY_KEY_SHIFT, 3),
                                         KC(",", ','), KC("‘", 0x2018), KC("“", 0x201C), KC("`", '`'),
                                         KC("^", '^'), KC(";", ';'), KC("|", '|'),
                                         KCTL(nullptr, fui::KeyKind::Delete, fui::QWERTY_KEY_BACKSPACE, 3)};

const fui::KeyboardKey KAFT_BOTTOM[] = {KCTL("123", fui::KeyKind::Mode, fui::QWERTY_KEY_MODE, 4),
                                        KCTL("", fui::KeyKind::Space, fui::QWERTY_KEY_SPACE, 12),
                                        KCTL("Done", fui::KeyKind::Ok, fui::QWERTY_KEY_ENTER, 4)};

#undef KC
#undef KCTL

const fui::KeyboardRow KAFT_LOWER_ROWS[] = {
    {KAFT_LOWER_R1, 10, 0}, {KAFT_LOWER_R2, 9, 1}, {KAFT_LOWER_R3, 9, 0}, {KAFT_BOTTOM, 3, 0}};
const fui::KeyboardRow KAFT_CAPS_ROWS[] = {
    {KAFT_CAPS_R1, 10, 0}, {KAFT_CAPS_R2, 9, 1}, {KAFT_CAPS_R3, 9, 0}, {KAFT_BOTTOM, 3, 0}};
const fui::KeyboardRow KAFT_SYM1_ROWS[] = {
    {KAFT_SYM1_R1, 10, 0}, {KAFT_SYM1_R2, 9, 1}, {KAFT_SYM1_R3, 9, 0}, {KAFT_BOTTOM, 3, 0}};
const fui::KeyboardRow KAFT_SYM2_ROWS[] = {
    {KAFT_SYM2_R1, 10, 0}, {KAFT_SYM2_R2, 9, 1}, {KAFT_SYM2_R3, 9, 0}, {KAFT_BOTTOM, 3, 0}};

const fui::KeyboardLayout KAFT_LOWER_LAYOUT{KAFT_LOWER_ROWS, 4};
const fui::KeyboardLayout KAFT_CAPS_LAYOUT{KAFT_CAPS_ROWS, 4};
const fui::KeyboardLayout KAFT_SYM1_LAYOUT{KAFT_SYM1_ROWS, 4};
const fui::KeyboardLayout KAFT_SYM2_LAYOUT{KAFT_SYM2_ROWS, 4};

// Long-press variants of the Kaft English letters. The capital sets are the
// capitals of the lowercase set; the sharp s has no capital in the UI font.
struct AccentSet {
  int16_t letter;
  const char* lower;
  const char* upper;
};
const AccentSet KAFT_ACCENTS[] = {
    {'a', "àáâäæãåā", "ÀÁÂÄÆÃÅĀ"}, {'c', "çćč", "ÇĆČ"},       {'e', "éèêëēęėě", "ÉÈÊËĒĘĖĚ"},
    {'i', "îïíīįì", "ÎÏÍĪĮÌ"},     {'l', "ł", "Ł"},           {'n', "ñń", "ÑŃ"},
    {'o', "ôöòóœøōõ", "ÔÖÒÓŒØŌÕ"},  {'s', "ßśš", "ŚŠ"},         {'u', "ûüùúū", "ÛÜÙÚŪ"},
    {'y', "ÿý", "ŸÝ"},              {'z', "žźż", "ŽŹŻ"},
};

// Variant text for a letter key, or nullptr. Capital keys get the capital set.
const char* accentVariants(const int16_t value) {
  const bool capital = value >= 'A' && value <= 'Z';
  const int16_t lower = capital ? static_cast<int16_t>(value + ('a' - 'A')) : value;
  for (const AccentSet& set : KAFT_ACCENTS) {
    if (set.letter == lower) return capital ? set.upper : set.lower;
  }
  return nullptr;
}

// Short codes shown on the Lang key, in keyboard_layouts::ALL order.
const char* const LAYOUT_CODES[] = {"EN", "FR", "DE", "ES", "RU", "UK", "BE", "KK", "HE", "AR"};
static_assert(sizeof(LAYOUT_CODES) / sizeof(LAYOUT_CODES[0]) == keyboard_layouts::COUNT,
              "one short code per keyboard layout");

const char* layoutCode(const fui::KeyboardLayoutId id) {
  for (uint8_t i = 0; i < keyboard_layouts::COUNT; ++i) {
    if (keyboard_layouts::ALL[i].id == id) return LAYOUT_CODES[i];
  }
  return nullptr;
}

}  // namespace

void KeyboardEntryActivity::onEnter() {
  Activity::onEnter();
  cursorPos = text.length();
  // URL layers are EN-arranged app tables; everything else opens on the UI
  // language's layout, or on an enabled one if the user switched that off.
  const bool needsLatin = inputType != InputType::Text;
  layoutId =
      inputType == InputType::Url ? fui::KeyboardLayoutId::QwertyEn : keyboard_layouts::startingLayout(needsLatin);
  // The key only earns its slot in the bottom row with somewhere to go.
  const uint16_t enabledLayouts = keyboard_layouts::enabled(needsLatin);
  showLangKey = (enabledLayouts & (enabledLayouts - 1)) != 0;
  shifted = false;
  symbols = false;
  urlPanel = false;
  cursorMode = false;
  togglePos = false;
  passwordVisible = false;
  selRow = 0;
  selCol = 0;
  delPressCount = 0;
  hintVisible = false;
  hintShowTime = 0;
  rightHeld = false;
  rightLongHandled = false;
  savedCursorPos = 0;
  rightStartCursorPos = 0;
  closeAccent();
  touchRouter.reset();
  touchRouter.holdMs = TOUCH_LONG_PRESS_MS - MappedInputManager::TOUCH_DOWN_SELECT_DELAY_MS;
  touchRouter.overrideHoldMs = TOUCH_DEL_LONG_PRESS_MS - MappedInputManager::TOUCH_DOWN_SELECT_DELAY_MS;
  interactionsReady = false;
  requestUpdate();
}

void KeyboardEntryActivity::onExit() { Activity::onExit(); }

// Kaft English draws the tables above. A user with several layouts enabled
// needs the Lang key, which those tables have no slot for, so that case keeps
// the SDK tables, restyled.
bool KeyboardEntryActivity::usesKaftEnglish() const {
  return GUI.hasKeyboard() && inputType != InputType::Url && layoutId == fui::KeyboardLayoutId::QwertyEn &&
         !showLangKey;
}

int KeyboardEntryActivity::keysHeightFor(const int rows, const bool hasTouch) const {
  if (GUI.hasKeyboard()) return GUI.keyboardPanelHeight(renderer, rows);
  return keyboardKeysHeight(UITheme::getInstance().getMetrics(), rows, hasTouch);
}

bool KeyboardEntryActivity::openAccent(const int16_t value) {
  const char* variants = accentVariants(value);
  if (!variants) return false;
  accentCount = 0;
  for (const char* p = variants; *p && accentCount < ACCENT_MAX;) {
    const char* start = p;
    ++p;
    while ((static_cast<uint8_t>(*p) & 0xC0) == 0x80) ++p;
    char* text = accentText[accentCount];
    const size_t len = std::min<size_t>(static_cast<size_t>(p - start), sizeof(accentText[0]) - 1);
    memcpy(text, start, len);
    text[len] = '\0';
    accentKeys[accentCount] = fui::KeyboardKey{text,
                                               text,
                                               fui::KeyKind::Normal,
                                               fui::StateNormal,
                                               static_cast<int16_t>(ACCENT_VALUE_BASE + accentCount),
                                               2,
                                               true,
                                               nullptr};
    ++accentCount;
  }
  // Centred on the same 20-column grid as the keyboard above it.
  accentRow.keys = accentKeys;
  accentRow.count = accentCount;
  accentRow.insetUnits = static_cast<uint8_t>((KAFT_COLUMNS - 2 * accentCount) / 2);
  accentRow.independentKeyWidth = false;
  accentLayout.rows = &accentRow;
  accentLayout.rowCount = 1;
  accentBase = value;
  accentSel = 0;
  accentSwallowRelease = false;
  accentOpen = true;
  return true;
}

void KeyboardEntryActivity::closeAccent() {
  accentOpen = false;
  accentSel = 0;
  accentSwallowRelease = false;
}

void KeyboardEntryActivity::insertAccent(const int index) {
  if (index >= 0 && index < accentCount) {
    insertUtf8(accentKeys[index].output);
    if (shifted && !symbols) {
      shifted = false;  // one-shot shift ends after a variant, as after a letter
      clampSelection();
    }
  }
  closeAccent();
}

const fui::KeyboardLayout& KeyboardEntryActivity::currentLayout() const {
  if (usesKaftEnglish()) {
    if (symbols) return shifted ? KAFT_SYM2_LAYOUT : KAFT_SYM1_LAYOUT;
    return shifted ? KAFT_CAPS_LAYOUT : KAFT_LOWER_LAYOUT;
  }
  if (symbols) return fui::builtinKeyboardLayout(layoutId, shifted, true);
  if (inputType == InputType::Url) {
    if (urlPanel) return URL_SNIPPET_LAYOUT;
    return shifted ? URL_SHIFT_LAYOUT : URL_LAYOUT;
  }
  return fui::builtinKeyboardLayout(layoutId, shifted, false, /*numberRow=*/true, showLangKey);
}

const fui::KeyboardKey* KeyboardEntryActivity::selectedKey() const {
  const fui::KeyboardLayout& layout = currentLayout();
  if (selRow < 0 || selRow >= layout.rowCount) return nullptr;
  const fui::KeyboardRow& row = layout.rows[selRow];
  if (selCol < 0 || selCol >= row.count) return nullptr;
  return &row.keys[selCol];
}

int KeyboardEntryActivity::selectedLogicalIndex() const {
  const fui::KeyboardLayout& layout = currentLayout();
  int index = 0;
  for (int r = 0; r < selRow && r < layout.rowCount; r++) {
    index += layout.rows[r].count;
  }
  return index + selCol;
}

void KeyboardEntryActivity::clampSelection() {
  const fui::KeyboardLayout& layout = currentLayout();
  if (layout.rowCount == 0) {
    selRow = 0;
    selCol = 0;
    return;
  }
  if (selRow < 0) selRow = 0;
  if (selRow >= layout.rowCount) selRow = layout.rowCount - 1;
  const int cols = layout.rows[selRow].count;
  if (selCol < 0) selCol = 0;
  if (selCol >= cols) selCol = cols > 0 ? cols - 1 : 0;
}

void KeyboardEntryActivity::moveSelectionRow(const int delta) {
  const fui::KeyboardLayout& layout = currentLayout();
  if (layout.rowCount == 0) return;
  const int oldCols = selRow < layout.rowCount ? layout.rows[selRow].count : 1;
  selRow = (selRow + delta + layout.rowCount) % layout.rowCount;
  const int newCols = layout.rows[selRow].count;
  // Proportional column mapping keeps vertical travel intuitive between rows
  // of different key counts (e.g. a 10-key letter row over a 6-key bottom row).
  if (oldCols > 0 && newCols > 0 && oldCols != newCols) {
    selCol = selCol * newCols / oldCols;
  }
  clampSelection();
}

void KeyboardEntryActivity::moveSelectionCol(const int delta) {
  const fui::KeyboardLayout& layout = currentLayout();
  if (selRow < 0 || selRow >= layout.rowCount) return;
  const int cols = layout.rows[selRow].count;
  if (cols <= 0) return;
  selCol = (selCol + delta + cols) % cols;
}

// Walk the whole grid in reading order: step along the row, and roll into the
// neighbouring row's near edge at either end. Keeps every key reachable from one
// button pair. Traversal is linear, so a far key costs proportionally many
// presses — add auto-repeat here if that becomes the complaint.
void KeyboardEntryActivity::moveSelectionLinear(const int delta) {
  const fui::KeyboardLayout& layout = currentLayout();
  if (layout.rowCount == 0 || selRow < 0 || selRow >= layout.rowCount) return;
  const int cols = layout.rows[selRow].count;
  if (cols <= 0) return;
  const int next = selCol + delta;
  if (next >= 0 && next < cols) {
    selCol = next;
    return;
  }
  selRow = (selRow + delta + layout.rowCount) % layout.rowCount;
  const int newCols = layout.rows[selRow].count;
  selCol = delta > 0 ? 0 : (newCols > 0 ? newCols - 1 : 0);
  clampSelection();
}

bool KeyboardEntryActivity::syncSelectionToValue(const int16_t value) {
  const fui::KeyboardLayout& layout = currentLayout();
  for (int r = 0; r < layout.rowCount; r++) {
    for (int c = 0; c < layout.rows[r].count; c++) {
      if (layout.rows[r].keys[c].value == value) {
        selRow = r;
        selCol = c;
        return true;
      }
    }
  }
  return false;
}

size_t KeyboardEntryActivity::utf8Prev(const std::string& s, size_t pos) {
  if (pos == 0) return 0;
  pos--;
  while (pos > 0 && (static_cast<uint8_t>(s[pos]) & 0xC0) == 0x80) pos--;
  return pos;
}

size_t KeyboardEntryActivity::utf8Next(const std::string& s, size_t pos) {
  if (pos >= s.length()) return s.length();
  pos++;
  while (pos < s.length() && (static_cast<uint8_t>(s[pos]) & 0xC0) == 0x80) pos++;
  return pos;
}

void KeyboardEntryActivity::insertUtf8(const char* out) {
  if (!out || !*out) return;
  const size_t n = strlen(out);
  if (maxLength != 0 && text.length() + n > maxLength) return;
  if (cursorPos > text.length()) cursorPos = text.length();
  text.insert(cursorPos, out, n);
  cursorPos += n;
}

bool KeyboardEntryActivity::backspaceUtf8() {
  if (text.empty() || cursorPos == 0) return false;
  const size_t prev = utf8Prev(text, cursorPos);
  text.erase(prev, cursorPos - prev);
  cursorPos = prev;
  return true;
}

bool KeyboardEntryActivity::activateValue(const int16_t value, const bool longPress) {
  switch (value) {
    case fui::QWERTY_KEY_SHIFT:
      delPressCount = 0;
      hintVisible = false;
      // Letters: case toggle. Symbols: pages between "?123" and "#+=".
      shifted = !shifted;
      clampSelection();
      return true;
    case fui::QWERTY_KEY_MODE:
      delPressCount = 0;
      hintVisible = false;
      if (urlPanel) {
        urlPanel = false;
      } else {
        symbols = !symbols;
        shifted = false;
      }
      clampSelection();
      return true;
    case fui::QWERTY_KEY_LANG: {
      delPressCount = 0;
      hintVisible = false;
      const fui::KeyboardLayoutId nextId = keyboard_layouts::next(layoutId, inputType != InputType::Text);
      // The non-Latin tables draw the key even with one layout enabled; a
      // full-screen e-ink repaint for an unchanged keyboard costs a second.
      if (nextId == layoutId) return false;
      layoutId = nextId;
      // Shift is per-layer: carrying it across would strand the new layout in
      // upper case. Row widths differ between scripts (Cyrillic runs 12/11/11
      // against Latin's 10/9/9), so the selection has to be re-clamped.
      shifted = false;
      clampSelection();
      return true;
    }
    case URL_PANEL_KEY:
      delPressCount = 0;
      hintVisible = false;
      urlPanel = !urlPanel;
      symbols = false;
      shifted = false;
      clampSelection();
      return true;
    case fui::QWERTY_KEY_ENTER:
      onComplete(text);
      return false;
    case fui::QWERTY_KEY_BACKSPACE:
      if (longPress) {
        text.clear();
        cursorPos = 0;
        return true;
      }
      delPressCount++;
      if (delPressCount >= 2) {
        hintVisible = true;
        hintShowTime = millis();
      }
      backspaceUtf8();
      return true;
    default: {
      delPressCount = 0;
      hintVisible = false;
      // Kaft English letters with variants open the variant row instead.
      if (longPress && usesKaftEnglish() && openAccent(value)) return true;
      const fui::KeyboardLayout& layer = currentLayout();
      // keyboardAltOutputFor covers explicit alts and the letter case-flip.
      const char* out = longPress ? fui::keyboardAltOutputFor(layer, value) : nullptr;
      if (!out) out = fui::keyboardOutputFor(layer, value);
      if (!out) return false;
      insertUtf8(out);
      if (shifted && !symbols) {
        shifted = false;  // shift auto-releases after one character
        clampSelection();
      }
      return true;
    }
  }
}

bool KeyboardEntryActivity::clearAllOrAltOnSelected() {
  const fui::KeyboardKey* key = selectedKey();
  if (!key) return false;
  if (key->value == fui::QWERTY_KEY_BACKSPACE) {
    text.clear();
    cursorPos = 0;
    return true;
  }
  if (usesKaftEnglish() && openAccent(key->value)) return true;
  // Explicit alts and the letter case-flip, same as touch long-press.
  const char* alt = fui::keyboardAltOutputFor(currentLayout(), key->value);
  if (alt) {
    insertUtf8(alt);
    return true;
  }
  return false;
}

namespace {
// Stands for one masked byte in Kaft's display text, so its offsets stay those of the text. Shown as a dot.
constexpr char MASK_BYTE = '\x01';

std::string withDots(const std::string& s) {
  std::string shown;
  shown.reserve(s.length() * 3);
  for (const char c : s) {
    if (c == MASK_BYTE) {
      shown += "•";
    } else {
      shown += c;
    }
  }
  return shown;
}
}  // namespace

std::string KeyboardEntryActivity::displayTextForCurrentState() const {
  std::string displayText = text;
  if (inputType != InputType::Password || passwordVisible) {
    return displayText;
  }

  // Keep byte offsets aligned with text, but never reveal a lone UTF-8 byte.
  const size_t revealEnd = cursorMode ? 0 : std::min(cursorPos, text.length());
  const size_t revealStart = utf8Prev(text, revealEnd);
  const char mask = GUI.hasKeyboard() ? MASK_BYTE : '*';
  for (size_t i = 0; i < displayText.length(); i++) {
    if (i < revealStart || i >= revealEnd) {
      displayText[i] = mask;
    }
  }
  return displayText;
}

namespace {
// Figma "Rename file", in design px.
constexpr int KAFT_FIELD_TOP = 16;   // below the header
constexpr int KAFT_FIELD_SIDE = 16;  // from the screen edge
constexpr int KAFT_FIELD_HEIGHT = 48;
constexpr int KAFT_FIELD_INSET = 14;   // box edge to text
constexpr int KAFT_TEXT_GAP = 8;       // text to clear button
constexpr int KAFT_CLEAR_BOX = 40;
constexpr int KAFT_CLEAR_PAD = 4;      // clear button from the box's right and top
constexpr int KAFT_CHECK_GAP = 8;      // field to the Show password row
constexpr int KAFT_CHECK_HEIGHT = 40;
constexpr int KAFT_CARET_HEIGHT = 28;
constexpr int KAFT_HINT_BAND = 50;

// Kaft types in Allo Medium 20 (the key label face: its Bold style); other themes keep UI 12.
int fieldFont() { return GUI.hasKeyboard() ? UI_KEY_FONT_ID : UI_12_FONT_ID; }
EpdFontFamily::Style fieldStyle() { return GUI.hasKeyboard() ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR; }
}  // namespace

int KeyboardEntryActivity::measureRange(std::string& s, const int start, const int end) const {
  if (end <= start) return 0;
  // s[end] is writable even at s.length() (the terminator slot); only '\0' may
  // be written there, which is exactly what the measurement needs.
  const char saved = s[end];
  s[end] = '\0';
  const bool masked = memchr(s.c_str() + start, MASK_BYTE, end - start) != nullptr;
  const int width = masked ? renderer.getTextAdvanceX(fieldFont(), withDots(s.c_str() + start).c_str(), fieldStyle())
                           : renderer.getTextAdvanceX(fieldFont(), s.c_str() + start, fieldStyle());
  s[end] = saved;
  return width;
}

bool KeyboardEntryActivity::rangeIsRtl(std::string& s, const int start, const int end) const {
  if (end <= start) return false;
  const char saved = s[end];
  s[end] = '\0';
  const bool isRtl = BidiUtils::detectParagraphLevel(s.c_str() + start, 0, end - start) != 0;
  s[end] = saved;
  return isRtl;
}

int KeyboardEntryActivity::lineBreakEnd(std::string& s, const int start, const int maxWidth) const {
  const int len = static_cast<int>(s.length());
  if (measureRange(s, start, len) <= maxWidth) return len;
  int lo = start + 1;
  int hi = len - 1;
  int best = start + 1;
  while (lo <= hi) {
    const int mid = lo + (hi - lo) / 2;
    if (measureRange(s, start, mid) <= maxWidth) {
      best = mid;
      lo = mid + 1;
    } else {
      hi = mid - 1;
    }
  }

  // The byte-index search can stop inside a character; snap back to a boundary,
  // keeping one whole character so the wrap loop always advances.
  const int firstCharEnd = static_cast<int>(utf8Next(s, static_cast<size_t>(start)));
  while (best > start && (static_cast<uint8_t>(s[best]) & 0xC0) == 0x80) best--;
  // Widths measured mid-character are unreliable, so the search can overshoot.
  while (best > firstCharEnd && measureRange(s, start, best) > maxWidth) {
    best = static_cast<int>(utf8Prev(s, static_cast<size_t>(best)));
  }
  return best < firstCharEnd ? firstCharEnd : best;
}

bool KeyboardEntryActivity::showsClearButton() const { return GUI.hasKeyboard() && !text.empty(); }

// Figma "Rename file" field: a 48 design px box, 16 below the header and 16 in
// from the sides (Figma has 32); text 14 in from its edge; the clear button a
// 40 design px square 4 in from the right and top.
KeyboardEntryActivity::KaftField KeyboardEntryActivity::kaftField() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect content = UITheme::getContentArea(renderer);
  const int side = designToLogical(renderer, KAFT_FIELD_SIDE);
  const int height = designToLogical(renderer, KAFT_FIELD_HEIGHT);
  const int inset = designToLogical(renderer, KAFT_FIELD_INSET);
  const int clear = designToLogical(renderer, KAFT_CLEAR_BOX);
  const int pad = designToLogical(renderer, KAFT_CLEAR_PAD);
  KaftField g;
  g.box = fui::Rect{static_cast<int16_t>(content.x + side),
                    static_cast<int16_t>(metrics.topPadding + metrics.headerHeight +
                                         designToLogical(renderer, KAFT_FIELD_TOP)),
                    static_cast<int16_t>(content.width - 2 * side), static_cast<int16_t>(height)};
  g.clear = fui::Rect{static_cast<int16_t>(g.box.x + g.box.width - pad - clear), static_cast<int16_t>(g.box.y + pad),
                      static_cast<int16_t>(clear), static_cast<int16_t>(clear)};
  g.textLeft = g.box.x + inset;
  const int gap = designToLogical(renderer, KAFT_TEXT_GAP);
  g.textRight = showsClearButton() ? g.clear.x - gap : g.box.x + g.box.width - inset;
  if (inputType == InputType::Password) {
    const int rowY = g.box.y + g.box.height + designToLogical(renderer, KAFT_CHECK_GAP);
    const int rowHeight = designToLogical(renderer, KAFT_CHECK_HEIGHT);
    // Landscape on a small screen has no room between the field and the keys; the row is left out there.
    if (rowY + rowHeight <= keyboardRect().y) {
      g.showPassword = fui::Rect{g.box.x, static_cast<int16_t>(rowY), g.box.width, static_cast<int16_t>(rowHeight)};
    }
  }
  return g;
}

// The slice of the text the one-line field shows: from the start while the
// caret fits, else scrolled so the caret sits at the right end.
KeyboardEntryActivity::KaftView KeyboardEntryActivity::kaftView(std::string& s, const KaftField& g) const {
  const int maxWidth = g.textRight - g.textLeft;
  const int cursor = static_cast<int>(std::min(cursorPos, s.length()));
  int start = 0;
  while (start < cursor && measureRange(s, start, cursor) > maxWidth) {
    start = static_cast<int>(utf8Next(s, static_cast<size_t>(start)));
  }
  KaftView v;
  v.start = start;
  v.end = lineBreakEnd(s, start, maxWidth);
  v.width = measureRange(s, v.start, v.end);
  v.rtl = rangeIsRtl(s, v.start, v.end);
  return v;
}

bool KeyboardEntryActivity::kaftCursorFromPoint(const int x, const int y, size_t& position) const {
  const KaftField g = kaftField();
  if (y < g.box.y || y >= g.box.y + g.box.height || x < g.box.x || x >= g.box.x + g.box.width) return false;
  std::string displayText = displayTextForCurrentState();
  const KaftView v = kaftView(displayText, g);
  if (x <= g.textLeft) {
    position = static_cast<size_t>(v.rtl ? v.end : v.start);
    return true;
  }
  if (x >= g.textLeft + v.width) {
    position = static_cast<size_t>(v.rtl ? v.start : v.end);
    return true;
  }
  int previousWidth = 0;
  for (int i = v.start; i < v.end;) {
    const int next = static_cast<int>(utf8Next(displayText, static_cast<size_t>(i)));
    const int nextWidth = measureRange(displayText, v.start, next);
    const int halfAdvance = (nextWidth - previousWidth) / 2;
    const int midpoint =
        v.rtl ? g.textLeft + v.width - previousWidth - halfAdvance : g.textLeft + previousWidth + halfAdvance;
    if ((v.rtl && x >= midpoint) || (!v.rtl && x < midpoint)) {
      position = static_cast<size_t>(i);
      return true;
    }
    previousWidth = nextWidth;
    i = next;
  }
  position = static_cast<size_t>(v.end);
  return true;
}

// Box, clear button, one line of text with its caret, and the Show password checkbox.
void KeyboardEntryActivity::drawKaftField(std::string& displayText) {
  const KaftField g = kaftField();
  const bool isPassword = inputType == InputType::Password;
  GUI.drawTextField(renderer, Rect{g.box.x, g.box.y, g.box.width, g.box.height}, 0, cursorMode);
  if (showsClearButton()) {
    GUI.drawTextFieldClear(renderer, Rect{g.clear.x, g.clear.y, g.clear.width, g.clear.height});
  }

  const int font = fieldFont();
  const EpdFontFamily::Style style = fieldStyle();
  const int lineHeight = renderer.getLineHeight(font);
  const int lineY = g.box.y + (g.box.height - lineHeight) / 2;
  const KaftView v = kaftView(displayText, g);
  const std::string lineText = displayText.substr(v.start, v.end - v.start);

  const size_t cursor = std::min(cursorPos, displayText.length());
  const size_t cursorBytes = cursor < text.length() ? utf8Next(text, cursor) - cursor : 0;
  char cursorChar[8] = {};
  char displayCursorChar[8] = {};
  if (cursorBytes > 0) {
    const size_t n = std::min(cursorBytes, sizeof(cursorChar) - 1);
    memcpy(cursorChar, text.data() + cursor, n);
    memcpy(displayCursorChar, displayText.data() + cursor, n);
  }
  const int cursorCharWidth =
      std::max(6, cursorBytes > 0 ? renderer.getTextWidth(font, cursorChar, style) : 0);

  // Caret x: advance of the text before it (from the right edge for right-to-left lines).
  const int beforeWidth =
      cursor > static_cast<size_t>(v.start) ? measureRange(displayText, v.start, static_cast<int>(cursor)) : 0;
  int cursorX = v.rtl ? g.textLeft + v.width - beforeWidth : g.textLeft + beforeWidth;
  if (cursorBytes > 0 && !v.rtl) {
    const std::string through = withDots(displayText.substr(v.start, cursor - v.start) + displayCursorChar);
    const int throughWidth = renderer.getTextAdvanceX(font, through.c_str(), style);
    const int charAdvance = renderer.getTextAdvanceX(font, withDots(displayCursorChar).c_str(), style);
    cursorX += throughWidth - beforeWidth - charAdvance;  // kerning with the previous letter
  }

  const bool blockCursor = cursorMode && !togglePos;
  if (blockCursor && isPassword && !passwordVisible && cursor >= static_cast<size_t>(v.start)) {
    // Skip the slot under the block; its real letter is drawn over the block below.
    renderer.drawText(font, g.textLeft, lineY, withDots(displayText.substr(v.start, cursor - v.start)).c_str(), true,
                      style);
    const int after = static_cast<int>(cursor + cursorBytes);
    if (after < v.end) {
      renderer.drawText(font, cursorX + cursorCharWidth, lineY,
                        withDots(displayText.substr(after, v.end - after)).c_str(), true, style);
    }
  } else {
    renderer.drawText(font, g.textLeft, lineY, withDots(lineText).c_str(), true, style);
  }

  if (blockCursor) {
    constexpr int blockPadding = 1;
    renderer.fillRect(cursorX - blockPadding, lineY, cursorCharWidth + blockPadding * 2, lineHeight, true);
    if (cursorBytes > 0) renderer.drawText(font, cursorX, lineY, cursorChar, false, style);
  } else {
    // Figma: 2 x 28 design px bar.
    const int caretH = designToLogical(renderer, KAFT_CARET_HEIGHT);
    renderer.fillRect(cursorX, g.box.y + (g.box.height - caretH) / 2, designToLogical(renderer, 2), caretH, true);
  }

  const fui::Rect& row = g.showPassword;
  const bool hasRow = row.height > 0;
  if (hasRow) {
    GUI.drawTextFieldCheckbox(renderer, Rect{row.x, row.y, row.width, row.height}, tr(STR_SHOW_PASSWORD),
                              passwordVisible, cursorMode && togglePos);
  }

  if (hintVisible && cursorMode && !text.empty()) {
    const int hintLh = renderer.getLineHeight(SMALL_FONT_ID);
    const fui::Rect& above = hasRow ? row : g.box;
    const int y = above.y + above.height + designToLogical(renderer, hasRow ? KAFT_CHECK_GAP : 16);
    if (isPassword && togglePos) {
      renderer.drawCenteredText(SMALL_FONT_ID, y, tr(STR_KB_HINT_RETURN_CURSOR), true);
    } else {
      renderer.drawCenteredText(SMALL_FONT_ID, y, tr(STR_KB_HINT_MOVE_CURSOR), true);
      if (isPassword) {
        renderer.drawCenteredText(SMALL_FONT_ID, y + hintLh, tr(STR_KB_HINT_REACH_SHOW_PASSWORD), true);
      }
    }
  }
}

bool KeyboardEntryActivity::cursorPositionFromPoint(const int x, const int y, size_t& position) const {
  // Key taps are the overwhelmingly common case; they land on the keyboard,
  // never the text field, so skip the wrap/measure work entirely.
  if (y >= keyboardRect().y) return false;
  if (GUI.hasKeyboard()) return kaftCursorFromPoint(x, y, position);

  const auto& metrics = UITheme::getInstance().getMetrics();
  // Text and cursor hit-testing live in the same bezel-safe content box the
  // field underline (drawTextField) and keyboard use; deriving the margin from
  // getScreenWidth() instead offset taps from the glyphs by content.x on
  // inset panels (EEGO A4).
  const Rect content = UITheme::getContentArea(renderer);

  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int inputStartY = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing +
                          metrics.verticalSpacing * 4 + metrics.keyboardVerticalOffset;

  int availableWidth = content.width;
  if (gpio.deviceIsX3()) {
    availableWidth -= 2 * metrics.sideButtonHintsWidth;
  }
  const int effectiveMargin = (content.width - availableWidth * metrics.keyboardTextFieldWidthPercent / 100) / 2;
  const int textLeft = content.x + effectiveMargin;
  const int toggleGap = inputType == InputType::Password ? 4 : 0;
  const int toggleReserve = inputType == InputType::Password ? std::max(renderer.getTextWidth(UI_12_FONT_ID, "[abc]"),
                                                                        renderer.getTextWidth(UI_12_FONT_ID, "[•••]")) +
                                                                   toggleGap
                                                             : 0;
  const int textAreaWidth = content.width - 2 * effectiveMargin - toggleReserve;
  const int maxLineWidth = textAreaWidth;
  const bool centerText = metrics.keyboardCenteredText;
  std::string displayText = displayTextForCurrentState();

  int lineStartIdx = 0;
  int lineY = inputStartY;

  while (true) {
    const int lineEndIdx = lineBreakEnd(displayText, lineStartIdx, maxLineWidth);
    const int textWidth = measureRange(displayText, lineStartIdx, lineEndIdx);
    const int lineStartX = centerText ? textLeft + (maxLineWidth - textWidth) / 2 : textLeft;
    const bool isRtl = rangeIsRtl(displayText, lineStartIdx, lineEndIdx);

    if (y >= lineY - metrics.verticalSpacing && y < lineY + lineHeight + metrics.verticalSpacing) {
      if (x <= lineStartX) {
        position = static_cast<size_t>(isRtl ? lineEndIdx : lineStartIdx);
        return true;
      }
      if (x >= lineStartX + textWidth) {
        position = static_cast<size_t>(isRtl ? lineStartIdx : lineEndIdx);
        return true;
      }

      int previousWidth = 0;
      for (int i = lineStartIdx; i < lineEndIdx;) {
        const int next = static_cast<int>(utf8Next(displayText, static_cast<size_t>(i)));
        const int nextWidth = measureRange(displayText, lineStartIdx, next);
        const int halfAdvance = (nextWidth - previousWidth) / 2;
        const int midpoint =
            isRtl ? lineStartX + textWidth - previousWidth - halfAdvance : lineStartX + previousWidth + halfAdvance;
        if ((isRtl && x >= midpoint) || (!isRtl && x < midpoint)) {
          position = static_cast<size_t>(i);
          return true;
        }
        previousWidth = nextWidth;
        i = next;
      }
      position = static_cast<size_t>(lineEndIdx);
      return true;
    }

    if (lineEndIdx == static_cast<int>(displayText.length())) {
      const int underlineBottom = lineY + lineHeight + metrics.verticalSpacing + 8;
      if (y >= inputStartY - metrics.verticalSpacing && y < underlineBottom && x >= textLeft &&
          x < textLeft + maxLineWidth + toggleReserve) {
        const bool insideText = x < lineStartX + textWidth;
        position = static_cast<size_t>(insideText == isRtl ? lineEndIdx : lineStartIdx);
        return true;
      }
      return false;
    }

    lineY += lineHeight;
    lineStartIdx = lineEndIdx;
  }
}

fui::Rect KeyboardEntryActivity::keyboardRect() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect content = UITheme::getContentArea(renderer);  // clear the bezel on rounded panels
  const int pageHeight = renderer.getScreenHeight();
  const int rows = currentLayout().rowCount;
  const bool hasTouch = mappedInput.hasTouch();
  const int height = keysHeightFor(rows, hasTouch);
  if (GUI.hasKeyboard()) {
    const Rect dock = UITheme::getBottomDock(renderer, height);
    return fui::Rect{static_cast<int16_t>(dock.x), static_cast<int16_t>(dock.y), static_cast<int16_t>(dock.width),
                     static_cast<int16_t>(dock.height)};
  }
  const int hintGap = hasTouch ? metrics.verticalSpacing - metrics.keyboardVerticalOffset : BUTTON_KEYBOARD_HINT_GAP;
  const int y = pageHeight - metrics.buttonHintsHeight - height - hintGap;
  return fui::Rect{static_cast<int16_t>(content.x), static_cast<int16_t>(y), static_cast<int16_t>(content.width),
                   static_cast<int16_t>(hasTouch ? pageHeight - y : height)};
}

void KeyboardEntryActivity::loop() {
  int tx = 0;
  int ty = 0;

  size_t touchedCursorPos = 0;
  if (GUI.hasKeyboard() && !accentOpen && mappedInput.wasScreenTapped(tx, ty)) {
    const auto hit = [&](const fui::Rect& r) {
      return tx >= r.x && tx < r.x + r.width && ty >= r.y && ty < r.y + r.height;
    };
    const KaftField field = kaftField();
    if (hit(field.showPassword)) {
      haptic_feedback::touchAction();
      passwordVisible = !passwordVisible;
      touchRouter.reset();
      requestUpdate();
      return;
    }
    if (showsClearButton() && hit(field.clear)) {
      haptic_feedback::touchAction();
      text.clear();
      cursorPos = 0;
      cursorMode = false;
      togglePos = false;
      hintVisible = false;
      touchRouter.reset();
      requestUpdate();
      return;
    }
  }
  if (mappedInput.wasScreenTapped(tx, ty) && !accentOpen && cursorPositionFromPoint(tx, ty, touchedCursorPos)) {
    haptic_feedback::touchAction();
    cursorPos = std::min(touchedCursorPos, text.length());
    // The masked text field maps taps per byte; snap back to a boundary so
    // the cursor never lands inside a multi-byte character.
    while (cursorPos > 0 && cursorPos < text.length() && (static_cast<uint8_t>(text[cursorPos]) & 0xC0) == 0x80) {
      cursorPos--;
    }
    cursorMode = false;
    togglePos = false;
    hintVisible = false;
    touchRouter.reset();
    requestUpdate();
    return;
  }

  if (!cursorMode && interactionsReady) {
    const bool pressedDown = mappedInput.wasScreenTouchDown(tx, ty);
    int tapX = 0;
    int tapY = 0;
    const bool tapped = mappedInput.wasScreenTapped(tapX, tapY);
    int hx = 0;
    int hy = 0;
    const bool inContact = mappedInput.isScreenTouchHeld(hx, hy);

    const fui::TouchHoldRouter::Result result =
        touchRouter.update(interactions, pressedDown, static_cast<int16_t>(tx), static_cast<int16_t>(ty), tapped,
                           static_cast<int16_t>(tapX), static_cast<int16_t>(tapY), inContact, millis());
    if (result.event) {
      if (accentOpen) {
        // The variant row takes the tap; any other key only closes it.
        insertAccent(result.event.value - ACCENT_VALUE_BASE);
        requestUpdate();
        return;
      }
      syncSelectionToValue(result.event.value);
      if (activateValue(result.event.value, result.event.longPress)) {
        haptic_feedback::touchAction(result.event.longPress);
        // Done/OK returns false above, so an exiting tap never flashes.
        if (!result.event.longPress) {
          // A new tap replaces any clear that was due; its frame will show the key.
          flashClearDue = false;
          flashKey.store(result.event.value);
        }
        requestUpdate();
      }
      // A long-press that opened the variant row also owns the release after it.
      if (accentOpen) accentSwallowRelease = true;
      return;
    }
    // Keyboard theme skips press repaints (taps show through flashKey); a cancel still repaints
    // so a key drawn pressed does not stay inverted.
    if (result.activeChanged && (!GUI.hasKeyboard() || !pressedDown)) {
      requestUpdate();
    }
    // A tap that routes to nothing dismisses the variant row, except the
    // release of the long-press that opened it.
    if (accentOpen && tapped) {
      if (accentSwallowRelease) {
        accentSwallowRelease = false;
      } else {
        closeAccent();
        requestUpdate();
      }
    }
    if (pressedDown || tapped) {
      return;
    }
  }

  if (!cursorMode && mappedInput.wasPressed(MappedInputManager::Button::Up)) {
    upHeld = true;
    upLongHandled = false;
  }

  if (upHeld && !upLongHandled && mappedInput.isPressed(MappedInputManager::Button::Up) &&
      mappedInput.getHeldTime() > LONG_PRESS_MS) {
    cursorMode = true;
    upLongHandled = true;
    hintVisible = true;
    hintShowTime = millis();
    requestUpdate();
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    if (upHeld && !upLongHandled && !cursorMode) {
      if (accentOpen) {
        closeAccent();
      } else {
        moveSelectionRow(-1);
      }
      requestUpdate();
    }
    upHeld = false;
    upLongHandled = false;
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Down)) {
    downHeld = true;
    if (cursorMode) {
      togglePos = false;
      // Kaft's checkbox keeps its state.
      if (!GUI.hasKeyboard()) passwordVisible = false;
      cursorMode = false;
      hintVisible = false;
      downLongHandled = true;
      requestUpdate();
    } else {
      downLongHandled = false;
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    if (downHeld && !downLongHandled && !cursorMode) {
      if (accentOpen) {
        closeAccent();
      } else {
        moveSelectionRow(1);
      }
      requestUpdate();
    }
    downHeld = false;
    downLongHandled = false;
  }

  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Left}, [this] {
    if (cursorMode) return;
    if (accentOpen) {
      const int n = accentCount;
      accentSel = (accentSel + n - 1) % n;
    } else {
      moveSelectionCol(-1);
    }
    requestUpdate();
  });

  if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    if (cursorMode) {
      if (togglePos) {
        cursorPos = savedCursorPos;
        togglePos = false;
        requestUpdate();
      } else if (cursorPos > 0) {
        cursorPos = utf8Prev(text, cursorPos);
        requestUpdate();
      }
    }
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Right)) {
    if (cursorMode && inputType == InputType::Password && !togglePos) {
      rightHeld = true;
      rightLongHandled = false;
      rightStartCursorPos = cursorPos;
    }
  }

  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Right}, [this] {
    if (cursorMode) return;
    if (accentOpen) {
      const int n = accentCount;
      accentSel = (accentSel + 1) % n;
    } else {
      moveSelectionCol(1);
    }
    requestUpdate();
  });

  if (rightHeld && !rightLongHandled && mappedInput.isPressed(MappedInputManager::Button::Right) &&
      mappedInput.getHeldTime() > LONG_PRESS_MS) {
    if (cursorMode && inputType == InputType::Password && !togglePos) {
      savedCursorPos = rightStartCursorPos;
      togglePos = true;
      rightLongHandled = true;
      requestUpdate();
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    if (cursorMode && inputType == InputType::Password) {
      rightHeld = false;
      rightLongHandled = false;
    }
    if (cursorMode && !togglePos && cursorPos < text.length()) {
      cursorPos = utf8Next(text, cursorPos);
      requestUpdate();
    }
    if (cursorMode) return;
    rightHeld = false;
    rightLongHandled = false;
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    confirmHeld = true;
    confirmLongHandled = false;
  }

  const fui::KeyboardKey* selKey = selectedKey();
  const bool selectedDel = selKey && selKey->value == fui::QWERTY_KEY_BACKSPACE;

  if (confirmHeld && !confirmLongHandled && mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() > DEL_LONG_PRESS_MS && selectedDel) {
    clearAllOrAltOnSelected();
    confirmLongHandled = true;
    requestUpdate();
  }

  if (confirmHeld && !confirmLongHandled && mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() > LONG_PRESS_MS) {
    if (!accentOpen && !selectedDel && clearAllOrAltOnSelected()) {
      requestUpdate();
      confirmLongHandled = true;
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (confirmHeld && !confirmLongHandled && !cursorMode) {
      if (accentOpen) {
        insertAccent(accentSel);
        requestUpdate();
      } else if (selKey && activateValue(selKey->value, false)) {
        requestUpdate();
      }
    } else if (confirmHeld && !confirmLongHandled && cursorMode && inputType == InputType::Password && togglePos) {
      passwordVisible = !passwordVisible;
      requestUpdate();
    }
    confirmHeld = false;
    confirmLongHandled = false;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (accentOpen) {
      closeAccent();
      requestUpdate();
    } else {
      onCancel();
    }
  }

  if (hintVisible && !cursorMode && millis() - hintShowTime > 4000) {
    hintVisible = false;
    requestUpdate();
  }

  // Restore the flashed key only once taps have gone quiet, not between taps.
  if (flashPending && renderer.refreshBusy()) flashShownAt = millis();
  if (flashPending && flashKey.load() == NO_FLASH_KEY && millis() - flashShownAt.load() >= FLASH_IDLE_MS) {
    // Much later than that, this screen was covered (the control panel): it needs a complete frame.
    if (millis() - flashShownAt.load() >= 2 * FLASH_IDLE_MS) redrawKeys = true;
    flashPending = false;
    flashClearDue = true;
    requestUpdate();
  }
}

void KeyboardEntryActivity::render(RenderLock&&) {
  renderer.clearScreen();

  const auto pageWidth = renderer.getScreenWidth();
  const Rect content = UITheme::getContentArea(renderer);  // bezel-safe content bounds
  const auto& metrics = UITheme::getInstance().getMetrics();

  const Rect headerBand{0, metrics.topPadding, pageWidth, metrics.headerHeight};
  if (headerValue.empty()) {
    GUI.drawHeader(renderer, headerBand, title.c_str());
  } else {
    GUI.drawValueHeader(renderer, headerBand, title.c_str(), headerValue.c_str());
  }

  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int inputStartY = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing +
                          metrics.verticalSpacing * 4 + metrics.keyboardVerticalOffset;
  int inputHeight = 0;

  std::string displayText = displayTextForCurrentState();

  const bool isPassword = (inputType == InputType::Password);
  if (GUI.hasKeyboard()) {
    drawKaftField(displayText);
  } else {
    // Field text/cursor share the bezel-safe content box the underline and
    // keyboard use (matches cursorPositionFromPoint); content.x offsets them past
    // the bezel on inset panels (EEGO A4).
    int availableWidth = content.width;
    if (gpio.deviceIsX3()) {
      availableWidth -= 2 * metrics.sideButtonHintsWidth;
    }
    const int effectiveMargin = (content.width - availableWidth * metrics.keyboardTextFieldWidthPercent / 100) / 2;
    const int textLeft = content.x + effectiveMargin;
    const int toggleGap = isPassword ? 4 : 0;
    const int toggleReserve = isPassword ? std::max(renderer.getTextWidth(UI_12_FONT_ID, "[abc]"),
                                                    renderer.getTextWidth(UI_12_FONT_ID, "[•••]")) +
                                               toggleGap
                                         : 0;
    const int textAreaWidth = content.width - 2 * effectiveMargin - toggleReserve;
    const int maxLineWidth = textAreaWidth;
    const bool centerText = metrics.keyboardCenteredText;

    // The cursor spans a whole code point: a lone byte of it renders as a replacement glyph.
    // Masking is per byte, so displayText keeps text's length and the same span applies to both.
    const size_t cursorCharBytes = (cursorPos < text.length()) ? utf8Next(text, cursorPos) - cursorPos : 0;
    char cursorChar[8] = {};         // the character under the cursor
    char displayCursorChar[8] = {};  // same span of displayText, masked for passwords
    if (cursorCharBytes > 0) {
      const size_t n = std::min(cursorCharBytes, sizeof(cursorChar) - 1);
      memcpy(cursorChar, text.data() + cursorPos, n);
      memcpy(displayCursorChar, displayText.data() + cursorPos, n);
    }

    int cursorCharWidth = 6;
    if (cursorCharBytes > 0) {
      int w = renderer.getTextWidth(UI_12_FONT_ID, cursorChar);
      if (w > cursorCharWidth) cursorCharWidth = w;
    }

    int lineStartIdx = 0;
    int textWidth = 0;
    int cursorPixelX = textLeft;
    int cursorLineY = inputStartY;
    bool cursorDrawn = false;

    while (true) {
      const int lineEndIdx = lineBreakEnd(displayText, lineStartIdx, maxLineWidth);
      const std::string lineText = displayText.substr(lineStartIdx, lineEndIdx - lineStartIdx);
      textWidth = renderer.getTextAdvanceX(UI_12_FONT_ID, lineText.c_str(), EpdFontFamily::REGULAR);
      {
        const bool isRtl = rangeIsRtl(displayText, lineStartIdx, lineEndIdx);
        const int lineStartX = centerText ? textLeft + (maxLineWidth - textWidth) / 2 : textLeft;
        const bool isLastLine = (lineEndIdx == static_cast<int>(displayText.length()));
        bool isCursorLine = false;
        if (!cursorDrawn && cursorPos >= lineStartIdx &&
            (isLastLine ? cursorPos <= lineEndIdx : cursorPos < lineEndIdx)) {
          std::string beforeCursor;
          if (isPassword && !passwordVisible && cursorMode) {
            beforeCursor = std::string(cursorPos - lineStartIdx, '*');
          } else {
            beforeCursor = displayText.substr(lineStartIdx, cursorPos - lineStartIdx);
          }
          int beforeWidth = renderer.getTextAdvanceX(UI_12_FONT_ID, beforeCursor.c_str(), EpdFontFamily::REGULAR);
          int throughCursorWidth = beforeWidth;
          int kernOffset = 0;
          if (cursorCharBytes > 0) {
            std::string beforeAndCursor = beforeCursor + displayCursorChar;
            throughCursorWidth = renderer.getTextAdvanceX(UI_12_FONT_ID, beforeAndCursor.c_str(), EpdFontFamily::REGULAR);
            int charAdvance = renderer.getTextAdvanceX(UI_12_FONT_ID, displayCursorChar, EpdFontFamily::REGULAR);
            kernOffset = throughCursorWidth - beforeWidth - charAdvance;
          }
          if (isRtl) {
            const int logicalWidth = cursorMode && cursorCharBytes > 0 ? throughCursorWidth : beforeWidth;
            cursorPixelX = lineStartX + textWidth - logicalWidth;
          } else {
            cursorPixelX = lineStartX + beforeWidth + kernOffset;
          }
          cursorLineY = inputStartY + inputHeight;
          cursorDrawn = true;
          isCursorLine = true;
        }

        if (isCursorLine && cursorMode && isPassword && !passwordVisible && !togglePos) {
          // Draw text in 3 parts to avoid block cursor overflowing onto next char.
          // Outside Kaft, displayText uses '*' for all chars; actual char may be wider than '*'.
          // Part 1: chars before cursor position
          const std::string part1 = displayText.substr(lineStartIdx, cursorPos - lineStartIdx);
          renderer.drawText(UI_12_FONT_ID, lineStartX, inputStartY + inputHeight, part1.c_str());
          // Part 2: skip cursor slot (block + actual char drawn later)
          // Part 3: chars after cursor position (skip char under cursor), starting at cursorPixelX + cursorCharWidth
          const int afterStart = static_cast<int>(cursorPos + cursorCharBytes);
          const int afterEnd = lineEndIdx;
          if (afterStart < afterEnd) {
            const std::string part3 = displayText.substr(afterStart, afterEnd - afterStart);
            renderer.drawText(UI_12_FONT_ID, cursorPixelX + cursorCharWidth, inputStartY + inputHeight, part3.c_str());
          }
        } else {
          renderer.drawText(UI_12_FONT_ID, lineStartX, inputStartY + inputHeight, lineText.c_str());
        }
        if (lineEndIdx == static_cast<int>(displayText.length())) {
          break;
        }

        inputHeight += lineHeight;
        lineStartIdx = lineEndIdx;
      }
    }

    const int fieldWidth = (inputHeight > 0) ? maxLineWidth : textWidth;
    const int lineMargin = effectiveMargin;
    GUI.drawTextField(renderer, Rect{content.x, inputStartY, content.width, inputHeight}, fieldWidth, cursorMode,
                      lineMargin, content.width - 2 * lineMargin);

    if (cursorMode && !togglePos && cursorPos <= displayText.length()) {
      static constexpr int blockPadding = 1;
      renderer.fillRect(cursorPixelX - blockPadding, cursorLineY, cursorCharWidth + blockPadding * 2, lineHeight, true);
      if (cursorCharBytes > 0) {
        renderer.drawText(UI_12_FONT_ID, cursorPixelX, cursorLineY, cursorChar, false);
      }
    } else if (cursorPos <= displayText.length()) {
      // A plain 2 design px bar, the height of the line.
      renderer.fillRect(cursorPixelX, cursorLineY, designToLogical(renderer, 2), lineHeight, true);
    }

    if (isPassword) {
      const char* toggleLabel = passwordVisible ? "[•••]" : "[abc]";
      const int toggleWidth = renderer.getTextWidth(UI_12_FONT_ID, toggleLabel);
      const int toggleX = content.x + content.width - effectiveMargin - toggleWidth;
      const int toggleY = inputStartY + inputHeight;
      const bool toggleSelected = cursorMode && togglePos;

      if (toggleSelected) {
        renderer.fillRect(toggleX - 2, toggleY, toggleWidth + 5, lineHeight + 3, true);
        renderer.drawText(UI_12_FONT_ID, toggleX, toggleY, toggleLabel, false);
      } else {
        renderer.drawText(UI_12_FONT_ID, toggleX, toggleY, toggleLabel, true);
      }
    }

    if (hintVisible && cursorMode && !text.empty()) {
      const int hintLh = renderer.getLineHeight(SMALL_FONT_ID);
      const int underlineY = inputStartY + inputHeight + lineHeight + metrics.verticalSpacing;
      const int hintY = underlineY + 4;
      int hintLineY = hintY;
      if (inputType == InputType::Password && togglePos) {
        renderer.drawCenteredText(
            SMALL_FONT_ID, hintLineY,
            passwordVisible ? tr(STR_KB_HINT_TOGGLE_HIDE_PASSWORD) : tr(STR_KB_HINT_TOGGLE_SHOW_PASSWORD), true);
        hintLineY += hintLh;
        renderer.drawCenteredText(SMALL_FONT_ID, hintLineY, tr(STR_KB_HINT_RETURN_CURSOR), true);
      } else {
        renderer.drawCenteredText(SMALL_FONT_ID, hintLineY, tr(STR_KB_HINT_MOVE_CURSOR), true);
        hintLineY += hintLh;
        if (inputType == InputType::Password) {
          const char* passTip = passwordVisible ? tr(STR_KB_HINT_HIDE_PASSWORD) : tr(STR_KB_HINT_SHOW_PASSWORD);
          renderer.drawCenteredText(SMALL_FONT_ID, hintLineY, passTip, true);
        }
      }
    }
  }

  const fui::Rect kbRect = keyboardRect();
  const int keysHeight = keysHeightFor(currentLayout().rowCount, mappedInput.hasTouch());
  const fui::Rect keysRect{kbRect.x, static_cast<int16_t>(kbRect.y + (kbRect.height - keysHeight) / 2), kbRect.width,
                           static_cast<int16_t>(keysHeight)};

  const int tipsLh = renderer.getLineHeight(SMALL_FONT_ID);
  const int underlineBottom = inputStartY + inputHeight + lineHeight + metrics.verticalSpacing + 4;
  auto drawTip = [&](const char* tip, int y) { renderer.drawCenteredText(SMALL_FONT_ID, y, tip, true); };

  // Reserve the Clear Text row even when the entry is empty.
  const int tipCount = cursorMode ? 1 : urlPanel ? 3 : symbols ? 2 : 3 + (inputType == InputType::Url ? 1 : 0);
  const int tipsHeight = (tipCount + 1) * tipsLh;
  // Reserve cursor instructions even for an empty field; passwords need a second row.
  const int tipsTop = underlineBottom + (cursorMode ? (isPassword ? 2 : 1) * tipsLh : 0);

  if (!GUI.hasKeyboard() && !accentOpen && kbRect.y - tipsTop >= tipsHeight) {
    int y = tipsTop + (kbRect.y - tipsTop - tipsHeight) / 2;
    drawTip(tr(STR_KB_TIPS), y);
    y += tipsLh;
    if (!cursorMode) {
      drawTip(tr(STR_KB_HINT_EDIT_ENTRY), y);
      y += tipsLh;
    }
    if (cursorMode) {
      drawTip(tr(STR_KB_HINT_RETURN_KEYBOARD), y);
    } else if (urlPanel) {
      drawTip(tr(STR_KB_HINT_EXIT_URL_MODE), y);
      y += tipsLh;
      if (!text.empty()) {
        drawTip(tr(STR_KB_HINT_CLEAR_TEXT), y);
      }
    } else if (symbols) {
      if (!text.empty()) {
        drawTip(tr(STR_KB_HINT_CLEAR_TEXT), y);
      }
    } else {
      const char* altCharTip;
      if (inputType == InputType::Url) {
        altCharTip = tr(STR_KB_HINT_SECONDARY_CHAR);
      } else if (shifted) {
        altCharTip = tr(STR_KB_HINT_LOWER_SECONDARY);
      } else {
        altCharTip = tr(STR_KB_HINT_UPPER_SECONDARY);
      }
      drawTip(altCharTip, y);
      y += tipsLh;
      if (inputType == InputType::Url) {
        drawTip(tr(STR_KB_HINT_URL_SNIPPETS), y);
        y += tipsLh;
      }
      if (!text.empty()) {
        drawTip(tr(STR_KB_HINT_CLEAR_TEXT), y);
      }
    }
  }

  // Figma: one hint in the band above the keys, where long-press letters have variants.
  const int band = designToLogical(renderer, KAFT_HINT_BAND);
  // On a low screen the Show password row can reach into the band; the hint gives way.
  const fui::Rect passwordRow = kaftField().showPassword;
  const bool bandFree = passwordRow.y + passwordRow.height <= kbRect.y - band;
  if (GUI.hasKeyboard() && usesKaftEnglish() && !symbols && !accentOpen && !cursorMode && bandFree) {
    GUI.drawKeyboardHint(renderer, Rect{content.x, kbRect.y - band, content.width, band},
                         tr(STR_KB_HINT_SPECIAL_CHARS));
  }

  // The FreeInkUI keyboard draws the keys and registers their hit rects into
  // `interactions`; loop() (the main task) routes touch snapshots against
  // that table via TouchHoldRouter, which reads the published generation
  // (routePublished()/publishedData()) — beginPublishCycle() here makes this
  // render build into the OTHER generation, so loop() never sees a
  // half-rebuilt table no matter when it runs relative to this.
  interactions.beginPublishCycle();
  // The Kaft path builds hits without a Frame, which is what normally clears the table.
  interactions.clear();
  const fui::KeyboardLayout& layout = currentLayout();
  const int bottomEdge =
      mappedInput.hasTouch() ? renderer.getScreenHeight() : renderer.getScreenHeight() - metrics.buttonHintsHeight;
  const int bottomHitOverflow = std::max(0, bottomEdge - keysRect.bottom());
  // Taken once per frame; a tap that lands during this render stays set for the next one.
  // A tap wins over a due clear, so the new key is drawn pressed without a clear frame first.
  const int16_t incomingFlash = static_cast<int16_t>(flashKey.exchange(NO_FLASH_KEY));
  const bool flashedFrame = incomingFlash != NO_FLASH_KEY;
  [[maybe_unused]] bool keyFrame = flashedFrame;  // draws a key pressed or released
  if (flashedFrame) {
    flashShown = incomingFlash;
    // Restart the idle timer for this flash; a stale armed timer would queue a second clear.
    flashPending = false;
    flashClearDue = false;
  } else if (flashClearDue.exchange(false)) {
    flashShown = NO_FLASH_KEY;
    keyFrame = true;
  }
  // Other key labels are too much for a quick frame: the old ones would show until its second one.
  const bool sameLayout = std::exchange(shownLayout, &layout) == &layout;
  const bool sameAccent = std::exchange(shownAccent, accentOpen) == accentOpen;
  [[maybe_unused]] const bool sameKeys = !redrawKeys.exchange(false) && sameLayout && sameAccent;

  if (GUI.hasKeyboard()) {
    BaseTheme::KeyboardDrawSpec spec;
    spec.layout = &layout;
    spec.accent = accentOpen ? &accentLayout : nullptr;
    spec.keyAction = ACTION_KEY;
    spec.inputMask = static_cast<uint16_t>(fui::InputTouch | fui::InputLongPress);
    spec.selectedIndex =
        (cursorMode || mappedInput.hasTouch() || accentOpen) ? -1 : static_cast<int16_t>(selectedLogicalIndex());
    spec.accentSelectedIndex = (accentOpen && !mappedInput.hasTouch()) ? static_cast<int16_t>(accentSel) : -1;
    spec.hasInkValue = accentOpen;
    spec.inkValue = accentBase;
    spec.mainTouchable = !accentOpen;
    spec.shiftActive = shifted;
    spec.modeActive = symbols;
    spec.flashValue = flashShown;
    spec.okLabel = tr(STR_DONE);
    // Kaft English labels its mode key in the layout tables ("123").
    const bool abcLabel = symbols || (inputType == InputType::Url && urlPanel);
    spec.modeLabel = usesKaftEnglish() ? nullptr : (abcLabel ? tr(STR_KEY_MODE_ABC) : tr(STR_KEY_MODE_SYMBOLS));
    spec.langLabel = layoutCode(layoutId);
    spec.bottomHitOverflow = bottomHitOverflow;
    GUI.drawKeyboard(renderer, keysRect, spec, interactions);
  } else {
    fui::GfxRendererTarget target(renderer);
    target.setFont(fui::GfxRendererTarget::FONT_SMALL, SMALL_FONT_ID);
    target.setFont(fui::GfxRendererTarget::FONT_BODY, UI_12_FONT_ID);
    const fui::DeviceContext device = target.deviceContext();
    const fui::InputSnapshot noInput{};
    fui::Frame<56> frame(target, device, noInput, interactions);

    fui::KeyboardProps props;
    props.layout = &layout;
    props.keyAction = ACTION_KEY;  // one action id; loop() dispatches on key value
    props.okLabel = tr(STR_OK_BUTTON);
    // Match the label to the layer the mode key leads back from: the symbols
    // layer and the URL snippet panel both label it "abc" in the static tables.
    props.modeLabel =
        (symbols || (inputType == InputType::Url && urlPanel)) ? tr(STR_KEY_MODE_ABC) : tr(STR_KEY_MODE_SYMBOLS);
    props.inputMask = static_cast<uint16_t>(fui::InputTouch | fui::InputLongPress);
    props.selectedIndex = (cursorMode || mappedInput.hasTouch()) ? -1 : static_cast<int16_t>(selectedLogicalIndex());
    // The 12-column Arabic rows need the smaller font for wide isolated letters.
    props.labelText.font = layoutId == fui::KeyboardLayoutId::ArabicAr && !symbols
                               ? fui::GfxRendererTarget::FONT_SMALL
                               : fui::GfxRendererTarget::FONT_BODY;
    props.altText.font = fui::GfxRendererTarget::FONT_SMALL;
    props.gap = props.rowGap = static_cast<int16_t>(keyboardGap(metrics));
    if (urlPanel) props.uniformKeyWidth = false;  // Shortcut rows stretch independently.
    if (!mappedInput.hasTouch()) props.background = fui::Paint::none();
    frame.target().fill(kbRect, props.background);
    props.bottomHitOverflow = static_cast<int16_t>(bottomHitOverflow);
    fui::keyboard(frame, keysRect, props);
  }
  interactions.publish();
  interactionsReady = true;

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_LEFT), tr(STR_DIR_RIGHT));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  GUI.drawSideButtonHints(renderer, ">", "<");

  // On a 16-level panel a key shows while the next tap is already read and drawn,
  // and that frame joins this one (see docs/eink-refresh.md).
#if CROSSPOINT_GRAY_UI
  const bool async = keyFrame && sameKeys && renderer.hasGray16Panel();
#else
  constexpr bool async = false;
#endif
  if (async) {
    renderer.displayBufferAsync();
  } else {
    renderer.displayBuffer();
  }
  // Idle-clear timing starts when this flashed frame is on the panel; loop() waits
  // for an async one and requests the clear.
  if (flashedFrame && GUI.hasKeyboard()) {
    flashShownAt = millis();
    flashPending = true;
  }
}

void KeyboardEntryActivity::onComplete(std::string text) {
  setResult(KeyboardResult{std::move(text)});
  finish();
}

void KeyboardEntryActivity::onCancel() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}
