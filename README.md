# Zhulis Mods Manager

A [Geode](https://geode-sdk.org) mod that installs and updates **Zhulis** mods straight from their GitHub releases, even before a new version is accepted on the Geode Index.

<img src="logo.png" width="128" alt="logo">

![The list of Zhulis mods](docs/manager.png)

## Features

- A **GitHub** button on the Geode mods page (left side) opens the list of Zhulis mods with their installed and latest versions, Install / Update buttons and release changelogs. A badge shows up on it when updates are available
- Mods with a newer GitHub release get a **GitHub vX** label in the mods list and an update button in their info popup
- **Update all**, download progress with a **Cancel** button and a single restart prompt per batch
- A mod that can't load on your GD or Geode gets a red mark on its logo, a click says what the build is for and what you have
- The recommended release for your GD is pinned at the top of the versions list, the installed version has a green dot
- Tools for mod developers are listed in their own section when **Show developer tools** is on
- Changelog of every release newer than the installed one, and a versions list to install any release or roll back
- **Nightly builds**: the versions list also offers the build of the latest commit on the default branch whose CI run passed and uploaded the **Build Output** artifact. Once a nightly is installed, newer nightlies show up as updates until a newer release comes out
- Every mod shows its logo and a short description
- Mods turned off in Geode show as **Disabled** and aren't offered updates until they're on again
- Checks for updates on startup and shows a notification
- Updates itself: the manager is always tracked and asks to update when a new version is out
- Never downgrades on its own: if the installed version is newer than the GitHub release, it's left alone. Mods that are on the Geode Index with the same or a newer version are left to Geode

## Safety

- What a release targets is read from the `mod.json` at its tag (a raw file, not an API request, kept for good), for the newest releases until one fits. Install and Update take that one
- The package is checked again before it's installed (the `mod.json` inside the `.geode`). One that doesn't fit after all is remembered until GD or Geode updates
- Downloads are verified against the SHA-256 digest GitHub provides for release assets
- Nightly builds are only taken from successful CI runs of the repo itself (not forks). GitHub requires a token to download artifacts, so the zip comes through [nightly.link](https://nightly.link) and is checked against the artifact digest from the GitHub API before it's unpacked
- Missing required dependencies are reported, with a shortcut to install them from the Geode Index
- Only `ZhulinskiiDanil/*` repos are trusted, entries pointing anywhere else are skipped
- GitHub allows 60 unauthenticated requests an hour (a `304 Not Modified` counts too), so releases are cached for 15 minutes, and so is the Geode Index answer. The refresh button skips the cache; offline or rate limited, the last known releases are used
- A nightly lookup takes 3-5 requests, so it only happens when the versions list is opened or a nightly is installed, and is cached for 15 minutes too

## Installation

Download `zhulis.mods-manager.geode` from the [latest release](https://github.com/ZhulinskiiDanil/zhulis-mods-manager/releases/latest) and put it into your Geode mods folder (or use **Install from file** on the Geode mods page), then restart the game.

## Tracked mods

The list lives in [`mods.json`](mods.json) and is fetched at runtime, so adding a mod doesn't need a new manager release:

```json
{
  "mods": [
    {
      "id": "zhulis.blitzkrieg",
      "name": "Blitzkrieg",
      "repo": "ZhulinskiiDanil/blitzkrieg",
      "description": "Automatic practice progression tracker for GD"
    }
  ]
}
```

To add a mod:

1. Add an entry with the mod `id`, display `name`, GitHub `repo` (`ZhulinskiiDanil/<name>`, must be public) and a short `description`. `"dev": true` puts it into the developer tools section. The list shows the repo's `logo.png` until the mod is installed
2. Publish releases in that repo with a tag the mod version can be parsed from (`v1.2.3`) and the asset named `<mod-id>.geode`
3. For nightly builds, run a workflow on pushes to the default branch that uploads a **Build Output** artifact with `<mod-id>.geode` inside (like this repo's [workflow](.github/workflows/multi-platform.yml)). Installing the [nightly.link GitHub App](https://github.com/apps/nightly-link) on the repo keeps its downloads off nightly.link's shared rate limit

If the registry can't be fetched, the `mods.json` the manager was built with is used: CMake embeds it, there is no second list to keep in sync.

## Settings

| Setting | Default | Description |
| --- | --- | --- |
| Check for updates on startup | on | Fetch the latest releases when the game starts |
| Include pre-releases | off | Offer GitHub pre-releases too |
| Show developer tools | off | Also list the mods made for mod developers |

## Building

Requires the [Geode SDK](https://docs.geode-sdk.org/getting-started/) and Geode CLI.

```sh
geode build --ninja
```

On Windows build with clang (as `geode build --ninja` does), MSVC 19.50 crashes with an internal compiler error on Geode's async tasks.

## Releasing

1. Bump `version` in `mod.json` and `CMakeLists.txt`, add a section to `changelog.md`
2. Push, wait for the **Build Geode Mod** workflow to pass on all platforms
3. Create a GitHub release with the tag `vX.Y.Z` and attach `zhulis.mods-manager.geode` from the workflow's **Build Output** artifact

## Project layout

```
src/
  main.cpp                  startup update check and notifications
  registry/                 tracked mods list (remote + built-in)
  github/                   GitHub releases and nightly builds API, downloads
  cache/                    releases, nightly and Geode Index cache (15 minute TTL)
  geodeindex/               latest version on the Geode Index
  manager/                  mod states, install/update logic
  hooks/ModsLayer.cpp       Geode mods page button and UI events
  popups/ManagerPopup/      the mods list popup
  popups/VersionsPopup/     nightly build and every release of a mod, install or roll back
mods.json                   tracked mods registry
```
