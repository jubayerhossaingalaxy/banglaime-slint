// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Suborno IME Authors

#pragma once

// UI/UX overhaul design tokens (Phase 1): one type scale, spacing
// scale and radius scale for every native surface. Colour tokens
// live in src/platform/windows/Theme.h (contrast-guarded by
// tests/unit/theme/test_theme_contrast.cpp). Sizes are DIP at
// 96 DPI; callers scale with draw::DpiScale.
namespace suborno::app::tokens {

// Type scale (px at 96 DPI, master prompt): caption 12, body 14,
// subtitle 16, title 20, candidate 18.
inline constexpr int kCaptionPx = 12;
inline constexpr int kBodyPx = 14;
inline constexpr int kSubtitlePx = 16;
inline constexpr int kTitlePx = 20;
inline constexpr int kCandidatePx = 18;
// Legacy pt scale for existing GDI font creation. Bangla body text never below kBodySmall so
// conjuncts and matras stay legible.
inline constexpr int kTitlePt = 14;
inline constexpr int kBodyPt = 11;
inline constexpr int kBodyLargePt = 13;
inline constexpr int kBodySmallPt = 10;
inline constexpr int kBodySmallLargePt = 12;

// Spacing scale (DIP).
inline constexpr int kSpaceXs = 4;
inline constexpr int kSpaceSm = 8;
inline constexpr int kSpaceMd = 12;
inline constexpr int kSpaceLg = 16;
inline constexpr int kSpaceXl = 24;
inline constexpr int kSpace2xl = 32;

// Radius scale (DIP).
inline constexpr int kRadiusControl = 4; // master prompt radius.control
inline constexpr int kRadiusCard = 8;    // master prompt radius.popup/card
inline constexpr int kRadiusWindow = 8;

// Toggle switch (DIP): Fluent 40x22 track, 16px knob, 3px inset.
inline constexpr int kToggleWidth = 40;
inline constexpr int kToggleHeight = 22;
inline constexpr int kToggleKnobInset = 3;
inline constexpr int kControlHeight = 32;
inline constexpr int kRowHeight = 40;

// Text-measured padding (DIP), CSS-style: a control is as wide as
// its measured label plus padding on both sides, never a fixed box
// the label is squeezed into (owner request 2026-12-27).
inline constexpr int kPadButtonX = 16;
inline constexpr int kPadButtonY = 8;
inline constexpr int kPadTabX = 16;
inline constexpr int kPadCardX = 16; // space.lg
inline constexpr int kPadCardY = 16;

// Settings layout (DIP): sidebar, card inset, title bar.
inline constexpr int kSettingsSidebarWidth = 146;
inline constexpr int kSettingsCardInsetRight = 24;
inline constexpr int kSettingsTitleBarHeight = 48;
// Footer strip below the card: 16 DIP gap + 32 DIP Save/Cancel row
// + 12 DIP bottom margin. Was 48, which left only 4 DIP above the
// buttons (they looked glued to the card).
inline constexpr int kSettingsFooterHeight = 60;

} // namespace suborno::app::tokens
