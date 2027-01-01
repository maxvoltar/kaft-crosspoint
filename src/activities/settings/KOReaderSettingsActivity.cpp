#include "KOReaderSettingsActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <iterator>
#include <memory>
#include <string>
#include <utility>

#include "ButtonChoiceActivity.h"
#include "KOReaderAuthActivity.h"
#include "KOReaderCredentialStore.h"
#include "MappedInputManager.h"
#include "NextBookPairActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/MaskIcon.h"
#include "components/ThemedRowList.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

namespace {
// In the order of KOReaderServer. Names of services, so not translated.
constexpr const char* SERVER_NAMES[] = {"KOReader", "CrossPoint Sync", "NextBook"};

std::string serverName() {
  const KOReaderServer server = KOREADER_STORE.getServer();
  if (server != KOReaderServer::CUSTOM) return SERVER_NAMES[static_cast<int>(server)];
  const std::string url = KOREADER_STORE.getBaseUrl();
  return url.substr(url.find("://") + 3);  // getBaseUrl() always has a protocol
}
}  // namespace

KOReaderSettingsActivity::KOReaderSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                   const Page page)
    : UiListActivity("KOReaderSettings", renderer, mappedInput), page_(page) {}

void KOReaderSettingsActivity::onEnter() {
  UiListActivity::onEnter();
  app.on(
      ACTION_BUTTON,
      [](const fui::ActionEvent& event, void* user) {
        static_cast<KOReaderSettingsActivity*>(user)->activateButton(event.value);
      },
      this);
  rebuildRows();
}

void KOReaderSettingsActivity::rebuildRows() {
  RenderLock lock(*this);
  serverName_ = serverName();
  count_ = 0;
  const auto add = [this](const Row row) { rows_[count_++] = row; };
  if (page_ == Page::Advanced) {
    add(Row::MatchBooks);
    add(Row::SendDetails);
  } else if (KOREADER_STORE.isSignedIn()) {
    add(Row::Account);
    add(Row::SyncOnSleep);
    if (KOREADER_STORE.offersClippings()) add(Row::SyncClippings);
    add(Row::Advanced);
    add(Row::SignOut);
  } else {
    add(Row::Server);
    if (KOREADER_STORE.getServer() == KOReaderServer::NEXTBOOK) {
      // Its usernames and passwords come from its phone app, so scanning a code is always less work.
      add(Row::Pair);
    } else {
      add(Row::Username);
      add(Row::Password);
      add(Row::SignIn);
      add(Row::CreateAccount);
    }
  }
  listed_ = count_;
  if (mappedInput.hasTouch() && GUI.hasRowList()) {
    while (isAction(rows_[listed_ - 1])) --listed_;
  }
  if (nav.selected >= listed_) nav.selected = listed_ - 1;
}

bool KOReaderSettingsActivity::isAction(const Row row) {
  return row == Row::SignIn || row == Row::CreateAccount || row == Row::Pair || row == Row::SignOut;
}

void KOReaderSettingsActivity::activateButton(const int index) {
  if (index < listed_ || index >= count_) return;
  if (!rowDisabled(rows_[index])) {
    activateIndex(index);
    return;
  }
  // Something is missing to sign in with: ask for it.
  app.clearTapFlash();
  askAccount(!KOREADER_STORE.getUsername().empty());
}

const char* KOReaderSettingsActivity::headerTitle() const {
  return page_ == Page::Advanced ? tr(STR_ADVANCED) : tr(STR_KOREADER_SYNC);
}

bool KOReaderSettingsActivity::rowDisabled(const Row row) const {
  if (row == Row::Account) return true;
  return (row == Row::SignIn || row == Row::CreateAccount) && !KOREADER_STORE.hasCredentials();
}

void KOReaderSettingsActivity::askServerAddress() {
  const bool custom = KOREADER_STORE.getServer() == KOReaderServer::CUSTOM;
  startActivityForResult(
      std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_SERVER_ADDRESS),
                                              custom ? KOREADER_STORE.getServerUrl() : "https://", 128, InputType::Url),
      [this](const ActivityResult& result) {
        if (result.isCancelled) return;
        const auto& address = std::get<KeyboardResult>(result.data).text;
        // Nothing typed: the server stays as it was.
        if (address.empty() || address == "https://" || address == "http://") return;
        KOREADER_STORE.setServerUrl(address);
        KOREADER_STORE.saveToFile();
        rebuildRows();
        requestUpdate();
      });
}

void KOReaderSettingsActivity::askAccount(const bool password) {
  startActivityForResult(
      std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, password ? tr(STR_PASSWORD) : tr(STR_USERNAME),
                                              password ? KOREADER_STORE.getPassword() : KOREADER_STORE.getUsername(),
                                              64, password ? InputType::Password : InputType::Credential),
      [this, password](const ActivityResult& result) {
        if (result.isCancelled) return;
        const auto& text = std::get<KeyboardResult>(result.data).text;
        KOREADER_STORE.setCredentials(password ? KOREADER_STORE.getUsername() : text,
                                      password ? text : KOREADER_STORE.getPassword());
        KOREADER_STORE.saveToFile();
        requestUpdate();
      });
}

void KOReaderSettingsActivity::openAuth(const bool createAccount) {
  using Mode = KOReaderAuthActivity::Mode;
  startActivityForResult(
      std::make_unique<KOReaderAuthActivity>(renderer, mappedInput, createAccount ? Mode::SIGN_UP : Mode::AUTHENTICATE),
      [this](const ActivityResult&) {
        rebuildRows();
        requestUpdate();
      });
}

void KOReaderSettingsActivity::activateIndex(const int index) {
  if (index < 0 || index >= count_ || rowDisabled(rows_[index])) return;
  // Activation opens a keyboard/sub-activity or repaints a new value; a
  // lingering flash would gray an unrelated row.
  app.clearTapFlash();
  switch (rows_[index]) {
    case Row::Server: {
      std::vector<std::string> names(std::begin(SERVER_NAMES), std::end(SERVER_NAMES));
      names.emplace_back(tr(STR_CUSTOM));
      auto choice = makeUniqueNoThrow<ButtonChoiceActivity>(
          renderer, mappedInput, StrId::STR_SYNC_SERVER, std::move(names), static_cast<int>(KOREADER_STORE.getServer()),
          [this](const int selected) {
            customChosen_ = selected == static_cast<int>(KOReaderServer::CUSTOM);
            KOREADER_STORE.setServer(static_cast<KOReaderServer>(selected));
          });
      if (!choice) {
        LOG_ERR("KOR", "OOM: server list");
        return;
      }
      customChosen_ = false;
      startActivityForResult(std::move(choice), [this](const ActivityResult&) {
        if (customChosen_) {
          askServerAddress();
          return;
        }
        KOREADER_STORE.saveToFile();
        rebuildRows();
        requestUpdate();
      });
      return;
    }
    case Row::Username:
      askAccount(false);
      return;
    case Row::Password:
      askAccount(true);
      return;
    case Row::SignIn:
      openAuth(false);
      return;
    case Row::CreateAccount:
      openAuth(true);
      return;
    case Row::Pair:
      startActivityForResult(std::make_unique<NextBookPairActivity>(renderer, mappedInput),
                             [this](const ActivityResult&) {
                               rebuildRows();
                               requestUpdate();
                             });
      return;
    case Row::Advanced:
      startActivityForResult(std::make_unique<KOReaderSettingsActivity>(renderer, mappedInput, Page::Advanced),
                             [this](const ActivityResult&) { requestUpdate(); });
      return;
    case Row::MatchBooks: {
      // The default first, as on Kaft for KOReader.
      auto choice = makeUniqueNoThrow<ButtonChoiceActivity>(
          renderer, mappedInput, StrId::STR_DOCUMENT_MATCHING,
          std::vector<StrId>{StrId::STR_BINARY, StrId::STR_FILENAME},
          KOREADER_STORE.getMatchMethod() == DocumentMatchMethod::BINARY ? 0 : 1, [](const int selected) {
            KOREADER_STORE.setMatchMethod(selected == 0 ? DocumentMatchMethod::BINARY : DocumentMatchMethod::FILENAME);
            KOREADER_STORE.saveToFile();
          });
      if (!choice) {
        LOG_ERR("KOR", "OOM: match list");
        return;
      }
      startActivityForResult(std::move(choice), [this](const ActivityResult&) { requestUpdate(); });
      return;
    }
    case Row::SendDetails:
      KOREADER_STORE.setSendMetadata(!KOREADER_STORE.getSendMetadata());
      break;
    case Row::SyncOnSleep:
      KOREADER_STORE.setSyncOnSleep(!KOREADER_STORE.getSyncOnSleep());
      break;
    case Row::SyncClippings:
      KOREADER_STORE.setSyncClippings(!KOREADER_STORE.getSyncClippings());
      break;
    case Row::SignOut:
      KOREADER_STORE.signOut();
      nav.selected = 0;
      rebuildRows();
      break;
    case Row::Account:
      return;
  }
  KOREADER_STORE.saveToFile();
  requestUpdate();
}

const char* KOReaderSettingsActivity::actionLabel(const Row row) {
  switch (row) {
    case Row::SignIn:
      return tr(STR_AUTHENTICATE);
    case Row::CreateAccount:
      return tr(STR_CREATE_ACCOUNT);
    case Row::Pair:
      return tr(STR_PAIR_WITH_NEXTBOOK);
    default:
      return tr(STR_SIGN_OUT);
  }
}

// As on the details screens: the main action is black and lowest, a second one is a gray button above it.
void KOReaderSettingsActivity::buildButtons(UiScreen& screen) {
  const int pad = designToLogical(renderer, 16);
  const int gap = designToLogical(renderer, 10);
  const int height = designToLogical(renderer, 40);
  const int count = count_ - listed_;
  if (count == 0) return;
  const fui::Rect band = screen.takeBottom(static_cast<int16_t>(2 * pad + count * height + (count - 1) * gap));
  int y = band.y + band.height - pad - height;
  for (int i = listed_; i < count_; ++i, y -= height + gap) {
    const fui::Rect button{static_cast<int16_t>(band.x + pad), static_cast<int16_t>(y),
                           static_cast<int16_t>(band.width - 2 * pad), static_cast<int16_t>(height)};
    screen.frame().hit(button, ACTION_BUTTON, static_cast<int16_t>(i), fui::InputTouch, fui::StateNormal);
    const Rect rect{button.x, button.y, button.width, button.height};
    if (i == listed_) {
      GUI.drawStrongButton(renderer, rect, actionLabel(rows_[i]));
    } else {
      GUI.drawWideButton(renderer, rect, actionLabel(rows_[i]), false);
    }
  }
}

void KOReaderSettingsActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();

  for (int i = 0; i < listed_; i++) {
    fui::ListItem item;
    item.actionValue = static_cast<int16_t>(i);
    item.enabled = !rowDisabled(rows_[i]);
    switch (rows_[i]) {
      case Row::Server:
        item.label = tr(STR_SYNC_SERVER);
        item.value = serverName_.c_str();
        break;
      case Row::Username:
        item.label = tr(STR_USERNAME);
        item.value = KOREADER_STORE.getUsername().empty() ? tr(STR_NOT_SET) : KOREADER_STORE.getUsername().c_str();
        break;
      case Row::Password:
        item.label = tr(STR_PASSWORD);
        item.value = KOREADER_STORE.getPassword().empty() ? tr(STR_NOT_SET) : "••••••";
        break;
      case Row::SignIn:
      case Row::CreateAccount:
      case Row::Pair:
      case Row::SignOut:
        item.label = actionLabel(rows_[i]);
        break;
      case Row::Account:
        item.label = serverName_.c_str();
        item.value = KOREADER_STORE.getAccountName().c_str();
        break;
      case Row::SyncOnSleep:
        item.label = tr(STR_SYNC_ON_SLEEP);
        GUI.setCheckboxRow(item, KOREADER_STORE.getSyncOnSleep());
        break;
      case Row::SyncClippings:
        item.label = tr(STR_SYNC_CLIPPINGS);
        GUI.setCheckboxRow(item, KOREADER_STORE.getSyncClippings());
        break;
      case Row::Advanced:
        item.label = tr(STR_ADVANCED);
        break;
      case Row::MatchBooks:
        item.label = tr(STR_DOCUMENT_MATCHING);
        item.value =
            KOREADER_STORE.getMatchMethod() == DocumentMatchMethod::FILENAME ? tr(STR_FILENAME) : tr(STR_BINARY);
        break;
      case Row::SendDetails:
        item.label = tr(STR_SEND_METADATA);
        GUI.setCheckboxRow(item, KOREADER_STORE.getSendMetadata());
        break;
    }
    rowItems_[i] = item;
  }

  fui::ListProps props;
  const bool themed = prepareThemedRows(props);
  if (themed) {
    setThemedListMargins(renderer, screen);
    buildButtons(screen);
  } else {
    // Content below the GUI.drawHeader band, above the button hints.
    screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                  static_cast<int16_t>(metrics.buttonHintsHeight), 0});
    screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
    props.valueInset = 8;  // air between the value and the row edge
    // Label at the value's font size: both sides of the row read as one unit.
    // maxLines=2 also marks the style caller-owned (see textStyleUnset).
    props.labelText = screen.theme().smallText;
    props.labelText.maxLines = 2;
  }
  props.items = rowItems_;
  props.count = static_cast<uint16_t>(listed_);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  syncListViewport(screen, props);
  drawRows(screen, props, themed);
}
