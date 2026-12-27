// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Suborno IME Authors

#include "SettingsWindow.h"
#include "../../src/core/common/UpdateInfo.h"
#include "AccessibilityProvider.h"
#include "QrCode.h"
#include "SettingsTransfer.h"
#include "Theme.h"
#include "ThemeDraw.h"
#include "ThemedMenu.h"
#include "UiTokens.h"
#include "tsf/Define.h"
#include "tsf/SettingsStore.h"

#include <commdlg.h>
#include <fstream>
#include <shellapi.h>

#include <algorithm>
#include <cwchar>
#include <string>
#include <utility>

namespace suborno::app {

namespace {

constexpr wchar_t kSettingsClassName[] = L"SubornoModernSettingsWindow";
// The developer's public contact address (published on the GitHub
// profile jubayerhossaindev). One constant so Contact text, the
// mailto target and the architecture contract can never drift apart;
// the old empty mailto with no address left users with nowhere to send.
constexpr wchar_t kContactEmail[] = L"jubayerhossainbook@gmail.com";
constexpr wchar_t kContactFacebook[] = L"https://www.facebook.com/iamjubayerhossainpk/";
// Donate number (owner 2026-12-27): same personal number for
// bKash, Nagad and Rocket; the Donate page QR encodes exactly this.
constexpr wchar_t kDonateNumber[] = L"01736943501";
// Bangla labels for the values a user actually reads in Settings.
// The core *DisplayName helpers stay English: Top Bar menus, the bug
// report and unit tests use them as stable identifiers, so only the
// Settings surface translates. English stays in parentheses where
// users know the term from Windows (Light/Dark/Green, English).
const wchar_t *BanglaThemeLabel(suborno::engine::ThemeId id) noexcept {
  switch (suborno::engine::MigrateTheme(id)) {
  case suborno::engine::ThemeId::Light:
    return L"হালকা (Light)";
  case suborno::engine::ThemeId::Default:
  default:
    return L"গাঢ় (Dark)";
  }
}

const wchar_t *BanglaStartAsLabel(suborno::engine::StartAsMode mode) noexcept {
  switch (mode) {
  case suborno::engine::StartAsMode::English:
    return L"English";
  case suborno::engine::StartAsMode::Bangla:
    return L"বাংলা";
  case suborno::engine::StartAsMode::LastState:
  default:
    return L"শেষ অবস্থা";
  }
}

const wchar_t *BanglaOrientationLabel(suborno::engine::CandidateOrientation ori) noexcept {
  return ori == suborno::engine::CandidateOrientation::Horizontal ? L"আড়াআড়ি" : L"লম্বালম্বি";
}

const wchar_t *BanglaSwitchingModeLabel(suborno::engine::SwitchingMode mode) noexcept {
  return mode == suborno::engine::SwitchingMode::Global ? L"সব জায়গায় একই" : L"প্রতি অ্যাপে আলাদা";
}

// Interface tab geometry (96-DPI logical px). B11 rebuilt the tab as one
// column: the three dropdowns sit on label-left/control-right rows at the
// top, and every toggle gets its own full-width row below (the old layout
// packed toggles into two uneven columns). The suggestion/autocorrect row
// once sat at 216..240, painting over the orientation/candidates labels at
// 226..248 in all three themes (screenshot audit P0); the static_asserts
// and reference_ui_contract.cmake keep the one-column grid overlap-free.
constexpr int kInterfaceRowHeight = 24;
constexpr int kInterfaceTogglePitch = 32;
constexpr int kInterfaceShowCandidateRowTop = 186;
constexpr int kInterfaceSuggestionRowTop = 250;
constexpr int kInterfaceReduceAnimationRowTop = 506;

constexpr int kSettingsLogicalWidth = 660;
// 616 logical px (owner request 2026-12-27: full UI height a little
// taller so everything is visible with real margin/padding, not only
// the General-tab lower block). Interface rows pitch 32, General
// warning/button/update blocks each get token gaps (8/16/16).
// 660 = 648 + 12: the extra 12 DIP is the Save/Cancel top margin.
// The buttons are bottom-anchored (btnY = height - 44), so growing
// the window alone never moved them away from the card; the footer
// token grew with it (48 -> 60), keeping the card bottom where it
// was and opening a real 16 DIP gap above Save/Cancel (owner
// screenshot 2026-12-27 22:08: gap was 4 DIP, buttons touching).
constexpr int kSettingsLogicalHeight = 660;

static_assert(kInterfaceSuggestionRowTop ==
                  kInterfaceShowCandidateRowTop + 2 * kInterfaceTogglePitch,
              "B11: the suggestion row sits two toggle pitches below the first row");
static_assert(kInterfaceReduceAnimationRowTop ==
                  kInterfaceShowCandidateRowTop + 10 * kInterfaceTogglePitch,
              "B11: the reduce-animation row is the 11th toggle row");
static_assert(kInterfaceShowCandidateRowTop + kInterfaceRowHeight <= kInterfaceSuggestionRowTop,
              "B11: adjacent toggle rows must not overlap");
static_assert(kInterfaceReduceAnimationRowTop + kInterfaceRowHeight <= kSettingsLogicalHeight - 60,
              "B11: the last toggle row must fit inside the settings card");

// Report copy/email actions belong to Bug Report (0) and Contact
// (1) only; Privacy/Help/About must not show them (audit P0).
constexpr bool HelpPageHasReportActions(int helpPage) noexcept {
  return helpPage == 0 || helpPage == 1;
}

enum ZoneId : int {
  Z_CLOSE = 1,
  Z_UI_LANG = 2,
  Z_TAB_GENERAL = 10,
  Z_TAB_INTERFACE = 11,
  Z_TAB_TOPBAR = 12,
  Z_TAB_INPUT = 13,
  Z_TAB_HELP = 14,
  Z_TAB_DONATE = 15,
  Z_BTN_SAVE = 20,
  Z_BTN_CANCEL = 21,

  // General tab
  Z_CHK_REMEMBER_LAYOUT = 100,
  Z_CHK_START_WITH_WIN = 101,
  Z_DD_START_AS = 102,
  Z_CHK_HIDE_INDICATOR = 103,
  Z_DD_DEFAULT_LAYOUT = 104,
  Z_BTN_WELCOME = 105,
  Z_BTN_RESET = 106,
  Z_BTN_EXPORT = 107,
  Z_BTN_IMPORT = 108,
  Z_BTN_TASKBAR_SETTINGS = 109,
  Z_UPDATE_DETAILS = 110,
  Z_UPDATE_LATER = 111,
  Z_UPDATE_NOW = 112,

  // Interface tab
  Z_DD_THEME = 200,
  Z_CHK_SHOW_CAND = 201,
  Z_CHK_NEXT_WORD = 202,
  Z_DD_ORIENTATION = 203,
  Z_CHK_FIXED_HEIGHT = 204,
  Z_CHK_OS_BANGLA_FONT = 205,
  Z_CHK_SLIDING_EFFECT = 206,
  Z_CHK_FOLLOW_MOUSE = 207,
  Z_CHK_REMEMBER_TOPBAR = 208,
  Z_CHK_SUGGESTION = 209,
  Z_CHK_AUTOCORRECT = 210,
  Z_DD_CANDIDATE_COUNT = 211,
  Z_CHK_LARGE_TEXT = 212,
  Z_CHK_REDUCE_ANIMATION = 213,

  // Topbar tab
  Z_CHK_IDLE_DIM = 300,
  Z_SLIDER_OPACITY = 301,
  Z_SLIDER_TIME = 302,
  Z_CHK_TOPBAR_VISIBLE = 303,
  Z_DD_OSK_SIZE = 304,

  // Input tab
  Z_DD_SHORTCUT = 400,
  Z_CHK_DISABLE_ENC_SC = 401,
  Z_CHK_NUMPAD_BN = 402,
  Z_CHK_LOCALE_BNBD = 403,
  Z_CHK_IGNORE_CAPS = 404,
  Z_CHK_NUM_SELECT = 405,
  Z_BTN_LEARNT_VIEW = 406,
  Z_BTN_LEARNT_CLEAR = 407,
  Z_BTN_HELP_BUG = 500,
  Z_BTN_HELP_CONTACT = 501,
  Z_BTN_HELP_HELP = 502,
  Z_BTN_HELP_PRIVACY = 503,
  Z_BTN_HELP_ABOUT = 504,
  Z_BTN_HELP_COPY = 505,
  Z_BTN_HELP_EMAIL = 506,
  Z_BTN_HELP_GUIDE = 507,
  Z_BTN_HELP_DONATE = 508,
  Z_BTN_HELP_DONATE_NAGAD = 509,
  Z_BTN_HELP_DONATE_ROCKET = 510,
  Z_TAB_DONATE_BKASH = 511,
  Z_TAB_DONATE_NAGAD = 512,
  Z_TAB_DONATE_ROCKET = 513,
};

} // namespace

// Measured label width in physical px for text-based padding:
// control width = measured text + 2 * paddingX (CSS box model),
// so Bangla labels always keep clear space on both sides.
int MeasureLabelWidth(HFONT font, const wchar_t *text) {
  text = draw::UiText(text); // measure what will actually be painted
  if (font == nullptr || text == nullptr) {
    return 0;
  }
  HDC dc = GetDC(nullptr);
  if (dc == nullptr) {
    return 0;
  }
  HFONT old = static_cast<HFONT>(SelectObject(dc, font));
  SIZE extent{};
  const BOOL ok = GetTextExtentPoint32W(dc, text, static_cast<int>(wcslen(text)), &extent);
  SelectObject(dc, old);
  ReleaseDC(nullptr, dc);
  return ok != FALSE ? static_cast<int>(extent.cx) : 0;
}

SettingsWindow::SettingsWindow(HINSTANCE hInst, IAppController *controller)
    : hInst_(hInst), controller_(controller) {}

SettingsWindow::~SettingsWindow() {
  Destroy();
}

void SettingsWindow::RebuildFonts() {
  if (fontUi_)
    DeleteObject(fontUi_);
  if (fontTitle_)
    DeleteObject(fontTitle_);
  if (fontSmall_)
    DeleteObject(fontSmall_);
  fontUi_ = draw::CreateUiFont(dpi_, draft_.largeText ? tokens::kBodyLargePt : tokens::kBodyPt,
                               FW_MEDIUM, L"Nirmala UI");
  fontTitle_ = draw::CreateUiFont(dpi_, tokens::kTitlePt, FW_SEMIBOLD, L"Nirmala UI");
  fontSmall_ =
      draw::CreateUiFont(dpi_, draft_.largeText ? tokens::kBodySmallLargePt : tokens::kBodySmallPt,
                         FW_MEDIUM, L"Nirmala UI");
}

void SettingsWindow::Show(HWND /*parent*/) {
  // Never reload over unsaved edits: re-invoking Settings (tray, Topbar,
  // shortcut) while a dirty draft exists must surface that draft, not
  // silently reset it to the persisted state.
  if (!draftDirty_) {
    draft_ = suborno::tsf::SettingsStore::Load();
    draftAutoStart_ = controller_ ? controller_->IsAutoStartEnabled() : false;
  }
  draw::SetUiLanguageEnglish(draft_.uiLanguageEnglish);
  if (hwnd_)
    RebuildFonts();
  const bool wasVisible = hwnd_ != nullptr && IsWindowVisible(hwnd_) != FALSE;

  if (!hwnd_) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = SettingsWindow::WndProc;
    wc.hInstance = hInst_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kSettingsClassName;
    RegisterClassExW(&wc);

    hwnd_ = CreateWindowExW(WS_EX_APPWINDOW, kSettingsClassName, L"Suborno Settings", WS_POPUP, 0,
                            0, width_, height_, nullptr, nullptr, hInst_, this);
    if (!hwnd_)
      return;

    RECT wa{.left = 0,
            .top = 0,
            .right = GetSystemMetrics(SM_CXSCREEN),
            .bottom = GetSystemMetrics(SM_CYSCREEN)};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    // Cap the effective DPI so the fixed 660x510 layout fits the work
    // area whole (e.g. 200% on a 1366x768 laptop) instead of centering
    // an oversized window with its edges off-screen.
    dpi_ = draw::FitDpiForLogicalSize(GetDpiForWindow(hwnd_), kSettingsLogicalWidth,
                                      kSettingsLogicalHeight, wa);
    width_ = draw::DpiScale(kSettingsLogicalWidth, dpi_);
    height_ = draw::DpiScale(kSettingsLogicalHeight, dpi_);
    RebuildFonts();

    RECT rc{.left = wa.left + ((wa.right - wa.left - width_) / 2),
            .top = wa.top + ((wa.bottom - wa.top - height_) / 2),
            .right = 0,
            .bottom = 0};
    rc.right = rc.left + width_;
    rc.bottom = rc.top + height_;
    draw::FitRectToWorkArea(rc, wa);
    width_ = rc.right - rc.left;
    height_ = rc.bottom - rc.top;
    SetWindowPos(hwnd_, nullptr, rc.left, rc.top, width_, height_, SWP_NOZORDER);
    draw::ApplyRoundedWindowRegion(hwnd_, draw::DpiScale(10, dpi_));
  }

  // An existing window may sit off-screen (dragged away, monitor
  // unplugged, resolution shrunk); Show() is the recovery path, so pull
  // it back into a work area — but leave a still-visible position,
  // including a multi-monitor straddle, exactly where the user put it.
  EnsureVisibleOnWorkArea();

  // A reopen (or re-invoke while visible) must never paint the previous
  // session's pressed/hover/drag look: the mouse is wherever the user
  // invoked Settings from, not necessarily over the last zone.
  pressedZoneId_ = 0;
  hoverZoneId_ = 0;
  draggingWindow_ = false;
  draggingSliderId_ = 0;
  BuildHitZones();
  if (!wasVisible) {
    focusZoneId_ = Z_TAB_GENERAL + static_cast<int>(activeTab_);
    focusRingVisible_ = false; // শুধু keyboard-এ ring
  }
  ShowWindow(hwnd_, SW_SHOWNORMAL);
  if (SetForegroundWindow(hwnd_) == FALSE) {
    // Foreground lock refused (e.g. invoked without a fresh input
    // event): still raise the window and flash its taskbar button so
    // the user can find it instead of it opening silently behind.
    BringWindowToTop(hwnd_);
    FLASHWINFO flash{.cbSize = sizeof(FLASHWINFO),
                     .hwnd = hwnd_,
                     .dwFlags = FLASHW_TRAY | FLASHW_TIMERNOFG,
                     .uCount = 0,
                     .dwTimeout = 0};
    FlashWindowEx(&flash);
  }
  SetFocus(hwnd_);
  InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::EnsureVisibleOnWorkArea() {
  if (!hwnd_) {
    return;
  }
  RECT rc{};
  if (GetWindowRect(hwnd_, &rc) == FALSE) {
    return;
  }
  if (rc.right <= rc.left || rc.bottom <= rc.top) {
    return;
  }
  // Fully (or near-fully, e.g. a taskbar-gap straddle) visible: the
  // user's position is valid, do not touch it. Shared union test, so
  // mirrored/overlapping work areas never double-count coverage.
  if (draw::RectMostlyVisibleOnWorkAreas(rc)) {
    return;
  }
  // Lost or clipped (Save/Cancel may be unreachable): refit size/DPI to
  // the nearest monitor's work area and clamp inside it, reusing the
  // DPI-change path so the layout scales instead of clipping.
  OnDpiChanged(GetDpiForWindow(hwnd_), nullptr);
}

void SettingsWindow::CancelDragState(bool clearHover) {
  const bool wasActive = draggingWindow_ || draggingSliderId_ != 0 || pressedZoneId_ != 0 ||
                         (clearHover && hoverZoneId_ != 0);
  draggingWindow_ = false;
  draggingSliderId_ = 0;
  pressedZoneId_ = 0;
  if (clearHover) {
    hoverZoneId_ = 0;
  }
  if (wasActive && hwnd_) {
    InvalidateRect(hwnd_, nullptr, FALSE);
  }
}

void SettingsWindow::HideWindow() {
  CancelDragState();
  if (hwnd_ && GetCapture() == hwnd_) {
    // Release before hiding: a capture held by a hidden window is
    // dropped by the system anyway, and the matching button-up must
    // not be swallowed by (or leak through) a window that is gone.
    // ReleaseCapture re-enters WM_CAPTURECHANGED with no new capture
    // window, which keeps hover cleared above (clearHover=false path
    // only preserves hover, it never restores it).
    ReleaseCapture();
  }
  if (hwnd_) {
    ShowWindow(hwnd_, SW_HIDE);
  }
}

void SettingsWindow::HideDiscardingDraft() {
  draftDirty_ = false;
  if (controller_) {
    const auto saved = suborno::tsf::SettingsStore::Load();
    controller_->PreviewTopbar(saved.topbarVisible, 100);
    // Undo a live indicator preview the user did not save.
    suborno::tsf::SettingsStore::ApplyLanguageIndicatorSetting(saved.hideLanguageIndicator, true);
  }
  draw::SetUiLanguageEnglish(suborno::tsf::SettingsStore::Load().uiLanguageEnglish);
  HideWindow();
}

void SettingsWindow::Destroy() {
  tooltip_.Destroy();
  if (hwnd_) {
    DestroyWindow(hwnd_);
    hwnd_ = nullptr;
  }
  if (fontUi_) {
    DeleteObject(fontUi_);
    fontUi_ = nullptr;
  }
  if (fontTitle_) {
    DeleteObject(fontTitle_);
    fontTitle_ = nullptr;
  }
  if (fontSmall_) {
    DeleteObject(fontSmall_);
    fontSmall_ = nullptr;
  }
}

void SettingsWindow::RefreshTheme(suborno::engine::ThemeId theme) {
  draft_.theme = theme;
  if (hwnd_ && IsWindowVisible(hwnd_)) {
    InvalidateRect(hwnd_, nullptr, FALSE);
  }
}

void SettingsWindow::OnDpiChanged(UINT newDpi, const RECT *suggested) {
  // No early return on unchanged DPI: the suggested rect still has to
  // be applied, and dpi_ may hold a work-area-capped value below the
  // system DPI that a larger monitor now allows in full.
  RECT current{};
  GetWindowRect(hwnd_, &current);
  const RECT wa = draw::MonitorWorkAreaForRect((suggested != nullptr) ? *suggested : current);
  dpi_ = draw::FitDpiForLogicalSize((newDpi != 0) ? newDpi : dpi_, kSettingsLogicalWidth,
                                    kSettingsLogicalHeight, wa);
  width_ = draw::DpiScale(kSettingsLogicalWidth, dpi_);
  height_ = draw::DpiScale(kSettingsLogicalHeight, dpi_);
  RebuildFonts();
  const RECT rc = draw::DpiChangedWindowRect(hwnd_, suggested, width_, height_);
  width_ = rc.right - rc.left;
  height_ = rc.bottom - rc.top;
  SetWindowPos(hwnd_, nullptr, rc.left, rc.top, width_, height_, SWP_NOZORDER);
  draw::ApplyRoundedWindowRegion(hwnd_, draw::DpiScale(10, dpi_));
  BuildHitZones();
  InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::BuildHitZones() {
  zones_.clear();
  auto s = [this](int px) { return draw::DpiScale(px, dpi_); };

  zones_.push_back(
      {.rc = {.left = width_ - s(40), .top = s(4), .right = width_ - s(6), .bottom = s(38)},
       .id = Z_CLOSE});
  // UI language toggle (i18n): English default, Bangla one click.
  zones_.push_back(
      {.rc = {.left = width_ - s(124), .top = s(8), .right = width_ - s(48), .bottom = s(36)},
       .id = Z_UI_LANG});

  // Left sidebar tabs: pill width is measured from the longest tab
  // label plus kPadTabX padding on both sides (CSS-style), with a
  // 112 DIP floor so the sidebar keeps its shape.
  // Sidebar pills are centred in the sidebar column (owner
  // screenshot 2026-12-27: left side had too much empty space),
  // text centred with equal text-measured padding both sides.
  int sideX = s(18);
  const wchar_t *tabLabels[6] = {L"সাধারণ", L"চেহারা", L"টপ বার", L"লেখা", L"সাহায্য", L"দান করুন"};
  int sideW = s(112);
  for (const wchar_t *label : tabLabels) {
    sideW = std::max(sideW, MeasureLabelWidth(fontUi_, label) + s(tokens::kPadTabX) * 2);
  }
  sideW = std::min(sideW, s(120)); // keep a gap before the card
  sideX = std::max(s(8), (s(tokens::kSettingsSidebarWidth) - sideW) / 2);
  const int tabH = s(36);
  const int tabGap = s(8);
  int ty = s(52);
  for (int i = 0; i < 6; ++i) {
    zones_.push_back({.rc = {.left = sideX, .top = ty, .right = sideX + sideW, .bottom = ty + tabH},
                      .id = Z_TAB_GENERAL + i});
    ty += tabH + tabGap;
  }

  // Footer Save / Cancel: measured label + kPadButtonX padding,
  // 86 DIP floor, right-aligned with a 10 DIP gap.
  const int btnH = s(32);
  const int btnY = height_ - s(44);
  const int cancelW =
      std::max(s(86), MeasureLabelWidth(fontUi_, L"বাতিল") + s(tokens::kPadButtonX) * 2);
  const int saveW =
      std::max(s(86), MeasureLabelWidth(fontUi_, L"সংরক্ষণ") + s(tokens::kPadButtonX) * 2);
  zones_.push_back({.rc = {.left = width_ - s(24) - cancelW - s(10) - saveW,
                           .top = btnY,
                           .right = width_ - s(24) - cancelW - s(10),
                           .bottom = btnY + btnH},
                    .id = Z_BTN_SAVE});
  zones_.push_back({.rc = {.left = width_ - s(24) - cancelW,
                           .top = btnY,
                           .right = width_ - s(24),
                           .bottom = btnY + btnH},
                    .id = Z_BTN_CANCEL});

  // Card content coordinates
  const int col1 = s(166);
  const int col2 = s(380);
  const int rowH = s(24);
  const int ddW = s(278);
  const int ddH = s(32);
  const int contentRight = width_ - s(24 + tokens::kPadCardX);

  // CSS-style button row: every button is its measured label plus
  // kPadButtonX padding on both sides, 8 DIP gap between buttons.
  // If the row cannot fit the card content width, padding shrinks
  // (floor 8 DIP) before any label may ellipsize.
  auto layoutButtonRow = [&](const std::vector<std::pair<int, const wchar_t *>> &items, int top,
                             int height, int left = -1, int right = -1) {
    if (left < 0) {
      left = col1;
    }
    if (right < 0) {
      right = contentRight;
    }
    const int gap = s(8);
    std::vector<int> textWidths;
    int totalText = 0;
    for (const auto &item : items) {
      const int w = MeasureLabelWidth(fontUi_, item.second);
      textWidths.push_back(w);
      totalText += w;
    }
    const int count = static_cast<int>(items.size());
    int padX = s(tokens::kPadButtonX);
    const int avail = right - left;
    if (totalText + padX * 2 * count + gap * (count - 1) > avail && count > 0) {
      padX = std::max(s(8), (avail - totalText - gap * (count - 1)) / (2 * count));
    }
    // Centered/balanced: leftover space splits evenly both sides
    // instead of piling up on the right (owner screenshot).
    const int rowW = totalText + padX * 2 * count + gap * (count - 1);
    int x = left + std::max(0, (avail - rowW) / 2);
    for (size_t i = 0; i < items.size(); ++i) {
      const int w = textWidths[i] + padX * 2;
      zones_.push_back({.rc = {.left = x, .top = top, .right = x + w, .bottom = top + height},
                        .id = items[i].first});
      x += w + gap;
    }
  };

  if (activeTab_ == Tab::General) {
    zones_.push_back(
        {.rc = {.left = col1, .top = s(102), .right = col2 - s(16), .bottom = s(102) + rowH},
         .id = Z_CHK_REMEMBER_LAYOUT});
    zones_.push_back({.rc = {.left = col2,
                             .top = s(102),
                             .right = width_ - s(24 + tokens::kPadCardX),
                             .bottom = s(102) + rowH},
                      .id = Z_CHK_START_WITH_WIN});
    zones_.push_back(
        {.rc = {.left = col1, .top = s(174), .right = col1 + ddW, .bottom = s(174) + ddH},
         .id = Z_DD_START_AS});
    zones_.push_back(
        {.rc = {.left = col1, .top = s(300), .right = col1 + s(292), .bottom = s(300) + rowH},
         .id = Z_CHK_HIDE_INDICATOR});
    zones_.push_back({.rc = {.left = col1 + s(300),
                             .top = s(296),
                             .right = width_ - s(24 + tokens::kPadCardX),
                             .bottom = s(328)},
                      .id = Z_BTN_TASKBAR_SETTINGS});
    zones_.push_back(
        {.rc = {.left = s(462), .top = s(174), .right = s(624), .bottom = s(174) + ddH},
         .id = Z_DD_DEFAULT_LAYOUT});
    // Welcome / reset / export / import in one row so the update card
    // below keeps its own space: no feature from either side is lost.
    layoutButtonRow({{Z_BTN_WELCOME, L"স্বাগতম দেখুন"},
                     {Z_BTN_RESET, L"সব রিসেট"},
                     {Z_BTN_EXPORT, L"ফাইলে রাখুন"},
                     {Z_BTN_IMPORT, L"ফাইল থেকে নিন"}},
                    s(384), s(32));
    // Update card buttons (summary first, details on request).
    layoutButtonRow({{Z_UPDATE_DETAILS, L"বিস্তারিত দেখুন"},
                     {Z_UPDATE_LATER, L"পরে মনে করাও"},
                     {Z_UPDATE_NOW, L"এখন হালনাগাদ"}},
                    s(486), s(32), col1 + s(12), contentRight - s(12));
  } else if (activeTab_ == Tab::Interface) {
    // B11 one-column grid: the three dropdowns are label-left/control-
    // right rows at the top, then one full-width toggle row per setting
    // (the old layout packed them into two uneven columns).
    const int ddRight = width_ - s(24 + tokens::kPadCardX);
    zones_.push_back(
        {.rc = {.left = ddRight - ddW, .top = s(68), .right = ddRight, .bottom = s(68) + ddH},
         .id = Z_DD_THEME});
    zones_.push_back(
        {.rc = {.left = ddRight - ddW, .top = s(104), .right = ddRight, .bottom = s(104) + ddH},
         .id = Z_DD_ORIENTATION});
    zones_.push_back(
        {.rc = {.left = ddRight - ddW, .top = s(140), .right = ddRight, .bottom = s(140) + ddH},
         .id = Z_DD_CANDIDATE_COUNT});
    const int toggleIds[11] = {Z_CHK_SHOW_CAND,      Z_CHK_NEXT_WORD,       Z_CHK_SUGGESTION,
                               Z_CHK_AUTOCORRECT,    Z_CHK_FIXED_HEIGHT,    Z_CHK_OS_BANGLA_FONT,
                               Z_CHK_SLIDING_EFFECT, Z_CHK_FOLLOW_MOUSE,    Z_CHK_REMEMBER_TOPBAR,
                               Z_CHK_LARGE_TEXT,     Z_CHK_REDUCE_ANIMATION};
    for (int i = 0; i < 11; ++i) {
      const int top = kInterfaceShowCandidateRowTop + i * kInterfaceTogglePitch;
      zones_.push_back({.rc = {.left = col1,
                               .top = s(top),
                               .right = width_ - s(24 + tokens::kPadCardX),
                               .bottom = s(top) + rowH},
                        .id = toggleIds[i]});
    }
  } else if (activeTab_ == Tab::Topbar) {
    zones_.push_back(
        {.rc = {.left = col1, .top = s(104), .right = col2 + s(60), .bottom = s(104) + rowH},
         .id = Z_CHK_IDLE_DIM});
    zones_.push_back({.rc = {.left = s(306), .top = s(152), .right = s(418), .bottom = s(174)},
                      .id = Z_SLIDER_OPACITY});
    zones_.push_back({.rc = {.left = s(306), .top = s(194), .right = s(418), .bottom = s(216)},
                      .id = Z_SLIDER_TIME});
    zones_.push_back({.rc = {.left = col1,
                             .top = s(238),
                             .right = width_ - s(24 + tokens::kPadCardX),
                             .bottom = s(238) + rowH},
                      .id = Z_CHK_TOPBAR_VISIBLE});
    zones_.push_back(
        {.rc = {.left = col1, .top = s(306), .right = col1 + ddW, .bottom = s(306) + ddH},
         .id = Z_DD_OSK_SIZE});
  } else if (activeTab_ == Tab::Input) {
    zones_.push_back(
        {.rc = {.left = col1, .top = s(96), .right = col1 + ddW, .bottom = s(96) + ddH},
         .id = Z_DD_SHORTCUT});
    zones_.push_back(
        {.rc = {.left = col1, .top = s(148), .right = col2 - s(10), .bottom = s(148) + rowH},
         .id = Z_CHK_DISABLE_ENC_SC});
    zones_.push_back({.rc = {.left = col2 - s(6),
                             .top = s(148),
                             .right = width_ - s(30),
                             .bottom = s(148) + rowH},
                      .id = Z_CHK_NUMPAD_BN});
    zones_.push_back({.rc = {.left = col1,
                             .top = s(190),
                             .right = width_ - s(24 + tokens::kPadCardX),
                             .bottom = s(190) + rowH},
                      .id = Z_CHK_LOCALE_BNBD});
    zones_.push_back({.rc = {.left = col1,
                             .top = s(232),
                             .right = width_ - s(24 + tokens::kPadCardX),
                             .bottom = s(232) + rowH},
                      .id = Z_CHK_IGNORE_CAPS});
    zones_.push_back({.rc = {.left = col1,
                             .top = s(306),
                             .right = width_ - s(24 + tokens::kPadCardX),
                             .bottom = s(306) + rowH},
                      .id = Z_CHK_NUM_SELECT});
    layoutButtonRow({{Z_BTN_LEARNT_VIEW, L"শেখা শব্দ দেখুন"}, {Z_BTN_LEARNT_CLEAR, L"শেখা শব্দ মুছুন"}},
                    s(348), s(32));
  } else if (activeTab_ == Tab::Help) {
    layoutButtonRow({{Z_BTN_HELP_BUG, L"সমস্যা জানান"},
                     {Z_BTN_HELP_CONTACT, L"যোগাযোগ"},
                     {Z_BTN_HELP_HELP, L"সাহায্য"},
                     {Z_BTN_HELP_PRIVACY, L"গোপনীয়তা"},
                     {Z_BTN_HELP_ABOUT, L"সম্পর্কে"}},
                    s(72), s(32));
    if (HelpPageHasReportActions(helpPage_)) {
      layoutButtonRow({{Z_BTN_HELP_COPY, L"রিপোর্ট কপি করুন"}, {Z_BTN_HELP_EMAIL, L"ইমেইল অ্যাপ খুলুন"}},
                      s(500), s(32));
    }
    if (helpPage_ == 2) {
      // Guide section: the full visual guide is a PDF beside the exe;
      // it opens in the default browser (Windows' PDF handler).
      layoutButtonRow({{Z_BTN_HELP_GUIDE, L"গাইড PDF খুলুন"}}, s(500), s(32));
    }
  } else if (activeTab_ == Tab::Donate) {
    const int cardW = s(144);
    const int cardGap = s(8);
    const int tabIds[3] = {Z_TAB_DONATE_BKASH, Z_TAB_DONATE_NAGAD, Z_TAB_DONATE_ROCKET};
    for (int i = 0; i < 3; ++i) {
      const int tabX = col1 + i * (cardW + cardGap);
      zones_.push_back(
          {.rc = {.left = tabX, .top = s(206), .right = tabX + cardW, .bottom = s(242)},
           .id = tabIds[i]});
    }
    const int copyIds[3] = {Z_BTN_HELP_DONATE, Z_BTN_HELP_DONATE_NAGAD, Z_BTN_HELP_DONATE_ROCKET};
    zones_.push_back(
        {.rc = {.left = col1 + s(16), .top = s(392), .right = col1 + s(216), .bottom = s(428)},
         .id = copyIds[donateService_]});
  }
  RefreshTooltips();
}

bool SettingsWindow::IsZoneDisabled(int zoneId) const {
  if ((zoneId == Z_SLIDER_OPACITY || zoneId == Z_SLIDER_TIME) && !draft_.enableIdleDimming) {
    return true;
  }
  // B09: শেষ লেআউট মনে রাখলে শুরুর বাছাই অপ্রযোজ্য।
  if (draft_.rememberLastLayout && (zoneId == Z_DD_START_AS || zoneId == Z_DD_DEFAULT_LAYOUT)) {
    return true;
  }
  // Update buttons always clickable (owner 2026-12-27): latest
  // shows a message, an available update shows the update window,
  // Remind me later snoozes. The details panel ends above the
  // button row, so nothing is covered any more.
  return false;
}

void SettingsWindow::RefreshTooltips() {
  if (!hwnd_) {
    return;
  }
  std::vector<RECT> rects;
  std::vector<const wchar_t *> texts;
  rects.reserve(zones_.size());
  texts.reserve(zones_.size());
  for (const auto &zone : zones_) {
    const wchar_t *text = nullptr;
    switch (zone.id) {
    case Z_CLOSE:
      text = L"বন্ধ করুন — সংরক্ষণ ছাড়া সেটিংস বন্ধ হবে";
      break;
    case Z_UI_LANG:
      text = L"UI language: English / বাংলা";
      break;
    case Z_TAB_GENERAL:
      text = L"সাধারণ — রোজকার আচরণ";
      break;
    case Z_TAB_INTERFACE:
      text = L"চেহারা — থিম ও পরামর্শ শব্দ";
      break;
    case Z_TAB_TOPBAR:
      text = L"টপ বার — ভাসমান বারের সেটিংস";
      break;
    case Z_TAB_INPUT:
      text = L"লেখা — শর্টকাট ও লেআউট";
      break;
    case Z_TAB_HELP:
      text = L"সাহায্য — সমস্যা, যোগাযোগ, গোপনীয়তা, সম্পর্কে";
      break;
    case Z_TAB_DONATE:
      text = L"দান করুন — bKash, Nagad, Rocket";
      break;
    case Z_BTN_SAVE:
      text = L"সংরক্ষণ — বদলগুলো রেখে দিন";
      break;
    case Z_BTN_CANCEL:
      text = L"বাতিল — বদলগুলো ফেলে দিন";
      break;
    case Z_UPDATE_DETAILS:
      text = L"নতুন সংস্করণের বিস্তারিত সহজ বাংলায় দেখুন";
      break;
    case Z_UPDATE_LATER:
      text = L"পরে মনে করিয়ে দেব, এখনকারটাই চলবে";
      break;
    case Z_UPDATE_NOW:
      text = L"আপনি চাইলেই update শুরু হবে";
      break;
    case Z_CHK_REMEMBER_LAYOUT:
      text = L"শেষ ব্যবহৃত layout মনে রাখুন";
      break;
    case Z_CHK_START_WITH_WIN:
      text = L"Windows চালু হলে Suborno চালু করুন";
      break;
    case Z_DD_START_AS:
      text = L"শুরুতে বাংলা না English থাকবে";
      break;
    case Z_CHK_SUGGESTION:
      text = L"লেখার সময় পরামর্শ শব্দ দেখান";
      break;
    case Z_CHK_AUTOCORRECT:
      text = L"ভুল বানান নিজে নিজে ঠিক করুন";
      break;
    case Z_CHK_LARGE_TEXT:
      text = L"বড় লেখা — চোখের জন্য সহজ";
      break;
    case Z_CHK_REDUCE_ANIMATION:
      text = L"নড়াচড়া কমান — শান্ত পর্দা";
      break;
    case Z_CHK_TOPBAR_VISIBLE:
      text = L"টপ বার পর্দায় দেখান";
      break;
    case Z_DD_DEFAULT_LAYOUT:
      text = L"শুরুতে কোন লেআউট থাকবে";
      break;
    case Z_DD_CANDIDATE_COUNT:
      text = L"একসঙ্গে কয়টা পরামর্শ দেখাবে";
      break;
    case Z_DD_OSK_SIZE:
      text = L"পর্দার কীবোর্ড কত বড় হবে";
      break;
    case Z_CHK_HIDE_INDICATOR:
      text = L"চালু করলে taskbar-এর ENG/বাং লুকানোর চেষ্টা হবে; সব ভাষায় প্রভাব পড়বে";
      break;
    case Z_BTN_TASKBAR_SETTINGS:
      text = L"Windows Taskbar settings খুলুন — Input Indicator বন্ধ করার নিরাপদ পথ";
      break;
    case Z_DD_THEME:
      text = L"রঙের থিম বেছে নিন";
      break;
    case Z_CHK_SHOW_CAND:
      text = L"পরামর্শ শব্দের জানালা দেখান";
      break;
    case Z_CHK_NEXT_WORD:
      text = L"পরের শব্দের পরামর্শ";
      break;
    case Z_DD_ORIENTATION:
      text = L"পরামর্শ তালিকা কোন দিকে যাবে";
      break;
    case Z_CHK_FIXED_HEIGHT:
      text = L"পরামর্শ জানালার উচ্চতা স্থির রাখুন";
      break;
    case Z_CHK_OS_BANGLA_FONT:
      text = L"Windows-এর নিজের বাংলা ফন্ট ব্যবহার করুন";
      break;
    case Z_CHK_SLIDING_EFFECT:
      text = L"মসৃণ নড়াচড়া চালু করুন";
      break;
    case Z_CHK_FOLLOW_MOUSE:
      text = L"লেখার জায়গা না পেলে মাউসের কাছে যান";
      break;
    case Z_CHK_REMEMBER_TOPBAR:
      text = L"টপ বার যেখানে রাখবেন সেখানেই থাকবে";
      break;
    case Z_CHK_IDLE_DIM:
      text = L"কাজ না করলে টপ বার ম্লান হয়ে যাবে";
      break;
    case Z_SLIDER_OPACITY:
      text = draft_.enableIdleDimming ? L"ম্লান অবস্থায় কতটা দেখা যাবে"
                                      : L"ম্লান হওয়া চালু করলে এটি বদলানো যাবে";
      break;
    case Z_SLIDER_TIME:
      text = draft_.enableIdleDimming ? L"কত সেকেন্ড পর ম্লান হবে"
                                      : L"ম্লান হওয়া চালু করলে এটি বদলানো যাবে";
      break;
    case Z_DD_SHORTCUT:
      text = L"লেআউট বদলানোর শর্টকাট";
      break;
    case Z_CHK_DISABLE_ENC_SC:
      text = L"এনকোডিং শর্টকাট বন্ধ করুন";
      break;
    case Z_CHK_NUMPAD_BN:
      text = L"নামপ্যাডে বাংলা সংখ্যা বসান";
      break;
    case Z_CHK_LOCALE_BNBD:
      text = L"বাংলা লেআউটে ভাষা bn_BD করুন";
      break;
    case Z_CHK_IGNORE_CAPS:
      text = L"বাংলা লেআউটে Caps Lock উপেক্ষা করুন";
      break;
    case Z_CHK_NUM_SELECT:
      text = L"সংখ্যার key দিয়ে candidate বেছে নিন";
      break;
    default:
      break;
    }
    if (text) {
      rects.push_back(zone.rc);
      texts.push_back(text);
    }
  }
  tooltip_.SetTools(hwnd_, hInst_, rects.data(), texts.data(), rects.size());
}

void SettingsWindow::UpdateSliderFromPoint(int zoneId, POINT pt) {
  for (const auto &z : zones_) {
    if (z.id != zoneId)
      continue;
    // Opacity range is 70..100 everywhere (draw + clamp): the old
    // min of 10 made the left two-thirds of the track dead, so the
    // thumb stuck then jumped -- the "আটকে আটকে যায়" slider.
    const int minVal = (zoneId == Z_SLIDER_OPACITY) ? 70 : 1;
    const int maxVal = (zoneId == Z_SLIDER_OPACITY) ? 100 : 60;
    const int w = std::max(1L, z.rc.right - z.rc.left);
    const int clampedX = std::clamp(static_cast<int>(pt.x - z.rc.left), 0, w);
    const int newVal = minVal + MulDiv(clampedX, maxVal - minVal, w);
    if (zoneId == Z_SLIDER_OPACITY) {
      draft_.idleOpacityPercent = std::clamp(newVal, 70, 100);
    } else {
      draft_.idleTimeSeconds = std::clamp(newVal, 1, 60);
    }
    draftDirty_ = true;
    if (controller_) {
      controller_->PreviewTopbar(draft_.topbarVisible, draft_.idleOpacityPercent);
    }
    // Repaint only the slider row (track + value label), never the
    // whole window per mouse-move: full repaint of every D2D shape
    // made dragging stutter on a 4 GB PC.
    RECT dirty = z.rc;
    dirty.right += draw::DpiScale(64, dpi_);
    InflateRect(&dirty, draw::DpiScale(4, dpi_), draw::DpiScale(4, dpi_));
    InvalidateRect(hwnd_, &dirty, FALSE);
    UpdateWindow(hwnd_);
    break;
  }
}

void SettingsWindow::OpenDropdown(int dropdownId, const RECT &boxRc) {
  RECT screenRc = boxRc;
  MapWindowPoints(hwnd_, nullptr, reinterpret_cast<POINT *>(&screenRc), 2);
  POINT anchor{.x = screenRc.left, .y = screenRc.bottom + draw::DpiScale(2, dpi_)};
  const int boxW = screenRc.right - screenRc.left;
  const auto &pal = suborno::tsf::GetThemePalette(draft_.theme);

  std::vector<ThemedMenuItem> items;
  if (dropdownId == Z_DD_START_AS) {
    for (int i = 0; i <= 2; ++i) {
      const auto m = static_cast<suborno::engine::StartAsMode>(i);
      items.push_back(ThemedMenuItem::Action(static_cast<UINT>(100 + i), BanglaStartAsLabel(m),
                                             draft_.startAs == m, false));
    }
  } else if (dropdownId == Z_DD_THEME) {
    // Only the three user-facing themes (Light/Dark/Green). The
    // command id carries the ThemeId value itself (200 + id), not
    // the list position, so Light=206, Dark=200, Green=210 stay
    // correct however kUserFacingThemes is ordered.
    for (const auto tid : suborno::engine::kUserFacingThemes) {
      items.push_back(ThemedMenuItem::Action(
          static_cast<UINT>(200 + static_cast<int>(tid)), BanglaThemeLabel(tid),
          suborno::engine::MigrateTheme(draft_.theme) == tid, false));
    }
  } else if (dropdownId == Z_DD_ORIENTATION) {
    for (int i = 0; i <= 1; ++i) {
      const auto o = static_cast<suborno::engine::CandidateOrientation>(i);
      items.push_back(ThemedMenuItem::Action(static_cast<UINT>(220 + i), BanglaOrientationLabel(o),
                                             draft_.orientation == o, false));
    }
  } else if (dropdownId == Z_DD_DEFAULT_LAYOUT) {
    for (const auto layout : suborno::engine::kUserFacingLayouts) {
      items.push_back(
          ThemedMenuItem::Action(static_cast<UINT>(400 + static_cast<int>(layout)),
                                 draw::Utf8ToWide(suborno::engine::LayoutDisplayName(layout)),
                                 draft_.defaultLayout == layout, false));
    }
  } else if (dropdownId == Z_DD_CANDIDATE_COUNT) {
    for (const int count : {3}) {
      items.push_back(ThemedMenuItem::Action(static_cast<UINT>(420 + count),
                                             std::to_wstring(count) + L"টি পরামর্শ",
                                             draft_.candidateCount == count, false));
    }
  } else if (dropdownId == Z_DD_OSK_SIZE) {
    for (const int size : {75, 90, 100, 115, 130, 150}) {
      items.push_back(ThemedMenuItem::Action(static_cast<UINT>(440 + size),
                                             std::to_wstring(size) + L"%",
                                             draft_.oskSizePercent == size, false));
    }
  } else if (dropdownId == Z_DD_SHORTCUT) {
    for (int i = 0; i <= static_cast<int>(suborno::engine::LayoutShortcut::CtrlAltB); ++i) {
      const auto sc = static_cast<suborno::engine::LayoutShortcut>(i);
      items.push_back(ThemedMenuItem::Action(
          static_cast<UINT>(300 + i), draw::Utf8ToWide(suborno::engine::ShortcutDisplayName(sc)),
          draft_.layoutShortcut == sc, false));
    }
  }

  openDropdownId_ = dropdownId;
  // The menu runs a modal loop with its own capture and can swallow
  // the matching WM_LBUTTONUP, and the mouse may end up anywhere when
  // it closes. Release this window's press capture and clear
  // pressed/hover before the modal loop starts; the open-dropdown
  // look is painted from openDropdownId_, not from pressed/hover.
  CancelDragState();
  if (GetCapture() == hwnd_) {
    ReleaseCapture();
  }
  InvalidateRect(hwnd_, nullptr, FALSE);
  const UINT picked = ThemedMenu::Track(hInst_, hwnd_, anchor, items, pal, false, boxW);
  openDropdownId_ = 0;
  SetFocus(hwnd_);

  if (picked >= 100 && picked <= 102) {
    draft_.startAs = static_cast<suborno::engine::StartAsMode>(picked - 100);
  } else if (picked >= 200 && picked <= 210 &&
             suborno::engine::IsUserFacingTheme(
                 static_cast<suborno::engine::ThemeId>(picked - 200))) {
    draft_.theme = static_cast<suborno::engine::ThemeId>(picked - 200);
  } else if (picked >= 220 && picked <= 221) {
    draft_.orientation = static_cast<suborno::engine::CandidateOrientation>(picked - 220);
  } else if (picked >= 300 && picked <= 309) {
    draft_.layoutShortcut = static_cast<suborno::engine::LayoutShortcut>(picked - 300);
  } else if (picked >= 402 && picked <= 406 &&
             suborno::engine::IsUserFacingLayout(
                 static_cast<suborno::engine::LayoutId>(picked - 400))) {
    draft_.defaultLayout = static_cast<suborno::engine::LayoutId>(picked - 400);
  } else if (picked == 423) {
    draft_.candidateCount = static_cast<int>(picked - 420);
  } else if (picked >= 515 && picked <= 590) {
    draft_.oskSizePercent = static_cast<int>(picked - 440);
  }
  InvalidateRect(hwnd_, nullptr, FALSE);
}

std::wstring SettingsWindow::HelpPanelText() const {
  if (draw::UiLanguageEnglish()) {
    switch (helpPage_) {
    case 1:
      return L"Contact\n\nEmail us with problems or feedback:\n" + std::wstring(kContactEmail) +
             L"\n\nFacebook:\n" + std::wstring(kContactFacebook) +
             L"\n\nThe email button below opens your mail app with this address filled in. "
             L"Describe the problem simply: which app, what you typed, what happened.\n\n"
             L"Example: in Notepad, amar stays Roman instead of becoming আমার.\n\n"
             L"Nothing is sent by itself. It only goes when you press Send.";
    case 2:
      return L"Help — how to use\n\n"
             L"1. Pick Avro from the Top Bar. Once picked, Bangla works in every app.\n"
             L"2. amar becomes আমার, ami becomes আমি. Space commits the word.\n"
             L"3. Pick a suggestion with number keys 1-9 or a click.\n"
             L"4. For English, pick English on the Top Bar or press Win+Space.\n"
             L"5. Layouts: Avro, Khipro, National, Probhat.\n\n"
             L"Keymap: in Avro, type Bangla sounds with Roman letters. "
             L"Reopen Welcome (General tab) to see fixed-layout keys.\n\n"
             L"If Bangla does not appear: check Avro is on the Top Bar, then pick Avro again.";
    case 3:
      return L"Privacy\n\n"
             L"What you type is never sent outside this computer. "
             L"Learnt words stay on this computer; see and delete them in the Typing tab.\n\n"
             L"A Bug Report only contains version, layout and theme; "
             L"never your text. Nothing is emailed unless you press Send yourself.";
    case 4:
      return L"About\n\nSuborno\nMy language, my right; my writing, my strength\n\n"
             L"Version " +
             std::wstring{suborno::version::kStringW} +
             L"\nLayouts: Avro, Khipro, National, Probhat\n"
             L"Pick a layout once and Bangla works in every app; pick English on the Top Bar "
             L"for English.\n\nCopyright © 2026 Jubayer Hossain.";
    default:
      return L"Bug Report\n\n"
             L"1. Copy the report with the Copy button below. It only has version, layout, theme; "
             L"never your text.\n"
             L"2. Open your mail app with the Email button and paste the report.\n"
             L"3. Add: which app, what you typed, what you expected, what happened.\n\n"
             L"Example: in Chrome, amar sOnar should become আমার সোনার but stays Roman.";
    }
  }
  switch (helpPage_) {
  case 1:
    return L"যোগাযোগ (Contact)\n\n"
           L"সমস্যা বা মতামত জানাতে এই ঠিকানায় ইমেইল করুন:\n" +
           std::wstring(kContactEmail) + L"\n\nFacebook:\n" + std::wstring(kContactFacebook) +
           L"\n\nনিচের ইমেইল বোতামে চাপ দিলে আপনার ইমেইল অ্যাপে এই ঠিকানাই বসে যাবে। "
           L"সেখানে সমস্যাটা সহজ বাংলায় লিখুন: কোন অ্যাপে, কী "
           L"লিখতে গিয়ে, কী হলো।\n\n"
           L"উদাহরণ: Notepad-এ amar লিখলে আমার আসে না, Roman থাকে।\n\n"
           L"আপনার লেখা নিজে থেকে পাঠানো হয় না। আপনি Send চাপলেই শুধু যাবে।";
  case 2:
    return L"সাহায্য (Help) — কীভাবে ব্যবহার করবেন\n\n"
           L"১. Top Bar থেকে Avro বাছুন। একবার বাছলেই সব app-এ বাংলা হবে।\n"
           L"২. amar লিখলে আমার, ami লিখলে আমি হবে। Space দিলে শব্দ বসবে।\n"
           L"৩. পরামর্শ তালিকা থেকে সংখ্যা ১–৯ বা click করে বাছুন।\n"
           L"৪. English চাইলে Top Bar-এ English বাছুন বা Win+Space চাপুন।\n"
           L"৫. Layout: Avro, Khipro, National, Probhat।\n\n"
           L"Keymap: Avro-তে Roman অক্ষরেই বাংলা শব্দের উচ্চারণ লিখুন। "
           L"Fixed layout-এর key দেখতে Welcome আবার খুলুন (General tab)।\n\n"
           L"বাংলা না হলে: Top Bar-এ Avro আছে কিনা দেখুন, তারপর আবার Avro বাছুন।";
  case 3:
    return L"গোপনীয়তা (Privacy)\n\n"
           L"আপনি যা লেখেন তা এই computer-এর বাইরে পাঠানো হয় না। "
           L"শেখা শব্দ শুধু এই computer-এ থাকে, লেখা tab থেকে দেখা ও মোছা যায়।\n\n"
           L"Bug Report-এ শুধু version, layout আর theme-এর মতো তথ্য থাকে; "
           L"আপনার লেখা থাকে না। Email আপনি নিজে Send না করলে কিছুই যায় না।";
  case 4:
    return L"সম্পর্কে (About)\n\nসুবর্ণ\nভাষা আমার অধিকার, লেখা আমার শক্তি\n\n"
           L"সংস্করণ " +
           std::wstring{std::wstring{suborno::version::kBanglaW}} +
           L"\n"
           L"লেআউট: Avro, Khipro, National, Probhat\n"
           L"একবার লেআউট বাছলেই সব অ্যাপে বাংলা হবে; English চাইলে টপ বার থেকে "
           L"English বাছুন।\n\n"
           L"কপিরাইট © ২০২৬ Jubayer Hossain।";
  default:
    return L"সমস্যা জানান (Bug Report)\n\n"
           L"১. নিচের Copy বোতামে report copy করুন। এতে শুধু version, layout, theme থাকে; "
           L"আপনার লেখা থাকে না।\n"
           L"২. Email বোতামে চাপ দিয়ে email app খুলুন, report paste করুন।\n"
           L"৩. সঙ্গে লিখুন: কোন app, কী লিখেছিলেন, কী আশা করেছিলেন, কী হলো।\n\n"
           L"উদাহরণ: Chrome-এ amar sOnar লিখলে আমার সোনার হওয়ার কথা, কিন্তু Roman থাকে।";
  }
}

void SettingsWindow::RunHelpAction(int zoneId) {
  if (zoneId >= Z_BTN_HELP_BUG && zoneId <= Z_BTN_HELP_ABOUT) {
    helpPage_ = zoneId - Z_BTN_HELP_BUG;
    if (zoneId == Z_BTN_HELP_ABOUT && controller_) {
      controller_->ShowAbout();
    }
    // Report actions exist only on Bug Report/Contact pages, so the
    // hit zones (and keyboard/UIA order) must rebuild per page.
    BuildHitZones();
    InvalidateRect(hwnd_, nullptr, FALSE);
    return;
  }
  if (zoneId == Z_BTN_LEARNT_VIEW) {
    const auto choices = suborno::tsf::SettingsStore::LoadLearntChoices();
    std::wstring text = L"শেখা শব্দ ও পছন্দ: " + std::to_wstring(choices.size()) + L"টি\n\n";
    std::size_t shown = 0;
    for (const auto &[key, chosen] : choices) {
      if (shown >= 30) {
        text += L"… আরও আছে\n";
        break;
      }
      const auto parts = suborno::engine::ParseLearntChoiceStorageKey(key);
      const std::string raw = parts ? std::string(parts->rawKeys) : key;
      text += draw::Utf8ToWide(raw) + L"  →  " + draw::Utf8ToWide(chosen) + L"\n";
      ++shown;
    }
    if (choices.empty()) {
      text += L"এখনো কিছু শেখা হয়নি। পরামর্শ থেকে শব্দ বাছলে এখানে জমবে।";
    }
    ShowSubornoDialog(hInst_, hwnd_, suborno::tsf::GetThemePalette(draft_.theme),
                      L"Suborno — শেখা শব্দ", text, {{IDOK, L"ঠিক আছে"}});
    return;
  }
  if (zoneId == Z_BTN_LEARNT_CLEAR) {
    if (ShowSubornoDialog(hInst_, hwnd_, suborno::tsf::GetThemePalette(draft_.theme),
                          L"Suborno — শেখা শব্দ",
                          L"শেখা শব্দ ও পছন্দ সব মুছে দেবেন? এটা ফেরত আনা যাবে না।",
                          {{IDYES, L"মুছে দিন"}, {IDNO, L"বাতিল"}}) == IDYES) {
      if (controller_) {
        controller_->ClearLearntWords();
        controller_->ClearCandidateChoices();
      }
      // Verify, never assume: the old code announced success even when
      // the store could not be cleared (lock timeout, delete failure,
      // no controller), so users believed words were gone while every
      // app kept promoting them.
      const bool cleared =
          controller_ != nullptr && suborno::tsf::SettingsStore::LoadLearntChoices().empty();
      ShowSubornoDialog(hInst_, hwnd_, suborno::tsf::GetThemePalette(draft_.theme), L"Suborno",
                        cleared ? L"শেখা শব্দ মুছে দেওয়া হয়েছে।"
                                : L"শেখা শব্দ মোছা যায়নি। আবার চেষ্টা করুন।",
                        {{IDOK, L"ঠিক আছে"}});
    }
    return;
  }
  if (zoneId == Z_BTN_HELP_COPY) {
    const std::wstring report =
        L"Suborno Bug Report\nVersion: " + std::wstring{suborno::version::kStringW} +
        L"\nLayout: " + draw::Utf8ToWide(suborno::engine::LayoutDisplayName(draft_.currentLayout)) +
        L"\nTheme: " + draw::Utf8ToWide(suborno::engine::ThemeDisplayName(draft_.theme)) +
        L"\nসমস্যা: (এখানে লিখুন কোন app-এ কী হলো)\n";
    bool copied = false;
    if (OpenClipboard(hwnd_) != FALSE) {
      EmptyClipboard();
      const std::size_t bytes = (report.size() + 1) * sizeof(wchar_t);
      HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
      if (memory != nullptr) {
        void *locked = GlobalLock(memory);
        if (locked != nullptr) {
          memcpy(locked, report.c_str(), bytes);
          GlobalUnlock(memory);
          copied = SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
          if (!copied) {
            GlobalFree(memory);
          }
        }
      }
      CloseClipboard();
    }
    ShowSubornoDialog(hInst_, hwnd_, suborno::tsf::GetThemePalette(draft_.theme), L"Suborno",
                      copied ? L"রিপোর্ট কপি হয়েছে। ইমেইলে পেস্ট করুন।"
                             : L"রিপোর্ট কপি করা যায়নি। আবার চেষ্টা করুন।",
                      {{IDOK, L"ঠিক আছে"}});
    return;
  }
  if (zoneId == Z_BTN_HELP_EMAIL) {
    // The user's own mail app opens addressed to the public contact
    // address with the subject filled; nothing is sent until the user
    // presses Send themselves.
    const std::wstring mailto =
        std::wstring(L"mailto:") + kContactEmail + L"?subject=Suborno%20Bug%20Report";
    ShellExecuteW(hwnd_, L"open", mailto.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  }
  if (zoneId == Z_BTN_HELP_DONATE || zoneId == Z_BTN_HELP_DONATE_NAGAD ||
      zoneId == Z_BTN_HELP_DONATE_ROCKET) {
    // Donate via bKash/Nagad/Rocket (owner 2026-12-27), same
    // number for all three: copy it so it can be pasted into the
    // app, and show it plainly.
    const std::wstring service = zoneId == Z_BTN_HELP_DONATE         ? L"bKash"
                                 : zoneId == Z_BTN_HELP_DONATE_NAGAD ? L"Nagad"
                                                                     : L"Rocket";
    const std::wstring number = kDonateNumber;
    bool copied = false;
    if (OpenClipboard(hwnd_) != FALSE) {
      EmptyClipboard();
      const std::size_t bytes = (number.size() + 1) * sizeof(wchar_t);
      HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
      if (memory != nullptr) {
        void *locked = GlobalLock(memory);
        if (locked != nullptr) {
          memcpy(locked, number.c_str(), bytes);
          GlobalUnlock(memory);
          copied = SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
          if (!copied) {
            GlobalFree(memory);
          }
        }
      }
      CloseClipboard();
    }
    ShowSubornoDialog(hInst_, hwnd_, suborno::tsf::GetThemePalette(draft_.theme),
                      (L"Donate — " + service).c_str(),
                      copied ? service + L" নম্বর কপি হয়েছে: " + number + L"\nআপনার " + service +
                                   L" app থেকে Send Money করে এই নম্বরে পাঠান। "
                                   L"আপনাকে আন্তরিক ধন্যবাদ!"
                             : service + L" নম্বর: " + number + L"\nআপনার " + service +
                                   L" app থেকে Send Money করে এই নম্বরে পাঠান। "
                                   L"আপনাকে আন্তরিক ধন্যবাদ!",
                      {{IDOK, L"ঠিক আছে"}});
    return;
  }
  if (zoneId == Z_BTN_HELP_GUIDE) {
    // Guide PDF ships in docs\ beside Suborno.exe; ShellExecute "open"
    // hands it to the default browser / PDF handler, never a web view
    // inside the app. Missing file (broken install) says so plainly.
    wchar_t exePath[MAX_PATH]{};
    std::wstring guidePath;
    if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) != 0) {
      guidePath = exePath;
      const std::size_t slash = guidePath.find_last_of(L"\\/");
      if (slash != std::wstring::npos) {
        guidePath.resize(slash + 1);
      }
      guidePath += L"docs\\Suborno-Guide.pdf";
    }
    const bool opened = !guidePath.empty() && draw::OpenPdfInDefaultBrowser(guidePath);
    if (!opened) {
      ShowSubornoDialog(hInst_, hwnd_, suborno::tsf::GetThemePalette(draft_.theme), L"Suborno",
                        L"গাইড PDF খোলা যায়নি। আবার ইনস্টল করে দেখুন।", {{IDOK, L"ঠিক আছে"}});
    }
  }
}

void SettingsWindow::ExportSettings() {
  wchar_t path[MAX_PATH] = L"suborno-settings.txt";
  OPENFILENAMEW dialog{};
  dialog.lStructSize = sizeof(dialog);
  dialog.hwndOwner = hwnd_;
  dialog.lpstrFilter = L"Suborno Settings (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
  dialog.lpstrFile = path;
  dialog.nMaxFile = MAX_PATH;
  dialog.lpstrDefExt = L"txt";
  dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
  if (GetSaveFileNameW(&dialog) == FALSE) {
    return;
  }
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  out << suborno::engine::ExportSettingsText(draft_);
  if (!out) {
    ShowSubornoDialog(hInst_, hwnd_, suborno::tsf::GetThemePalette(draft_.theme), L"Suborno",
                      L"সেটিংস ফাইলে রাখা যায়নি। অন্য জায়গায় চেষ্টা করুন।", {{IDOK, L"ঠিক আছে"}});
  } else {
    ShowSubornoDialog(hInst_, hwnd_, suborno::tsf::GetThemePalette(draft_.theme), L"Suborno",
                      L"সেটিংস ফাইলে রাখা হয়েছে।", {{IDOK, L"ঠিক আছে"}});
  }
}

void SettingsWindow::ImportSettings() {
  wchar_t path[MAX_PATH] = {};
  OPENFILENAMEW dialog{};
  dialog.lStructSize = sizeof(dialog);
  dialog.hwndOwner = hwnd_;
  dialog.lpstrFilter = L"Suborno Settings (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
  dialog.lpstrFile = path;
  dialog.nMaxFile = MAX_PATH;
  dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
  if (GetOpenFileNameW(&dialog) == FALSE) {
    return;
  }
  std::ifstream in(path, std::ios::binary);
  std::string text;
  text.resize(64 * 1024 + 1);
  in.read(text.data(), static_cast<std::streamsize>(text.size()));
  text.resize(static_cast<std::size_t>(in.gcount()));
  const auto imported = suborno::engine::ImportSettingsText(text);
  if (!imported.has_value()) {
    ShowSubornoDialog(hInst_, hwnd_, suborno::tsf::GetThemePalette(draft_.theme), L"Suborno",
                      L"এই ফাইলটা সুবর্ণের সেটিংস নয়, বা নষ্ট। কিছু বদলানো হয়নি।",
                      {{IDOK, L"ঠিক আছে"}});
    return;
  }
  draft_ = *imported;
  draftDirty_ = true;
  RebuildFonts();
  ShowSubornoDialog(hInst_, hwnd_, suborno::tsf::GetThemePalette(draft_.theme), L"Suborno",
                    L"সেটিংস আনা হয়েছে। ঠিক থাকলে সংরক্ষণ চাপুন।", {{IDOK, L"ঠিক আছে"}});
}

void SettingsWindow::OnLButtonDown(POINT pt) {
  int hitId = 0;
  RECT hitRc{};
  for (const auto &z : zones_) {
    if (PtInRect(&z.rc, pt)) {
      hitId = z.id;
      hitRc = z.rc;
      break;
    }
  }

  if (hitId == 0 && pt.y <= draw::DpiScale(42, dpi_)) {
    draggingWindow_ = true;
    GetCursorPos(&dragStartCursor_);
    RECT wr{};
    GetWindowRect(hwnd_, &wr);
    dragStartWin_ = {.x = wr.left, .y = wr.top};
    SetCapture(hwnd_);
    return;
  }

  if (hitId != 0 && IsZoneDisabled(hitId)) {
    return;
  }
  if (hitId != 0) {
    pressedZoneId_ = hitId;
    // Capture before activating (activation timing is unchanged: still
    // on button-down) so the matching button-up reaches this window
    // even when released outside it, and so Alt+Tab/a system dialog
    // stealing capture reports WM_CAPTURECHANGED here instead of
    // leaving pressed/hover painted with no up/leave ever arriving.
    // Activations that hide the window or open a dropdown release the
    // capture again first (HideWindow/OpenDropdown).
    SetCapture(hwnd_);
    SetFocus(hwnd_);
    SetFocusZone(hitId, false);
    InvalidateRect(hwnd_, nullptr, FALSE);
  }

  if (hitId == Z_SLIDER_OPACITY || hitId == Z_SLIDER_TIME) {
    draggingSliderId_ = hitId;
    UpdateSliderFromPoint(hitId, pt);
    return;
  }

  ActivateZone(hitId, hitRc);
  // A dropdown runs a modal menu loop that can swallow the matching
  // WM_LBUTTONUP; OpenDropdown already released capture and cleared
  // pressed/hover before that loop, this only re-asserts the pressed
  // look cannot stick afterwards.
  if (hitId == Z_DD_START_AS || hitId == Z_DD_THEME || hitId == Z_DD_ORIENTATION ||
      hitId == Z_DD_SHORTCUT || hitId == Z_DD_DEFAULT_LAYOUT || hitId == Z_DD_CANDIDATE_COUNT ||
      hitId == Z_DD_OSK_SIZE) {
    pressedZoneId_ = 0;
    InvalidateRect(hwnd_, nullptr, FALSE);
  }
}

void SettingsWindow::ActivateZone(int hitId, const RECT &hitRc) {
  if (IsZoneDisabled(hitId)) {
    return;
  }
  // Any control-zone activation edits the draft (tabs are < 100 and
  // Save/Cancel/Close return below); mark it before the switch so no
  // toggle/dropdown path can forget.
  const bool actionOnly = hitId == Z_BTN_WELCOME || hitId == Z_BTN_RESET || hitId == Z_BTN_EXPORT ||
                          hitId == Z_BTN_IMPORT || hitId == Z_BTN_TASKBAR_SETTINGS ||
                          hitId == Z_BTN_LEARNT_VIEW || hitId == Z_BTN_LEARNT_CLEAR ||
                          (hitId >= Z_UPDATE_DETAILS && hitId <= Z_UPDATE_NOW) ||
                          (hitId >= Z_BTN_HELP_BUG && hitId <= Z_TAB_DONATE_ROCKET);
  if (hitId >= 100 && !actionOnly) {
    draftDirty_ = true;
  }
  switch (hitId) {
  case Z_UI_LANG:
    draft_.uiLanguageEnglish = !draft_.uiLanguageEnglish;
    draftDirty_ = true;
    // Live preview: every screen repaints in the new language;
    // Cancel restores the persisted language (HideDiscardingDraft).
    draw::SetUiLanguageEnglish(draft_.uiLanguageEnglish);
    BuildHitZones();
    InvalidateRect(hwnd_, nullptr, TRUE);
    UpdateWindow(hwnd_);
    return;
  case Z_CLOSE:
  case Z_BTN_CANCEL:
    HideDiscardingDraft();
    return;
  case Z_BTN_SAVE:
    // Keep the dialog open when persistence fails so the user can retry or cancel.
    if (!controller_ || !controller_->ApplySettings(draft_, true, draftAutoStart_)) {
      return;
    }
    draftDirty_ = false;
    HideWindow();
    return;
  case Z_TAB_GENERAL:
  case Z_TAB_INTERFACE:
  case Z_TAB_TOPBAR:
  case Z_TAB_INPUT:
  case Z_TAB_HELP:
  case Z_TAB_DONATE:
    activeTab_ = static_cast<Tab>(hitId - Z_TAB_GENERAL);
    BuildHitZones();
    // Full erase+repaint on tab change: no ghost/overlap of the
    // previous tab's controls (video-proven repaint bug).
    InvalidateRect(hwnd_, nullptr, TRUE);
    UpdateWindow(hwnd_);
    break;
  case Z_UPDATE_DETAILS:
    updateDetailsOpen_ = !updateDetailsOpen_;
    break;
  case Z_UPDATE_LATER: {
    // Remind me later: snooze the update notification for 7 days
    // (persisted in the registry, honoured by the balloon check)
    // and confirm visibly.
    if (controller_) {
      controller_->SnoozeUpdate();
    }
    updateStatus_ = L"ঠিক আছে, ৭ দিন পরে আবার মনে করিয়ে দেব।";
    ShowSubornoDialog(hInst_, hwnd_, suborno::tsf::GetThemePalette(draft_.theme), L"Suborno",
                      L"ঠিক আছে, পরে মনে করিয়ে দেব।\nএখনকার সংস্করণই চলবে।", {{IDOK, L"ঠিক আছে"}});
    break;
  }
  case Z_UPDATE_NOW: {
    const auto info = controller_ ? controller_->GetUpdateInfo() : suborno::engine::UpdateInfo{};
    if (controller_ && suborno::engine::IsUpdateAvailable(info)) {
      // Update window: summary + details, then the user's choice.
      const std::wstring message = draw::Utf8ToWide(suborno::engine::UpdateSummaryBangla(info)) +
                                   L"\n" +
                                   draw::Utf8ToWide(suborno::engine::UpdateDetailsBangla(info));
      const UINT choice = ShowSubornoDialog(
          hInst_, hwnd_, suborno::tsf::GetThemePalette(draft_.theme), L"সুবর্ণ হালনাগাদ", message,
          {{IDYES, L"এখন হালনাগাদ"}, {IDNO, L"পরে মনে করাও"}});
      if (choice == IDYES) {
        controller_->StartUpdate();
        updateStatus_ = L"আপনার অনুমতিতেই শুরু হবে। settings থাকবে, restart লাগবে না।";
      } else if (choice == IDNO) {
        controller_->SnoozeUpdate();
        updateStatus_ = L"ঠিক আছে, ৭ দিন পরে আবার মনে করিয়ে দেব।";
      }
    } else {
      updateStatus_ = L"আপনার সুবর্ণ হালনাগাদ আছে।";
      ShowSubornoDialog(hInst_, hwnd_, suborno::tsf::GetThemePalette(draft_.theme), L"Suborno",
                        std::wstring{L"আপনার সুবর্ণ হালনাগাদ আছে (সংস্করণ "} +
                            std::wstring{suborno::version::kBanglaW} + L")।",
                        {{IDOK, L"ঠিক আছে"}});
    }
    break;
  }
  case Z_CHK_REMEMBER_LAYOUT:
    draft_.rememberLastLayout = !draft_.rememberLastLayout;
    break;
  case Z_CHK_START_WITH_WIN:
    draftAutoStart_ = !draftAutoStart_;
    break;
  case Z_CHK_HIDE_INDICATOR:
    draft_.hideLanguageIndicator = !draft_.hideLanguageIndicator;
    // Live apply (owner 2026-12-28: switch did nothing): the ENG
    // indicator reacts at once, like the Top Bar toggle; Cancel
    // restores the persisted choice in HideDiscardingDraft.
    suborno::tsf::SettingsStore::ApplyLanguageIndicatorSetting(draft_.hideLanguageIndicator, true);
    break;
  case Z_BTN_TASKBAR_SETTINGS:
    // Safest path: Windows' own Input Indicator on/off lives in
    // Taskbar settings. Opening it changes nothing by itself.
    ShellExecuteW(hwnd_, L"open", L"ms-settings:taskbar", nullptr, nullptr, SW_SHOWNORMAL);
    break;
  case Z_CHK_SHOW_CAND:
    draft_.showCandidateWindow = !draft_.showCandidateWindow;
    break;
  case Z_CHK_NEXT_WORD:
    draft_.nextWordPrediction = !draft_.nextWordPrediction;
    break;
  case Z_CHK_FIXED_HEIGHT:
    draft_.fixedHeight = !draft_.fixedHeight;
    break;
  case Z_CHK_OS_BANGLA_FONT:
    draft_.useOsDefaultBanglaFont = !draft_.useOsDefaultBanglaFont;
    break;
  case Z_CHK_SLIDING_EFFECT:
    draft_.enableSlidingEffect = !draft_.enableSlidingEffect;
    break;
  case Z_CHK_FOLLOW_MOUSE:
    draft_.followMousePointer = !draft_.followMousePointer;
    break;
  case Z_CHK_REMEMBER_TOPBAR:
    draft_.rememberTopbarPosition = !draft_.rememberTopbarPosition;
    break;
  case Z_CHK_IDLE_DIM:
    draft_.enableIdleDimming = !draft_.enableIdleDimming;
    break;
  case Z_CHK_DISABLE_ENC_SC:
    draft_.disableEncodingShortcut = !draft_.disableEncodingShortcut;
    break;
  case Z_CHK_NUMPAD_BN:
    draft_.mapNumpadToBanglaNumbers = !draft_.mapNumpadToBanglaNumbers;
    break;
  case Z_CHK_LOCALE_BNBD:
    draft_.changeLocaleToBnBD = !draft_.changeLocaleToBnBD;
    break;
  case Z_CHK_IGNORE_CAPS:
    draft_.ignoreCapsLock = !draft_.ignoreCapsLock;
    break;
  case Z_CHK_NUM_SELECT:
    draft_.selectCandidateWithNumbers = !draft_.selectCandidateWithNumbers;
    break;
  case Z_CHK_SUGGESTION:
    draft_.suggestionCandidates = !draft_.suggestionCandidates;
    break;
  case Z_CHK_AUTOCORRECT:
    draft_.phoneticAutoCorrect = !draft_.phoneticAutoCorrect;
    break;
  case Z_CHK_LARGE_TEXT:
    draft_.largeText = !draft_.largeText;
    RebuildFonts();
    break;
  case Z_CHK_REDUCE_ANIMATION:
    draft_.reduceAnimation = !draft_.reduceAnimation;
    break;
  case Z_CHK_TOPBAR_VISIBLE:
    draft_.topbarVisible = !draft_.topbarVisible;
    if (controller_) {
      controller_->PreviewTopbar(draft_.topbarVisible, draft_.idleOpacityPercent);
    }
    break;
  case Z_BTN_WELCOME:
    if (controller_)
      controller_->ShowWelcomeAgain();
    break;
  case Z_BTN_RESET:
    if (ShowSubornoDialog(hInst_, hwnd_, suborno::tsf::GetThemePalette(draft_.theme),
                          L"Suborno Settings",
                          L"Settings default করে দেবেন? Theme থাকবে, Windows চালুতে চালু বন্ধ হবে, "
                          L"শেখা শব্দ মুছবে না। Save চাপলেই কার্যকর।",
                          {{IDYES, L"Default করুন"}, {IDNO, L"বাতিল"}}) == IDYES) {
      const auto theme = draft_.theme;
      draft_ = suborno::engine::SettingsState{};
      draft_.theme = theme;
      draftAutoStart_ = false;
      draftDirty_ = true;
    }
    break;
  case Z_BTN_EXPORT:
    ExportSettings();
    break;
  case Z_BTN_IMPORT:
    ImportSettings();
    break;
  case Z_TAB_DONATE_BKASH:
  case Z_TAB_DONATE_NAGAD:
  case Z_TAB_DONATE_ROCKET:
    donateService_ = hitId - Z_TAB_DONATE_BKASH;
    BuildHitZones();
    InvalidateRect(hwnd_, nullptr, TRUE);
    UpdateWindow(hwnd_);
    break;
  case Z_BTN_LEARNT_VIEW:
  case Z_BTN_LEARNT_CLEAR:
  case Z_BTN_HELP_BUG:
  case Z_BTN_HELP_CONTACT:
  case Z_BTN_HELP_HELP:
  case Z_BTN_HELP_PRIVACY:
  case Z_BTN_HELP_ABOUT:
  case Z_BTN_HELP_COPY:
  case Z_BTN_HELP_EMAIL:
  case Z_BTN_HELP_GUIDE:
  case Z_BTN_HELP_DONATE:
  case Z_BTN_HELP_DONATE_NAGAD:
  case Z_BTN_HELP_DONATE_ROCKET:
    RunHelpAction(hitId);
    break;
  case Z_DD_DEFAULT_LAYOUT:
  case Z_DD_CANDIDATE_COUNT:
  case Z_DD_OSK_SIZE:
  case Z_DD_START_AS:
  case Z_DD_THEME:
  case Z_DD_ORIENTATION:
  case Z_DD_SHORTCUT:
    OpenDropdown(hitId, hitRc);
    return;
  default:
    break;
  }
  RefreshTooltips();
  InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::SetFocusZone(int zoneId, bool keyboard) {
  focusZoneId_ = zoneId;
  focusRingVisible_ = keyboard;
  InvalidateRect(hwnd_, nullptr, FALSE);
}

void SettingsWindow::MoveFocus(int direction) {
  // Tab order: sidebar tabs, active-tab controls in layout order, then
  // Save, Cancel, and finally Close.
  std::vector<int> order;
  for (int i = 0; i < 6; ++i) {
    order.push_back(Z_TAB_GENERAL + i);
  }
  for (const auto &zone : zones_) {
    if (zone.id >= 100 && !IsZoneDisabled(zone.id)) {
      order.push_back(zone.id);
    }
  }
  order.push_back(Z_BTN_SAVE);
  order.push_back(Z_BTN_CANCEL);
  order.push_back(Z_CLOSE);

  const auto it = std::find(order.begin(), order.end(), focusZoneId_);
  int index = it == order.end() ? 0 : static_cast<int>(std::distance(order.begin(), it));
  index = (index + direction + static_cast<int>(order.size())) % static_cast<int>(order.size());
  SetFocusZone(order[static_cast<size_t>(index)], true);
}

bool SettingsWindow::OnKeyDown(WPARAM key) {
  const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
  if (key == VK_TAB) {
    MoveFocus(shift ? -1 : 1);
    return true;
  }
  if (key == VK_ESCAPE) {
    HideDiscardingDraft();
    return true;
  }

  const auto zoneIt = std::find_if(zones_.begin(), zones_.end(),
                                   [this](const ClickZone &z) { return z.id == focusZoneId_; });
  if (zoneIt == zones_.end()) {
    return false;
  }
  const RECT focusRc = zoneIt->rc;

  // Arrow keys: move between sidebar tabs, adjust sliders.
  if (focusZoneId_ >= Z_TAB_GENERAL && focusZoneId_ <= Z_TAB_DONATE &&
      (key == VK_UP || key == VK_DOWN)) {
    const int next = std::clamp(focusZoneId_ + (key == VK_DOWN ? 1 : -1),
                                static_cast<int>(Z_TAB_GENERAL), static_cast<int>(Z_TAB_DONATE));
    SetFocusZone(next, true);
    ActivateZone(next, focusRc);
    return true;
  }
  if (focusZoneId_ == Z_SLIDER_OPACITY || focusZoneId_ == Z_SLIDER_TIME) {
    const int step = 1;
    const int large = focusZoneId_ == Z_SLIDER_OPACITY ? 10 : 5;
    int delta = 0;
    if (key == VK_LEFT || key == VK_DOWN) {
      delta = -step;
    } else if (key == VK_RIGHT || key == VK_UP) {
      delta = step;
    } else if (key == VK_PRIOR) {
      delta = large;
    } else if (key == VK_NEXT) {
      delta = -large;
    } else if (key == VK_HOME || key == VK_END) {
      delta = key == VK_HOME ? -1000 : 1000;
    }
    if (delta != 0) {
      if (focusZoneId_ == Z_SLIDER_OPACITY) {
        draft_.idleOpacityPercent = std::clamp(draft_.idleOpacityPercent + delta, 70, 100);
      } else {
        draft_.idleTimeSeconds = std::clamp(draft_.idleTimeSeconds + delta, 1, 60);
      }
      draftDirty_ = true;
      if (controller_) {
        controller_->PreviewTopbar(draft_.topbarVisible, draft_.idleOpacityPercent);
      }
      InvalidateRect(hwnd_, nullptr, FALSE);
      return true;
    }
  }

  if (key == VK_RETURN || key == VK_SPACE) {
    ActivateZone(focusZoneId_, focusRc);
    return true;
  }
  return false;
}

void SettingsWindow::OnMouseMove(POINT pt) {
  if (draggingWindow_) {
    POINT cur{};
    GetCursorPos(&cur);
    const int dx = cur.x - dragStartCursor_.x;
    const int dy = cur.y - dragStartCursor_.y;
    // Clamp so the title bar can never be dragged out of reach: at
    // least a grabbable strip stays inside the virtual screen (all
    // monitors), while straddling two monitors stays allowed. Full
    // work-area recovery happens in Show()/WM_DISPLAYCHANGE.
    const int vsLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int vsTop = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int vsRight = vsLeft + GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int vsBottom = vsTop + GetSystemMetrics(SM_CYVIRTUALSCREEN);
    const int grabW = std::min(width_, draw::DpiScale(120, dpi_));
    const int titleH = draw::DpiScale(42, dpi_);
    const int x = std::clamp(static_cast<int>(dragStartWin_.x) + dx, vsLeft - width_ + grabW,
                             vsRight - grabW);
    const int y = std::clamp(static_cast<int>(dragStartWin_.y) + dy, vsTop, vsBottom - titleH);
    SetWindowPos(hwnd_, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    return;
  }
  if (draggingSliderId_ != 0) {
    UpdateSliderFromPoint(draggingSliderId_, pt);
    return;
  }
  int newHover = 0;
  for (const auto &z : zones_) {
    if (PtInRect(&z.rc, pt)) {
      newHover = z.id;
      break;
    }
  }
  if (newHover != hoverZoneId_) {
    hoverZoneId_ = newHover;
    InvalidateRect(hwnd_, nullptr, FALSE);
  }
  TRACKMOUSEEVENT tme{.cbSize = sizeof(TRACKMOUSEEVENT),
                      .dwFlags = TME_LEAVE,
                      .hwndTrack = hwnd_,
                      .dwHoverTime = 0};
  TrackMouseEvent(&tme);
}

void SettingsWindow::OnLButtonUp(POINT /*pt*/) {
  // Snapshot and clear before ReleaseCapture: it synchronously sends
  // WM_CAPTURECHANGED, whose reset must not eat this state, and only
  // release capture this window still owns (a stolen capture is
  // already gone and its WM_CAPTURECHANGED already cleared us).
  // Hover is deliberately kept: it names the zone under the mouse,
  // and a release outside the window already cleared it via
  // mouse-move/mouse-leave while capture delivered those moves here.
  const bool wasActive = pressedZoneId_ != 0 || draggingWindow_ || draggingSliderId_ != 0;
  pressedZoneId_ = 0;
  draggingWindow_ = false;
  draggingSliderId_ = 0;
  if (GetCapture() == hwnd_) {
    ReleaseCapture();
  }
  if (wasActive && hwnd_) {
    InvalidateRect(hwnd_, nullptr, FALSE);
  }
}

void SettingsWindow::OnPaint(HWND hwnd) {
  PAINTSTRUCT ps{};
  HDC screenDc = BeginPaint(hwnd, &ps);
  RECT rc{};
  GetClientRect(hwnd, &rc);

  {
    draw::BufferedPaint bp(hwnd, screenDc, rc);
    HDC hdc = bp.Dc();
    const auto &pal = suborno::tsf::GetThemePalette(draft_.theme);
    auto s = [this](int px) { return draw::DpiScale(px, dpi_); };

    draw::FillRoundRect(hdc, rc, s(10), pal.windowBg, pal.border, 1);

    // Custom Title Bar
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, pal.textPrimary);
    HFONT oldF = static_cast<HFONT>(SelectObject(hdc, fontTitle_));
    const RECT logoRc{.left = s(18), .top = s(9), .right = s(42), .bottom = s(33)};
    draw::DrawSubornoLogo(hdc, logoRc, true, pal);
    SelectObject(hdc, fontTitle_);
    SetTextColor(hdc, pal.textPrimary);
    RECT titleRc{.left = s(52), .top = s(4), .right = width_ - s(56), .bottom = s(44)};
    draw::DrawTextCrisp(hdc, L"সুবর্ণ সেটিংস", &titleRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // UI language toggle pill: current language first.
    if (const auto it = std::find_if(zones_.begin(), zones_.end(),
                                     [](const ClickZone &z) { return z.id == Z_UI_LANG; });
        it != zones_.end()) {
      const bool hover = hoverZoneId_ == Z_UI_LANG || pressedZoneId_ == Z_UI_LANG;
      draw::FillRoundRect(hdc, it->rc, s(tokens::kRadiusControl),
                          hover ? pal.surfaceHover : pal.surfaceBg, pal.border, 1);
      SelectObject(hdc, fontSmall_);
      SetTextColor(hdc, pal.textPrimary);
      RECT langRc = it->rc;
      draw::DrawTextCrisp(hdc, draft_.uiLanguageEnglish ? L"EN | বাংলা" : L"বাংলা | EN", &langRc,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      SelectObject(hdc, fontTitle_);
    }

    // Close button (X)
    RECT closeRc{.left = width_ - s(40), .top = s(4), .right = width_ - s(6), .bottom = s(38)};
    if (pressedZoneId_ == Z_CLOSE || hoverZoneId_ == Z_CLOSE) {
      const COLORREF bg = pressedZoneId_ == Z_CLOSE ? pal.surfaceActive : pal.surfaceHover;
      draw::FillRoundRect(hdc, closeRc, s(6), bg, bg, 0);
    }
    InflateRect(&closeRc, -s(10), -s(10));
    draw::DrawCrossIcon(hdc, closeRc, pal.textSecondary);

    // Sidebar Tabs
    SelectObject(hdc, fontUi_);
    const wchar_t *tabNames[6] = {L"সাধারণ", L"চেহারা", L"টপ বার", L"লেখা", L"সাহায্য", L"দান করুন"};
    for (int i = 0; i < 6; ++i) {
      const int id = Z_TAB_GENERAL + i;
      const auto it = std::find_if(zones_.begin(), zones_.end(),
                                   [id](const ClickZone &z) { return z.id == id; });
      if (it == zones_.end())
        continue;
      const bool active = (static_cast<int>(activeTab_) == i);
      const bool hover = (hoverZoneId_ == id);
      const bool pressed = (pressedZoneId_ == id);
      if (active || hover || pressed) {
        const COLORREF bg = pressed  ? pal.surfaceActive
                            : active ? pal.selectedBg
                                     : pal.surfaceHover;
        draw::FillRoundRect(hdc, it->rc, s(8), bg, bg, 0);
      }
      RECT tr = it->rc;
      SetTextColor(hdc, active && !pressed ? pal.selectedText : pal.textPrimary);
      draw::DrawTextCrisp(hdc, tabNames[i], &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // Main Card Container
    RECT cardRc{.left = s(tokens::kSettingsSidebarWidth),
                .top = s(tokens::kSettingsTitleBarHeight),
                .right = width_ - s(tokens::kSettingsCardInsetRight),
                .bottom = height_ - s(tokens::kSettingsFooterHeight)};
    draw::FillRoundRect(hdc, cardRc, s(12), pal.cardBg, pal.subtleBorder, 1);

    auto drawLabel = [&](int x, int y, int w, const wchar_t *txt, bool secondary = false,
                         bool disabled = false) {
      RECT lr{.left = x, .top = y, .right = x + w, .bottom = y + s(26)};
      SetTextColor(hdc, disabled    ? pal.textDisabled
                        : secondary ? pal.textSecondary
                                    : pal.textPrimary);
      draw::DrawTextCrisp(hdc, txt, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    };

    // Toggle switch in place of the checkbox square: pill track
    // (accent when on, quiet surface when off) with a round knob.
    // Paint only -- zones, click, keyboard and UIA toggle state are
    // exactly the checkbox behaviour they replace. The track is
    // wider than the old 17px box, so the label area extends a few
    // pixels past the zone (into the inter-column gap, never over
    // the neighbouring control) and a label that still does not fit
    // drops to the small font before it may ellipsize: no hard clip.
    auto drawCheckItem = [&](int zoneId, const wchar_t *label, bool checked) {
      const auto it = std::find_if(zones_.begin(), zones_.end(),
                                   [zoneId](const ClickZone &z) { return z.id == zoneId; });
      if (it == zones_.end())
        return;
      const RECT &r = it->rc;
      const bool disabled = IsZoneDisabled(zoneId);
      const bool hovered = hoverZoneId_ == zoneId;
      const bool pressed = pressedZoneId_ == zoneId;
      const int trackW = s(tokens::kToggleWidth);
      const int trackH = s(tokens::kToggleHeight);
      const int trackTop = (r.top + r.bottom - trackH) / 2;
      const RECT trackRc{
          .left = r.left, .top = trackTop, .right = r.left + trackW, .bottom = trackTop + trackH};
      COLORREF trackBg = pal.surfaceBg;
      COLORREF trackBd = pal.checkBoxBorder;
      if (disabled) {
        trackBg = pal.surfaceDisabled;
        trackBd = pal.subtleBorder;
      } else if (checked) {
        trackBg = pal.accent;
        trackBd = pal.accent;
      } else if (pressed) {
        trackBg = pal.surfaceActive;
      } else if (hovered) {
        trackBg = pal.surfaceHover;
        trackBd = pal.accent;
      }
      if (pressed && !disabled) {
        trackBd = pal.focusRing;
      }
      draw::FillRoundRect(hdc, trackRc, trackH / 2, trackBg, trackBd,
                          pressed && !disabled ? std::max(2, s(2)) : 1);
      const int knobD = trackH - s(tokens::kToggleKnobInset) * 2;
      const int knobX = checked ? trackRc.right - s(tokens::kToggleKnobInset) - knobD
                                : trackRc.left + s(tokens::kToggleKnobInset);
      const RECT knobRc{.left = knobX,
                        .top = trackTop + s(tokens::kToggleKnobInset),
                        .right = knobX + knobD,
                        .bottom = trackTop + s(tokens::kToggleKnobInset) + knobD};
      const COLORREF knobCol = disabled  ? pal.textDisabled
                               : checked ? pal.accentText
                                         : pal.textSecondary;
      draw::FillEllipse(hdc, knobRc, knobCol);

      RECT textRc{.left = r.left + trackW + s(tokens::kSpaceMd),
                  .top = r.top,
                  .right = r.right + s(6),
                  .bottom = r.bottom};
      SetTextColor(hdc, disabled ? pal.textDisabled : pal.textPrimary);
      SelectObject(hdc, fontUi_);
      SIZE extent{};
      const wchar_t *shownLabel = draw::UiText(label);
      const int labelLen = static_cast<int>(wcslen(shownLabel));
      if (GetTextExtentPoint32W(hdc, shownLabel, labelLen, &extent) &&
          extent.cx > textRc.right - textRc.left) {
        SelectObject(hdc, fontSmall_);
      }
      draw::DrawTextCrisp(hdc, label, &textRc,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      SelectObject(hdc, fontUi_);
    };

    auto drawDdItem = [&](int zoneId, const wchar_t *label) {
      const auto it = std::find_if(zones_.begin(), zones_.end(),
                                   [zoneId](const ClickZone &z) { return z.id == zoneId; });
      if (it == zones_.end())
        return;
      draw::DrawDropdown(hdc, it->rc, label, hoverZoneId_ == zoneId, openDropdownId_ == zoneId,
                         fontUi_, dpi_, pal, pressedZoneId_ == zoneId, IsZoneDisabled(zoneId));
    };
    auto drawFixedValue = [&](int x, int y, int width, int height, const wchar_t *label) {
      RECT valueRc{.left = x, .top = y, .right = x + width, .bottom = y + height};
      draw::FillRoundRect(hdc, valueRc, s(6), pal.surfaceBg, pal.border, 1);
      valueRc.left += s(10);
      valueRc.right -= s(10);
      SetTextColor(hdc, pal.textSecondary);
      draw::DrawTextCrisp(hdc, label, &valueRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    };

    auto drawActionBtn = [&](int zoneId, const wchar_t *label, bool selected = false) {
      const auto it = std::find_if(zones_.begin(), zones_.end(),
                                   [zoneId](const ClickZone &z) { return z.id == zoneId; });
      if (it == zones_.end())
        return;
      const COLORREF bg = selected                     ? pal.selectedBg
                          : (pressedZoneId_ == zoneId) ? pal.surfaceActive
                          : (hoverZoneId_ == zoneId)   ? pal.surfaceHover
                                                       : pal.surfaceBg;
      draw::FillRoundRect(hdc, it->rc, s(tokens::kRadiusControl), bg,
                          selected ? pal.accent : pal.border, 1);
      SetTextColor(hdc, selected ? pal.selectedText : pal.textPrimary);
      RECT tr = it->rc;
      tr.left += s(8);
      tr.right -= s(8);
      draw::DrawTextCrisp(hdc, label, &tr,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    };

    const int col1 = s(166);
    const int ddW = s(278);
    const int ddH = s(32);
    if (activeTab_ == Tab::General) {
      drawLabel(col1, s(66), s(200), L"আচরণ");
      drawCheckItem(Z_CHK_REMEMBER_LAYOUT, L"শেষ লেআউট মনে রাখুন", draft_.rememberLastLayout);
      drawCheckItem(Z_CHK_START_WITH_WIN, L"Windows চালু হলে চালু হোক", draftAutoStart_);

      drawLabel(col1, s(146), s(200), L"শুরুতে থাকবে:");
      const std::wstring startAsTxt = BanglaStartAsLabel(draft_.startAs);
      drawDdItem(Z_DD_START_AS, startAsTxt.c_str());

      drawLabel(col1, s(224), s(240), L"সব জায়গায় একই লেআউট:");
      const std::wstring swTxt = BanglaSwitchingModeLabel(draft_.switchingMode);
      drawFixedValue(col1, s(252), ddW, ddH, swTxt.c_str());

      drawCheckItem(Z_CHK_HIDE_INDICATOR, L"Taskbar indicator লুকান (ENG/বাং)",
                    draft_.hideLanguageIndicator);
      drawLabel(s(462), s(146), s(162), L"শুরুতে কোন লেআউট:");
      drawDdItem(
          Z_DD_DEFAULT_LAYOUT,
          draw::Utf8ToWide(suborno::engine::LayoutDisplayName(draft_.defaultLayout)).c_str());
      drawActionBtn(Z_BTN_WELCOME, L"স্বাগতম দেখুন");
      drawActionBtn(Z_BTN_RESET, L"সব রিসেট");
      drawActionBtn(Z_BTN_EXPORT, L"ফাইলে রাখুন");
      drawActionBtn(Z_BTN_IMPORT, L"ফাইল থেকে নিন");
      if (const auto it =
              std::find_if(zones_.begin(), zones_.end(),
                           [](const ClickZone &z) { return z.id == Z_BTN_TASKBAR_SETTINGS; });
          it != zones_.end()) {
        const bool btnHover = hoverZoneId_ == Z_BTN_TASKBAR_SETTINGS;
        const bool btnPressed = pressedZoneId_ == Z_BTN_TASKBAR_SETTINGS;
        draw::FillRoundRect(hdc, it->rc, s(tokens::kRadiusControl),
                            btnPressed ? pal.surfaceActive : pal.cardBg,
                            btnHover ? pal.accent : pal.border, 1);
        SelectObject(hdc, fontSmall_);
        SetTextColor(hdc, pal.textPrimary);
        RECT btnRc = it->rc;
        draw::DrawTextCrisp(hdc, L"Taskbar সেটিংস", &btnRc,
                            DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(hdc, fontUi_);
      }
      {
        // Easy-Bangla warning, always visible beside the opt-in:
        // this touches every language's indicator, not only Suborno.
        SelectObject(hdc, fontSmall_);
        SetTextColor(hdc, pal.textSecondary);
        RECT warnRc{.left = col1,
                    .top = s(332),
                    .right = width_ - s(24 + tokens::kPadCardX),
                    .bottom = s(368)};
        draw::DrawTextCrisp(
            hdc, L"সতর্কতা: চালু করলে সব ভাষার indicator-এ প্রভাব পড়বে, sign out/in লাগতে পারে।",
            &warnRc, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
        SelectObject(hdc, fontUi_);
      }
      // Update section: short summary first, full easy-Bangla details
      // only when the user asks. Calm wording, no forced download.
      {
        const auto info =
            controller_ ? controller_->GetUpdateInfo() : suborno::engine::UpdateInfo{};
        RECT card{.left = col1,
                  .top = s(432),
                  .right = width_ - s(24 + tokens::kPadCardX),
                  .bottom = s(528)};
        draw::FillRoundRect(hdc, card, s(10), pal.surfaceBg, pal.subtleBorder, 1);
        RECT updateLogoRc{
            .left = col1 + s(12), .top = s(444), .right = col1 + s(36), .bottom = s(468)};
        draw::DrawSubornoLogo(hdc, updateLogoRc, true, pal);
        SelectObject(hdc, fontSmall_);
        SetTextColor(hdc, pal.textPrimary);
        RECT sumRc{.left = col1 + s(44), .top = s(442), .right = width_ - s(46), .bottom = s(478)};
        const std::wstring summary =
            updateStatus_.empty() ? draw::Utf8ToWide(suborno::engine::UpdateSummaryBangla(info))
                                  : updateStatus_;
        draw::DrawTextCrisp(hdc, summary.c_str(), &sumRc, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
        auto updBtn = [&](int zoneId, const wchar_t *label, bool primary) {
          const auto it = std::find_if(zones_.begin(), zones_.end(),
                                       [zoneId](const ClickZone &z) { return z.id == zoneId; });
          if (it == zones_.end())
            return;
          const COLORREF bg = primary ? pal.accent : pal.cardBg;
          draw::FillRoundRect(hdc, it->rc, s(tokens::kRadiusControl), bg,
                              primary ? pal.accent : pal.border, 1);
          SetTextColor(hdc, primary ? pal.accentText : pal.textPrimary);
          RECT tr = it->rc;
          draw::DrawTextCrisp(hdc, label, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        };
        updBtn(Z_UPDATE_DETAILS, updateDetailsOpen_ ? L"বিস্তারিত বন্ধ" : L"বিস্তারিত দেখুন", false);
        updBtn(Z_UPDATE_LATER, L"পরে মনে করাও", false);
        updBtn(Z_UPDATE_NOW, L"এখন হালনাগাদ", true);
        SelectObject(hdc, fontUi_);
        if (updateDetailsOpen_) {
          // Panel ends above the button row (486) so the button,
          // now labelled Hide details, stays visible and clickable
          // (owner 2026-12-27); it used to cover the row entirely.
          RECT det{.left = s(156), .top = s(58), .right = width_ - s(34), .bottom = s(478)};
          draw::FillRoundRect(hdc, det, s(12), pal.cardBg, pal.border, 1);
          RECT tr = det;
          InflateRect(&tr, -s(16), -s(12));
          SelectObject(hdc, fontSmall_);
          SetTextColor(hdc, pal.textPrimary);
          const std::wstring details = draw::Utf8ToWide(suborno::engine::UpdateDetailsBangla(info));
          draw::DrawTextCrisp(hdc, details.c_str(), &tr, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
          SelectObject(hdc, fontUi_);
        }
      }
    } else if (activeTab_ == Tab::Interface) {
      // B11 one-column: three dropdown rows, then one toggle per row.
      const std::wstring themeTxt = BanglaThemeLabel(draft_.theme);
      drawLabel(col1, s(73), s(170), L"রঙের থিম:");
      drawDdItem(Z_DD_THEME, themeTxt.c_str());
      drawLabel(col1, s(109), s(170), L"পরামর্শের দিক:");
      const std::wstring oriTxt = BanglaOrientationLabel(draft_.orientation);
      drawDdItem(Z_DD_ORIENTATION, oriTxt.c_str());
      drawLabel(col1, s(145), s(170), L"কয়টা পরামর্শ:");
      drawDdItem(Z_DD_CANDIDATE_COUNT,
                 (std::to_wstring(draft_.candidateCount) + L"টি পরামর্শ").c_str());
      drawCheckItem(Z_CHK_SHOW_CAND, L"পরামর্শ শব্দ দেখান", draft_.showCandidateWindow);
      drawCheckItem(Z_CHK_NEXT_WORD, L"পরের শব্দের পরামর্শ", draft_.nextWordPrediction);
      drawCheckItem(Z_CHK_SUGGESTION, L"শব্দের পরামর্শ", draft_.suggestionCandidates);
      drawCheckItem(Z_CHK_AUTOCORRECT, L"ভুল বানান ঠিক করুন", draft_.phoneticAutoCorrect);
      drawCheckItem(Z_CHK_FIXED_HEIGHT, L"উচ্চতা স্থির রাখুন", draft_.fixedHeight);
      drawCheckItem(Z_CHK_OS_BANGLA_FONT, L"Windows-এর বাংলা ফন্ট", draft_.useOsDefaultBanglaFont);
      drawCheckItem(Z_CHK_SLIDING_EFFECT, L"মসৃণ নড়াচড়া", draft_.enableSlidingEffect);
      drawCheckItem(Z_CHK_FOLLOW_MOUSE, L"কার্সর না পেলে মাউস অনুসরণ", draft_.followMousePointer);
      drawCheckItem(Z_CHK_REMEMBER_TOPBAR, L"টপ বারের জায়গা মনে রাখুন",
                    draft_.rememberTopbarPosition);
      drawCheckItem(Z_CHK_LARGE_TEXT, L"বড় লেখা", draft_.largeText);
      drawCheckItem(Z_CHK_REDUCE_ANIMATION, L"নড়াচড়া কমান", draft_.reduceAnimation);
    } else if (activeTab_ == Tab::Topbar) {
      drawLabel(col1, s(68), s(220), L"টপ বার দেখানো");
      drawCheckItem(Z_CHK_IDLE_DIM, L"কাজ না করলে ম্লান হোক", draft_.enableIdleDimming);

      drawLabel(col1, s(152), s(132), L"ম্লান হলে কতটা (%)", false, !draft_.enableIdleDimming);
      if (const auto it = std::find_if(zones_.begin(), zones_.end(),
                                       [](const ClickZone &z) { return z.id == Z_SLIDER_OPACITY; });
          it != zones_.end()) {
        draw::DrawSlider(hdc, it->rc, 70, 100, draft_.idleOpacityPercent,
                         hoverZoneId_ == Z_SLIDER_OPACITY, draggingSliderId_ == Z_SLIDER_OPACITY,
                         dpi_, pal, IsZoneDisabled(Z_SLIDER_OPACITY));
        const std::wstring valStr = std::to_wstring(draft_.idleOpacityPercent);
        drawLabel(s(428), s(152), s(40), valStr.c_str(), false, !draft_.enableIdleDimming);
      }

      drawLabel(col1, s(194), s(132), L"কত সেকেন্ড পর ম্লান", false, !draft_.enableIdleDimming);
      if (const auto it = std::find_if(zones_.begin(), zones_.end(),
                                       [](const ClickZone &z) { return z.id == Z_SLIDER_TIME; });
          it != zones_.end()) {
        draw::DrawSlider(hdc, it->rc, 1, 60, draft_.idleTimeSeconds, hoverZoneId_ == Z_SLIDER_TIME,
                         draggingSliderId_ == Z_SLIDER_TIME, dpi_, pal,
                         IsZoneDisabled(Z_SLIDER_TIME));
        const std::wstring valStr = std::to_wstring(draft_.idleTimeSeconds);
        drawLabel(s(428), s(194), s(40), valStr.c_str(), false, !draft_.enableIdleDimming);
      }
      drawCheckItem(Z_CHK_TOPBAR_VISIBLE, L"টপ বার দেখান", draft_.topbarVisible);
      drawLabel(col1, s(278), s(280), L"পর্দার কীবোর্ডের আকার:");
      drawDdItem(Z_DD_OSK_SIZE, (std::to_wstring(draft_.oskSizePercent) + L"%").c_str());
    } else if (activeTab_ == Tab::Input) {
      drawLabel(col1, s(68), s(280), L"লেআউট বদলানোর শর্টকাট:");
      const std::wstring scTxt =
          draw::Utf8ToWide(suborno::engine::ShortcutDisplayName(draft_.layoutShortcut));
      drawDdItem(Z_DD_SHORTCUT, scTxt.c_str());

      drawCheckItem(Z_CHK_DISABLE_ENC_SC, L"এনকোডিং শর্টকাট বন্ধ", draft_.disableEncodingShortcut);
      drawCheckItem(Z_CHK_NUMPAD_BN, L"নামপ্যাডে বাংলা সংখ্যা", draft_.mapNumpadToBanglaNumbers);
      drawCheckItem(Z_CHK_LOCALE_BNBD, L"বাংলা লেআউটে ভাষা bn_BD করুন", draft_.changeLocaleToBnBD);
      drawCheckItem(Z_CHK_IGNORE_CAPS, L"বাংলায় Caps Lock উপেক্ষা করুন", draft_.ignoreCapsLock);

      drawLabel(col1, s(274), s(240), L"পরামর্শ বাছাই");
      drawCheckItem(Z_CHK_NUM_SELECT, L"সংখ্যার বোতামে পরামর্শ বাছুন",
                    draft_.selectCandidateWithNumbers);
      drawActionBtn(Z_BTN_LEARNT_VIEW, L"শেখা শব্দ দেখুন");
      drawActionBtn(Z_BTN_LEARNT_CLEAR, L"শেখা শব্দ মুছুন");
    } else if (activeTab_ == Tab::Help) {
      drawActionBtn(Z_BTN_HELP_BUG, L"সমস্যা জানান", helpPage_ == 0);
      drawActionBtn(Z_BTN_HELP_CONTACT, L"যোগাযোগ", helpPage_ == 1);
      drawActionBtn(Z_BTN_HELP_HELP, L"সাহায্য", helpPage_ == 2);
      drawActionBtn(Z_BTN_HELP_PRIVACY, L"গোপনীয়তা", helpPage_ == 3);
      drawActionBtn(Z_BTN_HELP_ABOUT, L"সম্পর্কে", helpPage_ == 4);
      RECT panel{.left = col1,
                 .top = s(120),
                 .right = width_ - s(24 + tokens::kPadCardX),
                 .bottom = s(HelpPageHasReportActions(helpPage_) ? 428 : 488)};
      draw::FillRoundRect(hdc, panel, s(10), pal.surfaceBg, pal.subtleBorder, 1);
      panel.left += s(tokens::kPadCardX);
      panel.top += s(tokens::kPadCardY);
      panel.right -= s(tokens::kPadCardX);
      panel.bottom -= s(tokens::kPadCardY);
      // B16: heading + body paragraphs filling the card (no large empty
      // area), and the guide text never shrinks below Caption size — the
      // old blob auto-shrank to 8 pt, which is unreadable Bangla
      // (PC video 2026-12-25: third line under the button; Large Text
      // made it worse). The panel is tall enough that the fallback never
      // clips in practice; the font floor keeps it legible regardless.
      const std::wstring panelText = HelpPanelText();
      const size_t headingEnd = panelText.find(L"\n\n");
      std::wstring heading;
      std::wstring body;
      if (headingEnd == std::wstring::npos) {
        heading = panelText;
      } else {
        heading = panelText.substr(0, headingEnd);
        body = panelText.substr(headingEnd + 2);
      }
      HFONT oldHelp = static_cast<HFONT>(SelectObject(hdc, fontTitle_));
      SetTextColor(hdc, pal.textPrimary);
      RECT headRc = panel;
      draw::DrawTextCrisp(hdc, heading.c_str(), &headRc,
                          DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
      draw::DrawTextCrisp(hdc, heading.c_str(), &headRc,
                          DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
      RECT bodyRc = panel;
      bodyRc.top = headRc.bottom + s(8);
      SelectObject(hdc, fontUi_);
      RECT measured = bodyRc;
      draw::DrawTextCrisp(hdc, body.c_str(), &measured,
                          DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
      if (measured.bottom - measured.top > bodyRc.bottom - bodyRc.top) {
        // Caption floor: one step down, never further.
        SelectObject(hdc, fontSmall_);
      }
      draw::DrawTextCrisp(hdc, body.c_str(), &bodyRc,
                          DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
      SelectObject(hdc, oldHelp);
      if (HelpPageHasReportActions(helpPage_)) {
        drawActionBtn(Z_BTN_HELP_COPY, L"রিপোর্ট কপি করুন");
        drawActionBtn(Z_BTN_HELP_EMAIL, L"ইমেইল অ্যাপ খুলুন");
      }
      if (helpPage_ == 2) {
        drawActionBtn(Z_BTN_HELP_GUIDE, L"গাইড PDF খুলুন");
      }
    } else if (activeTab_ == Tab::Donate) {
      // Separate Donate section (owner 2026-12-28), final demo in
      // native code, tab-wise: bKash / Nagad / Rocket tabs, the
      // selected tab shows its card with QR of the number, the
      // number and a copy button. No amount box, ever.
      const int contentRight = width_ - s(24 + tokens::kPadCardX);
      const RECT donateLogoRc{.left = col1, .top = s(64), .right = col1 + s(40), .bottom = s(104)};
      draw::DrawSubornoLogo(hdc, donateLogoRc, true, pal);
      SelectObject(hdc, fontTitle_);
      SetTextColor(hdc, pal.textPrimary);
      RECT donateTitleRc{
          .left = col1 + s(52), .top = s(60), .right = contentRight, .bottom = s(92)};
      draw::DrawTextCrisp(hdc, L"দান করুন", &donateTitleRc,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      SelectObject(hdc, fontSmall_);
      SetTextColor(hdc, pal.accent);
      RECT donateSubRc{.left = col1 + s(52), .top = s(94), .right = contentRight, .bottom = s(118)};
      draw::DrawTextCrisp(hdc, L"আপনার সহায়তাই আমাদের শক্তি", &donateSubRc,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      SelectObject(hdc, fontUi_);
      SetTextColor(hdc, pal.textPrimary);
      RECT donateBodyRc{.left = col1, .top = s(124), .right = contentRight, .bottom = s(198)};
      draw::DrawTextCrisp(
          hdc,
          L"আপনার ছোট্ট সহায়তাও সুবর্ণকে এগিয়ে নিতে অনেক সাহায্য করে। "
          L"আপনি চাইলে bKash, Nagad অথবা Rocket — যেকোনো একটি মাধ্যমে সহজে দান পাঠাতে পারেন।",
          &donateBodyRc, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
      struct DonateService {
        int tabId;
        int copyId;
        const wchar_t *name;
        COLORREF brand;
      };
      const DonateService services[3] = {
          {Z_TAB_DONATE_BKASH, Z_BTN_HELP_DONATE, L"bKash", RGB(226, 19, 110)},
          {Z_TAB_DONATE_NAGAD, Z_BTN_HELP_DONATE_NAGAD, L"Nagad", RGB(238, 64, 35)},
          {Z_TAB_DONATE_ROCKET, Z_BTN_HELP_DONATE_ROCKET, L"Rocket", RGB(140, 52, 148)}};
      const DonateService &svc = services[donateService_];
      for (int i = 0; i < 3; ++i) {
        const auto it =
            std::find_if(zones_.begin(), zones_.end(),
                         [&services, i](const ClickZone &z) { return z.id == services[i].tabId; });
        if (it == zones_.end()) {
          continue;
        }
        const bool selected = i == donateService_;
        const bool hover = hoverZoneId_ == services[i].tabId;
        draw::FillRoundRect(hdc, it->rc, s(8),
                            selected ? services[i].brand
                                     : (hover ? pal.surfaceHover : pal.surfaceBg),
                            selected ? services[i].brand : pal.border, 1);
        SelectObject(hdc, fontUi_);
        SetTextColor(hdc, selected ? RGB(255, 255, 255) : pal.textPrimary);
        RECT tabRc = it->rc;
        draw::DrawTextCrisp(hdc, services[i].name, &tabRc,
                            DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      }
      const RECT card{.left = col1, .top = s(254), .right = contentRight, .bottom = s(444)};
      draw::FillRoundRect(hdc, card, s(10), pal.surfaceBg, svc.brand, 1);
      const RECT brandBar{.left = col1, .top = s(254), .right = contentRight, .bottom = s(260)};
      draw::FillRoundRect(hdc, brandBar, s(3), svc.brand, svc.brand, 0);
      SelectObject(hdc, fontTitle_);
      SetTextColor(hdc, svc.brand);
      RECT svcRc{.left = col1 + s(16), .top = s(272), .right = s(430), .bottom = s(306)};
      draw::DrawTextCrisp(hdc, svc.name, &svcRc,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      SelectObject(hdc, fontSmall_);
      SetTextColor(hdc, pal.textSecondary);
      RECT numLabelRc{.left = col1 + s(16), .top = s(314), .right = s(430), .bottom = s(336)};
      draw::DrawTextCrisp(hdc, L"মোবাইল নম্বর", &numLabelRc,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      SelectObject(hdc, fontTitle_);
      SetTextColor(hdc, pal.textPrimary);
      RECT numRc{.left = col1 + s(16), .top = s(336), .right = s(430), .bottom = s(380)};
      draw::DrawTextCrisp(hdc, kDonateNumber, &numRc,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      if (const auto it = std::find_if(zones_.begin(), zones_.end(),
                                       [&svc](const ClickZone &z) { return z.id == svc.copyId; });
          it != zones_.end()) {
        const bool hover = hoverZoneId_ == svc.copyId;
        const bool pressed = pressedZoneId_ == svc.copyId;
        draw::FillRoundRect(hdc, it->rc, s(tokens::kRadiusControl),
                            pressed ? pal.surfaceActive : svc.brand,
                            hover ? pal.focusRing : svc.brand, 1);
        SelectObject(hdc, fontUi_);
        SetTextColor(hdc, RGB(255, 255, 255));
        RECT btnRc = it->rc;
        draw::DrawTextCrisp(hdc, L"নম্বর কপি করুন", &btnRc,
                            DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      }
      const RECT qrCard{.left = s(448), .top = s(266), .right = s(604), .bottom = s(432)};
      draw::FillRoundRect(hdc, qrCard, s(10), RGB(255, 255, 255), pal.subtleBorder, 1);
      int qrCaptionTop = qrCard.bottom - s(28);
      {
        const auto modules = qr::QrVersion2Encoder::Encode(draw::WideToUtf8(kDonateNumber));
        const int totalUnits = qr::QrVersion2Encoder::kSize + 4;
        const int cellPx = std::max(1, s(140) / totalUnits);
        const int gridPx = totalUnits * cellPx;
        // QR + caption are one block, centred in the card both
        // ways (owner 2026-12-28: QR was stuck to the card top
        // with empty space underneath).
        const int captionH = s(24);
        const int blockH = gridPx + s(8) + captionH;
        const int gridX = qrCard.left + ((qrCard.right - qrCard.left) - gridPx) / 2;
        const int gridY = qrCard.top + ((qrCard.bottom - qrCard.top) - blockH) / 2;
        HBRUSH blackBr = CreateSolidBrush(RGB(0, 0, 0));
        for (int y = 0; y < qr::QrVersion2Encoder::kSize; ++y) {
          for (int x = 0; x < qr::QrVersion2Encoder::kSize; ++x) {
            if (modules[static_cast<size_t>(y * qr::QrVersion2Encoder::kSize + x)] != 0) {
              RECT cell{.left = gridX + (x + 2) * cellPx,
                        .top = gridY + (y + 2) * cellPx,
                        .right = gridX + (x + 3) * cellPx,
                        .bottom = gridY + (y + 3) * cellPx};
              FillRect(hdc, &cell, blackBr);
            }
          }
        }
        DeleteObject(blackBr);
        qrCaptionTop = gridY + gridPx + s(8);
      }
      SelectObject(hdc, fontSmall_);
      SetTextColor(hdc, RGB(30, 30, 30));
      // Caption rect inset inside the card with an ellipsis guard:
      // the old full-card rect let the longer English caption run
      // past both card edges and hard-clip (owner PC 2026-12-28).
      RECT qrCapRc{.left = qrCard.left + s(8),
                   .top = qrCaptionTop,
                   .right = qrCard.right - s(8),
                   .bottom = qrCaptionTop + s(24)};
      draw::DrawTextCrisp(hdc, L"QR scan করে নম্বর নিন", &qrCapRc,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      const int cardW = s(144);
      const int cardGap = s(8);
      const wchar_t *stepTitles[3] = {L"১. পছন্দ করুন", L"২. নম্বর কপি করুন", L"৩. টাকা পাঠান"};
      const wchar_t *stepBodies[3] = {L"আপনি পছন্দের মাধ্যমটি বেছে নিন",
                                      L"কপি বোতামে click করে নম্বরটি কপি করুন",
                                      L"আপনার bKash / Nagad / Rocket app থেকে Send Money করুন"};
      for (int i = 0; i < 3; ++i) {
        const int stepX = col1 + i * (cardW + cardGap);
        SelectObject(hdc, fontUi_);
        SetTextColor(hdc, pal.textPrimary);
        RECT stepTitleRc{.left = stepX, .top = s(456), .right = stepX + cardW, .bottom = s(480)};
        draw::DrawTextCrisp(hdc, stepTitles[i], &stepTitleRc,
                            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(hdc, fontSmall_);
        SetTextColor(hdc, pal.textSecondary);
        RECT stepBodyRc{.left = stepX, .top = s(482), .right = stepX + cardW, .bottom = s(544)};
        draw::DrawTextCrisp(hdc, stepBodies[i], &stepBodyRc,
                            DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
      }
      SelectObject(hdc, fontUi_);
      SetTextColor(hdc, pal.accent);
      RECT thanksRc{.left = col1, .top = s(548), .right = contentRight, .bottom = s(578)};
      draw::DrawTextCrisp(hdc, L"আপনার উদারতার জন্য আপনাকে আন্তরিক ধন্যবাদ।", &thanksRc,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    // Bottom Save / Cancel buttons
    auto drawBtn = [&](int zoneId, const wchar_t *label) {
      const auto it = std::find_if(zones_.begin(), zones_.end(),
                                   [zoneId](const ClickZone &z) { return z.id == zoneId; });
      if (it == zones_.end())
        return;
      const bool primary = zoneId == Z_BTN_SAVE;
      const COLORREF bg = primary                      ? pal.accent
                          : (pressedZoneId_ == zoneId) ? pal.surfaceActive
                          : (hoverZoneId_ == zoneId)   ? pal.surfaceHover
                                                       : pal.surfaceBg;
      const COLORREF bd = primary && (hoverZoneId_ == zoneId || pressedZoneId_ == zoneId)
                              ? pal.focusRing
                          : primary ? pal.accent
                                    : pal.border;
      draw::FillRoundRect(hdc, it->rc, s(tokens::kRadiusControl), bg, bd, 1);
      SetTextColor(hdc, primary ? pal.accentText : pal.textPrimary);
      RECT tr = it->rc;
      draw::DrawTextCrisp(hdc, label, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    };
    drawBtn(Z_BTN_SAVE, L"সংরক্ষণ");
    drawBtn(Z_BTN_CANCEL, L"বাতিল");

    // Keyboard focus ring (BUG-008): accent outline around the focused
    // virtual control, shown only for keyboard navigation.
    if (focusRingVisible_ && GetFocus() == hwnd) {
      const auto focusIt = std::find_if(zones_.begin(), zones_.end(), [this](const ClickZone &z) {
        return z.id == focusZoneId_;
      });
      if (focusIt != zones_.end()) {
        RECT ring = focusIt->rc;
        InflateRect(&ring, s(2), s(2));
        HPEN pen = CreatePen(PS_SOLID, std::max(1, s(2)), pal.focusRing);
        HGDIOBJ oldPen = SelectObject(hdc, pen);
        HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        RoundRect(hdc, ring.left, ring.top, ring.right, ring.bottom, s(8), s(8));
        SelectObject(hdc, oldBrush);
        SelectObject(hdc, oldPen);
        DeleteObject(pen);
      }
    }

    SelectObject(hdc, oldF);
  }
  EndPaint(hwnd, &ps);
}

LRESULT CALLBACK SettingsWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  SettingsWindow *self = nullptr;
  if (msg == WM_NCCREATE) {
    auto *cs = reinterpret_cast<CREATESTRUCTW *>(lParam);
    self = static_cast<SettingsWindow *>(cs->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
  } else {
    self = reinterpret_cast<SettingsWindow *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }
  if (!self)
    return DefWindowProcW(hwnd, msg, wParam, lParam);

  if (msg == WM_GETOBJECT) {
    // Live element source (BUG-006): the provider rebuilds this list
    // on every getter, so state never goes stale. The guard keeps a
    // provider that outlives the window from touching freed state.
    auto buildElements = [hwnd, self]() -> std::vector<AccessibilityElement> {
      if (!IsWindow(hwnd) ||
          reinterpret_cast<SettingsWindow *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA)) != self) {
        return {};
      }
      std::vector<AccessibilityElement> elements;
      elements.reserve(self->zones_.size());
      for (const auto &zone : self->zones_) {
        const wchar_t *name = L"সেটিংস নিয়ন্ত্রণ";
        CONTROLTYPEID type = UIA_ButtonControlTypeId;
        switch (zone.id) {
        case Z_CLOSE:
          name = L"সেটিংস বন্ধ করুন";
          break;
        case Z_TAB_GENERAL:
          name = L"সাধারণ ট্যাব";
          type = UIA_TabItemControlTypeId;
          break;
        case Z_TAB_INTERFACE:
          name = L"চেহারা ট্যাব";
          type = UIA_TabItemControlTypeId;
          break;
        case Z_TAB_TOPBAR:
          name = L"টপ বার ট্যাব";
          type = UIA_TabItemControlTypeId;
          break;
        case Z_TAB_INPUT:
          name = L"লেখা ট্যাব";
          type = UIA_TabItemControlTypeId;
          break;
        case Z_BTN_SAVE:
          name = L"সেটিংস সংরক্ষণ করুন";
          break;
        case Z_BTN_CANCEL:
          name = L"সেটিংস বাতিল করুন";
          break;
        case Z_UPDATE_DETAILS:
          name = L"সহজ বাংলায় হালনাগাদের বিবরণ";
          break;
        case Z_UPDATE_LATER:
          name = L"পরে মনে করাও";
          break;
        case Z_UPDATE_NOW:
          name = L"এখন হালনাগাদ করুন";
          break;
        case Z_CHK_REMEMBER_LAYOUT:
          name = L"শেষ লেআউট মনে রাখুন";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_START_WITH_WIN:
          name = L"Windows চালুর সঙ্গে শুরু করুন";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_DD_START_AS:
          name = L"শুরুতে থাকবে";
          type = UIA_ComboBoxControlTypeId;
          break;
        case Z_BTN_TASKBAR_SETTINGS:
          name = L"Windows টাস্কবার সেটিংস খুলুন";
          break;
        case Z_CHK_HIDE_INDICATOR:
          name = L"টাস্কবারের ভাষা চিহ্ন লুকান, সব ভাষায় প্রভাব পড়বে";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_DD_THEME:
          name = L"অ্যাপের থিম";
          type = UIA_ComboBoxControlTypeId;
          break;
        case Z_CHK_SHOW_CAND:
          name = L"পরামর্শ বাক্স দেখান";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_NEXT_WORD:
          name = L"পরের শব্দের পরামর্শ চালু করুন";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_DD_ORIENTATION:
          name = L"পরামর্শ বাক্সের দিক";
          type = UIA_ComboBoxControlTypeId;
          break;
        case Z_CHK_FIXED_HEIGHT:
          name = L"উচ্চতা স্থির রাখুন";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_OS_BANGLA_FONT:
          name = L"Windows-এর বাংলা ফন্ট ব্যবহার করুন";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_SLIDING_EFFECT:
          name = L"স্লাইডিং চলন চালু করুন";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_FOLLOW_MOUSE:
          name = L"মাউস অনুসরণ করুন";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_REMEMBER_TOPBAR:
          name = L"টপ বারের অবস্থান মনে রাখুন";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_IDLE_DIM:
          name = L"নিষ্ক্রিয় থাকলে ঝাপসা করুন";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_SLIDER_OPACITY:
          name = L"নিষ্ক্রিয় অবস্থার স্বচ্ছতা";
          type = UIA_SliderControlTypeId;
          break;
        case Z_SLIDER_TIME:
          name = L"নিষ্ক্রিয় সময়";
          type = UIA_SliderControlTypeId;
          break;
        case Z_DD_SHORTCUT:
          name = L"লেআউট বদলের শর্টকাট";
          type = UIA_ComboBoxControlTypeId;
          break;
        case Z_CHK_DISABLE_ENC_SC:
          name = L"এনকোডিং শর্টকাট বন্ধ রাখুন";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_NUMPAD_BN:
          name = L"নামপ্যাডে বাংলা সংখ্যা";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_LOCALE_BNBD:
          name = L"ভাষা বাংলা (বাংলাদেশ) করুন";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_IGNORE_CAPS:
          name = L"বাংলা লেআউটে Caps Lock উপেক্ষা করুন";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_NUM_SELECT:
          name = L"সংখ্যা চাবিতে পরামর্শ বাছুন";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_TAB_HELP:
          name = L"সাহায্য ট্যাব";
          type = UIA_TabItemControlTypeId;
          break;
        case Z_TAB_DONATE:
          name = L"দান করুন ট্যাব";
          type = UIA_TabItemControlTypeId;
          break;
        case Z_DD_DEFAULT_LAYOUT:
          name = L"শুরুর লেআউট";
          type = UIA_ComboBoxControlTypeId;
          break;
        case Z_DD_CANDIDATE_COUNT:
          name = L"পরামর্শের সংখ্যা";
          type = UIA_ComboBoxControlTypeId;
          break;
        case Z_DD_OSK_SIZE:
          name = L"অন-স্ক্রিন কীবোর্ডের মাপ";
          type = UIA_ComboBoxControlTypeId;
          break;
        case Z_CHK_SUGGESTION:
          name = L"পরামর্শের শব্দ";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_AUTOCORRECT:
          name = L"স্বয়ংশুদ্ধি";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_LARGE_TEXT:
          name = L"বড় লেখা";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_REDUCE_ANIMATION:
          name = L"নড়াচড়া কমান";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_CHK_TOPBAR_VISIBLE:
          name = L"টপ বার দেখান";
          type = UIA_CheckBoxControlTypeId;
          break;
        case Z_BTN_WELCOME:
          name = L"স্বাগত আবার দেখান";
          break;
        case Z_BTN_RESET:
          name = L"সেটিংস রিসেট করুন";
          break;
        case Z_BTN_EXPORT:
          name = L"সেটিংস রপ্তানি করুন";
          break;
        case Z_BTN_IMPORT:
          name = L"সেটিংস আমদানি করুন";
          break;
        case Z_BTN_LEARNT_VIEW:
          name = L"শেখা শব্দ দেখুন";
          break;
        case Z_BTN_LEARNT_CLEAR:
          name = L"শেখা শব্দ মুছুন";
          break;
        case Z_BTN_HELP_BUG:
          name = L"সমস্যা জানান";
          break;
        case Z_BTN_HELP_CONTACT:
          name = L"যোগাযোগ";
          break;
        case Z_BTN_HELP_HELP:
          name = L"সাহায্য";
          break;
        case Z_BTN_HELP_PRIVACY:
          name = L"গোপনীয়তা";
          break;
        case Z_BTN_HELP_ABOUT:
          name = L"পরিচিতি";
          break;
        case Z_BTN_HELP_COPY:
          name = L"সমস্যার বিবরণ কপি করুন";
          break;
        case Z_BTN_HELP_EMAIL:
          name = L"ইমেইল অ্যাপ খুলুন";
          break;
        case Z_BTN_HELP_GUIDE:
          name = L"গাইড PDF খুলুন";
          break;
        case Z_TAB_DONATE_BKASH:
          name = L"bKash ট্যাব";
          type = UIA_TabItemControlTypeId;
          break;
        case Z_TAB_DONATE_NAGAD:
          name = L"Nagad ট্যাব";
          type = UIA_TabItemControlTypeId;
          break;
        case Z_TAB_DONATE_ROCKET:
          name = L"Rocket ট্যাব";
          type = UIA_TabItemControlTypeId;
          break;
        case Z_BTN_HELP_DONATE:
          name = L"দান করুন (bKash)";
          break;
        case Z_BTN_HELP_DONATE_NAGAD:
          name = L"দান করুন (Nagad)";
          break;
        case Z_BTN_HELP_DONATE_ROCKET:
          name = L"দান করুন (Rocket)";
          break;
        default:
          break;
        }
        AccessibilityElement element{
            .id = zone.id, .name = name, .bounds = zone.rc, .controlType = type};
        element.enabled = !self->IsZoneDisabled(zone.id);
        element.keyboardFocusable = element.enabled;
        element.hasKeyboardFocus = zone.id == self->focusZoneId_;
        // Expose the real draft state through the pattern that matches the
        // control type, so assistive technology can read (and change) it
        // instead of only seeing a named rectangle.
        switch (zone.id) {
        case Z_TAB_GENERAL:
        case Z_TAB_INTERFACE:
        case Z_TAB_TOPBAR:
        case Z_TAB_INPUT:
        case Z_TAB_HELP:
        case Z_TAB_DONATE:
          element.selectable = true;
          element.isSelected = static_cast<int>(self->activeTab_) == zone.id - Z_TAB_GENERAL;
          break;
        case Z_CHK_REMEMBER_LAYOUT:
          element.toggleable = true;
          element.toggleState = self->draft_.rememberLastLayout;
          break;
        case Z_CHK_START_WITH_WIN:
          element.toggleable = true;
          element.toggleState = self->draftAutoStart_;
          break;
        case Z_CHK_HIDE_INDICATOR:
          element.toggleable = true;
          element.toggleState = self->draft_.hideLanguageIndicator;
          break;
        case Z_CHK_SHOW_CAND:
          element.toggleable = true;
          element.toggleState = self->draft_.showCandidateWindow;
          break;
        case Z_CHK_NEXT_WORD:
          element.toggleable = true;
          element.toggleState = self->draft_.nextWordPrediction;
          break;
        case Z_CHK_FIXED_HEIGHT:
          element.toggleable = true;
          element.toggleState = self->draft_.fixedHeight;
          break;
        case Z_CHK_OS_BANGLA_FONT:
          element.toggleable = true;
          element.toggleState = self->draft_.useOsDefaultBanglaFont;
          break;
        case Z_CHK_SLIDING_EFFECT:
          element.toggleable = true;
          element.toggleState = self->draft_.enableSlidingEffect;
          break;
        case Z_CHK_FOLLOW_MOUSE:
          element.toggleable = true;
          element.toggleState = self->draft_.followMousePointer;
          break;
        case Z_CHK_REMEMBER_TOPBAR:
          element.toggleable = true;
          element.toggleState = self->draft_.rememberTopbarPosition;
          break;
        case Z_CHK_IDLE_DIM:
          element.toggleable = true;
          element.toggleState = self->draft_.enableIdleDimming;
          break;
        case Z_CHK_DISABLE_ENC_SC:
          element.toggleable = true;
          element.toggleState = self->draft_.disableEncodingShortcut;
          break;
        case Z_CHK_NUMPAD_BN:
          element.toggleable = true;
          element.toggleState = self->draft_.mapNumpadToBanglaNumbers;
          break;
        case Z_CHK_LOCALE_BNBD:
          element.toggleable = true;
          element.toggleState = self->draft_.changeLocaleToBnBD;
          break;
        case Z_CHK_IGNORE_CAPS:
          element.toggleable = true;
          element.toggleState = self->draft_.ignoreCapsLock;
          break;
        case Z_CHK_NUM_SELECT:
          element.toggleable = true;
          element.toggleState = self->draft_.selectCandidateWithNumbers;
          break;
        case Z_CHK_SUGGESTION:
          element.toggleable = true;
          element.toggleState = self->draft_.suggestionCandidates;
          break;
        case Z_CHK_AUTOCORRECT:
          element.toggleable = true;
          element.toggleState = self->draft_.phoneticAutoCorrect;
          break;
        case Z_CHK_LARGE_TEXT:
          element.toggleable = true;
          element.toggleState = self->draft_.largeText;
          break;
        case Z_CHK_REDUCE_ANIMATION:
          element.toggleable = true;
          element.toggleState = self->draft_.reduceAnimation;
          break;
        case Z_CHK_TOPBAR_VISIBLE:
          element.toggleable = true;
          element.toggleState = self->draft_.topbarVisible;
          break;
        case Z_DD_DEFAULT_LAYOUT:
        case Z_DD_CANDIDATE_COUNT:
        case Z_DD_OSK_SIZE:
          element.expandable = true;
          element.expandState = self->openDropdownId_ == zone.id ? ExpandCollapseState_Expanded
                                                                 : ExpandCollapseState_Collapsed;
          break;
        case Z_DD_START_AS:
          element.expandable = true;
          element.expandState = self->openDropdownId_ == zone.id ? ExpandCollapseState_Expanded
                                                                 : ExpandCollapseState_Collapsed;
          element.name += std::wstring(L": ") + BanglaStartAsLabel(self->draft_.startAs);
          break;
        case Z_DD_THEME:
          element.expandable = true;
          element.expandState = self->openDropdownId_ == zone.id ? ExpandCollapseState_Expanded
                                                                 : ExpandCollapseState_Collapsed;
          element.name += std::wstring(L": ") + BanglaThemeLabel(self->draft_.theme);
          break;
        case Z_DD_ORIENTATION:
          element.expandable = true;
          element.expandState = self->openDropdownId_ == zone.id ? ExpandCollapseState_Expanded
                                                                 : ExpandCollapseState_Collapsed;
          element.name += std::wstring(L": ") + BanglaOrientationLabel(self->draft_.orientation);
          break;
        case Z_DD_SHORTCUT:
          element.expandable = true;
          element.expandState = self->openDropdownId_ == zone.id ? ExpandCollapseState_Expanded
                                                                 : ExpandCollapseState_Collapsed;
          element.name +=
              L": " +
              draw::Utf8ToWide(suborno::engine::ShortcutDisplayName(self->draft_.layoutShortcut));
          break;
        case Z_SLIDER_OPACITY:
          element.rangeValue = self->draft_.idleOpacityPercent;
          element.rangeMinimum = 10;
          element.rangeMaximum = 100;
          element.rangeSmallChange = 1;
          element.rangeLargeChange = 10;
          break;
        case Z_SLIDER_TIME:
          element.rangeValue = self->draft_.idleTimeSeconds;
          element.rangeMinimum = 1;
          element.rangeMaximum = 60;
          element.rangeSmallChange = 1;
          element.rangeLargeChange = 5;
          break;
        default:
          break;
        }
        elements.push_back(std::move(element));
      }
      return elements;
    };
    LRESULT result = 0;
    if (HandleAccessibilityGetObject(hwnd, wParam, lParam, L"Suborno Settings", buildElements,
                                     result)) {
      return result;
    }
  }

  switch (msg) {
  case WM_ERASEBKGND:
    return 1;
  case WM_DPICHANGED:
    self->OnDpiChanged(HIWORD(wParam), reinterpret_cast<const RECT *>(lParam));
    return 0;
  case WM_DISPLAYCHANGE:
    // Monitor unplugged/resolution changed: if the window no longer
    // fits any work area, pull it back instead of leaving it lost.
    self->EnsureVisibleOnWorkArea();
    return 0;
  case WM_CAPTURECHANGED:
    // Capture was taken away (Alt+Tab, another window, system dialog):
    // the matching WM_LBUTTONUP will never arrive here, so end any
    // drag/slider/pressed state now instead of sticking to the mouse.
    // Hover clears too when another window took capture; this window's
    // own ReleaseCapture reports no new capture window (lParam null)
    // and the mouse is still over the zone, so hover must survive
    // that re-entry. No ReleaseCapture here: capture is already gone.
    if (reinterpret_cast<HWND>(lParam) != hwnd) {
      const bool hoverStale = lParam != 0;
      self->CancelDragState(hoverStale);
    }
    return 0;
  case WM_CANCELMODE:
    self->CancelDragState();
    return 0;
  case WM_ACTIVATE:
    // Focus loss without a press (Alt+Tab or clicking another app
    // while merely hovering) delivers no capture change, button-up or
    // mouse-leave while the other window covers this one, so pressed/
    // hover would stay painted on the inactive window and greet the
    // user on return. Deactivation ends that look (and any drag);
    // activation itself changes nothing.
    if (LOWORD(wParam) == WA_INACTIVE) {
      self->CancelDragState();
      return 0;
    }
    // Activation falls through: DefWindowProc sets keyboard focus to
    // the newly active window, which Tab/Escape handling relies on
    // after Alt+Tab back or a title-bar click.
    break;
  case WM_MOUSEMOVE:
    self->OnMouseMove(
        {.x = static_cast<short>(LOWORD(lParam)), .y = static_cast<short>(HIWORD(lParam))});
    return 0;
  case WM_MOUSELEAVE:
    if (self->hoverZoneId_ != 0 || self->pressedZoneId_ != 0) {
      self->hoverZoneId_ = 0;
      self->pressedZoneId_ = 0;
      InvalidateRect(hwnd, nullptr, FALSE);
    }
    return 0;
  case WM_LBUTTONDOWN:
    self->OnLButtonDown(
        {.x = static_cast<short>(LOWORD(lParam)), .y = static_cast<short>(HIWORD(lParam))});
    return 0;
  case WM_LBUTTONUP:
    self->OnLButtonUp(
        {.x = static_cast<short>(LOWORD(lParam)), .y = static_cast<short>(HIWORD(lParam))});
    return 0;
  case WM_KEYDOWN:
    if (self->OnKeyDown(wParam)) {
      return 0;
    }
    break;
  case WM_SETFOCUS:
  case WM_KILLFOCUS:
    InvalidateRect(hwnd, nullptr, FALSE);
    return 0;
  case kAccessibilitySetFocusMessage:
    self->SetFocusZone(static_cast<int>(wParam), true);
    return 0;
  case WM_CLOSE:
    self->HideDiscardingDraft();
    return 0;
  case WM_PAINT:
    self->OnPaint(hwnd);
    return 0;
  default:
    break;
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace suborno::app
