// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Suborno IME Authors

#include "AboutWindow.h"
#include "AccessibilityProvider.h"
#include "Theme.h"
#include "ThemeDraw.h"
#include "tsf/Define.h"
#include "tsf/Globals.h"

#include <commctrl.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace suborno::app {

namespace {
constexpr wchar_t kAboutClassName[] = L"SubornoModernAboutWindow";
// B18: About and the license documents are views of this single popup, so
// the separate SubornoLicenseViewerWindow class no longer exists and no
// second window can stack over About.
constexpr int kAboutLogicalWidth = 600;
constexpr int kAboutLogicalHeight = 500;
// Sent by the document edit's subclass so Escape returns to the About view
// instead of hiding the whole window.
constexpr UINT kAboutBackViewMessage = WM_APP + 0x51;

// The document edit is not inside a dialog, so no dialog manager routes Tab
// or Escape for it (BUG-008): Tab keeps focus on the caret instead of
// beeping or inserting, Escape walks back to the About view.
LRESULT CALLBACK DocEditSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                     UINT_PTR /*subclassId*/, DWORD_PTR /*refData*/) {
  if (msg == WM_KEYDOWN && wParam == VK_TAB) {
    return 0;
  }
  if (msg == WM_KEYDOWN && wParam == VK_ESCAPE) {
    SendMessageW(GetParent(hwnd), kAboutBackViewMessage, 0, 0);
    return 0;
  }
  if (msg == WM_NCDESTROY) {
    RemoveWindowSubclass(hwnd, DocEditSubclassProc, 1);
  }
  return DefSubclassProc(hwnd, msg, wParam, lParam);
}
} // namespace

AboutWindow::AboutWindow(HINSTANCE hInst) : hInst_(hInst) {}
AboutWindow::~AboutWindow() {
  Destroy();
}

void AboutWindow::RebuildFonts() {
  if (fontTitle_)
    DeleteObject(fontTitle_);
  if (fontBig_)
    DeleteObject(fontBig_);
  if (fontBody_)
    DeleteObject(fontBody_);
  if (fontSmall_)
    DeleteObject(fontSmall_);
  if (viewerFont_)
    DeleteObject(viewerFont_);
  fontTitle_ = draw::CreateUiFont(dpi_, 10, FW_SEMIBOLD, L"Segoe UI");
  fontBig_ = draw::CreateUiFont(dpi_, 20, FW_BOLD, L"Segoe UI");
  fontBody_ = draw::CreateUiFont(dpi_, 11, FW_MEDIUM, L"Nirmala UI");
  fontSmall_ = draw::CreateUiFont(dpi_, 10, FW_NORMAL, L"Nirmala UI");
  viewerFont_ = draw::CreateUiFont(dpi_, 10, FW_NORMAL, L"Segoe UI");
  if (hwndDocEdit_) {
    SendMessageW(hwndDocEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(viewerFont_), TRUE);
  }
}

void AboutWindow::RefreshDocBrush() {
  const auto &pal = suborno::tsf::GetThemePalette(theme_);
  if (docBgBrush_)
    DeleteObject(docBgBrush_);
  docBgBrush_ = CreateSolidBrush(pal.cardBg);
}

void AboutWindow::Show(suborno::engine::ThemeId theme, bool openLicenseDirectly) {
  theme_ = theme;
  RefreshDocBrush();

  if (openLicenseDirectly) {
    // LoadLicenseFileText(true) is the open-source notices document, not
    // the GPL. The direct license view must show the complete GPL text
    // from the packaged LICENSE file, exactly like the About button does.
    SetDocView(1);
  } else {
    view_ = 0;
    if (hwnd_) {
      SetWindowTextW(hwnd_, L"About Suborno");
    }
  }

  if (!hwnd_) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = AboutWindow::WndProc;
    wc.hInstance = hInst_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kAboutClassName;
    RegisterClassExW(&wc);

    hwnd_ = CreateWindowExW(WS_EX_APPWINDOW, kAboutClassName, L"About Suborno", WS_POPUP, 0, 0,
                            width_, height_, nullptr, nullptr, hInst_, this);
    if (!hwnd_)
      return;

    RECT wa{.left = 0,
            .top = 0,
            .right = GetSystemMetrics(SM_CXSCREEN),
            .bottom = GetSystemMetrics(SM_CYSCREEN)};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    // Cap the effective DPI so the fixed layout fits the work area
    // whole instead of centering an oversized window off-screen.
    dpi_ = draw::FitDpiForLogicalSize(GetDpiForWindow(hwnd_), kAboutLogicalWidth,
                                      kAboutLogicalHeight, wa);
    width_ = draw::DpiScale(kAboutLogicalWidth, dpi_);
    height_ = draw::DpiScale(kAboutLogicalHeight, dpi_);
    RebuildFonts();

    // The merged document edit lives inside this window (B18); it is
    // created hidden and only shown by the document views.
    hwndDocEdit_ = CreateWindowExW(0, L"EDIT", L"",
                                   WS_CHILD | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_READONLY |
                                       ES_AUTOVSCROLL,
                                   0, 0, 0, 0, hwnd_, nullptr, hInst_, nullptr);
    SendMessageW(hwndDocEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(viewerFont_), TRUE);
    SetWindowSubclass(hwndDocEdit_, DocEditSubclassProc, 1, 0);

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
  } else {
    // Existing window: a display change while hidden may have left it
    // lost or clipped, and WM_DISPLAYCHANGE delivery to a hidden
    // window is not something to rely on, so Show() is the recovery
    // point. Refit through the DPI path only when under 99% of the
    // rect lies inside the work areas; a still-visible position,
    // including a multi-monitor straddle, is left exactly where the
    // user put it. The DPI path moves with SWP_NOACTIVATE, so this
    // adds no focus change beyond Show()'s own foreground/focus.
    RECT current{};
    if (GetWindowRect(hwnd_, &current) && !draw::RectMostlyVisibleOnWorkAreas(current)) {
      WndProc(hwnd_, WM_DPICHANGED, MAKELPARAM(0, GetDpiForWindow(hwnd_)),
              reinterpret_cast<LPARAM>(&current));
    }
  }

  ApplyLayout();
  if (view_ != 0 && hwndDocEdit_) {
    SetWindowTextW(hwndDocEdit_, viewerBody_.c_str());
    ShowWindow(hwndDocEdit_, SW_SHOW);
    // SetDocView ran before the window existed on the direct-license
    // path, so the landmark title has to be applied again here.
    SetWindowTextW(hwnd_, viewerTitle_.c_str());
  }
  focusId_ = (view_ == 0) ? 1 : 6;
  focusRingVisible_ = false; // শুধু keyboard-এ ring
  // A press on Close hides on button-down, so its mouse-leave may
  // never arrive; never reopen with that hover still painted.
  hoverId_ = 0;
  ShowWindow(hwnd_, SW_SHOWNORMAL);
  SetForegroundWindow(hwnd_);
  if (view_ != 0 && hwndDocEdit_) {
    SetFocus(hwndDocEdit_);
  } else {
    SetFocus(hwnd_);
  }
  InvalidateRect(hwnd_, nullptr, FALSE);
}

void AboutWindow::ApplyLayout() {
  auto s = [this](int px) { return draw::DpiScale(px, dpi_); };
  rcClose_ = {.left = width_ - s(38), .top = s(6), .right = width_ - s(6), .bottom = s(38)};
  rcBackBtn_ = {.left = s(12), .top = s(8), .right = s(12) + s(100), .bottom = s(36)};
  rcDocArea_ = {.left = s(12), .top = s(44), .right = width_ - s(12), .bottom = height_ - s(12)};
  if (hwndDocEdit_) {
    // Keep a 1px gap so the themed border frame around the document card
    // stays visible behind the edit.
    const RECT inner{.left = rcDocArea_.left + s(1),
                     .top = rcDocArea_.top + s(1),
                     .right = rcDocArea_.right - s(1),
                     .bottom = rcDocArea_.bottom - s(1)};
    SetWindowPos(hwndDocEdit_, nullptr, inner.left, inner.top, inner.right - inner.left,
                 inner.bottom - inner.top, SWP_NOZORDER);
  }
}

void AboutWindow::Activate(int id) {
  switch (id) {
  case 1:
    // Release any press capture and clear hover before the hide: a
    // hidden window cannot rely on receiving the button-up.
    hoverId_ = 0;
    if (GetCapture() == hwnd_) {
      ReleaseCapture();
    }
    ShowWindow(hwnd_, SW_HIDE);
    break;
  case 5:
    ShowAboutView();
    SetFocus(hwnd_);
    break;
  case 6:
    // The document edit itself: focus lands on the caret, no ring.
    if (hwndDocEdit_) {
      SetFocus(hwndDocEdit_);
    }
    break;
  default:
    break;
  }
}

void AboutWindow::SetFocusId(int id, bool keyboard) {
  if (id < 1 || id > 6) {
    return;
  }
  focusId_ = id;
  if (id == 6) {
    // The edit shows a caret, not a ring.
    focusRingVisible_ = false;
    if (hwndDocEdit_) {
      SetFocus(hwndDocEdit_);
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
    return;
  }
  focusRingVisible_ = keyboard;
  InvalidateRect(hwnd_, nullptr, FALSE);
}

bool AboutWindow::OnKeyDown(WPARAM key) {
  if (view_ != 0) {
    if (key == VK_TAB) {
      // Tab order in a document view: back, document text, close.
      const int order[3] = {5, 6, 1};
      const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
      int index = 0;
      for (int i = 0; i < 3; ++i) {
        if (order[i] == focusId_) {
          index = i;
          break;
        }
      }
      index = (index + (shift ? 2 : 1)) % 3;
      SetFocusId(order[index], true);
      return true;
    }
    if (key == VK_ESCAPE) {
      // Escape in a document view walks back to About; a second Escape
      // (from the About view) hides the window.
      ShowAboutView();
      SetFocus(hwnd_);
      return true;
    }
    if (key == VK_RETURN || key == VK_SPACE) {
      Activate(focusId_ == 0 ? 5 : focusId_);
      return true;
    }
    return false;
  }

  if (key == VK_TAB) {
    // Tab order: Close only (no licence/credit buttons).
    const int order[1] = {1};
    const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    int index = 0;
    for (int i = 0; i < 1; ++i) {
      if (order[i] == focusId_) {
        index = i;
        break;
      }
    }
    index = (index + (shift ? 0 : 1)) % 1;
    SetFocusId(order[index], true);
    return true;
  }
  if (key == VK_ESCAPE) {
    ShowWindow(hwnd_, SW_HIDE);
    return true;
  }
  if (key == VK_RETURN || key == VK_SPACE) {
    Activate(focusId_);
    return true;
  }
  return false;
}

void AboutWindow::SetDocView(int which) {
  view_ = which;
  viewerTitle_ =
      (which == 2) ? std::wstring{L"আইনি নথি"} : std::wstring{L"GNU General Public License v3.0"};
  viewerBody_ = LoadLicenseFileText(which == 2);
  if (hwndDocEdit_) {
    SetWindowTextW(hwndDocEdit_, viewerBody_.c_str());
    ShowWindow(hwndDocEdit_, SW_SHOW);
  }
  if (hwnd_) {
    // The (never painted, WS_POPUP) window text doubles as the UIA and
    // audit landmark for the active view.
    SetWindowTextW(hwnd_, viewerTitle_.c_str());
  }
  focusId_ = 6;
  focusRingVisible_ = false;
  hoverId_ = 0;
  InvalidateRect(hwnd_, nullptr, FALSE);
}

void AboutWindow::ShowAboutView() {
  view_ = 0;
  if (hwndDocEdit_) {
    ShowWindow(hwndDocEdit_, SW_HIDE);
  }
  if (hwnd_) {
    SetWindowTextW(hwnd_, L"About Suborno");
  }
  focusId_ = 1; // close is the only About-view button
  focusRingVisible_ = false;
  hoverId_ = 0;
  InvalidateRect(hwnd_, nullptr, FALSE);
}

void AboutWindow::Destroy() {
  if (hwndDocEdit_) {
    DestroyWindow(hwndDocEdit_);
    hwndDocEdit_ = nullptr;
  }
  if (docBgBrush_) {
    DeleteObject(docBgBrush_);
    docBgBrush_ = nullptr;
  }
  if (hwnd_) {
    DestroyWindow(hwnd_);
    hwnd_ = nullptr;
  }
  if (fontTitle_) {
    DeleteObject(fontTitle_);
    fontTitle_ = nullptr;
  }
  if (fontBig_) {
    DeleteObject(fontBig_);
    fontBig_ = nullptr;
  }
  if (fontBody_) {
    DeleteObject(fontBody_);
    fontBody_ = nullptr;
  }
  if (fontSmall_) {
    DeleteObject(fontSmall_);
    fontSmall_ = nullptr;
  }
  if (viewerFont_) {
    DeleteObject(viewerFont_);
    viewerFont_ = nullptr;
  }
}

void AboutWindow::RefreshTheme(suborno::engine::ThemeId theme) {
  theme_ = theme;
  RefreshDocBrush();
  if (hwnd_ && IsWindowVisible(hwnd_)) {
    InvalidateRect(hwnd_, nullptr, FALSE);
  }
}

std::wstring AboutWindow::LoadLicenseFileText(bool openSourceNotice) const {
  const std::wstring modDir = suborno::tsf::GetModuleDirectory(hInst_);
  // The installer packages the upstream GPL text as {app}\\LICENSE (no
  // .md suffix). Keep the source-tree documentation path for attribution.
  const wchar_t *rel = openSourceNotice ? L"docs\\LICENSE_COMPLIANCE.md" : L"LICENSE";
  std::wstring paths[3] = {
      modDir + L"\\" + rel,
      modDir + L"\\..\\" + rel,
      modDir + L"\\..\\..\\" + rel,
  };
  for (const auto &p : paths) {
    std::ifstream in(std::filesystem::path(p), std::ios::binary);
    if (in.is_open()) {
      std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
      std::string crlf;
      crlf.reserve(raw.size() + 128);
      for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '\n' && (i == 0 || raw[i - 1] != '\r')) {
          crlf.push_back('\r');
        }
        crlf.push_back(raw[i]);
      }
      return draw::Utf8ToWide(crlf);
    }
  }

  if (openSourceNotice) {
    return L"SUBORNO IME — CREDITS & THIRD-PARTY NOTICES\r\n"
           L"===================================================\r\n\r\n"
           L"Suborno IME — Copyright © 2026 Jubayer Hossain.\r\n"
           L"Third-party components below remain under their respective licences.\r\n\r\n"
           L"1. BornoTSF / Borno Desktop (Reference Inspiration & Baseline Architecture)\r\n"
           L"   Author: Jayed Ahsan Saad — GNU GPL v3.0 or later\r\n\r\n"
           L"2. cppAvroPhonetic (Avro Phonetic Rule Logic)\r\n"
           L"   Copyright (C) 2014-2015 Muhammad Mominul Huque; based on Avro\r\n"
           L"   Phonetic by Dr. Mehdi Hasan Khan / OmicronLab\r\n"
           L"   License: GNU General Public License v3.0 or later (GPL-3.0-or-later)\r\n\r\n"
           L"3. Khipro (bn-khipro.mim layout specification)\r\n"
           L"   Copyright (C) 2024 rank_coder\r\n"
           L"   License: MIT License\r\n\r\n"
           L"4. borno-lite (legacy .kbl layouts and bundled images)\r\n"
           L"   Project: JayedAhsan/borno-lite\r\n"
           L"   License: GNU General Public License v3.0 (GPL-3.0)\r\n\r\n"
           L"5. Noto Sans Bengali (bundled font)\r\n"
           L"   Copyright 2022 The Noto Project Authors\r\n"
           L"   License: SIL Open Font License 1.1 (see licenses/NotoSansBengali-OFL.txt)\r\n\r\n"
           L"6. National (Jatiyo) & Probhat Fixed Layouts\r\n"
           L"   Pure C++23 deterministic table implementation.\r\n";
  }

  // Never substitute a short summary for the complete GPL text. The
  // packaged LICENSE file is the authoritative copy; show an explicit error
  // if packaging or installation omitted it so the failure is diagnosable.
  return L"Unable to load the complete GNU General Public License v3.0 text.\r\n"
         L"The installed LICENSE file could not be found or read.\r\n\r\n"
         L"Please repair or reinstall Suborno IME. The full license must be\r\n"
         L"available from the LICENSE file in the application installation folder.\r\n";
}

void AboutWindow::OnPaint(HWND hwnd) {
  PAINTSTRUCT ps{};
  HDC screenDc = BeginPaint(hwnd, &ps);
  RECT rc{};
  GetClientRect(hwnd, &rc);

  {
    draw::BufferedPaint bp(hwnd, screenDc, rc);
    HDC hdc = bp.Dc();
    const auto &pal = suborno::tsf::GetThemePalette(theme_);
    auto s = [this](int px) { return draw::DpiScale(px, dpi_); };

    draw::FillRoundRect(hdc, rc, s(10), pal.windowBg, pal.border, 1);
    SetBkMode(hdc, TRANSPARENT);

    if (view_ != 0) {
      // Document view: back button, document title, close, framed edit.
      HFONT oldDoc = static_cast<HFONT>(SelectObject(hdc, fontTitle_));
      SetTextColor(hdc, pal.textPrimary);
      draw::FillRoundRect(hdc, rcBackBtn_, s(6), (hoverId_ == 5) ? pal.surfaceHover : pal.surfaceBg,
                          pal.border, 1);
      draw::DrawTextCrisp(hdc, L"← পেছনে", &rcBackBtn_, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
      RECT titleRc{.left = rcBackBtn_.right + s(8),
                   .top = s(8),
                   .right = rcClose_.left - s(4),
                   .bottom = s(36)};
      draw::DrawTextCrisp(hdc, viewerTitle_.c_str(), &titleRc,
                          DT_CENTER | DT_END_ELLIPSIS | DT_VCENTER | DT_SINGLELINE);

      if (hoverId_ == 1) {
        draw::FillRoundRect(hdc, rcClose_, s(6), pal.surfaceHover, pal.surfaceHover, 0);
      }
      RECT xr = rcClose_;
      InflateRect(&xr, -s(10), -s(10));
      draw::DrawCrossIcon(hdc, xr, pal.textSecondary);

      // The read-only edit paints its own background (WM_CTLCOLOREDIT)
      // on top of this framed card.
      draw::FillRoundRect(hdc, rcDocArea_, s(6), pal.cardBg, pal.border, 1);
      SelectObject(hdc, oldDoc);
    } else {
      // Header: centred title + X (owner 2026-12-27: no update
      // button in About, everything centre-wise).
      HFONT oldF = static_cast<HFONT>(SelectObject(hdc, fontTitle_));
      SetTextColor(hdc, pal.textPrimary);
      RECT titleRc{.left = s(48), .top = s(8), .right = width_ - s(48), .bottom = s(38)};
      draw::DrawTextCrisp(hdc, L"সুবর্ণ সম্পর্কে", &titleRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

      if (hoverId_ == 1) {
        draw::FillRoundRect(hdc, rcClose_, s(6), pal.surfaceHover, pal.surfaceHover, 0);
      }
      RECT xr = rcClose_;
      InflateRect(&xr, -s(10), -s(10));
      draw::DrawCrossIcon(hdc, xr, pal.textSecondary);

      // Centred stack: logo, name, info — equal margin both sides.
      // Every info line is its own row on a fixed pitch (owner
      // 2026-12-27: more info, no overlap). The old single
      // multi-line block could spill past its box into the next
      // block, and the bottom ~116 DIP sat empty.
      const int logoLeft = (width_ - s(72)) / 2;
      RECT logoRc{.left = logoLeft, .top = s(64), .right = logoLeft + s(72), .bottom = s(136)};
      draw::DrawSubornoLogo(hdc, logoRc, true, pal);

      SelectObject(hdc, fontBig_);
      SetTextColor(hdc, pal.textPrimary);
      RECT nameRc{.left = s(24), .top = s(144), .right = width_ - s(24), .bottom = s(182)};
      draw::DrawTextCrisp(hdc, L"সুবর্ণ", &nameRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

      // One centred row: 26 DIP tall, vertically centred text, so
      // Bangla line height can never overlap the neighbouring row.
      auto drawInfoRow = [&](const std::wstring &text, int top) {
        RECT rc{.left = s(24), .top = s(top), .right = width_ - s(24), .bottom = s(top + 26)};
        draw::DrawTextCrisp(hdc, text.c_str(), &rc,
                            DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      };

      SelectObject(hdc, fontBody_);
      SetTextColor(hdc, pal.textPrimary);
      drawInfoRow(L"ভাষা আমার অধিকার, লেখা আমার শক্তি", 190);
      drawInfoRow(draw::UiLanguageEnglish()
                      ? std::wstring{L"Version "} + std::wstring{suborno::version::kStringW}
                      : std::wstring{L"সংস্করণ "} + std::wstring{suborno::version::kBanglaW},
                  218);
      drawInfoRow(L"কপিরাইট © ২০২৬ Jubayer Hossain", 246);
      drawInfoRow(L"যোগাযোগ: jubayerhossainbook@gmail.com", 274);
      drawInfoRow(L"Facebook: facebook.com/iamjubayerhossainpk", 302);

      // No extra emblem or latin brand line (owner 2026-12-27):
      // the red/green স logo above is the only logo, everywhere.

      SelectObject(hdc, fontSmall_);
      SetTextColor(hdc, pal.textSecondary);
      drawInfoRow(L"Avro · Khipro · National · Probhat — একবার বাছলেই সব অ্যাপে বাংলা", 344);
      drawInfoRow(L"স্মার্ট সাজেশন · অটোকারেক্ট · শেখা শব্দ মনে রাখে", 372);
      drawInfoRow(L"অফলাইনেই কাজ করে — আপনার লেখা আপনার PC-তেই থাকে", 400);
      drawInfoRow(L"Windows 10 ও 11-এর জন্য", 428);
      SelectObject(hdc, oldF);
    }

    // Keyboard focus ring (BUG-008): accent outline around the focused
    // virtual button, shown only for keyboard navigation. The document
    // edit (id 6) shows a caret instead.
    if (focusRingVisible_ && focusId_ != 6 && GetFocus() == hwnd) {
      RECT ring = focusId_ == 1 ? rcClose_ : rcBackBtn_;
      InflateRect(&ring, s(2), s(2));
      HPEN pen = CreatePen(PS_SOLID, std::max(1, s(2)), pal.accent);
      HGDIOBJ oldPen = SelectObject(hdc, pen);
      HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
      RoundRect(hdc, ring.left, ring.top, ring.right, ring.bottom, s(8), s(8));
      SelectObject(hdc, oldBrush);
      SelectObject(hdc, oldPen);
      DeleteObject(pen);
    }
  }
  EndPaint(hwnd, &ps);
}

LRESULT CALLBACK AboutWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  AboutWindow *self = nullptr;
  if (msg == WM_NCCREATE) {
    auto *cs = reinterpret_cast<CREATESTRUCTW *>(lParam);
    self = static_cast<AboutWindow *>(cs->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
  } else {
    self = reinterpret_cast<AboutWindow *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }
  if (!self)
    return DefWindowProcW(hwnd, msg, wParam, lParam);

  if (msg == WM_GETOBJECT) {
    // Live element source (BUG-006): rebuilt on every getter; the
    // guard keeps an outliving provider from touching freed state.
    // The exposed elements follow the active view (B18): the About
    // view exposes its close button, a document view exposes back,
    // title, document text and close.
    auto buildElements = [hwnd, self]() -> std::vector<AccessibilityElement> {
      if (!IsWindow(hwnd) ||
          reinterpret_cast<AboutWindow *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA)) != self) {
        return {};
      }
      std::vector<AccessibilityElement> elements;
      if (self->view_ == 0) {
        elements = {
            {.id = 1,
             .name = L"পরিচিতি বন্ধ করুন",
             .bounds = self->rcClose_,
             .controlType = UIA_ButtonControlTypeId},
        };
        // The close button is really in the window's Tab order (BUG-008).
        for (auto &element : elements) {
          element.keyboardFocusable = true;
          element.hasKeyboardFocus = element.id == self->focusId_;
        }
        return elements;
      }
      auto s = [self](int px) { return draw::DpiScale(px, self->dpi_); };
      const RECT docTitleRc{.left = self->rcBackBtn_.right + s(8),
                            .top = s(8),
                            .right = self->rcClose_.left - s(4),
                            .bottom = s(36)};
      elements = {
          {.id = 5,
           .name = L"নোটিশ থেকে পেছনে যান",
           .bounds = self->rcBackBtn_,
           .controlType = UIA_ButtonControlTypeId},
          {.id = 6101,
           .name = self->viewerTitle_,
           .bounds = docTitleRc,
           .controlType = UIA_TextControlTypeId},
          {.id = 6102,
           .name = self->viewerTitle_,
           .bounds = self->rcDocArea_,
           .controlType = UIA_EditControlTypeId,
           .enabled = true,
           .invoke = false,
           .hwnd = self->hwndDocEdit_,
           .labeledById = 6101},
          {.id = 1,
           .name = L"পরিচিতি বন্ধ করুন",
           .bounds = self->rcClose_,
           .controlType = UIA_ButtonControlTypeId},
      };
      elements[0].keyboardFocusable = true;
      elements[2].keyboardFocusable = true;
      elements[3].keyboardFocusable = true;
      elements[0].hasKeyboardFocus = self->focusId_ == 5;
      elements[2].hasKeyboardFocus = self->focusId_ == 6;
      elements[3].hasKeyboardFocus = self->focusId_ == 1;
      return elements;
    };
    LRESULT result = 0;
    if (HandleAccessibilityGetObject(hwnd, wParam, lParam,
                                     (self->view_ == 0) ? L"About Suborno" : L"আইনি নথি",
                                     buildElements, result)) {
      return result;
    }
  }

  switch (msg) {
  case WM_ERASEBKGND:
    return 1;
  case WM_CTLCOLOREDIT: {
    // The merged document edit paints on the theme card (B18).
    HDC hdc = reinterpret_cast<HDC>(wParam);
    const auto &pal = suborno::tsf::GetThemePalette(self->theme_);
    SetTextColor(hdc, pal.textPrimary);
    SetBkColor(hdc, pal.cardBg);
    return reinterpret_cast<LRESULT>(self->docBgBrush_);
  }
  case kAboutBackViewMessage:
    // Escape inside the document edit: back to the About view.
    self->ShowAboutView();
    SetFocus(hwnd);
    return 0;
  case WM_DPICHANGED: {
    // No early return on unchanged DPI: the suggested rect still has
    // to be applied, and dpi_ may hold a work-area-capped value below
    // the system DPI that a larger monitor now allows in full.
    const UINT newDpi = HIWORD(wParam);
    const auto *suggested = reinterpret_cast<const RECT *>(lParam);
    RECT current{};
    GetWindowRect(hwnd, &current);
    const RECT wa = draw::MonitorWorkAreaForRect((suggested != nullptr) ? *suggested : current);
    self->dpi_ = draw::FitDpiForLogicalSize((newDpi != 0) ? newDpi : self->dpi_, kAboutLogicalWidth,
                                            kAboutLogicalHeight, wa);
    self->width_ = draw::DpiScale(kAboutLogicalWidth, self->dpi_);
    self->height_ = draw::DpiScale(kAboutLogicalHeight, self->dpi_);
    self->RebuildFonts();
    const RECT rc = draw::DpiChangedWindowRect(hwnd, suggested, self->width_, self->height_);
    self->width_ = rc.right - rc.left;
    self->height_ = rc.bottom - rc.top;
    self->ApplyLayout();
    SetWindowPos(hwnd, nullptr, rc.left, rc.top, self->width_, self->height_,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    draw::ApplyRoundedWindowRegion(hwnd, draw::DpiScale(10, self->dpi_));
    InvalidateRect(hwnd, nullptr, FALSE);
    return 0;
  }
  case WM_DISPLAYCHANGE: {
    // Monitor unplugged/resolution changed: a window left lost or
    // clipped outside every work area is refit through the same path
    // as a DPI change (effective DPI re-capped, layout rescaled, rect
    // fitted into the nearest work area); a still-visible position,
    // including a multi-monitor straddle, is left exactly as placed.
    RECT current{};
    if (GetWindowRect(hwnd, &current) && !draw::RectMostlyVisibleOnWorkAreas(current)) {
      return WndProc(hwnd, WM_DPICHANGED, MAKELPARAM(0, GetDpiForWindow(hwnd)),
                     reinterpret_cast<LPARAM>(&current));
    }
    return 0;
  }
  case WM_CAPTURECHANGED:
    // Capture was taken away (Alt+Tab, another window, system dialog):
    // the matching WM_LBUTTONUP will never arrive here, so end the
    // title-bar drag now instead of sticking to the mouse. Hover
    // clears too when another window took capture; our own
    // ReleaseCapture in WM_LBUTTONUP reports no new capture window
    // (lParam null) and the mouse is still over the button, so hover
    // must survive that re-entry. No ReleaseCapture here: capture is
    // already gone.
    if (reinterpret_cast<HWND>(lParam) != hwnd) {
      self->dragging_ = false;
      if (lParam != 0 && self->hoverId_ != 0) {
        self->hoverId_ = 0;
        InvalidateRect(hwnd, nullptr, FALSE);
      }
    }
    return 0;
  case WM_CANCELMODE:
    self->dragging_ = false;
    if (self->hoverId_ != 0) {
      self->hoverId_ = 0;
      InvalidateRect(hwnd, nullptr, FALSE);
    }
    return 0;
  case WM_MOUSEMOVE: {
    if (self->dragging_) {
      POINT cur{};
      GetCursorPos(&cur);
      SetWindowPos(hwnd, nullptr, self->dragStartWin_.x + (cur.x - self->dragStartCursor_.x),
                   self->dragStartWin_.y + (cur.y - self->dragStartCursor_.y), 0, 0,
                   SWP_NOSIZE | SWP_NOZORDER);
      return 0;
    }
    POINT pt{.x = static_cast<short>(LOWORD(lParam)), .y = static_cast<short>(HIWORD(lParam))};
    int nh = 0;
    if (PtInRect(&self->rcClose_, pt)) {
      nh = 1;
    } else if (self->view_ != 0 && PtInRect(&self->rcBackBtn_, pt)) {
      nh = 5;
    }
    if (nh != self->hoverId_) {
      self->hoverId_ = nh;
      InvalidateRect(hwnd, nullptr, FALSE);
    }
    TRACKMOUSEEVENT tme{.cbSize = sizeof(TRACKMOUSEEVENT),
                        .dwFlags = TME_LEAVE,
                        .hwndTrack = hwnd,
                        .dwHoverTime = 0};
    TrackMouseEvent(&tme);
    return 0;
  }
  case WM_MOUSELEAVE:
    if (self->hoverId_ != 0) {
      self->hoverId_ = 0;
      InvalidateRect(hwnd, nullptr, FALSE);
    }
    return 0;
  case WM_LBUTTONDOWN: {
    POINT pt{.x = static_cast<short>(LOWORD(lParam)), .y = static_cast<short>(HIWORD(lParam))};
    int hitId = 0;
    if (self->view_ == 0) {
      hitId = PtInRect(&self->rcClose_, pt) ? 1 : 0;
    } else {
      hitId = PtInRect(&self->rcClose_, pt) ? 1 : PtInRect(&self->rcBackBtn_, pt) ? 5 : 0;
    }
    if (hitId != 0) {
      SetFocus(hwnd);
      self->SetFocusId(hitId, false);
      // Capture before activating (still on button-down, timing
      // unchanged) so the button-up reaches this window even when
      // released outside it or over a document view Activate may
      // switch to. Close releases capture again before hiding.
      // SetCapture does not move keyboard focus.
      SetCapture(hwnd);
      self->Activate(hitId);
      return 0;
    }
    if (pt.y <= draw::DpiScale(44, self->dpi_)) {
      self->dragging_ = true;
      GetCursorPos(&self->dragStartCursor_);
      RECT wr{};
      GetWindowRect(hwnd, &wr);
      self->dragStartWin_ = {.x = wr.left, .y = wr.top};
      SetCapture(hwnd);
    }
    return 0;
  }
  case WM_LBUTTONUP: {
    // Snapshot and clear before ReleaseCapture: it synchronously
    // sends WM_CAPTURECHANGED, whose reset must not eat this state.
    const bool wasDragging = self->dragging_;
    self->dragging_ = false;
    if (GetCapture() == hwnd) {
      ReleaseCapture();
    }
    if (wasDragging) {
      InvalidateRect(hwnd, nullptr, FALSE);
    }
    return 0;
  }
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
    self->SetFocusId(static_cast<int>(wParam), true);
    return 0;
  case WM_CLOSE:
    ShowWindow(hwnd, SW_HIDE);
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
