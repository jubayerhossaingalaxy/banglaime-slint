# SPDX-FileCopyrightText: 2026 Suborno IME Authors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Regression contract for the 2026-12-27 PC screenshot batch:
#   1. Top Bar pill border looked blurry (low-contrast border token,
#      painted radius half a pixel larger than the window region).
#   2. Menu rows had no breathing gap (30 DIP rows, fills touching).
#   3. Welcome showed a thick focus border around "শুরু করুন" on
#      open; the owner ordered the border removed entirely.
#   4. Settings title/toggle labels/button text were clipped:
#      DrawTextCrisp clipped Bangla glyphs to the row-height layout
#      box and never implemented DT_END_ELLIPSIS trimming.
#
# Source contract only; pixel proof is the PC screenshot.

if(NOT DEFINED SOURCE_ROOT)
  set(SOURCE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
endif()

file(READ "${SOURCE_ROOT}/apps/desktop/ThemeDraw.cpp" themedraw_text)
file(READ "${SOURCE_ROOT}/apps/desktop/ThemedMenu.cpp" menu_text)
file(READ "${SOURCE_ROOT}/apps/desktop/WelcomeWindow.cpp" welcome_text)
file(READ "${SOURCE_ROOT}/apps/desktop/SettingsWindow.cpp" settings_text)
file(READ "${SOURCE_ROOT}/src/platform/windows/Theme.h" theme_text)

function(require_contains text needle label)
  string(FIND "${text}" "${needle}" found_at)
  if(found_at EQUAL -1)
    message(FATAL_ERROR "UI sharp contract broken: ${label} (missing: ${needle})")
  endif()
endfunction()

function(require_absent text needle label)
  string(FIND "${text}" "${needle}" found_at)
  if(NOT found_at EQUAL -1)
    message(FATAL_ERROR "UI sharp contract broken: ${label} (found: ${needle})")
  endif()
endfunction()

# 1. Border stroke snaps inside the shape: outer radius must match
# the window region, not exceed it by half the stroke width.
require_contains("${themedraw_text}" "(radiusPx) - half"
                 "FillRoundRect must shrink radius by half the border width")
# Border token must stay clearly darker than the old washed-out
# Light value RGB(140, 154, 144) that read as blur on the pill.
require_absent("${theme_text}" ".border = RGB(140, 154, 144)"
               "washed-out Light border token is back")

# 2. Menu rows come from the design token (36 DIP) with a visible
# gap between row fills, never the old hardcoded 30 DIP pitch.
require_contains("${theme_text}" "kMenuRowHeight = 36"
                 "menu row token must be 36 DIP")
require_contains("${menu_text}" "kMenuRowHeight"
                 "ThemedMenu must use the menu row token")
require_absent("${menu_text}" "DpiScale(30"
               "hardcoded 30 DIP menu row is back")
require_contains("${menu_text}" "kMenuRowGap"
                 "menu rows must keep a gap between fills")

# 3. Welcome: no focus border at all (owner decision 2026-12-27),
# and the ring must not be visible on open.
require_absent("${welcome_text}" "focusRingVisible_ = true"
               "Welcome focus border must not show on open")
require_absent("${welcome_text}" "InflateRect(&ring, s(3), s(3))"
               "Welcome focus border drawing is back")

# 4. Crisp text: single-line Bangla gets a layout box taller than
# the row so matras/conjuncts are not clipped, and ellipsis
# trimming is implemented instead of hard-clipping button labels.
require_contains("${themedraw_text}" "kBanglaLineFactor"
                 "DrawTextCrisp must expand the single-line layout height")
require_contains("${themedraw_text}" "SetTrimming"
                 "DrawTextCrisp must implement DT_END_ELLIPSIS trimming")
# Settings buttons use the control radius token, not pill radii
# that eat the label ends.
require_absent("${settings_text}" "FillRoundRect(hdc, it->rc, s(16)"
               "Settings action buttons must not use pill radius 16")
require_absent("${settings_text}" "FillRoundRect(hdc, it->rc, s(18)"
               "Settings Save/Cancel must not use pill radius 18")

# 5. Tick mark: one round-joined path, stroke clamped, never the
# old s/9 two-line tick that ballooned unevenly in menu rows.
require_contains("${themedraw_text}" "D2D1_LINE_JOIN_ROUND"
                 "checkmark must be one round-joined path")
require_absent("${themedraw_text}" "s / 9.0F"
               "thick uneven checkmark stroke is back")
# 6. স logo: Direct2D AA shapes (rounded tile + split circle), no
# GDI region ellipse.
require_contains("${themedraw_text}" "FillRoundedRectangle"
                 "logo tile must be a Direct2D AA rounded rectangle")
require_contains("${themedraw_text}" "halfDisc(172.0F * u, true"
                 "logo split circle must be Direct2D AA half discs")
require_absent("${themedraw_text}" "CreateEllipticRgn"
               "jagged GDI logo ellipse is back")
# 7. Settings text-measured padding (CSS-style).
require_contains("${settings_text}" "MeasureLabelWidth"
                 "Settings controls must measure label text for padding")
require_contains("${settings_text}" "layoutButtonRow"
                 "Settings button rows must lay out from measured text")
require_contains("${settings_text}" "kPadButtonX"
                 "Settings buttons must use the padding token")
require_contains("${settings_text}" "kPadTabX"
                 "Settings tab pills must use the padding token")

# 8. UI language i18n: English default, Bangla toggle in Settings,
# central translation so every screen switches together.
file(READ "${SOURCE_ROOT}/src/core/common/Types.h" types_text)
file(READ "${SOURCE_ROOT}/apps/desktop/UiStrings.h" uistrings_text)
require_contains("${types_text}" "bool uiLanguageEnglish = true"
                 "UI language must default to English")
require_contains("${settings_text}" "Z_UI_LANG"
                 "Settings must offer the UI language toggle")
require_contains("${themedraw_text}" "text = UiText(text)"
                 "DrawTextCrisp must translate painted labels centrally")
require_contains("${uistrings_text}" "Suborno Settings"
                 "string table must carry English UI text")


# 9. Full UI height + General-tab spacing (owner screenshot
# 2026-12-27 red box): warning text had an 18 DIP box and the
# button row touched it. Window is 600 DIP, warning box 36 DIP,
# token gaps between indicator/warning/buttons/update card.
require_contains("${settings_text}" "kSettingsLogicalHeight = 660"
                 "Settings window height must stay 660 DIP (reduce-animation row keeps card bottom padding)")
# Save/Cancel top margin (owner screenshot 2026-12-27 22:08): the
# card bottom sits kSettingsFooterHeight above the window bottom and
# the buttons start 44 DIP above it, so the visible gap above
# Save/Cancel is footer - 44. It was 48 - 44 = 4 DIP (touching);
# footer 60 gives a real 16 DIP margin. Growing the window alone
# does not help: the buttons are bottom-anchored.
file(READ "${SOURCE_ROOT}/apps/desktop/UiTokens.h" uitokens_text)
require_contains("${uitokens_text}" "kSettingsFooterHeight = 60"
                 "Save/Cancel must keep a 16 DIP top margin below the card")
require_contains("${settings_text}" "const int btnY = height_ - s(44);"
                 "Save/Cancel row must stay bottom-anchored 44 DIP up")
require_contains("${settings_text}" ".bottom = s(368)"
                 "warning text box must keep its full height")
require_contains("${settings_text}" "s(384), s(32)"
                 "action button row must keep its gap below the warning")
require_contains("${settings_text}" ".top = s(432)"
                 "update card must keep its gap below the button row")
require_contains("${settings_text}" "kInterfaceTogglePitch = 32"
                 "Interface toggle rows must keep 32 DIP pitch")
file(READ "${SOURCE_ROOT}/apps/desktop/AboutWindow.cpp" about_text)
file(READ "${SOURCE_ROOT}/apps/desktop/SyncTypeWindow.cpp" sync_text)
require_contains("${about_text}" "kAboutLogicalHeight = 500"
                 "About window height must stay 500 DIP")
require_contains("${sync_text}" "kSyncLogicalHeight = 450"
                 "SyncType window height must stay 450 DIP")
require_contains("${welcome_text}" "kBaseHeight = 586"
                 "Welcome window height must stay 586 DIP")

# 10. Hang guard: one cached Direct2D DC target re-bound per paint,
# never a fresh DCRenderTarget per shape/text (repaint storm on a
# 4 GB PC), and Welcome animation throttled to 160 ms.
require_contains("${themedraw_text}" "thread_local ComPtr<ID2D1DCRenderTarget> cachedTarget"
                 "Direct2D DC target must be cached, not recreated per shape")
require_absent("${welcome_text}" "kAnimTimerId, 80"
               "Welcome animation timer must stay throttled")


# 11. Sidebar pills centred in the sidebar column, tab text centred
# with equal padding both sides (owner screenshot 2026-12-27).
require_contains("${settings_text}" "(s(tokens::kSettingsSidebarWidth) - sideW) / 2"
                 "sidebar pills must be centred in the sidebar column")
require_contains("${settings_text}" "tabNames[i], &tr, DT_CENTER"
                 "sidebar tab text must be centred")


# 12. Top Bar: no CS_DROPSHADOW halo around the pill.
file(READ "${SOURCE_ROOT}/apps/desktop/TopbarWindow.cpp" topbar_text)
require_absent("${topbar_text}" "CS_DROPSHADOW"
               "Top Bar drop-shadow halo is back")


# 13. Top Bar cross asks: tray or exit, full button text both
# languages, never straight to tray with no choice.
require_contains("${topbar_text}" "ThemedMenuItem::Action(1001"
                 "cross click must offer tray/exit choice")
require_contains("${topbar_text}" "Tray-তে লুকান"
                 "cross choice must carry the tray button text")
require_contains("${topbar_text}" "পুরোপুরি বন্ধ করুন"
                 "cross choice must carry the exit button text")
require_contains("${uistrings_text}" "Hide in tray"
                 "cross choice English tray text missing")
require_contains("${uistrings_text}" "Exit completely"
                 "cross choice English exit text missing")


# 14. Settings/window surfaces: one clean border, no drop-shadow
# halo reading as an extra border (owner Dark screenshot).
require_absent("${settings_text}" "CS_DROPSHADOW"
               "Settings drop-shadow extra border is back")
require_absent("${about_text}" "CS_DROPSHADOW"
               "About drop-shadow extra border is back")
require_absent("${welcome_text}" "CS_DROPSHADOW"
               "Welcome drop-shadow extra border is back")


# 15. About: no infinity emblem/latin brand, only red/green স logo;
# update button keeps full-label padding.
require_absent("${about_text}" "infinity emblem"
               "About infinity emblem is back")
require_absent("${about_text}" "L\"suborno\""
               "About latin brand line is back")
require_absent("${about_text}" "rcCheckUpdate_"
               "About Update in Settings button must be removed")
require_absent("${about_text}" "সেটিংসে হালনাগাদ"
               "About Update in Settings label must be removed")
require_contains("${about_text}" "(width_ - s(72)) / 2"
                 "About logo must be centred")
require_contains("${about_text}" "nameRc{.left = s(24)"
                 "About name must span centred width")
# About info stack (owner 2026-12-27: more info, no overlap): every
# line is its own centred row on a fixed pitch, never one multi-line
# block whose line height can spill into the next block.
require_contains("${about_text}" "drawInfoRow"
                 "About info lines must be separate centred rows")
require_contains("${about_text}" "স্মার্ট সাজেশন · অটোকারেক্ট · শেখা শব্দ মনে রাখে"
                 "About must list the typing features")
require_contains("${about_text}" "অফলাইনেই কাজ করে — আপনার লেখা আপনার PC-তেই থাকে"
                 "About must state offline/privacy")
require_contains("${about_text}" "Windows 10 ও 11-এর জন্য"
                 "About must state supported Windows")


# 16. No extra border anywhere: no drop-shadow halo on any surface,
# and software-icon click opens Top Bar only, not Settings too.
file(READ "${SOURCE_ROOT}/apps/desktop/main.cpp" main_text)
file(READ "${SOURCE_ROOT}/apps/desktop/ThemedMenu.cpp" themedmenu_text)
file(READ "${SOURCE_ROOT}/src/platform/windows/tsf/display/CandidateWindow.cpp" candidate_text)
require_absent("${themedmenu_text}" "CS_DROPSHADOW"
               "menu drop-shadow extra border is back")
require_absent("${candidate_text}" "CS_DROPSHADOW"
               "candidate drop-shadow extra border is back")
require_contains("${main_text}" "Software icon click: Top Bar only"
                 "icon click must open Top Bar only")


# 17. Slider smooth + crisp: opacity range consistent, row-only
# repaint while dragging, Direct2D thumb (no GDI Ellipse).
require_contains("${settings_text}" "? 70 : 1"
                 "opacity slider range must match its draw range")
require_contains("${settings_text}" "Repaint only the slider row"
                 "slider drag must not repaint the whole window")
require_contains("${themedraw_text}" "Thumb: Direct2D anti-aliased"
                 "slider thumb must be Direct2D crisp")

# 18. One logo everywhere (owner 2026-12-28, gemini-svg.svg): light
# rounded square, white ring, red left / green right split circle,
# big white স. The desktop .ico (from suborno.svg) and the in-app
# DrawSubornoLogo must be the same artwork.
require_contains("${themedraw_text}" "RGB(0, 106, 78)"
                 "logo green must be #006A4E")
require_contains("${themedraw_text}" "RGB(229, 26, 34)"
                 "logo red must be #E51A22")
require_contains("${themedraw_text}" "RGB(244, 245, 246)"
                 "logo tile must be #F4F5F6")
file(READ "${SOURCE_ROOT}/resources/icons/suborno.svg" logo_svg_text)
require_contains("${logo_svg_text}" "#006A4E"
                 "desktop icon green must be #006A4E")
require_contains("${logo_svg_text}" "#E51A22"
                 "desktop icon red must be #E51A22")
require_contains("${logo_svg_text}" "#F4F5F6"
                 "desktop icon tile must be #F4F5F6")
require_absent("${logo_svg_text}" "linearGradient"
               "desktop icon must be pure flat flag colours, no gradient")

# 19. SyncType Copy IP button: same button style as everywhere
# (owner 2026-12-27): 32 DIP control height, text-measured width
# with kPadButtonX padding both sides, control radius token.
require_contains("${sync_text}" "tokens::kControlHeight"
                 "Copy IP button must use the shared control height")
require_contains("${sync_text}" "tokens::kPadButtonX"
                 "Copy IP button must use the shared button padding")
require_contains("${sync_text}" "tokens::kRadiusControl"
                 "Copy IP button must use the shared control radius")

# 20. Complete exit notifies like hide-to-tray does (owner
# 2026-12-27): balloon first, quit delayed by timer so the tray
# icon (and its notification) is not deleted instantly.
require_contains("${main_text}" "সুবর্ণ পুরোপুরি বন্ধ হয়েছে"
                 "complete exit must show a tray notification")
require_contains("${main_text}" "kExitNotifyTimerId"
                 "exit quit must wait for the notification")

message(STATUS "UI sharp contract holds")

# 16. Owner branding: About/Settings/menu show the owner's copyright,
# never a GPL/open-source/free-software claim for Suborno itself.
# Legally required third-party attribution (BornoTSF et al.) stays in
# the separate notices document and its fallback text.
file(READ "${SOURCE_ROOT}/apps/desktop/main.cpp" main_text)
file(READ "${SOURCE_ROOT}/apps/desktop/SubornoApp.rc" app_rc_text)
foreach(branding_text IN ITEMS about_text settings_text uistrings_text main_text topbar_text app_rc_text)
  require_absent("${${branding_text}}" "মুক্ত সফটওয়্যার (GNU GPL"
                 "About/Settings must not claim Suborno is GPL free software")
  require_absent("${${branding_text}}" "Free software (GNU GPL"
                 "About/Settings must not claim Suborno is GPL free software")
  require_absent("${${branding_text}}" "Open Source Software"
                 "About must not brand Suborno as open source")
  require_absent("${${branding_text}}" "লাইসেন্স (GPLv3)"
                 "About button must not be a GPL licence button")
endforeach()
require_contains("${about_text}" "কপিরাইট © ২০২৬ Jubayer Hossain"
                 "About must show the owner's copyright")
require_contains("${uistrings_text}" "Copyright © 2026 Jubayer Hossain"
                 "English About must show the owner's copyright")
require_absent("${about_text}" "rcLicenseBtn_"
               "About licence button must be removed")
require_absent("${about_text}" "কৃতজ্ঞতা"
               "About credit text must be removed")
foreach(branding_text IN ITEMS about_text settings_text uistrings_text main_text topbar_text)
  require_absent("${${branding_text}}" "কৃতজ্ঞতা ও তৃতীয় পক্ষের নোটিশ"
                 "licence/credit menu text must be removed from UI")
endforeach()
file(READ "${SOURCE_ROOT}/docs/LICENSE_COMPLIANCE.md" compliance_text)
require_contains("${compliance_text}" "BornoTSF"
                 "legally required attribution must stay in installed notices file")
require_contains("${compliance_text}" "Jayed Ahsan Saad"
                 "BornoTSF author attribution must stay in installed notices file")
require_contains("${app_rc_text}" "Copyright © 2026 Jubayer Hossain"
                 "exe LegalCopyright must name the owner")

# 21. Logo স centred on its ink box (owner screenshot 2026-12-27):
# font-drawn স centred its line box, so the glyph sat high in the
# disc with empty space below. The স is a vector path scaled so
# its ink-box centre lands on the logo centre at every size.
require_contains("${themedraw_text}" "kSaInkCentreX"
                 "logo স must be centred on its ink box, not its line box")
require_contains("${themedraw_text}" "FillGeometry"
                 "logo স must be a filled vector path, not font text")
require_contains("${logo_svg_text}" "text-anchor=\"middle\""
                 "desktop icon স must be centred")
# স ink width is 170/344 of the disc diameter (disc = 344/512 of
# the tile), identical size to the old 170/512-of-tile formula and
# correct for the round-only Top Bar disc too.
require_contains("${themedraw_text}" "170.0F / 344.0F"
                 "in-app স ink width must match the SVG logo")

# 22. Layout Editor labels + rules scroll (owner 2026-12-27):
# Roman/Bangla labels sat in an 18 DIP box and their glyphs ran
# into the edit boxes below; labels get a taller box ending above
# the edits. The rules list scrolls (wheel + scrollbar) so every
# rule is reachable, not just the first four.
file(READ "${SOURCE_ROOT}/apps/desktop/LayoutEditorWindow.cpp" layout_text)
require_contains("${layout_text}" "s(266)"
                 "rule labels must sit above the edit boxes with a gap")
require_absent("${layout_text}" "s(274)"
               "old overlapping rule label position is back")
require_contains("${layout_text}" "ruleScroll_"
                 "rules list must scroll so all rules show")
require_contains("${layout_text}" "WM_MOUSEWHEEL"
                 "rules list must scroll with the mouse wheel")
require_absent("${layout_text}" "আরো \" + std::to_wstring"
               "rules list must scroll, not hide rules behind a count")

# 23. Rules list starts empty (owner 2026-12-27): only
# user-defined rules are listed/edited/deleted. The shipped
# baseline lives under assets\dictionaries; reading the wrong
# path left the baseline empty and listed all 386 shipped rules.
require_contains("${layout_text}" "assets"
                 "shipped baseline must be read from assets dictionaries")
require_contains("${layout_text}" "SetWindowTextW(edtRuleKey_"
                 "selecting a rule must load it for editing")

# 24. Tray menu margin (owner 2026-12-27): the menu clamped flush
# against the work-area edge with no margin. Positioning keeps an
# 8 DIP margin from every work-area edge.
file(READ "${SOURCE_ROOT}/apps/desktop/ThemedMenu.cpp" menu_text)
require_contains("${menu_text}" "kMenuWorkAreaMargin"
                 "menu must keep a margin from the work-area edge")

# 25. Show details -> Hide details (owner 2026-12-27): the details
# panel covered the button row, hiding the Hide details button.
# The panel ends above the buttons so Hide stays visible.
file(READ "${SOURCE_ROOT}/apps/desktop/SettingsWindow.cpp" settings_text)
require_contains("${settings_text}" "RECT det{.left = s(156), .top = s(58), .right = width_ - s(34), .bottom = s(478)}"
                 "details panel must end above the Hide details button")
require_absent("${settings_text}" "RECT det{.left = s(156), .top = s(58), .right = width_ - s(34), .bottom = s(528)}"
               "details panel covering the button row is back")

# 26. About free claim removed + Donate (owner 2026-12-27):
# premium comes later, so About must not say completely free.
# Settings Contact gets a Donate button with the bKash number.
file(READ "${SOURCE_ROOT}/apps/desktop/AboutWindow.cpp" about_text)
require_absent("${about_text}" "সম্পূর্ণ বিনামূল্যে"
               "About must not claim completely free")
require_contains("${settings_text}" "01736943501"
                 "Donate button must carry the bKash number")
require_contains("${settings_text}" "Z_BTN_HELP_DONATE"
                 "Settings must have a Donate button")

# 27. Donate services separate (owner 2026-12-27): bKash, Nagad
# and Rocket each get their own Donate button, same number.
require_contains("${settings_text}" "Z_BTN_HELP_DONATE_NAGAD"
                 "Nagad donate button missing")
require_contains("${settings_text}" "Z_BTN_HELP_DONATE_ROCKET"
                 "Rocket donate button missing")

# 28. Dialog OK button centred (owner 2026-12-27): dialog buttons
# are text-measured and centred, never full-width menu rows.
require_contains("${menu_text}" "centeredButton"
                 "dialog buttons must be centred, not full width")

# 29. Update buttons functional (owner 2026-12-27): Update now
# always clickable -- latest shows a message, an available update
# shows the update window; Remind me later snoozes with feedback.
require_absent("${settings_text}" "return !suborno::engine::IsUpdateAvailable(info);"
               "update buttons must not be disabled when latest")
require_contains("${settings_text}" "আপনার সুবর্ণ হালনাগাদ আছে"
                 "latest version must show a message")
require_contains("${settings_text}" "SnoozeUpdate();"
                 "remind me later must snooze")

# 30. Separate Donate section (owner 2026-12-28): Donate is its own
# sidebar section under Help, final-demo page with QR of the number,
# copy buttons, no amount box. It no longer lives on Contact.
require_contains("${settings_text}" "Z_TAB_DONATE"
                 "Donate must be a separate sidebar section")
require_contains("${settings_text}" "Tab::Donate"
                 "Donate section page missing")
require_contains("${settings_text}" "QrVersion2Encoder::Encode"
                 "Donate page must draw a QR of the number")
require_contains("${settings_text}" "kDonateNumber"
                 "Donate number must be one constant")
require_absent("${settings_text}" "টাকার পরিমাণ"
               "Donate page must not ask for an amount")

# 23. Donate QR centred (owner 2026-12-28): QR grid + caption are
# one block centred in the QR card, not stuck to its top.
file(READ "${SOURCE_ROOT}/apps/desktop/SettingsWindow.cpp" settings_donate_text)
require_contains("${settings_donate_text}" "const int blockH = gridPx + s(8) + captionH"
                 "Donate QR block height must include the caption")
require_contains("${settings_donate_text}"
                 "const int gridY = qrCard.top + ((qrCard.bottom - qrCard.top) - blockH) / 2"
                 "Donate QR must be vertically centred in its card")
require_absent("${settings_donate_text}" "const int gridY = qrCard.top + s(2)"
               "Donate QR stuck to card top is back")

# 31. Owner PC 2026-12-28 (Donate/Top Bar/candidate):
# - Donate QR caption English text was wider than the QR card and
#   hard-clipped at both ends ("...the QR code for the num").
#   Short caption, inset rect, ellipsis guard.
# - Top Bar logo: round disc only, no white/light tile behind it.
# - Candidate border sharp/clear/crisp: DPI-scaled accent border
#   drawn last (rows cannot paint over it), no same-colour ring
#   around the selected row, and the tomato bar sits inside the
#   row where it is clearly visible, not clipped at the edge.
require_contains("${uistrings_text}" "Scan for the number"
                 "Donate QR caption must fit the QR card")
require_absent("${uistrings_text}" "Scan the QR code for the number"
               "over-wide Donate QR caption is back")
require_contains("${settings_text}" "qrCard.left + s(8)"
                 "Donate QR caption rect must be inset in the card")
require_contains("${topbar_text}" "DrawSubornoLogo(hdc, logoRc, settings_.imeEnabled, pal, true)"
                 "Top Bar must draw the round-only logo, no white tile")
require_contains("${themedraw_text}" "bool roundOnly"
                 "logo painter must support the round-only Top Bar form")
file(READ "${SOURCE_ROOT}/src/platform/windows/Theme.h" theme31_text)
require_contains("${theme31_text}" "kCandidateSelectedBar = 4"
                 "tomato selected bar must be clearly visible (4 DIP)")
require_contains("${candidate_text}" "palette.accent"
                 "candidate border must use the clear accent colour")
require_contains("${candidate_text}" "item.left + Scale(2, dpi_)"
                 "tomato bar must sit inside the selected row")
require_absent("${candidate_text}" "CreatePen(PS_SOLID, 1, palette.focusRing)"
               "same-colour ring around selected row muddies its edge")
