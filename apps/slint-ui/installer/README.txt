Suborno Slint UI 0.1.0
======================

Run SubornoSlintUi.exe for Settings.
  --installer   installer screens
  --topbar      floating Top Bar
  --candidate   candidate window preview
  --update / --uptodate / --uninstall

Settings are real: on Windows they load/save through the Suborno
SettingsStore registry (HKCU\Software\Suborno) with the same revision
protocol the TSF engine uses, and every Save broadcasts the settings-
changed message so open apps reload. Start with Windows writes the
per-user Run entry (SubornoIME). Donate QR encodes 01736943501.

Unsigned build: Windows SmartScreen may show "More info -> Run anyway".
