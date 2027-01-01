#pragma once

#include <functional>
#include <string>
#include <vector>

#include "activities/UiListActivity.h"

/**
 * Progress sync settings. Signed out: the server, the account and the two ways in. Signed in: the
 * account, what to sync and Sign out. What few people need is on the Advanced page.
 */
class KOReaderSettingsActivity final : public UiListActivity {
 public:
  enum class Page : uint8_t { Main, Advanced };
  explicit KOReaderSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, Page page = Page::Main);

  void onEnter() override;

 private:
  enum class Row : uint8_t {
    Server,
    Username,
    Password,
    SignIn,
    CreateAccount,
    Pair,
    Account,
    SyncOnSleep,
    SyncClippings,
    Advanced,
    SignOut,
    MatchBooks,
    SendDetails,
  };
  static constexpr int MAX_ROWS = 5;
  static constexpr freeink::ui::ActionId ACTION_BUTTON = ACTION_USER;

  const Page page_;
  Row rows_[MAX_ROWS]{};
  int count_ = 0;
  int listed_ = 0;  // The rows after these are actions, drawn as buttons at the foot of the screen (with touch)
  std::string serverName_;
  bool customChosen_ = false;  // The server list closed on Custom: its address is asked next
  freeink::ui::ListItem rowItems_[MAX_ROWS]{};

  void rebuildRows();
  static bool isAction(Row row);
  static const char* actionLabel(Row row);
  void buildButtons(UiScreen& screen);
  void activateButton(int index);
  // A row that cannot be used now: the account while signed in, the ways in without a name and password.
  bool rowDisabled(Row row) const;
  void askServerAddress();
  void askAccount(bool password);
  void openAuth(bool createAccount);

  int listCount() const override { return listed_; }
  bool rowValueMedium(int) const override { return true; }
  bool rowMuted(int index) const override { return index >= 0 && index < listed_ && rowDisabled(rows_[index]); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override;
};
