# Orbit independent engine — beta
Source pin: https://github.com/davidkalil10/n-launcher/tree/675e2d155ed51bb65a3430c12ca799d0e36e9cfd
(N Launcher v0.0.53, David Kalil Braga and upstream contributors).
The private game component is built from this source, with the AllNROStore
headless entry point and local progress/confirmation UI. It is not a redirect to
an installed launcher. The GPL-2.0-or-later component, its MIT and other
dependencies and their notices are supplied in the separate engine-source archive.
The main application embeds this component and extracts its internal runtimes on SD.
The device still requires a compatible runtime/firmware and lawful game files
already held by the user. No keys, games or proprietary compatibility modules are
distributed. SW1 Direct setup requires a compatible local host; no network access
is used for this setup.

The beta enables SW2 Direct for native NUP, SW1 Direct for compatible NSP/XCI,
and LayeredFS for compatible locally owned containers. Separate update and up to
four DLC paths, language, donor selection, GPU memory, and loader memory are
per-game options where supported. Direct has preference for supported contents.
LayeredFS is intentionally limited to SD-isolated saves; no donor save swapping
or enlargement is permitted. No automatic donor fallback is used after a failed
launch. A shared recovery marker plus a private owner marker prevents overlapping
LayeredFS sessions; restoration on return runs before network services.
32-bit LayeredFS is blocked pending a safe tested save strategy.
Successful build and synthetic tests are not proof any specific game starts.

TorBox: paired LAN settings validate an account key only in RAM; the web, magnet and NZB link
flows list authorized downloads, resolves selected file links and writes directly
to the open SD folder. The browser supports deletion of individual cloud jobs (confirmed), and pause/resume where the service supports it. The key is not embedded in the binary.

Artwork: exact local files and title-ID covers are preferred. Embedded game
icons are distinct from physical box covers. SteamGridDB is opt-in online art;
fan art is not presented as official box art. No unlicensed bulk cover set is
redistributed.

Keyless box-front lookup uses the public LaunchBox community index
(https://github.com/Denarmo/launchbox-covers) and image host.
Match one unique normalized title on a known platform; prefer European art.
This index may use reconstructed or fan-made art and is not an authoritative
physical release catalog. User-provided physical images at
games/covers/physical/<16-digit-title-id>.jpg or .png take priority.
Provider images are downloaded only for selected/missing local games, not
redistributed in an unverified bulk image collection.
