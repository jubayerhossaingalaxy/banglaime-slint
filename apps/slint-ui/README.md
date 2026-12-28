# Suborno Slint UI

Slint (C++ API) redesign layer for Suborno IME, based on branch
`perf/lookup-cache`. The engine (`src/core`) and TSF platform code
(`src/platform/windows`) are unchanged; this layer owns Settings,
Top Bar preview, Installer and About/Welcome screens. The candidate
window remains native Win32 inside the TSF DLL (it runs in-process in
every app); `ui/candidate.slint` is its design-token reference.

## Screens
- `ui/settings.slint` — General (faithful to the reference: Behaviour
  toggles, Start as / Default layout, Same layout everywhere, Hide
  taskbar indicator + warning, Show welcome / Reset all / Export /
  Import, update bar, Save/Cancel, EN | BN), Appearance (6 theme
  colours), Top Bar, Typing, Help, Donate (bKash/Nagad/Rocket + QR),
  About, Privacy, Bug Report.
- `ui/topbar.slint` — floating pill, 5 layouts, EN | BN.
- `ui/candidate.slint` — candidate list design reference.
- `ui/installer.slint` — Welcome, License, Layout, Features,
  Installing (animated progress), Complete, Update, Up to date,
  Uninstall. Sidebar steps.
- `ui/theme.slint` — mint theme default (light mint background, deep
  green buttons, white cards) + orange/purple/pink/blue/teal variants.
  Solid colours only, no glass. English UI text only.
- Motifs (doyel, shapla, flag, nabanna paddy, Boishakh sun) live in
  background corners only, never under text. Animations: toggle slide,
  tab fade, installer progress, layout pill highlight (Slint `animate`).

## Build (Windows, MSVC)
```powershell
cmake -S apps/slint-ui -B build/slint-ui -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/slint-ui
.\build\slint-ui\SubornoSlintUi.exe            # Settings
.\build\slint-ui\SubornoSlintUi.exe --installer
```
Requires CMake 3.21+, Ninja, MSVC 2022, Rust toolchain (Slint builds
its compiler/runtime from source via FetchContent, pinned v1.9.2).

## Licence note
Suborno is GPL-3.0; Slint's GPLv3 option is compatible. Decide the
Slint licence path before any non-GPL distribution.

## Functional build (v0.2.0)
Every control works: sidebar tabs switch pages; toggles flip; dropdowns open
an option list; sliders click/drag; segmented controls select (EN|BN switches
labels, Donate switches method/colour, Theme Light/Dark/Green recolours live).
Save persists all settings to `%APPDATA%\Suborno\settings.json`
(`~/.config/suborno/settings.json` on Linux, `SUBORNO_CONFIG_DIR` override);
Cancel reverts to the saved snapshot; Reset all restores defaults.
Buttons do real actions: Export/Import (file dialog), Copy number/report
(clipboard), Open email (mailto), Taskbar settings (ms-settings:taskbar),
Show welcome (installer window), Update now (status), learnt-words
view/clear, Guide PDF, Facebook. Installer Next/Back navigate, layout cards
select, license agreement gates Next, Installing progress animates to
Complete. TopBar chips select + persist, EN/BN toggles, Set opens Settings.
