// SPDX-FileCopyrightText: 2026 Suborno IME Authors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../core/common/Types.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace suborno::tsf {

// Suborno design system (owner decision 2026-12-25): one token set for
// every surface -- Top Bar, layout menu, Settings, candidate, OSK,
// Welcome, About -- in exactly three themes: Light, Dark, Green. The
// structure of every window is unchanged; only the skin is modern.
// Token order is a contract: tests/unit/theme/test_theme_contrast.cpp
// parses these literals and checks accentText on accent (6th/7th RGB)
// plus textPrimary on windowBg/cardBg for WCAG AA >= 4.5:1.
struct ThemePalette {
  COLORREF windowBg = 0;
  COLORREF cardBg = 0;
  COLORREF surfaceBg = 0;
  COLORREF surfaceHover = 0;
  COLORREF surfaceActive = 0;
  COLORREF accent = 0;
  COLORREF accentText = 0;
  COLORREF border = 0;
  COLORREF subtleBorder = 0;
  COLORREF textPrimary = 0;
  COLORREF textSecondary = 0;
  COLORREF checkBoxBg = 0;
  COLORREF checkBoxBorder = 0;
  COLORREF checkTick = 0;
  COLORREF sliderTrack = 0;
  COLORREF sliderThumb = 0;
  // Legacy name kept for call-site stability; now the gear/settings
  // icon colour (no more orange wrench).
  COLORREF wrenchColor = 0;
  COLORREF surfaceDisabled = 0;
  COLORREF textDisabled = 0;
  // Brand + component tokens.
  COLORREF brandRed = 0;   // logo red half, English/danger text
  COLORREF brandGreen = 0; // logo green half
  COLORREF danger = 0;     // English mode label, destructive text
  COLORREF keyBg = 0;      // OSK key face
  COLORREF keyBorder = 0;  // OSK key outline
  COLORREF keyText = 0;    // OSK main letter
  COLORREF keySubText = 0; // OSK corner Bangla letter
  COLORREF selectedBg = 0; // candidate/menu selected row
  COLORREF selectedText = 0;
  COLORREF focusRing = 0;
  bool isDark = false;
};

// Spacing / radius / size tokens (96-DPI logical pixels). Every window
// draws from these instead of inventing its own numbers.
namespace design {
inline constexpr int kSpaceXs = 4;
inline constexpr int kSpaceSm = 8;
inline constexpr int kSpaceMd = 12;
inline constexpr int kSpaceLg = 16;
inline constexpr int kSpaceXl = 24;
inline constexpr int kRadiusSm = 4; // radius.control (master prompt)
inline constexpr int kRadiusMd = 8; // radius.popup
inline constexpr int kRadiusLg = 8; // radius.card
inline constexpr int kRadiusPill = 999;
inline constexpr int kTopbarHeight = 40;
inline constexpr int kMenuRowHeight = 36;
// Compact candidate (owner demo 2026-12-28): small rows, tight pads.
inline constexpr int kCandidateRowHeight = 28;
inline constexpr int kMinTarget = 32;
inline constexpr int kSpace2xl = 32;
// Type scale (px at 96 DPI, master prompt): caption/body/subtitle/title/candidate.
inline constexpr int kTypeCaptionPx = 12;
inline constexpr int kTypeBodyPx = 14;
inline constexpr int kTypeSubtitlePx = 16;
inline constexpr int kTypeTitlePx = 20;
inline constexpr int kTypeCandidatePx = 15;
inline constexpr int kCandidateMinWidth = 120;
inline constexpr int kCandidateMaxWidth = 420;
inline constexpr int kCandidateRowPadX = 8;
inline constexpr int kCandidateSelectedBar = 4;
// Owner choice 2026-12-27: tomato red selected-row bar.
inline constexpr COLORREF kCandidateSelectedBarColor = RGB(255, 99, 71);
inline constexpr int kStrokeThin = 1;
inline constexpr int kStrokeFocus = 2;
inline constexpr int kMotionFastMs = 100;
inline constexpr int kMotionNormalMs = 200;
} // namespace design

inline const ThemePalette &GetThemePalette(suborno::engine::ThemeId id) noexcept {
  using suborno::engine::ThemeId;
  // Light: pale-green card on a near-white Fluent surface (reference
  // installer cards), deep-green accent, red brand half.
  static constexpr ThemePalette kLight{.windowBg = RGB(247, 248, 247),
                                       .cardBg = RGB(255, 255, 255),
                                       .surfaceBg = RGB(238, 241, 238),
                                       .surfaceHover = RGB(226, 232, 226),
                                       .surfaceActive = RGB(212, 222, 212),
                                       .accent = RGB(11, 122, 67),
                                       .accentText = RGB(255, 255, 255),
                                       .border = RGB(104, 120, 110),
                                       .subtleBorder = RGB(193, 203, 195),
                                       .textPrimary = RGB(23, 32, 27),
                                       .textSecondary = RGB(85, 99, 91),
                                       .checkBoxBg = RGB(255, 255, 255),
                                       .checkBoxBorder = RGB(150, 164, 154),
                                       .checkTick = RGB(11, 90, 58),
                                       .sliderTrack = RGB(206, 216, 208),
                                       .sliderThumb = RGB(11, 122, 67),
                                       .wrenchColor = RGB(84, 100, 90),
                                       .surfaceDisabled = RGB(242, 244, 242),
                                       .textDisabled = RGB(148, 158, 150),
                                       .brandRed = RGB(198, 40, 40),
                                       .brandGreen = RGB(11, 122, 67),
                                       .danger = RGB(196, 40, 45),
                                       .keyBg = RGB(255, 255, 255),
                                       .keyBorder = RGB(221, 227, 222),
                                       .keyText = RGB(20, 32, 26),
                                       .keySubText = RGB(198, 40, 40),
                                       .selectedBg = RGB(11, 122, 67),
                                       .selectedText = RGB(255, 255, 255),
                                       .focusRing = RGB(11, 122, 67),
                                       .isDark = false};
  // Dark: near-black green-tinted surface, bright green accent with
  // dark on-accent text.
  static constexpr ThemePalette kDark{.windowBg = RGB(20, 23, 21),
                                      .cardBg = RGB(29, 33, 31),
                                      .surfaceBg = RGB(31, 42, 36),
                                      .surfaceHover = RGB(42, 56, 47),
                                      .surfaceActive = RGB(52, 70, 58),
                                      .accent = RGB(76, 195, 138),
                                      .accentText = RGB(6, 40, 26),
                                      .border = RGB(92, 104, 96),
                                      .subtleBorder = RGB(38, 50, 44),
                                      .textPrimary = RGB(238, 242, 239),
                                      .textSecondary = RGB(169, 181, 174),
                                      .checkBoxBg = RGB(24, 33, 28),
                                      .checkBoxBorder = RGB(96, 116, 104),
                                      .checkTick = RGB(232, 240, 233),
                                      .sliderTrack = RGB(52, 70, 58),
                                      .sliderThumb = RGB(47, 191, 113),
                                      .wrenchColor = RGB(169, 189, 176),
                                      .surfaceDisabled = RGB(22, 30, 26),
                                      .textDisabled = RGB(112, 128, 118),
                                      .brandRed = RGB(255, 107, 107),
                                      .brandGreen = RGB(47, 191, 113),
                                      .danger = RGB(255, 138, 128),
                                      .keyBg = RGB(34, 43, 38),
                                      .keyBorder = RGB(51, 65, 58),
                                      .keyText = RGB(242, 247, 243),
                                      // Brand red, not pale pink: 4.64:1 on keyBg.
                                      .keySubText = RGB(255, 85, 85),
                                      .selectedBg = RGB(47, 191, 113),
                                      .selectedText = RGB(6, 40, 26),
                                      .focusRing = RGB(47, 191, 113),
                                      .isDark = true};
  // Windows High Contrast: system রংই সত্য, theme token নয়।
  HIGHCONTRASTW hc{.cbSize = sizeof(hc), .dwFlags = 0, .lpszDefaultScheme = nullptr};
  if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) &&
      (hc.dwFlags & HCF_HIGHCONTRASTON) != 0) {
    static ThemePalette kHighContrast;
    kHighContrast = kLight;
    kHighContrast.windowBg = GetSysColor(COLOR_WINDOW);
    kHighContrast.cardBg = GetSysColor(COLOR_WINDOW);
    kHighContrast.surfaceBg = GetSysColor(COLOR_BTNFACE);
    kHighContrast.surfaceHover = GetSysColor(COLOR_HIGHLIGHT);
    kHighContrast.surfaceActive = GetSysColor(COLOR_HIGHLIGHT);
    kHighContrast.accent = GetSysColor(COLOR_HIGHLIGHT);
    kHighContrast.accentText = GetSysColor(COLOR_HIGHLIGHTTEXT);
    kHighContrast.border = GetSysColor(COLOR_WINDOWTEXT);
    kHighContrast.subtleBorder = GetSysColor(COLOR_GRAYTEXT);
    kHighContrast.textPrimary = GetSysColor(COLOR_WINDOWTEXT);
    kHighContrast.textSecondary = GetSysColor(COLOR_WINDOWTEXT);
    kHighContrast.selectedBg = GetSysColor(COLOR_HIGHLIGHT);
    kHighContrast.selectedText = GetSysColor(COLOR_HIGHLIGHTTEXT);
    kHighContrast.focusRing = GetSysColor(COLOR_HIGHLIGHT);
    kHighContrast.keyBg = GetSysColor(COLOR_WINDOW);
    kHighContrast.keyText = GetSysColor(COLOR_WINDOWTEXT);
    kHighContrast.keySubText = GetSysColor(COLOR_WINDOWTEXT);
    return kHighContrast;
  }
  switch (suborno::engine::MigrateTheme(id)) {
  case ThemeId::Light:
    return kLight;
  case ThemeId::Default:
  default:
    return kDark;
  }
}

} // namespace suborno::tsf
