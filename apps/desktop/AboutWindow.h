// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Suborno IME Authors

#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "../../src/core/common/Types.h"
#include <string>

namespace suborno::app {

// B18: About and the license viewer are one window. The About view and the
// two license document views (GPL text, open-source notices) are states of
// the same popup, so at most one window and one close button exist; the
// document views add a back button instead of stacking a second window.
class AboutWindow {
public:
  explicit AboutWindow(HINSTANCE hInst);
  ~AboutWindow();

  void Show(suborno::engine::ThemeId theme, bool openLicenseDirectly = false);
  void Destroy();
  void RefreshTheme(suborno::engine::ThemeId theme);
  HWND Hwnd() const noexcept {
    return hwnd_;
  }

private:
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

  void OnPaint(HWND hwnd);
  void RebuildFonts();
  void ApplyLayout();
  // Keyboard focus model (BUG-008), same pattern as Settings: the virtual
  // buttons are in a Tab order with a visible focus ring and Enter/Space
  // activation. Ids: 1 close, 5 back,
  // 6 document edit (focus goes to the caret, no ring).
  void Activate(int id);
  void SetFocusId(int id, bool keyboard);
  bool OnKeyDown(WPARAM key);
  void SetDocView(int which);
  void ShowAboutView();
  void RefreshDocBrush();
  std::wstring LoadLicenseFileText(bool openSourceNotice) const;

  HINSTANCE hInst_ = nullptr;
  HWND hwnd_ = nullptr;
  HWND hwndDocEdit_ = nullptr;
  HBRUSH docBgBrush_ = nullptr;
  UINT dpi_ = 96;
  int width_ = 600;
  int height_ = 460;

  HFONT fontTitle_ = nullptr;
  HFONT fontBig_ = nullptr;
  HFONT fontBody_ = nullptr;
  HFONT fontSmall_ = nullptr;
  HFONT viewerFont_ = nullptr;

  suborno::engine::ThemeId theme_ = suborno::engine::ThemeId::Default;
  // 0 = about view, 1 = GPL document, 2 = open-source notices document.
  int view_ = 0;
  std::wstring viewerTitle_;
  std::wstring viewerBody_;
  RECT rcClose_{};
  RECT rcBackBtn_{};
  RECT rcDocArea_{};
  int hoverId_ = 0; // same ids as the focus model
  int focusId_ = 1; // Close is the only About-view button
  bool focusRingVisible_ = false;
  bool dragging_ = false;
  POINT dragStartCursor_{};
  POINT dragStartWin_{};
};

} // namespace suborno::app
