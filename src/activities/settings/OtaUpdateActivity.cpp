#include "OtaUpdateActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <WiFi.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "DateTimeActivity.h"
#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/MaskIcon.h"
#include "components/StatusMessage.h"
#include "components/ThemedRowList.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/OtaUpdater.h"
#include "util/ButtonNavigator.h"

namespace {
// Figma 747:38145, in design px.
constexpr int PAD = 16;      // beside the text, above the heading and around the button
constexpr int HEADING = 24;  // heading line, then the gap to the list
constexpr int HEADING_GAP = 8;
constexpr int LINE = 20;
constexpr int BULLET_W = 14;  // a wrapped item continues beside its bullet
constexpr int MAX_LINES = 8;  // of one item
constexpr char BULLET[] = "\u2022";

struct Row {
  enum class Kind : uint8_t { Version, Released, Heading, Line };
  Kind kind;
  int height;
  std::string text;
  bool bullet = false;
};
}  // namespace

void OtaUpdateActivity::onWifiSelectionComplete(const bool success) {
  if (!success) {
    LOG_ERR("OTA", "WiFi connection failed, exiting");
    finish();
    return;
  }

  LOG_DBG("OTA", "WiFi connected, checking for update");

  {
    RenderLock lock(*this);
    state = CHECKING_FOR_UPDATE;
  }
  requestUpdateAndWait();

  const auto res = updater.checkForUpdate();
  // NO_UPDATE here means the release carries no firmware asset for this board
  // (expected until per-board assets are published) — not a failure.
  if (res == OtaUpdater::NO_UPDATE) {
    LOG_DBG("OTA", "No firmware asset for this board in latest release");
    {
      RenderLock lock(*this);
      state = NO_UPDATE;
    }
    return;
  }
  if (res != OtaUpdater::OK) {
    LOG_DBG("OTA", "Update check failed: %d", res);
    {
      RenderLock lock(*this);
      state = FAILED;
    }
    return;
  }

  if (!updater.isUpdateNewer()) {
    LOG_DBG("OTA", "No new update available");
    {
      RenderLock lock(*this);
      state = NO_UPDATE;
    }
    return;
  }

  {
    RenderLock lock(*this);
    state = WAITING_CONFIRMATION;
  }
  requestUpdate();
}

void OtaUpdateActivity::onEnter() {
  Activity::onEnter();

  // Turn on WiFi immediately
  LOG_DBG("OTA", "Turning on WiFi...");
  WiFi.mode(WIFI_STA);

  // Launch WiFi selection subactivity
  LOG_DBG("OTA", "Launching WifiSelectionActivity...");
  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) { onWifiSelectionComplete(!result.isCancelled); });
}

void OtaUpdateActivity::onExit() {
  Activity::onExit();

  // Success path reboots via the SHUTTING_DOWN state's plain ESP.restart()
  // (loop() above) so the new firmware boots normally. Back-out paths land
  // here with wifi still active; silent-restart to free the LWIP/mbedTLS
  // fragmentation, same as the other wifi activities.
  if (WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(false);
    delay(30);
    silentRestart();
  }
}

void OtaUpdateActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();

  renderer.clearScreen();

  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_SOFTWARE_UPDATE));

  const Rect area = statusMessageArea(renderer, state == WAITING_CONFIRMATION);

  if (state == CHECKING_FOR_UPDATE) {
    drawStatusMessage(renderer, area, tr(STR_CHECKING_UPDATE), nullptr, 0, MessageIcon::KaftLogo);
  } else if (state == WAITING_CONFIRMATION && GUI.hasRowList()) {
    drawNewVersion();
  } else if (state == WAITING_CONFIRMATION) {
    drawStatusMessage(renderer, area, (std::string(tr(STR_NEW_VERSION)) + updater.getLatestVersion()).c_str(),
                      (std::string(tr(STR_CURRENT_VERSION)) + CROSSPOINT_VERSION).c_str(), 0, MessageIcon::KaftLogo);
    GUI.drawWideButton(renderer, statusButtonRect(renderer), tr(STR_UPDATE), false);
  } else if (state == UPDATE_IN_PROGRESS) {
    const uint64_t done = updater.getProcessedSize();
    const uint64_t total = updater.getTotalSize();
    // Hundredths of a MB, not "%.2f": newlib keeps a float conversion's buffers, which fragment the heap.
    const auto hundredths = [](const uint64_t bytes) {
      return static_cast<unsigned>((bytes * 100 + 512 * 1024) / (1024 * 1024));
    };
    const unsigned doneMb = hundredths(done);
    const unsigned totalMb = hundredths(total);
    char size[40];
    snprintf(size, sizeof(size), "%u.%02u / %u.%02u MB", doneMb / 100, doneMb % 100, totalMb / 100, totalMb % 100);
    const int y = drawStatusMessage(renderer, area, tr(STR_UPDATING), size, statusProgressReserve(renderer),
                                    MessageIcon::Install);
    drawStatusProgress(renderer, area, y, total > 0 ? static_cast<int>(done * 100 / total) : 0);
  } else if (state == NO_UPDATE) {
    drawStatusMessage(renderer, area, tr(STR_NO_UPDATE), nullptr, 0, MessageIcon::Settings);
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state == FAILED) {
    drawStatusMessage(renderer, area, tr(STR_UPDATE_FAILED), failedDetail, 0, MessageIcon::Settings);
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state == FINISHED) {
    drawStatusMessage(renderer, area, tr(STR_UPDATE_COMPLETE), tr(STR_RESTARTING_HINT), 0, MessageIcon::KaftLogo);
  }

  renderer.displayBuffer();
}

// The version, its date and the short list from its release page, above the button.
void OtaUpdateActivity::drawNewVersion() {
  const auto D = [this](const int px) { return designToLogical(renderer, px); };
  const Rect button = statusButtonRect(renderer);
  Rect area = statusMessageArea(renderer, true);
  area.height = button.y - D(PAD) - area.y;

  char date[40] = "";
  int year = 0, month = 0, day = 0;
  if (sscanf(updater.getPublishedAt().c_str(), "%d-%d-%d", &year, &month, &day) != 3 ||
      !DateTimeActivity::formatDate(date, sizeof(date), day, month, year)) {
    date[0] = '\0';
  }

  std::vector<Row> rows;
  const int rowHeight = GUI.rowListMinHeight(renderer);
  rows.push_back({Row::Kind::Version, rowHeight, updater.getLatestVersion()});
  if (date[0]) rows.push_back({Row::Kind::Released, rowHeight, date});
  const std::string& list = updater.getWhatsNew();
  if (!list.empty()) {
    rows.push_back({Row::Kind::Heading, D(PAD + HEADING + HEADING_GAP), tr(STR_UPDATE_WHATS_NEW)});
    const int width = area.width - 2 * D(PAD) - D(BULLET_W);
    for (size_t start = 0; start < list.size();) {
      const size_t end = std::min(list.find('\n', start), list.size());
      bool bullet = true;
      for (auto& line :
           renderer.wrappedText(UI_10_FONT_ID, list.substr(start, end - start).c_str(), width, MAX_LINES)) {
        rows.push_back({Row::Kind::Line, D(LINE), std::move(line), bullet});
        bullet = false;
      }
      start = end + 1;
    }
  }

  // The highest first row that still fills the screen.
  const int count = static_cast<int>(rows.size());
  int last = count;
  for (int used = 0; last > 0 && used + rows[last - 1].height <= area.height; --last) used += rows[last - 1].height;
  lastFirstRow = std::min(last, count - 1);
  firstRow = std::clamp(firstRow, 0, lastFirstRow);

  const auto clip = renderer.getClipRect();
  renderer.setClipRect(area.x, area.y, area.width, area.height);
  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const int x = area.x + D(PAD);
  int y = area.y;
  shownRows = 0;
  for (int i = firstRow; i < count && y < area.y + area.height; ++i) {
    const Row& row = rows[i];
    if (row.kind == Row::Kind::Heading) {
      renderer.drawText(UI_10_FONT_ID, x, y + D(PAD) + (D(HEADING) - lineHeight) / 2, row.text.c_str(), true,
                        EpdFontFamily::BOLD);
    } else if (row.kind == Row::Kind::Line) {
      const int textY = y + (D(LINE) - lineHeight) / 2;
      if (row.bullet) renderer.drawText(UI_10_FONT_ID, x, textY, BULLET);
      renderer.drawText(UI_10_FONT_ID, x + D(BULLET_W), textY, row.text.c_str());
    } else {
      BaseTheme::ListRowSpec spec;
      spec.title = row.kind == Row::Kind::Version ? tr(STR_UPDATE_NEW_VERSION) : tr(STR_UPDATE_RELEASED);
      spec.value = row.text.c_str();
      spec.valueMedium = true;
      GUI.drawRowListRow(renderer, Rect{area.x, y, area.width, row.height}, spec, false);
    }
    y += row.height;
    if (y <= area.y + area.height) ++shownRows;
  }
  renderer.setClipRect(clip[0], clip[1], clip[2], clip[3]);
  if (lastFirstRow > 0) GUI.drawRowListScroll(renderer, area, count, shownRows, firstRow);

  drawStatusButton(renderer, tr(STR_DOWNLOAD_AND_INSTALL));
}

// Swipes and the page buttons move the rows, when they don't all fit. True when they moved.
bool OtaUpdateActivity::scrollNewVersion() {
  int travel = 0;
  int page = 0;
  const auto swipe = mappedInput.wasSwipe(nullptr, nullptr, &travel);
  if (swipe == MappedInputManager::SwipeDir::Up) page = 1;
  if (swipe == MappedInputManager::SwipeDir::Down) page = -1;
  const bool swiped = page != 0;
  ButtonNavigator::onNextPress([&page] { page = 1; });
  ButtonNavigator::onPreviousPress([&page] { page = -1; });
  if (page == 0) return false;

  RenderLock lock(*this);
  const int step = swiped ? rowsForSwipeTravel(travel, designToLogical(renderer, LINE), shownRows) : shownRows;
  const int target = std::clamp(firstRow + page * std::max(1, step), 0, lastFirstRow);
  if (target == firstRow) return false;
  firstRow = target;
  return true;
}

// Called between two flash writes; returns when the frame is on the glass (UPDATE_PROGRESS_INTERVAL_MS).
void OtaUpdateActivity::showProgress() {
  if (millis() - lastProgressMs < UPDATE_PROGRESS_INTERVAL_MS) return;
  requestUpdateAndWait();
  lastProgressMs = millis();
}

void OtaUpdateActivity::runUpdateInstall() {
  LOG_DBG("OTA", "New update available, starting download...");
  {
    RenderLock lock(*this);
    state = UPDATE_IN_PROGRESS;
  }
  requestUpdateAndWait();
  lastProgressMs = millis();
  const auto res = updater.installUpdate([](void* ctx) { static_cast<OtaUpdateActivity*>(ctx)->showProgress(); }, this);

  if (res != OtaUpdater::OK) {
    LOG_DBG("OTA", "Update failed: %d", res);
    {
      RenderLock lock(*this);
      failedDetail = res == OtaUpdater::WRONG_DEVICE_ERROR ? tr(STR_FIRMWARE_WRONG_DEVICE) : nullptr;
      state = FAILED;
    }
    requestUpdate();
    return;
  }

  {
    RenderLock lock(*this);
    state = FINISHED;
  }
  requestUpdateAndWait();
  // Hold the completion screen briefly so the user sees it, then restart.
  delay(3000);
  {
    RenderLock lock(*this);
    state = SHUTTING_DOWN;
  }
}

void OtaUpdateActivity::loop() {
  if (state == WAITING_CONFIRMATION) {
    switch (statusConfirmInput(renderer, mappedInput)) {
      case StatusConfirm::Cancel:
        finish();
        break;
      case StatusConfirm::Confirm:
        runUpdateInstall();
        break;
      case StatusConfirm::None:
        if (scrollNewVersion()) requestUpdate();
        break;
    }
    return;
  }

  if (state == FAILED) {
    int x = 0;
    int y = 0;
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      finish();
    } else if (mappedInput.wasScreenTapped(x, y)) {
      haptic_feedback::touchAction();
      finish();
    }
    return;
  }

  if (state == NO_UPDATE) {
    int x = 0;
    int y = 0;
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      finish();
    } else if (mappedInput.wasScreenTapped(x, y)) {
      haptic_feedback::touchAction();
      finish();
    }
    return;
  }

  if (state == SHUTTING_DOWN) {
    ESP.restart();
  }
}
