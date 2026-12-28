# Suborno UI Inventory (from codebase, perf/lookup-cache f471d35)

Source read: apps/desktop/{SettingsWindow,TopbarWindow,WelcomeWindow,AboutWindow,
LayoutEditorWindow,OskWindow,SyncTypeWindow,ThemedMenu,ThemeDraw,UiStrings,UiTokens},
src/core/common/Types.h (SettingsState defaults), src/platform/windows/Theme.h,
src/platform/windows/tsf/SettingsStore, apps/installer/*, candidate window
(src/platform/windows/tsf/display/CandidateWindow.cpp).
English labels are the UiStrings.h English table (EN default, BN toggle).

## Settings window (sidebar tabs: General, Appearance, Top Bar, Typing, Help, Donate; EN|BN segmented; Save/Cancel buttons)
### General
| Option | Control | Default |
|---|---|---|
| Remember last layout | toggle | on |
| Start with Windows | toggle | (host) |
| Start as: English/Bangla/Last state | dropdown | English |
| Default layout: Avro/Khipro/National/Probhat (+Borno) | dropdown | Avro Phonetic |
| Same layout everywhere: Same everywhere/Per app | dropdown | Same everywhere (Global) |
| Hide taskbar indicator (ENG/BN) + warning text | toggle | off |
| Taskbar settings | button (opens ms-settings:taskbar) | - |
| Show welcome / Reset all / Export / Import | buttons | - |
| Update card: status text, Show details, Remind me later, Update now | text+buttons | up to date |
### Appearance
| Theme: Light/Dark/Green (only 3 real palettes) | segmented/dropdown | Dark (Default) |
| Suggestion direction: Horizontal/Vertical | segmented | Vertical |
| Suggestions count | slider/stepper | 3 |
| Show suggestion words | toggle | on |
| Next-word suggestions | toggle | on |
| Word suggestions | toggle | on |
| Fix spelling (autocorrect) | toggle | on |
| Fixed height (candidate) | toggle | off |
| Windows Bangla font | toggle | on |
| Smooth animation | toggle | on |
| Follow mouse when no caret | toggle | on |
| Large text | toggle | off |
| Reduce animation | toggle | off |
### Top Bar
| Show Top Bar | toggle | on |
| Dim when idle | toggle | on |
| Dimmed opacity (%) | slider | 70 |
| Dim after (seconds) | slider | 10 |
| Remember Top Bar position | toggle | on |
| On-screen keyboard size (%) | slider | 100 (75-150) |
### Typing
| Layout shortcut | dropdown | F10 |
| Disable encoding shortcut | toggle | off |
| Bangla digits on numpad | toggle | on |
| Set language bn_BD in Bangla layout | toggle | on |
| Ignore Caps Lock in Bangla | toggle | off |
| Select suggestions with number keys | toggle | on |
| View learnt words / Clear learnt words | buttons | - |
| Clear suggestion choices | button | - |
### Help (sub-pages: Report a problem, Contact, Privacy, About)
- Report: info text (version/layout/theme only, never text), Copy report button, Open email app button
- Contact: email jubayerhossainbook@gmail.com, Facebook link button
- Privacy: info text (offline, typing stays on PC), learnt-words clear
- About: logo, Suborno, version, slogan, copyright 2026 Jubayer Hossain, legal doc
- Open Guide PDF button
### Donate
- Segmented tabs bKash/Nagad/Rocket, QR code (scan for number),
  Mobile number 01736943501, Copy number button,
  steps 1 Choose 2 Copy the number 3 Send money, thank-you text

## Top Bar (floating pill)
Logo, EN/BN toggle, layout name + layout menu (Avro/Khipro/National/Probhat,
Keyboard layout editor), tools menu (Settings, On-screen keyboard, Theme,
Suggestion bar, Guide, About), close menu (Hide in tray / Exit completely).

## Candidate window (Win32 in TSF DLL, design reference only in Slint)
Suggestion list (orientation/count from settings), number keys 1-9, click select.

## Welcome window
Logo, slogan, Choose your starting layout (layout cards), Get started / Later buttons.

## About window
Logo, Suborno, version, slogan, features, contact, copyright, legal, Back/Close.

## Layout editor / layout test (SyncType)
Roman keys text input, Bangla replacement text input, Add rule button,
your rules list with Delete, Try typing text input, layout selector.

## On-screen keyboard
Key grid, shrink/enlarge buttons, close button, size from settings.

## Installer (apps/installer, assets welcome/features/installing/complete/update/up-to-date/uninstall)
Welcome -> Features -> Installing (progress) -> Complete; Update notification;
Up to date; Uninstall. Buttons Back/Next/Cancel/Start.

## Rules for Slint redesign
- No invented options, no missing options vs this inventory.
- Toggles only for on/off; dropdowns for choices; sliders for numbers;
  buttons for actions; segmented for EN|BN/Donate/direction; text inputs in editor/report.
- Mint theme default (user reference), solid colours, no glass, English UI,
  motifs background corners only, never overlapping text.
