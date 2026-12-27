# SPDX-FileCopyrightText: 2026 Jubayer Hossain
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Guide section contract: the full-app guide is a visual PDF (never a
# Markdown file), shipped in docs\ beside Suborno.exe by the Inno
# installer, staged by build_windows.bat, and opened from Settings ->
# Help -> "গাইড PDF খুলুন" through ShellExecute so the default browser /
# PDF handler shows it. Source contract, not runtime proof: PC proof
# is clicking the button and seeing the guide open.

if(NOT DEFINED SOURCE_ROOT)
  set(SOURCE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
endif()

if(NOT EXISTS "${SOURCE_ROOT}/docs/guide/Suborno-Guide.pdf")
  message(FATAL_ERROR "guide PDF missing: docs/guide/Suborno-Guide.pdf")
endif()
file(READ "${SOURCE_ROOT}/docs/guide/Suborno-Guide.pdf" guide_pdf LIMIT 5 HEX)
if(NOT guide_pdf STREQUAL "255044462d")
  message(FATAL_ERROR "guide file is not a PDF")
endif()

file(READ "${SOURCE_ROOT}/apps/desktop/SettingsWindow.cpp" settings_text)
foreach(needle IN ITEMS "Z_BTN_HELP_GUIDE" "গাইড PDF খুলুন" "docs\\\\Suborno-Guide.pdf")
  string(FIND "${settings_text}" "${needle}" found)
  if(found EQUAL -1)
    message(FATAL_ERROR "SettingsWindow missing guide wiring: ${needle}")
  endif()
endforeach()

file(READ "${SOURCE_ROOT}/installer/windows/suborno_installer.iss" iss_text)
string(FIND "${iss_text}" "docs\\Suborno-Guide.pdf" found)
if(found EQUAL -1)
  message(FATAL_ERROR "Inno installer does not ship the guide PDF")
endif()

file(READ "${SOURCE_ROOT}/scripts/build_windows.bat" bat_text)
string(FIND "${bat_text}" "docs\\guide\\Suborno-Guide.pdf" found)
if(found EQUAL -1)
  message(FATAL_ERROR "build_windows.bat does not stage the guide PDF")
endif()

message(STATUS "guide_pdf_contract: PASS")

# Every Guide entry point opens the PDF in the default browser
# (owner 2026-12-27): the menu Guide item used to open
# KEYBOARD_LAYOUTS.md. No .md may be opened from the app guide
# path, and the PDF goes to the default browser explicitly.
file(READ "${SOURCE_ROOT}/apps/desktop/main.cpp" main_text)
string(FIND "${main_text}" "KEYBOARD_LAYOUTS.md" found)
if(NOT found EQUAL -1)
  message(FATAL_ERROR "Guide still opens a Markdown file")
endif()
foreach(needle IN ITEMS "Suborno-Guide.pdf" "OpenPdfInDefaultBrowser")
  string(FIND "${main_text}" "${needle}" found)
  if(found EQUAL -1)
    message(FATAL_ERROR "main Guide wiring missing: ${needle}")
  endif()
endforeach()
string(FIND "${settings_text}" "OpenPdfInDefaultBrowser" found)
if(found EQUAL -1)
  message(FATAL_ERROR "Settings guide button must open the PDF in the default browser")
endif()

# Guide URL (owner PC 2026-12-28): the browser gets a real
# file:/// URL, never the raw path (ERR_INVALID_URL).
file(READ "${SOURCE_ROOT}/apps/desktop/ThemeDraw.cpp" themedraw_text)
string(FIND "${themedraw_text}" "file:///" found)
if(found EQUAL -1)
  message(FATAL_ERROR "Guide PDF must open as a file:/// URL in the browser")
endif()
