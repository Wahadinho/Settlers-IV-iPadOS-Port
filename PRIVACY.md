# Privacy

ReSettlered IV collects no data about you or your games. It goes online
only in the cases below, and only to GitHub. The game's own LAN games
stay in your local networks ([LAN games](#lan-games)).

| When | To | What happens |
|---|---|---|
| The standalone launcher starts with updates enabled | `api.github.com` | checks the package's chosen channel for a new release |
| You press **Update** on desktop | `github.com` (release downloads) | downloads the new package |
| You open an Android update | your browser | opens the APK download on GitHub |
| You press a button that opens a web page (GitHub, Join Discord, another ReSettlered project, a release's page) | your browser | opens the page |

Each request the launcher sends carries the program's name, `ReSettlered4`, as its user
agent. GitHub sees your IP address, as with any website; its own privacy
statement applies there.

## LAN games

When you open **Multiplayer**, then **LAN**, the game sends UDP on port
3105 in every local network your computer is in, VPNs included: it
broadcasts to find or announce games, then exchanges its game messages
(your user name, the game's name and settings, the players' moves) with
the computers in the game. It looks up no names on the internet, and the
**Internet** button, which would open Blue Byte's long-gone web lobby,
opens nothing.

## Discord

Discord integration runs on desktop only.

When the Discord desktop app is running, the game sends your activity to
it over a local connection. The activity identifies ReSettlered IV and
its process. It shows the main menu or the kind of game, the map's
filename without the folder or extension when available, and the time
since you started or loaded the map. Discord can show this on your profile.
**Discord status** is on by default. Turn it off in the launcher's
**Settings**, or under **ReSettlered IV**, **Settings** in the game's
main menu. Turning it off in the game clears the activity right away.

## Your files

ReSettlered IV writes saved games, settings and logs to its local data
folder. When you report a bug, you choose what to attach. When you use
RecompLauncher, its save sync and reporting features can use files from
the [managed data folder](docs/launcher.md#recomplauncher).

On Android the system picker grants access to the installer or folder
you select. The app copies the [game files](docs/android.md#import-and-storage)
to private storage. It asks for access to all files so it can write
saves, settings and logs to the [data folder](docs/android.md#data-folder)
you choose; it reads and writes nowhere else in shared storage. Kept in
the app, the data needs no such access. Android cloud backup is off.
