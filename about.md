# Zhulis Mods Manager

Install and update <cg>Zhulis</c> mods straight from their <cy>GitHub releases</c>, even before a new version is accepted on the Geode Index.

## Where to find it

Open <cg>Geode → Mods</c> and press the <cy>GitHub</c> button on the left side. A badge shows up on it when updates are available.

The list shows every Zhulis mod with:
- the installed and the latest version
- an <cg>Install</c> / <cg>Update</c> button, or <cg>Update all</c> at the top
- the changelog of everything new since your version
- a versions list to install any release or <cy>roll back</c>
- the <cy>nightly</c> build: the latest commit that passed CI, for trying fixes before they're released

Mods with a newer GitHub release also get a <cy>GitHub vX</c> label in the mods list and an update button in their info popup.

## Tracked mods

- <cj>Blitzkrieg</c>, <cj>Icon Mayhem</c>, <cj>MiSide Menu</c>, <cj>Session Tracker</c>
- <cj>Zhulis Mods Manager</c> itself, so it keeps itself up to date

New mods are added to the list online, no manager update needed.

## How it works

On startup the mod checks the GitHub releases of every tracked mod. Installing downloads the mod's <cy>.geode</c> file into your mods folder, then you <cr>restart the game</c> to load it.

Before installing, the manager makes sure the release:
- is <cg>compatible</c> with your GD and Geode versions
- matches the <cg>SHA-256</c> digest from GitHub
- has its required <cg>dependencies</c>, missing ones can be installed from the Geode Index

Nightly builds are untested and may be unstable. Once you install one, newer nightlies are offered as updates until the next release.

If you already have a newer version, the manager leaves it alone. Mods that are on the Geode Index with the same or a newer version are left to Geode.

## Settings

- **Check for updates on startup**: on by default
- **Include pre-releases**: offer GitHub pre-releases too
- **Show developer tools**: also list the mods made for mod developers
