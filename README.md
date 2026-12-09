# NotProton Discord RPC

An opt-in plugin that forwards Discord Rich Presence from Windows games running
under NotProton to the macOS Discord desktop app. It bridges Discord's Windows
named pipe to Discord's local Unix socket. The game supplies its own Discord
application ID and activity for relay mode. The optional basic activity uses
the bundled Discord Application ID.

Requires **NotProton 1.3.0 or newer** and a supported CrossOver runner.
The single `notproton-plugin-discord-rpc.zip` includes arm64 and x86_64 code
for FEX and Rosetta. It uses the released plugin system's dylib injection;
no NotProton session-helper extension is required.

Games need to implement Discord's local RPC protocol for the bridge to show
activity.

## Install

Quit Steam. Extract the ZIP **into** `~/Library/Application Support/notproton`
so that the archive's `plugins/` and `integrations/` directories merge into the
existing ones. For example, to install the plugin from the download directory:

```sh
unzip -o notproton-plugin-discord-rpc.zip -d "$HOME/Library/Application Support/notproton"
```

1. Open Discord on macOS and enable activity sharing if you want your activity visible.
2. Open Steam, then open the game's **Properties → Compatibility**.
3. Select a compatible NotProton tool and enable **Discord Rich Presence** in the
   Discord section.
4. Launch the game. The injected dylib starts the relay alongside Wine; the relay stops when its owning Wine process exits. Games that attempt RPC during a cold start may need to retry
   the connection while the helper starts.

To uninstall, quit Steam and remove `plugins/discord-rpc.conf` and
`integrations/discord-rpc/` from the NotProton support directory.

## Optional basic activity

With the main **Discord Rich Presence** toggle enabled, turn on **Show basic
Discord activity** in the game's Compatibility settings. It defaults to off
and uses the bundled Application ID `1569701971353534514`.

To override the ID, put your numeric Discord Application ID in a plain-text
file named `activity-client-id` alongside the installed `host` at
`~/Library/Application Support/notproton/integrations/discord-rpc/`.

The plugin sends the Steam game or shortcut title as the activity name, with an elapsed timer. If Discord rejects the name
override, the plugin uses the title as the activity details instead. Some Discord clients may use the registered
application name as the card heading. If you own the application, a short name
such as **NotProton** gives that heading a readable fallback. When Steam metadata
is unavailable, the plugin uses the install-folder name. Basic activity yields
while a game has a Discord RPC connection and clears when the session ends.
The configuration is local to your install and persists when you extract an
updated ZIP over it.

### Game artwork

Basic activity looks for artwork in this order:

1. A per-game override. Put a public HTTPS image URL or Discord asset key in
   `activity-icons/<AppID>` next to the installed `host`.
2. A Steam-hosted icon identified by Steam's local cache.
3. A SteamGridDB icon, if you supplied an API key.
4. Steam's header artwork by AppID.

To enable SteamGridDB, put your key in a plain-text file named
`steamgriddb-api-key` next to the installed `host` in
`~/Library/Application Support/notproton/integrations/discord-rpc/`.
Keep this file private. The plugin sends the key and the game's Steam AppID
to SteamGridDB only when it needs a lookup. If the API returns no suitable
icon or times out, the Steam header remains the fallback. With the bundled
Discord application, non-Steam shortcuts request the `notproton` art asset.
The plugin also tries that asset if Discord rejects a game image.

## Build and verify

Use macOS with Xcode Command Line Tools, MinGW-w64, and Python 3. On Homebrew,
the cross compiler is provided by `mingw-w64`.

```sh
make test
make release
```

The archive is written to `dist/`. Set
`CX_ROOT` to the runner's CrossOver directory and set `DISCORD_TEST_WINE` and
`DISCORD_TEST_WINESERVER` to the matching runner executables. Run `make wine-test`
to exercise the relay with 32-bit and 64-bit clients in a disposable prefix
against a mock Discord socket. Run once with each runner to cover both.

## Injection and upgrades

The descriptor follows the [NotProton plugin how-to](https://github.com/NotProtonNot/NotProton/wiki/04-Get-Your-macOS-Library-Inside-of-the-Process):
`inject = 1` loads the universal dylib selected by `requires`. Rosetta uses
`DYLD_INSERT_LIBRARIES`; FEX uses NotProton's patched ntdll and `npload.so`
to load its arm64 slice after kernel32 starts. The constructor starts the
native `host`, which runs the Windows named-pipe relay with the original
runner loader and prefix. Injection and overlay state is removed from that
child environment. The named-pipe first-instance guard prevents duplicate
relays from taking over an existing bridge.

Upgrading from either old ZIP uses the same extraction command and preserves
both toggle IDs and local configuration files. The old
`integrations/discord-rpc/session-helper` file is unused and can be deleted.
NotProton versions before 1.3.0 are no longer supported by this package.

## Credits

The bridge and transport tests are adapted from [NotProton PR #273](https://github.com/NotProtonNot/NotProton/pull/273),
which rebased the original bridge from PR #119. See [NOTICE](NOTICE) and [LICENSE](LICENSE).

## Releases

The current version is **0.1.2**, recorded in `VERSION`. Push a matching stable
`vMAJOR.MINOR.PATCH` tag (for example, `v0.1.2`) to run the release workflow.
It checks the tag against `VERSION`, runs `make test release`, and publishes the
ZIP with direct commit changes plus GitHub's generated pull request notes.
For a local notes preview, run:

```sh
python3 scripts/release-notes.py v0.1.2 --repo tsuki-tsuki/notproton-plugin-discord-rpc --ref HEAD --output build/release-notes.md
```
