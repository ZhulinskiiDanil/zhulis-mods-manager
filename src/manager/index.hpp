#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>

#include "../registry/index.hpp"
#include "../github/index.hpp"

using namespace geode::prelude;

namespace manager
{
  enum class Status
  {
    Loading,
    NotInstalled,
    UpdateAvailable,
    UpToDate,
    OnIndex, // the Geode Index has this version or newer, Geode handles it
    NoRelease,
    Downloading,
    Downloaded, // waits for a restart
    Disabled,   // installed but turned off in Geode
    Incompatible, // nothing here fits the running GD and Geode
    Error,
  };

  // A build that doesn't fit the running game, for the badge on the mod's logo
  struct Incompatible
  {
    std::string what; // "v1.2.3" or "v1.2.3 (installed)"
    std::string gd;   // what it's built for, empty if unknown
    std::string geode;
  };

  struct ModState
  {
    registry::ModEntry entry;
    std::vector<github::Release> releases; // newest first
    std::optional<VersionInfo> installed;
    std::optional<VersionInfo> indexVersion;
    Status status = Status::Loading;
    std::string error;

    float progress = 0.f;      // 0..1 while downloading
    std::string downloadedTag; // set once downloaded
    std::vector<std::string> missingDeps;
    std::optional<Incompatible> incompatible; // set by updateStatus

    int pending = 0; // requests still running for this mod

    // ! --- Nightly --- !
    std::optional<github::Nightly> nightly; // looked up on demand
    bool nightlyChecked = false;
    bool nightlyLoading = false;
    std::string nightlyError;
    std::optional<std::string> installedNightly; // commit of the installed nightly build
    bool nightlyUpdate = false;                  // the update is a newer nightly, not a release
    bool installingNightly = false;              // the last install was a nightly, for Retry
    bool installingLatest = false;               // the last install took the latest release, not a chosen tag

    // The newest release that isn't known not to fit, which is what Install and Update take
    github::Release const *latest() const
    {
      for (auto const &release : releases)
      {
        if (release.compat != github::Compat::No)
          return &release;
      }

      return nullptr;
    }

    // The newest release known to fit the running GD and Geode
    github::Release const *recommended() const
    {
      for (auto const &release : releases)
      {
        if (release.compat == github::Compat::Yes)
          return &release;
      }

      return nullptr;
    }

    // What "Update" installs: a release tag or a nightly label
    std::string updateName() const
    {
      if (nightlyUpdate && nightly)
        return nightly->label();

      return latest() ? latest()->tag : "";
    }
  };

  class Manager
  {
  private:
    using Task = async::TaskHolder<web::WebResponse>;
    using NightlyTask = async::TaskHolder<Result<std::optional<github::Nightly>>>;

    std::vector<ModState> m_mods;
    bool m_loading = false;
    bool m_loaded = false;
    bool m_force = false;
    bool m_starting = false; // requests of a refresh are still being started

    Task m_registryTask;
    std::map<std::string, Task> m_releaseTasks;
    std::map<std::string, Task> m_indexTasks;
    std::map<std::string, Task> m_downloadTasks;
    std::map<std::string, Task> m_compatTasks;
    std::map<std::string, NightlyTask> m_nightlyTasks;
    std::set<std::string> m_restartPrompted;

    size_t m_nextSubscriber = 0;
    std::map<size_t, std::function<void()>> m_subscribers;

    Manager() = default;

    void setMods(std::vector<registry::ModEntry> entries);
    void fetchMod(std::string const &id);
    void setReleases(ModState &state, std::optional<std::string> const &body, std::string error);

    void onRegistry(web::WebResponse const &response);
    void onRelease(std::string const &id, web::WebResponse const &response);
    void onIndex(std::string const &id, web::WebResponse const &response);
    // Looks up what the newest releases target, newest first, until one fits. Ends the releases request
    void resolveCompat(std::string const &id);
    void onModJson(std::string const &id, std::string const &tag, web::WebResponse const &response);
    void finishRequest(std::string const &id);
    // `counted` when it's part of a refresh and the mod status waits for it
    void loadNightly(std::string const &id, bool counted);
    void onNightly(std::string const &id, Result<std::optional<github::Nightly>> result, bool counted);

    void startDownload(ModState &state, bool nightly);
    Function<void(web::WebProgress const &)> progressCallback(std::string const &id);
    void onDownload(std::string const &id, github::Release const &release, web::WebResponse const &response);
    void onNightlyDownload(std::string const &id, github::Nightly const &nightly, web::WebResponse const &response);
    // Checks the downloaded package at `temp` and puts it into the mods folder
    void installPackage(ModState &state, asp::fs::Path const &temp,
                        std::string label, std::optional<std::string> nightlySha);
    void failInstall(ModState &state, std::string error);
    void promptRestart();

    void updateStatus(ModState &state);
    ModState *findMut(std::string_view id);
    void notify();

  public:
    static Manager &get();

    // `force` skips the releases cache, for a manual refresh
    void refresh(bool force = false);
    // Installs the given tag, or what "Update" offers
    void install(std::string const &id, std::optional<std::string> tag = std::nullopt);
    void installNightly(std::string const &id);
    // Looks up the latest nightly build, cached like releases
    void fetchNightly(std::string const &id);
    void installAll();
    // Stops a running download, the mod goes back to what it was
    void cancel(std::string const &id);

    std::vector<ModState> const &mods() const { return m_mods; }
    ModState const *find(std::string_view id) const;
    size_t updatesCount() const;
    bool isLoading() const { return m_loading; }
    bool isLoaded() const { return m_loaded; }

    // Called on the main thread whenever any mod state changes
    size_t subscribe(std::function<void()> callback);
    void unsubscribe(size_t id);
  };

  char const *statusText(Status status);

  // Markdown with the notes of every release newer than the installed one
  std::string changelog(ModState const &state);

}
