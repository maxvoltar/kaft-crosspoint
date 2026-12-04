#pragma once

#include <cstdint>

class GfxRenderer;

// The bottom tab bar on touch boards (Kaft theme: Home, Library, Files,
// Transfer, Settings). The theme decides whether there is a bar and how tall
// it is (BaseTheme::navBarHeight). Activities that sit on a tab report it
// through Activity::navTab(); the screen draws the bar (UiListActivity::render,
// HomeActivity::render) and ActivityManager::loop hit-tests taps on it, so
// there is no per-screen touch routing. Physical buttons are not affected.
namespace NavTabBar {
enum class Tab : uint8_t { Home, Library, Files, Transfer, Settings, None };

// True when the current theme shows the bar.
bool enabled(const GfxRenderer& renderer);
// Logical pixels the bar takes at the bottom of the screen (0 when disabled).
// Screens add this to the bottom margin of their content.
int height(const GfxRenderer& renderer);
// Called before every render: the bar counts as shown only if the render draws it.
void beginFrame();
void draw(const GfxRenderer& renderer, Tab selected);
// The tab drawn in the last rendered frame, or Tab::None (popups, menus and
// modal states draw no bar, so taps there must not switch tabs).
Tab drawn();
// The tab under a logical screen point, or Tab::None.
Tab hit(const GfxRenderer& renderer, int x, int y);
// Switch to the screen of a tab (replaces the whole activity stack).
void open(Tab tab);

// Where the optional Plugins and OPDS entries live. Without the bar, Home has
// one menu slot: Plugins when the plugin system is on, else OPDS when a server
// exists. With the bar Home has no menu rows: Plugins is a Settings row and
// OPDS a Transfer row (shown only when a server exists).
struct ExtraEntries {
  bool homePlugins;
  bool homeOpds;
  bool settingsPlugins;
  bool transferOpds;
};
ExtraEntries extraEntries(const GfxRenderer& renderer, bool pluginsOn, bool hasOpdsServers);
// The same with the current settings.
ExtraEntries extraEntries(const GfxRenderer& renderer);
}  // namespace NavTabBar
