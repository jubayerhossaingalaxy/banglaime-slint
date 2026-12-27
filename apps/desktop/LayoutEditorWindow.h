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

#include "../../src/core/phonetic/ImeEngine.h"
#include "AppController.h"

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace suborno::app {

class LayoutEditorWindow {
public:
  LayoutEditorWindow(HINSTANCE hInst, IAppController *controller);
  ~LayoutEditorWindow();

  void Show(const suborno::engine::SettingsState &st);
  void Destroy();
  void RefreshTheme(suborno::engine::ThemeId theme);
  HWND Hwnd() const noexcept {
    return hwnd_;
  }

private:
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
  void OnPaint(HWND hwnd);
  void RebuildFonts();
  void LoadEngineAndRules();
  void SaveCustomRule();
  // B37: the rules list shows the user's own rules (per-user dictionary
  // entries that differ from the shipped baseline) with a delete action
  // per row; both share the save path's snapshot/persist helpers.
  void DeleteCustomRule(int index);
  RECT RuleScrollThumbRect() const;
  void ClampRuleScroll();
  void RefreshCustomRules();
  bool LoadDictionarySnapshot(std::unordered_map<std::string, std::string> &entries,
                              std::wstring *error);
  std::wstring PersistCustomDictionary(const std::unordered_map<std::string, std::string> &entries,
                                       bool &revisionPublished,
                                       const std::string *verifyKey = nullptr,
                                       const std::string *verifyVal = nullptr);
  void UpdateLivePreview();
  // Keyboard focus model (BUG-008), following SettingsWindow: layout
  // pills, the three native edit controls, Add Rule, Set Active
  // Layout, and Close form one Tab order (ids match the accessibility
  // element ids). Native edits keep real focus and their caret;
  // virtual controls get a visible focus ring and Enter/Space
  // activation through the same path as a mouse click.
  void SetFocusId(int id, bool keyboard);
  void MoveFocus(int direction);
  void ActivateId(int id);
  bool OnKeyDown(WPARAM key);
  RECT FocusRect(int id) const;
  static LRESULT CALLBACK EditSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                           UINT_PTR subclassId, DWORD_PTR refData);

  HINSTANCE hInst_ = nullptr;
  IAppController *controller_ = nullptr;
  HWND hwnd_ = nullptr;
  HWND edtInput_ = nullptr;
  HWND lblRuleKey_ = nullptr;
  HWND edtRuleKey_ = nullptr;
  HWND lblRuleVal_ = nullptr;
  HWND edtRuleVal_ = nullptr;
  HBRUSH ctrlBgBrush_ = nullptr;

  UINT dpi_ = 96;
  int width_ = 560;
  int height_ = 640;

  HFONT fontTitle_ = nullptr;
  HFONT fontUi_ = nullptr;
  HFONT fontBangla_ = nullptr;

  suborno::engine::SettingsState settings_;
  suborno::engine::ImeEngine engine_;
  std::wstring livePreview_;
  std::wstring statusText_;
  // B37: the user's own rules (key, replacement), sorted case-insensitively.
  std::vector<std::pair<std::wstring, std::wstring>> customRules_;
  int selectedRule_ = -1;
  // Rules list scroll offset (first visible rule); every
  // user-defined rule is reachable by wheel/scrollbar/keys.
  int ruleScroll_ = 0;
  bool draggingRuleScroll_ = false;
  int ruleScrollDragStartY_ = 0;
  int ruleScrollDragStart_ = 0;

  RECT rcClose_{};
  RECT rcLayoutPills_[4]{};
  RECT rcAddRuleBtn_{};
  RECT rcUseLayoutBtn_{};
  RECT rcRulePanel_{};
  RECT rcRuleRow_[4]{};
  RECT rcRuleDelete_[4]{};
  int hoverId_ = 0; // 1 close, 10..13 pills, 20 add rule, 21 set active,
                    // 50..53 rule rows, 60..63 per-row delete (B37)
  int pressedId_ = 0;
  int focusId_ = 30; // accessibility id of the focused control
  bool focusRingVisible_ = false;
  bool dragging_ = false;
  POINT dragStartCursor_{};
  POINT dragStartWin_{};
};

} // namespace suborno::app
