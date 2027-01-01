// Test of tinyGS/src/Identity/PasswordStore.cpp on a computer:
//   g++ -std=c++11 -Wall -Wextra test/host/password_store_test.cpp tinyGS/src/Identity/PasswordStore.cpp -o password_store_test
#include "../../tinyGS/src/Identity/PasswordStore.h"
#include <stdio.h>
#include <string.h>
#include <string>

static int failures = 0;

static void check(const char *name, bool ok)
{
  printf("%s  %s\n", ok ? "ok  " : "FAIL", name);
  if (!ok)
    failures++;
}

struct PowerCut {};

// Flash of the board. cutBefore: the power fails just before that write, counting from 1.
struct Flash : PasswordStore::Storage
{
  std::string userName = "1234567", configured = "old-password";
  PasswordStore::Record stored;
  bool hasRecord = false, broken = false;
  int writes = 0, cutBefore = 0;

  void write()
  {
    if (++writes == cutBefore)
      throw PowerCut();
  }
  const char *user() override { return userName.c_str(); }
  const char *activePassword() override { return configured.c_str(); }
  bool saveActivePassword(const char *password) override
  {
    write();
    configured = password;
    return true;
  }
  bool load(PasswordStore::Record &record) override
  {
    if (hasRecord)
      record = stored;
    return hasRecord;
  }
  bool save(const PasswordStore::Record &record) override
  {
    write();
    if (broken)
      return false;
    stored = record;
    hasRecord = true;
    return true;
  }
};

// Broker that accepts one password. Returns the attempts needed, 0 if there was no connection.
static int connect(PasswordStore &store, const std::string &valid, int attempts)
{
  for (int i = 1; i <= attempts; i++)
  {
    if (valid == store.password())
    {
      store.accepted();
      return i;
    }
    store.rejected();
  }
  return 0;
}

int main()
{
  {
    Flash flash;
    PasswordStore store(flash);
    check("without another password it always tries the same", !connect(store, "none", 6) && std::string(store.password()) == "old-password");
    check("the next password is stored", store.offer(7, "new-password") == PasswordStore::STORED && store.hasNext() && store.otherVersion() == 7);
    check("and not used", std::string(store.password()) == "old-password" && flash.configured == "old-password");
    check("the same version again", store.offer(7, "new-password") == PasswordStore::ALREADY_STORED);
    check("an older version", store.offer(6, "older-password") == PasswordStore::OLD_VERSION && store.otherVersion() == 7);

    PasswordStore restarted(flash);
    check("it survives a restart", restarted.hasNext() && restarted.otherVersion() == 7);
    check("network failures do not change it", connect(restarted, "old-password", 1) == 1 && restarted.hasNext());
    check("activation: second attempt", connect(restarted, "new-password", 6) == 2 && flash.configured == "new-password");
    check("versions after the activation", restarted.activeVersion() == 7 && !restarted.hasNext());
    check("the active version is ignored", restarted.offer(7, "new-password") == PasswordStore::OLD_VERSION);
    check("going back", connect(restarted, "old-password", 6) == 2 && restarted.activeVersion() == 0 && restarted.hasNext() && restarted.otherVersion() == 7);
    check("activating again", connect(restarted, "new-password", 6) == 2 && restarted.activeVersion() == 7);
    check("next rotation", restarted.offer(8, "third-password") == PasswordStore::STORED && connect(restarted, "third-password", 6) == 2 && restarted.activeVersion() == 8);
    check("after a restart it starts with the active one", connect(*new PasswordStore(flash), "third-password", 1) == 1);
  }

  {
    Flash flash;
    PasswordStore store(flash);
    store.password();
    check("refused with nothing else to try", !store.rejected() && !store.rejected());
    store.offer(7, "new-password");
    check("refused with another one to try", store.rejected() && std::string(store.password()) == "new-password");
    check("both refused", !store.rejected() && std::string(store.password()) == "old-password");
  }

  // Power cut before each write of the whole change: there must always be a password that works
  int cuts = 0;
  for (int cut = 1; cut <= 6; cut++)
  {
    Flash flash;
    flash.cutBefore = cut;
    std::string valid = "old-password";
    try
    {
      PasswordStore store(flash);
      connect(store, valid, 6);
      store.offer(7, "new-password");
      if (store.hasNext())
        valid = "new-password";
      connect(store, valid, 6);
    }
    catch (PowerCut &)
    {
      cuts++;
    }
    PasswordStore store(flash);
    const bool connected = connect(store, valid, 4) > 0;
    const uint32_t version = valid == "new-password" ? 7 : 0;
    if (!connected || store.activeVersion() != version || flash.configured != valid)
      check("power cut", false);
  }
  check("power cuts in every write", cuts == 4);

  {
    Flash flash;
    PasswordStore store(flash);
    store.offer(7, "new-password");
    flash.configured = "by-hand-password";
    check("changed by hand: unknown version", store.activeVersion() == 0 && std::string(store.password()) == "by-hand-password");
    check("changed by hand: the next one is kept", store.hasNext() && store.otherVersion() == 7);
    flash.configured = "new-password";
    check("the next one written by hand", store.activeVersion() == 7 && !store.hasNext());
    flash.configured = "wrong-password";
    check("wrong password by hand: the last one still works", connect(store, "new-password", 6) == 2 && flash.configured == "new-password");
    flash.userName = "7654321";
    check("another user starts from zero", store.activeVersion() == 0 && store.otherVersion() == 0);
    flash.userName = "";
    flash.configured = "";
    store.forget();
    flash.hasRecord = false;
    check("erased", store.activeVersion() == 0 && !store.hasNext() && !store.password()[0]);
  }

  {
    Flash flash;
    PasswordStore store(flash);
    connect(store, "none", 1);
    check("one refusal is not enough to recover", !store.needsRecovery(1000000, 5));
    connect(store, "none", 1);
    check("two are", store.needsRecovery(1000000, 5));
    store.offer(7, "new-password");
    check("but not with another password to try", !store.needsRecovery(1000000, 5));
    connect(store, "none", 4);
    check("both refused twice", store.needsRecovery(1000000, 5));
    check("both are kept", store.hasNext() && flash.configured == "old-password");
    check("start", store.recoveryStarted(1000000, 5) && !store.needsRecovery(1000001, 5));

    PasswordStore restarted(flash);
    connect(restarted, "none", 6);
    check("once an hour, also after a restart", !restarted.needsRecovery(1003599, 6) && restarted.needsRecovery(1003600, 6));
    check("without a clock, by restarts", !restarted.needsRecovery(0, 11) && restarted.needsRecovery(0, 12));
    check("clock that went back", restarted.needsRecovery(999, 6));
    check("recovered", restarted.recovered(9, "server-password") == PasswordStore::STORED && flash.configured == "old-password");
    check("it is the first one to be tried", connect(restarted, "server-password", 1) == 1 && flash.configured == "server-password" && restarted.activeVersion() == 9);
    connect(restarted, "none", 6);
    check("recovering the stored one", restarted.recovered(9, "server-password") == PasswordStore::ALREADY_STORED && std::string(restarted.password()) == "server-password");
    check("user without rotation", restarted.recovered(0, "first-password") == PasswordStore::STORED && connect(restarted, "first-password", 1) == 1 && restarted.activeVersion() == 0);
  }

  {
    Flash flash;
    flash.broken = true;
    PasswordStore store(flash);
    check("flash that does not write: not stored", store.offer(7, "new-password") == PasswordStore::NOT_SAVED && !store.hasNext());
    connect(store, "none", 6);
    check("nor requests without limit", !store.recoveryStarted(1000000, 5));
    check("and the station still connects", connect(store, "old-password", 6) > 0);
    flash.broken = false;
    flash.hasRecord = true;
    memset(&flash.stored, 0xFF, sizeof(flash.stored));
    PasswordStore damaged(flash);
    check("damaged record", connect(damaged, "old-password", 1) == 1 && damaged.activeVersion() == 0 && !damaged.hasNext());
  }

  printf("%s\n", failures ? "FAILED" : "all passed");
  return failures ? 1 : 0;
}
