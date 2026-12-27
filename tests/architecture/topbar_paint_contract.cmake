# SPDX-FileCopyrightText: 2026 Suborno IME Authors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Regression contract for the white Top Bar bug (real-PC video,
# 2026-12-24: blank white bar for ~2 s on double-click open).
#
# Root causes pinned here:
#   1. WM_ERASEBKGND returned 1 without painting, so the surface stayed
#      default white until the low-priority WM_PAINT ran.
#   2. A hardcoded dark class brush (leaked, never deleted) would
#      black-flash light themes and was never used by DefWindowProc
#      because of (1).
#   3. RegisterClassExW result was unchecked.
#   4. Create() called UpdateWindow without an explicit invalidation;
#      UpdateWindow only paints synchronously with a non-empty update
#      region.
#   5. Double-click/tray open ran PersistAndSync (registry save +
#      broadcast) before showing/painting the bar.
#
# This is a source contract, not runtime proof: it cannot see pixels.
# The real proof is the PC double-click test (cold process and
# existing host) recorded in the IME skill checklist.

if(NOT DEFINED SOURCE_ROOT)
  set(SOURCE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
endif()

file(READ "${SOURCE_ROOT}/apps/desktop/TopbarWindow.cpp" topbar_text)
file(READ "${SOURCE_ROOT}/apps/desktop/ThemeDraw.cpp" themedraw_text)
file(READ "${SOURCE_ROOT}/apps/desktop/main.cpp" main_text)
file(READ "${SOURCE_ROOT}/scripts/windows/test_desktop_app_typing.ps1" desktop_e2e_text)

function(require_contains text needle label)
  string(FIND "${text}" "${needle}" found_at)
  if(found_at EQUAL -1)
    message(FATAL_ERROR "Top Bar paint contract broken: ${label} (missing: ${needle})")
  endif()
endfunction()

function(require_absent text needle label)
  string(FIND "${text}" "${needle}" found_at)
  if(NOT found_at EQUAL -1)
    message(FATAL_ERROR "Top Bar paint contract broken: ${label} (found: ${needle})")
  endif()
endfunction()

# 1+2: no allocated/hardcoded class brush; erase paints the theme.
require_absent("${topbar_text}" "CreateSolidBrush(RGB(24, 24, 28))"
               "hardcoded dark class brush is back")
require_contains("${topbar_text}" "wc.hbrBackground = nullptr"
                 "class brush must stay null so WM_ERASEBKGND owns the background")
require_contains("${topbar_text}" "SetDCBrushColor(hdc, pal.windowBg)"
                 "WM_ERASEBKGND/paint must fill the selected theme windowBg")

# 3: registration result checked, already-exists tolerated.
require_contains("${topbar_text}" "RegisterClassExW(&wc) == 0"
                 "RegisterClassExW result must be checked")
require_contains("${topbar_text}" "ERROR_CLASS_ALREADY_EXISTS"
                 "re-creating the Top Bar must tolerate an existing class")

# 4: synchronous paint = explicit erase-invalidation + UpdateWindow.
require_contains("${topbar_text}" "InvalidateRect(hwnd_, nullptr, TRUE)"
                 "PaintNow must explicitly invalidate with erase")
require_contains("${topbar_text}" "UpdateWindow(hwnd_)" "PaintNow must force the synchronous paint")

# Buffered paint allocation failure falls back to direct painting,
# never to blitting undefined pixels.
require_contains("${themedraw_text}" "memDc_ = targetDc"
                 "BufferedPaint must fall back to direct painting on GDI failure")

# 5: paint before persist on both double-click paths and tray click.
require_contains("${main_text}" "ShowTopbarNow();\n      if (!PersistAndSync())"
                 "cold double-click must paint before PersistAndSync")
require_contains("${main_text}" "self->ShowTopbarNow();\n        self->PersistAndSync();"
                 "existing-host double-click/tray must paint before PersistAndSync")

message(STATUS "Top Bar paint contract holds")

# --- Top Bar + menu UI polish (2026-12-25, reference pill audit) ---
file(READ "${SOURCE_ROOT}/apps/desktop/ThemedMenu.cpp" menu_text)

# 6. The layout/tools/close menu had the same white-flash root cause
#    as (1): WM_ERASEBKGND returned 1 without painting and the class
#    has no brush, so the popup surface stayed default white until
#    WM_PAINT. Erase must fill the theme card surface.
require_contains("${menu_text}" "SetDCBrushColor(eraseDc, st.pal.cardBg)"
                 "menu WM_ERASEBKGND must paint the theme cardBg, not return 1 blank")

# 7. Menu rows need a pressed state (surfaceActive), not only hover:
#    a click that only changes on button-up reads as unresponsive.
require_contains("${menu_text}" "pressedIdx"
                 "menu must track and paint a pressed row")
require_contains("${menu_text}" "pal.surfaceActive"
                 "menu pressed row must use the surfaceActive token")

# 8. The close (X) menu must anchor to the close zone, right-aligned
#    to the bar edge -- it previously anchored to zoneRects_[0] (the
#    logo), so the exit menu opened under the wrong end of the bar.
# Owner reversed B27 (2026-12-27): cross asks tray or exit first.
require_contains("${topbar_text}" "ThemedMenuItem::Action(1001"
                 "close icon must offer tray/exit choice")
require_contains("${topbar_text}" "controller_->ExitApp()"
                 "close choice must be able to exit completely")

# 9. RoundRect takes ellipse width/height, so the focus-ring radius
#    must be doubled like FillRoundRect does; undoubled it drew a
#    ring half as round as the hover fill it outlines.
require_contains("${topbar_text}" "ringRadius * 2, ringRadius * 2"
                 "Top Bar focus ring radius must be doubled for RoundRect")

# 10. Zone insets are logical pixels and must DPI-scale, or the
#     hover/focus spacing collapses at 150-200% scaling.
require_contains("${topbar_text}" "const int inset = draw::DpiScale(2, dpi_);"
                 "Top Bar zone inset must DPI-scale")

# 11. Menu tick / chevron / close-cross strokes were fixed 1-2 px, so
#     at 200% DPI they rendered hair-thin inside doubled rects.
require_contains("${themedraw_text}" "std::clamp(s / 12.0F, 1.5F, 2.5F)"
                 "menu checkmark AA stroke must scale with its rect, not balloon")

# 12. Screenshot audit 2026-12-25: layout menu must match the
#     reference -- brand header, keyboard icon per layout, English
#     row, selected tick at the right edge, and no Encoding row.
require_contains("${topbar_text}" "ThemedMenuItem::Header(L\"সুবর্ণ\")"
                 "layout menu must start with the Suborno brand header")
require_contains("${topbar_text}" "ThemedMenuIcon::Keyboard"
                 "layout rows must carry the keyboard icon")
require_contains("${topbar_text}" "CMD_ENGLISH, L\"English\""
                 "layout menu must have an English row")
require_absent("${topbar_text}" "L\"Encoding\""
               "Encoding row is back in the Top Bar layout menu")
require_contains("${menu_text}" "draw::DrawCheckmark(hdc, tRc, pal.accent)"
                 "selected-row tick must draw at the right edge (tRc)")

# 13. The desktop typing E2E clicks layout rows by DIP offset; with
#     the brand header at row 0, Avro's center is 62 (padY 6 + header
#     36 + gap 2 + half row 18), not 24. Clicking 24 hits the non-selectable
#     header and the menu stays open (CI run 51789764194).
require_contains("${desktop_e2e_text}" "$rowOffset = 62 + (38 * $rowIndex)"
                 "desktop E2E layout click must skip the menu header row")

# 14. National/Probhat are submenu parents: the selected Normal/
#     Traditional child is hidden until the submenu opens, so the
#     parent row itself must carry the tick. Submenu() had no
#     checked/radio parameter at all, so no call site could ever
#     tick a parent (PC screenshot audit 2026-12-25). The factory
#     derives the parent tick from any checked/radio descendant,
#     which also ticks tray "Keyboard Layout" and "Quick Theme".
file(READ "${SOURCE_ROOT}/apps/desktop/ThemedMenu.h" menu_header_text)
require_contains("${menu_header_text}" "it.checked = HasCheckedDescendant(sub);"
                 "submenu parent must derive its tick from a checked descendant")

# 15. Tray double tick: the tray layout radios were not gated on
#     Bangla mode, so in English mode the saved layout AND the
#     English row both showed a tick. The Top Bar menu already
#     gates with banglaOn; the tray must match.
require_contains("${main_text}" "banglaOn && settings_.currentLayout =="
                 "tray Avro radio must be gated on Bangla mode")
require_contains("${main_text}" "banglaOn && isNat && !isTrad"
                 "tray National Normal radio must be gated on Bangla mode")
require_contains("${main_text}" "banglaOn && isProb && isTrad"
                 "tray Probhat Traditional radio must be gated on Bangla mode")

# 16. Owner PC screenshot 2026-12-27: the cross looked trapped in a
#     square hover box and the স logo was small/soft. Logo and close
#     zones draw no hover box; both icons draw larger.
file(READ "${SOURCE_ROOT}/apps/desktop/TopbarWindow.cpp" topbar_text)
require_contains("${topbar_text}" "hoverZone_ != Zone::Close"
                 "close zone must not draw a hover box around the cross")
require_contains("${topbar_text}" "hoverZone_ != Zone::Shield"
                 "logo zone must not draw a hover box around the logo")
require_contains("${topbar_text}" "InflateRect(&crossRc, -draw::DpiScale(6, dpi_)"
                 "cross icon must draw larger/cleaner")
require_contains("${topbar_text}" "InflateRect(&logoRc, -draw::DpiScale(5, dpi_)"
                 "logo must draw larger/sharper")

# 17. Owner 2026-12-27: candidate selected row carries a tomato-red
#     bar at the left.
file(READ "${SOURCE_ROOT}/src/platform/windows/Theme.h" theme_text)
require_contains("${theme_text}" "kCandidateSelectedBarColor = RGB(255, 99, 71)"
                 "candidate selected bar must be tomato red")
file(READ "${SOURCE_ROOT}/src/platform/windows/tsf/display/CandidateWindow.cpp" candidate_text)
require_contains("${candidate_text}" "design::kCandidateSelectedBarColor"
                 "candidate selected bar must use the tomato token")

# 18. Owner 2026-12-27: free tier 3 suggestions (6 premium later);
#     OSK special-key icons anti-aliased, not GDI Polygon.
file(READ "${SOURCE_ROOT}/src/core/common/Types.h" types_text)
require_contains("${types_text}" "candidateCount = 3"
                 "free tier must default to 3 suggestions")
file(READ "${SOURCE_ROOT}/apps/desktop/OskWindow.cpp" osk_text)
require_contains("${osk_text}" "draw::StrokeLine(hdc, ax, ay, bx, by, col, stroke)"
                 "OSK special-key icons must use AA strokes")

# 19. Owner 2026-12-27: update-notification buttons overlapped the
#     card's left edge with empty space on the right; button rows
#     are centered/balanced, one button style everywhere.
file(READ "${SOURCE_ROOT}/apps/desktop/SettingsWindow.cpp" settings_text)
require_contains("${settings_text}" "int x = left + std::max(0, (avail - rowW) / 2);"
                 "button rows must be centered/balanced")
require_contains("${settings_text}" "s(486), s(32), col1 + s(12), contentRight - s(12)"
                 "update buttons must inset inside the card")

# 20. Owner 2026-12-27: Top Bar slider/toggle in Settings must apply
#     live, not only after Save; Cancel restores the saved state.
require_contains("${settings_text}" "controller_->PreviewTopbar(draft_.topbarVisible"
                 "settings slider/toggle must preview the Top Bar live")
require_contains("${settings_text}" "controller_->PreviewTopbar(saved.topbarVisible, 100)"
                 "cancel must restore the saved Top Bar state")

# 21. Owner 2026-12-27: cross choice is a Suborno themed flyout, not
#     a native dialog; tray double-click restores the Top Bar
#     (NOTIFYICON_VERSION_4 event decoded from LOWORD).
file(READ "${SOURCE_ROOT}/apps/desktop/TopbarWindow.cpp" topbar_text2)
require_contains("${topbar_text2}" "ThemedMenuItem::Action(1001"
                 "cross choice must use the themed flyout")
require_absent("${topbar_text2}" "TaskDialogIndirect"
                     "cross choice must not use a native dialog")
file(READ "${SOURCE_ROOT}/apps/desktop/main.cpp" main_text2)
require_contains("${main_text2}" "const UINT trayEvent = LOWORD(lParam);"
                 "tray event must decode LOWORD(lParam)")
require_contains("${main_text2}" "trayEvent == WM_LBUTTONDBLCLK"
                 "tray double-click must restore the Top Bar")

# 22. Owner 2026-12-27: Green theme deleted, only Light/Dark.
file(READ "${SOURCE_ROOT}/src/core/common/Types.h" types_text2)
require_contains("${types_text2}" "std::array<ThemeId, 2> kUserFacingThemes"
                 "only Light and Dark themes may be offered")

# 23. Owner 2026-12-27: no native MessageBox dialogs anywhere in the
#     desktop app; all dialogs use the modern Suborno themed style.
require_absent("${settings_text}" "MessageBoxW"
               "settings dialogs must use ShowSubornoDialog")
require_absent("${main_text2}" "MessageBoxW"
               "host dialogs must use ShowSubornoDialog")
