// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Suborno IME Authors

#include "LayoutEditorWindow.h"
#include "AccessibilityProvider.h"
#include "Theme.h"
#include "ThemeDraw.h"
#include "UiTokens.h"
#include "tsf/Globals.h"
#include "tsf/SettingsStore.h"

#include <algorithm>
#include <commctrl.h>
#include <cstdint>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <shlobj.h>
#include <sstream>
#include <system_error>
#include <utility>
#include <vector>

namespace suborno::app {

namespace {

constexpr wchar_t kLayoutEditorClassName[] = L"SubornoLayoutEditorWindow";
constexpr int kLayoutLogicalWidth = 560;
// B37: 640 logical px so the rules list (4 visible rows) fits below the
// add-rule section and above the bottom-anchored Set Active button.
constexpr int kLayoutLogicalHeight = 640;
constexpr int kRuleVisibleRows = 4;
constexpr int kRuleRowHeight = 34;
constexpr int kRuleRowPitch = 36;
constexpr int kRulePanelTop = 408;
constexpr int IDC_LE_TEST_INPUT = 6001;
constexpr int IDC_LE_RULE_KEY = 6002;
constexpr int IDC_LE_RULE_VAL = 6003;

const suborno::engine::LayoutId kLayoutIds[4] = {
    suborno::engine::LayoutId::AvroPhonetic,
    suborno::engine::LayoutId::Khipro,
    suborno::engine::LayoutId::National,
    suborno::engine::LayoutId::Probhat,
};

bool IncrementAutoCorrectDictionaryRevision(DWORD &revision) noexcept {
  HKEY key = nullptr;
  const LONG createResult =
      RegCreateKeyExW(HKEY_CURRENT_USER, SUBORNO_REG_KEY, 0, nullptr, REG_OPTION_NON_VOLATILE,
                      KEY_QUERY_VALUE | KEY_SET_VALUE, nullptr, &key, nullptr);
  if (createResult != ERROR_SUCCESS) {
    return false;
  }

  DWORD currentRevision = 0;
  DWORD valueType = 0;
  DWORD valueSize = sizeof(currentRevision);
  const LONG queryResult =
      RegQueryValueExW(key, L"AutoCorrectDictionaryRevision", nullptr, &valueType,
                       reinterpret_cast<BYTE *>(&currentRevision), &valueSize);
  if (queryResult != ERROR_SUCCESS && queryResult != ERROR_FILE_NOT_FOUND) {
    RegCloseKey(key);
    return false;
  }
  if (queryResult == ERROR_SUCCESS &&
      (valueType != REG_DWORD || valueSize != sizeof(currentRevision))) {
    RegCloseKey(key);
    return false;
  }

  revision = currentRevision == MAXDWORD ? 1u : currentRevision + 1u;
  const LONG writeResult =
      RegSetValueExW(key, L"AutoCorrectDictionaryRevision", 0, REG_DWORD,
                     reinterpret_cast<const BYTE *>(&revision), sizeof(revision));
  RegCloseKey(key);
  return writeResult == ERROR_SUCCESS;
}

} // namespace

LayoutEditorWindow::LayoutEditorWindow(HINSTANCE hInst, IAppController *controller)
    : hInst_(hInst), controller_(controller) {}

LayoutEditorWindow::~LayoutEditorWindow() {
  Destroy();
}

void LayoutEditorWindow::RebuildFonts() {
  if (fontTitle_)
    DeleteObject(fontTitle_);
  if (fontUi_)
    DeleteObject(fontUi_);
  if (fontBangla_)
    DeleteObject(fontBangla_);
  fontTitle_ = draw::CreateUiFont(dpi_, 10, FW_SEMIBOLD, L"Segoe UI");
  fontUi_ = draw::CreateUiFont(dpi_, 10, FW_NORMAL, L"Segoe UI");
  fontBangla_ = draw::CreateUiFont(dpi_, 13, FW_NORMAL, L"Nirmala UI");
}

void LayoutEditorWindow::LoadEngineAndRules() {
  std::wstring dictionaryPath =
      suborno::tsf::ResolveAssetPath(hInst_, L"dictionaries\\autocorrect.sbd");
  if (dictionaryPath.empty()) {
    // Migration only: a per-user ac.json from a pre-.sbd install is
    // read once here so its custom rules are not lost; the shipped
    // dictionary is autocorrect.sbd and saving removes the legacy
    // file. The TSF/OSK runtime never reads ac.json.
    dictionaryPath = suborno::tsf::ResolveAssetPath(hInst_, L"dictionaries\\ac.json");
  }
  if (!dictionaryPath.empty()) {
    engine_.LoadAutoCorrectDictionary(draw::WideToUtf8(dictionaryPath));
  }
  const std::wstring khiproPath = suborno::tsf::ResolveAssetPath(hInst_, L"layouts\\bn-khipro.mim");
  if (!khiproPath.empty()) {
    engine_.LoadKhiproSpec(draw::WideToUtf8(khiproPath));
  }
  engine_.SetSettings(settings_);
  RefreshCustomRules();
  UpdateLivePreview();
}

void LayoutEditorWindow::UpdateLivePreview() {
  if (!edtInput_)
    return;
  wchar_t buf[512] = {};
  GetWindowTextW(edtInput_, buf, ARRAYSIZE(buf));
  const std::string ascii = draw::WideToUtf8(buf);
  livePreview_ = draw::Utf8ToWide(engine_.ConvertString(ascii, true));
  if (hwnd_)
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void LayoutEditorWindow::SaveCustomRule() {
  const auto fail = [this](const wchar_t *message) {
    statusText_ = message;
    InvalidateRect(hwnd_, nullptr, FALSE);
  };

  // Read the full edit text dynamically. The previous fixed 128-wchar
  // buffers silently truncated longer input, so a different rule than the
  // user typed could be saved without any indication. Overlong input is
  // now rejected with an explicit message instead of being cut.
  constexpr int kMaxRuleChars = 512;
  const auto readEdit = [](HWND edit) {
    const int length = GetWindowTextLengthW(edit);
    std::wstring text(static_cast<size_t>(length) + 1U, L'\0');
    const int copied = GetWindowTextW(edit, text.data(), length + 1);
    text.resize(static_cast<size_t>(copied < 0 ? 0 : copied));
    return text;
  };
  const std::wstring keyWide = readEdit(edtRuleKey_);
  const std::wstring valWide = readEdit(edtRuleVal_);
  if (static_cast<int>(keyWide.size()) > kMaxRuleChars ||
      static_cast<int>(valWide.size()) > kMaxRuleChars) {
    fail(L"Rule is too long: Roman key and Bangla replacement must each be at most 512 "
         L"characters. Nothing was saved.");
    return;
  }

  std::wstring keyTrimmed = keyWide;
  const auto trimWide = [](std::wstring &s) {
    const auto first = s.find_first_not_of(L" \t\r\n");
    const auto last = s.find_last_not_of(L" \t\r\n");
    s = first == std::wstring::npos ? std::wstring{} : s.substr(first, last - first + 1);
  };
  trimWide(keyTrimmed);
  for (wchar_t &ch : keyTrimmed) {
    if (ch >= L'A' && ch <= L'Z') {
      ch = static_cast<wchar_t>(ch - L'A' + L'a');
    }
  }
  const bool romanOnly =
      !keyTrimmed.empty() &&
      keyTrimmed.find_first_not_of(
          L"abcdefghijklmnopqrstuvwxyz0123456789`-=[]\\;',./~!@#$%^&*()_+{}|:<>?") ==
          std::wstring::npos;
  if (!romanOnly) {
    fail(L"রোমান চাবিতে শুধু ইংরেজি অক্ষর ও চিহ্ন হবে, ফাঁকা জায়গা নয়।");
    return;
  }
  const std::string key = draw::WideToUtf8(keyTrimmed.c_str());
  std::wstring valTrimmed = valWide;
  trimWide(valTrimmed);
  const std::string val = draw::WideToUtf8(valTrimmed.c_str());

  if (key.empty() || val.empty()) {
    fail(L"রোমান চাবি ও বাংলা বদলি দুটোই লিখুন।");
    return;
  }

  // Build and validate the merged dictionary before replacing the user's file.
  // The old implementation mutated the live engine and truncated the target
  // directly, then showed "Saved" even when directory creation or writing failed.
  // B37: the snapshot/persist flow is shared with the rules-list delete
  // path (DeleteCustomRule); both keep the same guards and atomic
  // replacement semantics.
  std::unordered_map<std::string, std::string> mergedEntries;
  std::wstring snapshotError;
  if (!LoadDictionarySnapshot(mergedEntries, &snapshotError)) {
    fail(snapshotError.c_str());
    return;
  }
  // BUG-023: a duplicate Roman key updates the existing rule in
  // place (last value wins, no duplicate JSON keys). This update
  // behavior is the specification; the UI manifest and audit plan
  // say "update-duplicate-rule", not reject.
  mergedEntries[key] = val;

  bool revisionPublished = false;
  const std::wstring persistError =
      PersistCustomDictionary(mergedEntries, revisionPublished, &key, &val);
  if (!persistError.empty()) {
    fail(persistError.c_str());
    return;
  }

  // Publish the in-memory change only after the durable file replacement succeeds.
  engine_.Dictionary().SetEntry(key, val);
  SetWindowTextW(edtRuleKey_, L"");
  SetWindowTextW(edtRuleVal_, L"");
  suborno::tsf::SettingsStore::NotifySettingsChanged();

  // Recreate the active Suborno TSF instance so an updated rule is usable
  // immediately. The refresh helper leaves other input methods untouched.
  const HRESULT refreshResult = suborno::tsf::RefreshActiveSubornoProfile();
  if (!revisionPublished) {
    statusText_ = L"Saved custom rule, but Windows could not publish its reload revision. "
                  L"The active keyboard will retry using the file-change metadata.";
  } else if (FAILED(refreshResult)) {
    statusText_ = L"Saved custom rule, but the active Suborno keyboard could not refresh. "
                  L"Re-select Suborno to apply the change. HRESULT: " +
                  std::to_wstring(static_cast<long>(refreshResult));
  } else if (refreshResult == S_FALSE) {
    statusText_ = L"Saved custom auto-correct rule (" + keyWide + L" -> " + valWide +
                  L"). It will apply when Suborno is active.";
  } else {
    statusText_ =
        L"Saved and refreshed custom auto-correct rule (" + keyWide + L" -> " + valWide + L")";
  }
  RefreshCustomRules();
  UpdateLivePreview();
}

// Atomically writes entries as the per-user .sbd image, bumps the reload
// revision, and returns an empty string on success or a user-facing error.
// Shared by SaveCustomRule and DeleteCustomRule (B37).
std::wstring LayoutEditorWindow::PersistCustomDictionary(
    const std::unordered_map<std::string, std::string> &entries, bool &revisionPublished,
    const std::string *verifyKey, const std::string *verifyVal) {
  wchar_t appData[MAX_PATH] = {};
  if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, appData))) {
    return L"Unable to access the current user's application-data folder.";
  }
  const std::filesystem::path dictionaryDir =
      std::filesystem::path(appData) / L"Suborno" / L"dictionaries";
  std::error_code fsError;
  std::filesystem::create_directories(dictionaryDir, fsError);
  if (fsError || !std::filesystem::is_directory(dictionaryDir, fsError) || fsError) {
    return L"Unable to create the Suborno dictionary folder. Check folder permissions.";
  }

  // Persist as the sorted .sbd image the TSF runtime memory-maps.
  // The per-user copy wins over the installed dictionary through
  // ResolveAssetPath's search order, exactly as ac.json did.
  const std::string mergedSbd = suborno::engine::AutoCorrectDictionary::BuildSbd(entries);

  suborno::engine::AutoCorrectDictionary verifiedDictionary;
  if (!verifiedDictionary.LoadFromSbdBytes(mergedSbd)) {
    return L"The custom rule could not be validated. No changes were saved.";
  }
  if (verifyKey != nullptr && verifyVal != nullptr) {
    std::string persistedValue;
    if (!verifiedDictionary.Lookup(*verifyKey, persistedValue) || persistedValue != *verifyVal) {
      return L"The custom rule could not be validated. No changes were saved.";
    }
  }

  const std::filesystem::path outputPath = dictionaryDir / L"autocorrect.sbd";
  std::filesystem::path temporaryPath = outputPath;
  temporaryPath += L".tmp." + std::to_wstring(GetCurrentProcessId());

  {
    std::ofstream out(temporaryPath, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
      return L"Unable to create a temporary dictionary file. Check folder permissions.";
    }
    out.write(mergedSbd.data(), static_cast<std::streamsize>(mergedSbd.size()));
    out.flush();
    if (!out.good()) {
      out.close();
      DeleteFileW(temporaryPath.c_str());
      return L"Unable to write the complete custom dictionary. The previous file was preserved.";
    }
  }

  if (!MoveFileExW(temporaryPath.c_str(), outputPath.c_str(),
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    // The TSF runtime memory-maps the per-user dictionary in every
    // host process (including this editor after the first save), and
    // replacing a mapped destination can fail even with delete
    // sharing. Rename the mapped destination aside first (the same
    // rename-then-delete pattern the installer uses for the TSF DLL),
    // then move the new image into place; existing mappings keep
    // reading the old image until their dictionary reload unmaps it.
    const DWORD replaceError = GetLastError();
    std::filesystem::path retiredPath = outputPath;
    retiredPath += L".old." + std::to_wstring(GetCurrentProcessId()) + L"." +
                   std::to_wstring(GetTickCount64());
    const bool retired =
        MoveFileExW(outputPath.c_str(), retiredPath.c_str(), MOVEFILE_WRITE_THROUGH) != FALSE;
    const bool installed = retired && MoveFileExW(temporaryPath.c_str(), outputPath.c_str(),
                                                  MOVEFILE_WRITE_THROUGH) != FALSE;
    if (!installed) {
      if (retired) {
        // Roll the previous dictionary back into place.
        MoveFileExW(retiredPath.c_str(), outputPath.c_str(), MOVEFILE_WRITE_THROUGH);
      }
      DeleteFileW(temporaryPath.c_str());
      const std::wstring message =
          L"Unable to safely replace the custom dictionary (Windows error " +
          std::to_wstring(replaceError) + L"). The previous file was preserved.";
      return message;
    }
    // Best effort: a still-mapped retired image deletes when the last
    // mapping closes; a leftover .old file is harmless and the next
    // save uses a fresh unique name.
    DeleteFileW(retiredPath.c_str());
  }

  // The .sbd copy supersedes any legacy per-user ac.json; removing
  // it keeps one source of truth. Failure is harmless: the runtime
  // resolves autocorrect.sbd first.
  DeleteFileW((dictionaryDir / L"ac.json").c_str());

  // Publish a monotonic per-user revision after the durable file replacement. The TSF
  // process reads this small registry value before key classification, so a dictionary
  // update is observable even when filesystem timestamp/size metadata is unchanged.
  DWORD dictionaryRevision = 0;
  revisionPublished = IncrementAutoCorrectDictionaryRevision(dictionaryRevision);
  return {};
}

// Loads the current auto-correct dictionary the runtime resolves (per-user
// copy first, then the installed one) and returns its entries. Returns
// false with a user-facing message when the dictionary cannot be read.
bool LayoutEditorWindow::LoadDictionarySnapshot(
    std::unordered_map<std::string, std::string> &entries, std::wstring *error) {
  std::wstring existingPath =
      suborno::tsf::ResolveAssetPath(hInst_, L"dictionaries\\autocorrect.sbd");
  if (existingPath.empty()) {
    existingPath = suborno::tsf::ResolveAssetPath(hInst_, L"dictionaries\\ac.json");
  }
  if (!existingPath.empty()) {
    // Bound the read so a corrupt or hostile oversized file cannot exhaust
    // memory. The shipped dictionary is ~43 KB; 16 MiB leaves ample room
    // for legitimate growth while still failing closed with a message.
    constexpr std::uintmax_t kMaxDictionaryBytes = 16U * 1024U * 1024U;
    std::error_code sizeError;
    const std::uintmax_t existingSize =
        std::filesystem::file_size(std::filesystem::path(existingPath), sizeError);
    if (sizeError) {
      *error = L"Unable to read the existing auto-correct dictionary. No changes were saved.";
      return false;
    }
    if (existingSize > kMaxDictionaryBytes) {
      *error = L"The existing auto-correct dictionary is larger than 16 MB and cannot be merged "
               L"safely. No changes were saved.";
      return false;
    }
    // The size bound above is the guard; the load below reads the
    // file (memory-mapped for .sbd) and fails closed on any error.
  }

  suborno::engine::AutoCorrectDictionary baseDictionary;
  if (!existingPath.empty() && !baseDictionary.LoadFromFile(draw::WideToUtf8(existingPath))) {
    *error = L"The existing auto-correct dictionary is invalid. No changes were saved.";
    return false;
  }
  entries = baseDictionary.SnapshotEntries();
  return true;
}

// B37: removes one user rule from the per-user dictionary and republishes
// it, so the list rows can delete rules without touching the shipped ones.
void LayoutEditorWindow::DeleteCustomRule(int index) {
  const auto fail = [this](const wchar_t *message) {
    statusText_ = message;
    InvalidateRect(hwnd_, nullptr, FALSE);
  };
  if (index < 0 || index >= static_cast<int>(customRules_.size())) {
    return;
  }
  const std::wstring keyWide = customRules_[index].first;
  const std::string key = draw::WideToUtf8(keyWide.c_str());

  std::unordered_map<std::string, std::string> entries;
  std::wstring snapshotError;
  if (!LoadDictionarySnapshot(entries, &snapshotError)) {
    fail(snapshotError.c_str());
    return;
  }
  if (entries.erase(key) == 0) {
    // Another surface already deleted it; refresh the list to match.
    RefreshCustomRules();
    InvalidateRect(hwnd_, nullptr, FALSE);
    return;
  }

  bool revisionPublished = false;
  const std::wstring persistError = PersistCustomDictionary(entries, revisionPublished);
  if (!persistError.empty()) {
    fail(persistError.c_str());
    return;
  }

  // There is no in-memory remove on the engine dictionary: the file is
  // the source of truth, so reload the freshly written per-user image.
  const std::wstring perUserPath =
      suborno::tsf::ResolveAssetPath(hInst_, L"dictionaries\\autocorrect.sbd");
  if (!perUserPath.empty()) {
    engine_.LoadAutoCorrectDictionary(draw::WideToUtf8(perUserPath));
  }
  suborno::tsf::SettingsStore::NotifySettingsChanged();
  const HRESULT refreshResult = suborno::tsf::RefreshActiveSubornoProfile();
  if (!revisionPublished) {
    statusText_ = L"নিয়মটি মুছে ফেলা হয়েছে, কিন্তু Windows reload revision দিতে পারেনি।";
  } else if (FAILED(refreshResult)) {
    statusText_ = L"নিয়মটি মুছে ফেলা হয়েছে, কিন্তু চালু কিবোর্ড রিফ্রেশ হয়নি। "
                  L"Suborno আবার বাছুন।";
  } else {
    statusText_ = L"নিয়মটি মুছে ফেলা হয়েছে (" + keyWide + L")।";
  }
  RefreshCustomRules();
  UpdateLivePreview();
}

// Rebuilds the rules list: per-user dictionary entries that differ from
// the shipped baseline are the user's own rules (B37).
void LayoutEditorWindow::RefreshCustomRules() {
  customRules_.clear();
  std::unordered_map<std::string, std::string> current;
  std::wstring snapshotError;
  if (!LoadDictionarySnapshot(current, &snapshotError)) {
    selectedRule_ = -1;
    return;
  }

  // Shipped baseline: the module-directory dictionary, never the per-user
  // copy (ResolveAssetPath prefers the per-user file). A missing or
  // unreadable baseline leaves every entry in the diff, which the list
  // reports through its overflow caption.
  std::unordered_map<std::string, std::string> shipped;
  const std::wstring modDir = suborno::tsf::GetModuleDirectory(hInst_);
  // Installed layout is assets\dictionaries\autocorrect.sbd; the
  // old dictionaries\ path never existed, so the baseline was
  // empty and every shipped rule listed as a "user rule" (owner
  // screenshot 2026-12-27: 386 rules). The list starts empty and
  // shows only rules the user defined.
  const std::filesystem::path shippedPath =
      std::filesystem::path(modDir) / L"assets" / L"dictionaries" / L"autocorrect.sbd";
  std::error_code existsError;
  if (std::filesystem::exists(shippedPath, existsError)) {
    suborno::engine::AutoCorrectDictionary shippedDictionary;
    if (shippedDictionary.LoadFromFile(draw::WideToUtf8(shippedPath.wstring()))) {
      shipped = shippedDictionary.SnapshotEntries();
    }
  }

  for (const auto &entry : current) {
    const auto it = shipped.find(entry.first);
    if (it == shipped.end() || it->second != entry.second) {
      customRules_.emplace_back(draw::Utf8ToWide(entry.first.c_str()),
                                draw::Utf8ToWide(entry.second.c_str()));
    }
  }
  std::sort(customRules_.begin(), customRules_.end(), [](const auto &a, const auto &b) {
    std::wstring la = a.first;
    std::wstring lb = b.first;
    for (wchar_t &ch : la) {
      ch = static_cast<wchar_t>(towlower(ch));
    }
    for (wchar_t &ch : lb) {
      ch = static_cast<wchar_t>(towlower(ch));
    }
    return la < lb;
  });
  if (selectedRule_ >= static_cast<int>(customRules_.size())) {
    selectedRule_ = -1;
  }
  ClampRuleScroll();
}

void LayoutEditorWindow::ClampRuleScroll() {
  const int maxScroll = std::max(0, static_cast<int>(customRules_.size()) - kRuleVisibleRows);
  ruleScroll_ = std::clamp(ruleScroll_, 0, maxScroll);
}

RECT LayoutEditorWindow::RuleScrollThumbRect() const {
  if (static_cast<int>(customRules_.size()) <= kRuleVisibleRows) {
    return {};
  }
  auto sc = [this](int px) { return draw::DpiScale(px, dpi_); };
  const int trackTop = rcRulePanel_.top + sc(4);
  const int trackBottom = rcRulePanel_.bottom - sc(4);
  const int trackH = std::max(1, trackBottom - trackTop);
  const int total = static_cast<int>(customRules_.size());
  const int thumbH = std::max(sc(24), trackH * kRuleVisibleRows / total);
  const int maxScroll = total - kRuleVisibleRows;
  const int thumbTop = trackTop + (maxScroll > 0 ? (trackH - thumbH) * ruleScroll_ / maxScroll : 0);
  return {.left = rcRulePanel_.right - sc(12),
          .top = thumbTop,
          .right = rcRulePanel_.right - sc(6),
          .bottom = thumbTop + thumbH};
}

void LayoutEditorWindow::SetFocusId(int id, bool keyboard) {
  focusId_ = id;
  focusRingVisible_ = keyboard;
  // Native edits take real focus (caret, selection); virtual controls
  // keep focus on the parent window and show the ring instead.
  HWND native = id == 30 ? edtInput_ : id == 32 ? edtRuleKey_ : id == 34 ? edtRuleVal_ : nullptr;
  if (native) {
    focusRingVisible_ = false;
    SetFocus(native);
  } else if (GetFocus() != hwnd_) {
    SetFocus(hwnd_);
  }
  InvalidateRect(hwnd_, nullptr, FALSE);
}

void LayoutEditorWindow::MoveFocus(int direction) {
  // Tab order: layout pills, live-preview input, rule key, rule
  // replacement, Add Rule, Set Active Layout, the rules-list delete
  // buttons (B37), Close.
  static constexpr int kOrder[] = {10, 11, 12, 13, 30, 32, 34, 20, 21, 60, 61, 62, 63, 1};
  constexpr int kCount = static_cast<int>(sizeof(kOrder) / sizeof(kOrder[0]));
  int index = 0;
  for (int i = 0; i < kCount; ++i) {
    if (kOrder[i] == focusId_) {
      index = i;
      break;
    }
  }
  index = (index + direction + kCount) % kCount;
  SetFocusId(kOrder[index], true);
}

RECT LayoutEditorWindow::FocusRect(int id) const {
  if (id == 1) {
    return rcClose_;
  }
  if (id >= 10 && id <= 13) {
    return rcLayoutPills_[id - 10];
  }
  if (id == 20) {
    return rcAddRuleBtn_;
  }
  if (id == 21) {
    return rcUseLayoutBtn_;
  }
  if (id >= 60 && id < 60 + kRuleVisibleRows) {
    // B37 delete buttons are keyboard-reachable only while their rule
    // exists; empty rows fall out of the ring.
    if (ruleScroll_ + id - 60 < static_cast<int>(customRules_.size())) {
      return rcRuleDelete_[id - 60];
    }
    return {};
  }
  return {};
}

void LayoutEditorWindow::ActivateId(int id) {
  if (id == 1) {
    // Release any press capture and clear pressed/hover before the
    // hide: a hidden window cannot rely on receiving the button-up.
    pressedId_ = 0;
    hoverId_ = 0;
    if (GetCapture() == hwnd_) {
      ReleaseCapture();
    }
    ShowWindow(hwnd_, SW_HIDE);
    return;
  }
  if (id >= 10 && id <= 13) {
    settings_.currentLayout = kLayoutIds[id - 10];
    engine_.SetSettings(settings_);
    UpdateLivePreview();
    InvalidateRect(hwnd_, nullptr, FALSE);
    return;
  }
  if (id == 20) {
    SaveCustomRule();
    return;
  }
  if (id >= 50 && id <= 59) {
    // B37 rule row: selection only (the delete button is id 60+i).
    const int index = ruleScroll_ + id - 50;
    if (index < static_cast<int>(customRules_.size())) {
      selectedRule_ = index;
      // Load the rule into the edit boxes so it can be edited;
      // "নিয়ম যোগ করুন" then updates it in place.
      SetWindowTextW(edtRuleKey_, customRules_[index].first.c_str());
      SetWindowTextW(edtRuleVal_, customRules_[index].second.c_str());
      InvalidateRect(hwnd_, nullptr, FALSE);
    }
    return;
  }
  if (id >= 60 && id <= 69) {
    DeleteCustomRule(ruleScroll_ + id - 60);
    return;
  }
  if (id == 21) {
    pressedId_ = 0;
    hoverId_ = 0;
    if (GetCapture() == hwnd_) {
      ReleaseCapture();
    }
    if (controller_) {
      controller_->SetLayoutAndStyle(settings_.currentLayout, settings_.typingStyle);
    }
    ShowWindow(hwnd_, SW_HIDE);
  }
}

bool LayoutEditorWindow::OnKeyDown(WPARAM key) {
  const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
  if (key == VK_TAB) {
    MoveFocus(shift ? -1 : 1);
    return true;
  }
  if (key == VK_ESCAPE) {
    ShowWindow(hwnd_, SW_HIDE);
    return true;
  }
  if (key == VK_NEXT || key == VK_PRIOR || key == VK_HOME || key == VK_END) {
    const int maxScroll = std::max(0, static_cast<int>(customRules_.size()) - kRuleVisibleRows);
    if (key == VK_NEXT) {
      ruleScroll_ = std::min(maxScroll, ruleScroll_ + kRuleVisibleRows);
    } else if (key == VK_PRIOR) {
      ruleScroll_ = std::max(0, ruleScroll_ - kRuleVisibleRows);
    } else if (key == VK_HOME) {
      ruleScroll_ = 0;
    } else {
      ruleScroll_ = maxScroll;
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
    return true;
  }
  // Arrow keys move within the layout-pill radio group and select,
  // matching the Settings sidebar tabs.
  if (focusId_ >= 10 && focusId_ <= 13 && (key == VK_LEFT || key == VK_RIGHT)) {
    const int next = std::clamp(focusId_ + (key == VK_RIGHT ? 1 : -1), 10, 13);
    SetFocusId(next, true);
    ActivateId(next);
    return true;
  }
  if ((key == VK_RETURN || key == VK_SPACE) && FocusRect(focusId_).right != 0) {
    ActivateId(focusId_);
    return true;
  }
  return false;
}

LRESULT CALLBACK LayoutEditorWindow::EditSubclassProc(HWND hwnd, UINT msg, WPARAM wParam,
                                                      LPARAM lParam, UINT_PTR /*subclassId*/,
                                                      DWORD_PTR refData) {
  auto *self = reinterpret_cast<LayoutEditorWindow *>(refData);
  if (self && msg == WM_KEYDOWN) {
    // Without a dialog manager the edit would swallow Tab; route
    // Tab/Escape (and Enter in the rule fields, as Add Rule) through
    // the window's focus model instead.
    if (wParam == VK_TAB || wParam == VK_ESCAPE) {
      self->OnKeyDown(wParam);
      return 0;
    }
    if (wParam == VK_RETURN && (hwnd == self->edtRuleKey_ || hwnd == self->edtRuleVal_)) {
      self->ActivateId(20);
      return 0;
    }
  }
  if (self && msg == WM_SETFOCUS) {
    self->focusId_ = hwnd == self->edtInput_ ? 30 : hwnd == self->edtRuleKey_ ? 32 : 34;
    self->focusRingVisible_ = false;
    InvalidateRect(self->hwnd_, nullptr, FALSE);
  }
  return DefSubclassProc(hwnd, msg, wParam, lParam);
}

void LayoutEditorWindow::Show(const suborno::engine::SettingsState &st) {
  settings_ = st;
  statusText_.clear();

  const auto &pal = suborno::tsf::GetThemePalette(settings_.theme);
  if (ctrlBgBrush_)
    DeleteObject(ctrlBgBrush_);
  ctrlBgBrush_ = CreateSolidBrush(pal.surfaceBg);

  if (!hwnd_) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = LayoutEditorWindow::WndProc;
    wc.hInstance = hInst_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kLayoutEditorClassName;
    RegisterClassExW(&wc);

    hwnd_ =
        CreateWindowExW(WS_EX_APPWINDOW, kLayoutEditorClassName, L"Suborno Keyboard Layout Editor",
                        WS_POPUP, 0, 0, width_, height_, nullptr, nullptr, hInst_, this);
    if (!hwnd_)
      return;

    RECT wa{.left = 0,
            .top = 0,
            .right = GetSystemMetrics(SM_CXSCREEN),
            .bottom = GetSystemMetrics(SM_CYSCREEN)};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    // Cap the effective DPI so the fixed layout fits the work area
    // whole instead of centering an oversized window off-screen.
    dpi_ = draw::FitDpiForLogicalSize(GetDpiForWindow(hwnd_), kLayoutLogicalWidth,
                                      kLayoutLogicalHeight, wa);
    width_ = draw::DpiScale(kLayoutLogicalWidth, dpi_);
    height_ = draw::DpiScale(kLayoutLogicalHeight, dpi_);
    RebuildFonts();
    // Final fitted rect before child controls are placed from
    // width_/height_, so they never layout against a pre-fit size.
    RECT windowRect{.left = wa.left + ((wa.right - wa.left - width_) / 2),
                    .top = wa.top + ((wa.bottom - wa.top - height_) / 2),
                    .right = 0,
                    .bottom = 0};
    windowRect.right = windowRect.left + width_;
    windowRect.bottom = windowRect.top + height_;
    draw::FitRectToWorkArea(windowRect, wa);
    width_ = windowRect.right - windowRect.left;
    height_ = windowRect.bottom - windowRect.top;

    auto s = [this](int px) { return draw::DpiScale(px, dpi_); };
    rcClose_ = {.left = width_ - s(38), .top = s(6), .right = width_ - s(6), .bottom = s(38)};
    int px = s(22);
    const int pillW = s(96);
    const int pillH = s(32);
    for (int i = 0; i < 4; ++i) {
      rcLayoutPills_[i] = {.left = px, .top = s(56), .right = px + pillW, .bottom = s(56) + pillH};
      px += pillW + s(8);
    }

    const DWORD editStyle = WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL;

    edtInput_ = CreateWindowExW(
        0, L"EDIT", L"ami bangla likhchi", editStyle, s(24), s(124), width_ - s(48), s(32), hwnd_,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_LE_TEST_INPUT)), hInst_, nullptr);
    SendMessageW(edtInput_, WM_SETFONT, reinterpret_cast<WPARAM>(fontUi_), TRUE);

    lblRuleKey_ = CreateWindowExW(
        0, L"STATIC", draw::UiText(L"রোমান চাবি"), WS_CHILD | WS_VISIBLE | SS_LEFT, s(24), s(266),
        s(190), s(22), hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(6102)), hInst_, nullptr);
    SendMessageW(lblRuleKey_, WM_SETFONT, reinterpret_cast<WPARAM>(fontUi_), TRUE);

    edtRuleKey_ = CreateWindowExW(0, L"EDIT", L"", editStyle, s(24), s(296), s(190), s(32), hwnd_,
                                  reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_LE_RULE_KEY)),
                                  hInst_, nullptr);
    SendMessageW(edtRuleKey_, WM_SETFONT, reinterpret_cast<WPARAM>(fontUi_), TRUE);

    lblRuleVal_ = CreateWindowExW(
        0, L"STATIC", draw::UiText(L"বাংলা বদলি"), WS_CHILD | WS_VISIBLE | SS_LEFT, s(226), s(266),
        s(200), s(22), hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(6103)), hInst_, nullptr);
    SendMessageW(lblRuleVal_, WM_SETFONT, reinterpret_cast<WPARAM>(fontUi_), TRUE);

    edtRuleVal_ = CreateWindowExW(0, L"EDIT", L"", editStyle, s(226), s(296), s(200), s(32), hwnd_,
                                  reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_LE_RULE_VAL)),
                                  hInst_, nullptr);
    SendMessageW(edtRuleVal_, WM_SETFONT, reinterpret_cast<WPARAM>(fontBangla_), TRUE);

    SetWindowSubclass(edtInput_, EditSubclassProc, 1, reinterpret_cast<DWORD_PTR>(this));
    SetWindowSubclass(edtRuleKey_, EditSubclassProc, 1, reinterpret_cast<DWORD_PTR>(this));
    SetWindowSubclass(edtRuleVal_, EditSubclassProc, 1, reinterpret_cast<DWORD_PTR>(this));

    rcAddRuleBtn_ = {.left = s(438), .top = s(296), .right = width_ - s(24), .bottom = s(328)};
    rcUseLayoutBtn_ = {.left = width_ - s(172),
                       .top = height_ - s(48),
                       .right = width_ - s(24),
                       .bottom = height_ - s(16)};
    // B37 rules list geometry: panel below the add-rule section, four
    // visible rows, per-row delete button at the row's right edge.
    rcRulePanel_ = {.left = s(24),
                    .top = s(kRulePanelTop),
                    .right = width_ - s(24),
                    .bottom = s(kRulePanelTop + kRuleVisibleRows * kRuleRowPitch + 4)};
    for (int i = 0; i < kRuleVisibleRows; ++i) {
      const int rowTop = kRulePanelTop + 4 + i * kRuleRowPitch;
      rcRuleRow_[i] = {.left = s(28),
                       .top = s(rowTop),
                       .right = width_ - s(44),
                       .bottom = s(rowTop + kRuleRowHeight)};
      rcRuleDelete_[i] = {.left = width_ - s(104),
                          .top = s(rowTop + 5),
                          .right = width_ - s(52),
                          .bottom = s(rowTop + kRuleRowHeight - 5)};
    }

    SetWindowPos(hwnd_, nullptr, windowRect.left, windowRect.top, width_, height_, SWP_NOZORDER);
    draw::ApplyRoundedWindowRegion(hwnd_, s(10));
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

  // A press on Close/Use Layout activates (and hides) on button-down,
  // so the matching button-up may never reach this window. The press
  // path now captures the mouse and clears pressed/hover before the
  // hide, but Show() stays the recovery point if a hide ever bypasses
  // it, so pressed/hover is never painted stale on reopen.
  pressedId_ = 0;
  hoverId_ = 0;
  LoadEngineAndRules();
  ShowWindow(hwnd_, SW_SHOWNORMAL);
  SetForegroundWindow(hwnd_);
  SetFocusId(30, false);
  InvalidateRect(hwnd_, nullptr, TRUE);
}

void LayoutEditorWindow::Destroy() {
  if (hwnd_) {
    DestroyWindow(hwnd_);
    hwnd_ = nullptr;
    edtInput_ = nullptr;
    lblRuleKey_ = nullptr;
    edtRuleKey_ = nullptr;
    lblRuleVal_ = nullptr;
    edtRuleVal_ = nullptr;
  }
  if (ctrlBgBrush_) {
    DeleteObject(ctrlBgBrush_);
    ctrlBgBrush_ = nullptr;
  }
  if (fontTitle_) {
    DeleteObject(fontTitle_);
    fontTitle_ = nullptr;
  }
  if (fontUi_) {
    DeleteObject(fontUi_);
    fontUi_ = nullptr;
  }
  if (fontBangla_) {
    DeleteObject(fontBangla_);
    fontBangla_ = nullptr;
  }
}

void LayoutEditorWindow::RefreshTheme(suborno::engine::ThemeId theme) {
  settings_.theme = theme;
  if (lblRuleKey_)
    SetWindowTextW(lblRuleKey_, draw::UiText(L"রোমান চাবি"));
  if (lblRuleVal_)
    SetWindowTextW(lblRuleVal_, draw::UiText(L"বাংলা বদলি"));
  const auto &pal = suborno::tsf::GetThemePalette(theme);
  if (ctrlBgBrush_)
    DeleteObject(ctrlBgBrush_);
  ctrlBgBrush_ = CreateSolidBrush(pal.surfaceBg);
  if (hwnd_ && IsWindowVisible(hwnd_)) {
    InvalidateRect(hwnd_, nullptr, TRUE);
  }
}

void LayoutEditorWindow::OnPaint(HWND hwnd) {
  PAINTSTRUCT ps{};
  HDC screenDc = BeginPaint(hwnd, &ps);
  RECT rc{};
  GetClientRect(hwnd, &rc);

  {
    draw::BufferedPaint bp(hwnd, screenDc, rc);
    HDC hdc = bp.Dc();
    const auto &pal = suborno::tsf::GetThemePalette(settings_.theme);
    auto s = [this](int px) { return draw::DpiScale(px, dpi_); };

    draw::FillRoundRect(hdc, rc, s(10), pal.windowBg, pal.border, 1);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, pal.textPrimary);

    HFONT oldF = static_cast<HFONT>(SelectObject(hdc, fontTitle_));
    RECT titleRc{.left = s(20), .top = s(8), .right = width_ - s(48), .bottom = s(38)};
    draw::DrawTextCrisp(hdc, L"লেআউট পরীক্ষা ও স্বয়ংশুদ্ধি", &titleRc,
                        DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    if (pressedId_ == 1 || hoverId_ == 1) {
      const COLORREF bg = pressedId_ == 1 ? pal.surfaceActive : pal.surfaceHover;
      draw::FillRoundRect(hdc, rcClose_, s(suborno::app::tokens::kRadiusControl), bg, bg, 0);
    }
    RECT xr = rcClose_;
    InflateRect(&xr, -s(10), -s(10));
    draw::DrawCrossIcon(hdc, xr, pal.textSecondary);

    SelectObject(hdc, fontUi_);
    for (int i = 0; i < 4; ++i) {
      const bool active = (settings_.currentLayout == kLayoutIds[i]);
      const bool hov = (hoverId_ == 10 + i);
      const bool pressed = (pressedId_ == 10 + i);
      draw::FillRoundRect(
          hdc, rcLayoutPills_[i], s(suborno::app::tokens::kRadiusControl),
          active ? pal.accent
                 : (pressed ? pal.surfaceActive : (hov ? pal.surfaceHover : pal.surfaceBg)),
          pal.border, 1);
      SetTextColor(hdc, active ? pal.accentText : pal.textPrimary);
      const std::wstring lbl = draw::Utf8ToWide(suborno::engine::LayoutShortName(kLayoutIds[i]));
      RECT tr = rcLayoutPills_[i];
      draw::DrawTextCrisp(hdc, lbl.c_str(), &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    SetTextColor(hdc, pal.textSecondary);
    RECT l1{.left = s(24), .top = s(100), .right = s(360), .bottom = s(120)};
    draw::DrawTextCrisp(hdc, L"নিচে ইংরেজি চাবি লিখে বাংলা ফল দেখুন:", &l1,
                        DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    RECT outBox{.left = s(24), .top = s(166), .right = width_ - s(24), .bottom = s(232)};
    draw::FillRoundRect(hdc, outBox, s(8), pal.cardBg, pal.subtleBorder, 1);
    SelectObject(hdc, fontBangla_);
    SetTextColor(hdc, pal.textPrimary);
    RECT outText{.left = outBox.left + s(12),
                 .top = outBox.top,
                 .right = outBox.right - s(12),
                 .bottom = outBox.bottom};
    draw::DrawTextCrisp(hdc, livePreview_.c_str(), &outText,
                        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    SelectObject(hdc, fontUi_);
    SetTextColor(hdc, pal.textSecondary);
    RECT l2{.left = s(24), .top = s(238), .right = width_ - s(24), .bottom = s(260)};
    draw::DrawTextCrisp(hdc, L"নিজের স্বয়ংশুদ্ধি নিয়ম যোগ করুন:", &l2,
                        DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    draw::FillRoundRect(hdc, rcAddRuleBtn_, s(suborno::app::tokens::kRadiusControl),
                        (pressedId_ == 20) ? pal.surfaceActive
                        : (hoverId_ == 20) ? pal.surfaceHover
                                           : pal.surfaceBg,
                        pal.border, 1);
    SetTextColor(hdc, pal.textPrimary);
    draw::DrawTextCrisp(hdc, L"নিয়ম যোগ করুন", &rcAddRuleBtn_,
                        DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    if (!statusText_.empty()) {
      SetTextColor(hdc, pal.accent);
      RECT stRc{.left = s(24), .top = s(344), .right = width_ - s(24), .bottom = s(376)};
      draw::DrawTextCrisp(hdc, statusText_.c_str(), &stRc,
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    // B37: the user's own rules, one 34 px row each with a per-row
    // delete action; the selected row gets a 3 px accent bar.
    SelectObject(hdc, fontUi_);
    SetTextColor(hdc, pal.textSecondary);
    RECT ll{.left = s(24),
            .top = s(kRulePanelTop - 26),
            .right = width_ - s(24),
            .bottom = s(kRulePanelTop - 6)};
    draw::DrawTextCrisp(hdc, L"নিজের যোগ করা নিয়ম:", &ll, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw::FillRoundRect(hdc, rcRulePanel_, s(8), pal.cardBg, pal.subtleBorder, 1);
    if (customRules_.empty()) {
      RECT emptyRc = rcRulePanel_;
      InflateRect(&emptyRc, -s(12), -s(8));
      draw::DrawTextCrisp(hdc,
                          L"এখনো নিজের কোনো নিয়ম যোগ করা হয়নি। উপরে রোমান চাবি ও বাংলা বদলি "
                          L"লিখে ‘নিয়ম যোগ করুন’ চাপুন।",
                          &emptyRc, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
    } else {
      const int shown =
          std::min<int>(kRuleVisibleRows, static_cast<int>(customRules_.size()) - ruleScroll_);
      for (int i = 0; i < shown; ++i) {
        const int index = ruleScroll_ + i;
        const bool selected = (index == selectedRule_);
        const bool hov = (hoverId_ == 50 + i);
        const bool pressed = (pressedId_ == 50 + i);
        draw::FillRoundRect(
            hdc, rcRuleRow_[i], s(suborno::app::tokens::kRadiusControl),
            selected ? pal.selectedBg
                     : (pressed ? pal.surfaceActive : (hov ? pal.surfaceHover : pal.surfaceBg)),
            pal.subtleBorder, 1);
        if (selected) {
          RECT bar = rcRuleRow_[i];
          bar.right = bar.left + s(3);
          draw::FillRoundRect(hdc, bar, s(1), pal.accent, pal.accent, 0);
        }
        RECT tr = rcRuleRow_[i];
        tr.left += s(12);
        tr.right = rcRuleDelete_[i].left - s(8);
        const std::wstring ruleText =
            customRules_[index].first + L"  →  " + customRules_[index].second;
        draw::DrawTextCrisp(hdc, ruleText.c_str(), &tr,
                            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

        draw::FillRoundRect(hdc, rcRuleDelete_[i], s(suborno::app::tokens::kRadiusControl),
                            (pressedId_ == 60 + i) ? pal.surfaceActive
                            : (hoverId_ == 60 + i) ? pal.surfaceHover
                            : selected             ? pal.selectedBg
                                                   : pal.surfaceBg,
                            pal.border, 1);
        SetTextColor(hdc, selected ? pal.textPrimary : pal.textSecondary);
        RECT delTr = rcRuleDelete_[i];
        SelectObject(hdc, fontUi_);
        draw::DrawTextCrisp(hdc, L"মুছুন", &delTr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, fontUi_);
        SetTextColor(hdc, pal.textPrimary);
      }
      // Scrollbar: track + thumb, so every rule is reachable.
      const RECT thumb = RuleScrollThumbRect();
      if (!IsRectEmpty(&thumb)) {
        RECT track{.left = thumb.left,
                   .top = rcRulePanel_.top + s(4),
                   .right = thumb.right,
                   .bottom = rcRulePanel_.bottom - s(4)};
        draw::FillRoundRect(hdc, track, s(3), pal.surfaceActive, pal.surfaceActive, 0);
        draw::FillRoundRect(hdc, thumb, s(3), pal.textSecondary, pal.textSecondary, 0);
      }
    }

    draw::FillRoundRect(hdc, rcUseLayoutBtn_, s(suborno::app::tokens::kRadiusControl),
                        (pressedId_ == 21) ? pal.surfaceActive
                        : (hoverId_ == 21) ? pal.surfaceHover
                                           : pal.surfaceBg,
                        pal.border, 1);
    SetTextColor(hdc, pal.textPrimary);
    draw::DrawTextCrisp(hdc, L"এই লেআউট চালু করুন", &rcUseLayoutBtn_,
                        DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // Keyboard focus ring (BUG-008): accent outline around the focused
    // virtual control, shown only for keyboard navigation.
    if (focusRingVisible_ && GetFocus() == hwnd) {
      RECT ring = FocusRect(focusId_);
      if (!IsRectEmpty(&ring)) {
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

    SelectObject(hdc, oldF);
  }
  EndPaint(hwnd, &ps);
}

LRESULT CALLBACK LayoutEditorWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  LayoutEditorWindow *self = nullptr;
  if (msg == WM_NCCREATE) {
    auto *cs = reinterpret_cast<CREATESTRUCTW *>(lParam);
    self = static_cast<LayoutEditorWindow *>(cs->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
  } else {
    self = reinterpret_cast<LayoutEditorWindow *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }
  if (!self)
    return DefWindowProcW(hwnd, msg, wParam, lParam);

  if (msg == WM_GETOBJECT) {
    // Live element source (BUG-006): the provider rebuilds this list
    // on every getter, so state never goes stale. The guard keeps a
    // provider that outlives the window from touching freed state.
    auto buildElements = [hwnd, self]() -> std::vector<AccessibilityElement> {
      if (!IsWindow(hwnd) ||
          reinterpret_cast<LayoutEditorWindow *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA)) != self) {
        return {};
      }
      std::vector<AccessibilityElement> elements{
          {.id = 1,
           .name = L"লেআউট পরীক্ষা বন্ধ করুন",
           .bounds = self->rcClose_,
           .controlType = UIA_ButtonControlTypeId},
          {.id = 30,
           .name = L"লিখে পরীক্ষা করুন",
           .bounds = {},
           .controlType = UIA_EditControlTypeId,
           .enabled = true,
           .invoke = false,
           .hwnd = self->edtInput_,
           .labeledById = 0},
          {.id = 31,
           .name = L"রোমান চাবি",
           .bounds = {},
           .controlType = UIA_TextControlTypeId,
           .enabled = true,
           .invoke = false,
           .hwnd = self->lblRuleKey_,
           .labeledById = 0},
          {.id = 32,
           .name = L"রোমান চাবি",
           .bounds = {},
           .controlType = UIA_EditControlTypeId,
           .enabled = true,
           .invoke = false,
           .hwnd = self->edtRuleKey_,
           .labeledById = 31},
          {.id = 33,
           .name = L"বাংলা বদলি",
           .bounds = {},
           .controlType = UIA_TextControlTypeId,
           .enabled = true,
           .invoke = false,
           .hwnd = self->lblRuleVal_,
           .labeledById = 0},
          {.id = 34,
           .name = L"বাংলা বদলি",
           .bounds = {},
           .controlType = UIA_EditControlTypeId,
           .enabled = true,
           .invoke = false,
           .hwnd = self->edtRuleVal_,
           .labeledById = 33},
          {.id = 20,
           .name = L"নিজের নিয়ম যোগ করুন",
           .bounds = self->rcAddRuleBtn_,
           .controlType = UIA_ButtonControlTypeId},
          {.id = 21,
           .name = L"চালু লেআউট ঠিক করুন",
           .bounds = self->rcUseLayoutBtn_,
           .controlType = UIA_ButtonControlTypeId},
      };
      // The layout pills are a single-selection radio group, not plain
      // buttons: expose which layout is active through SelectionItem.
      const wchar_t *pillNames[4] = {L"Avro layout", L"Khipro layout", L"National layout",
                                     L"Probhat layout"};
      for (int i = 0; i < 4; ++i) {
        AccessibilityElement pill{.id = 10 + i,
                                  .name = pillNames[i],
                                  .bounds = self->rcLayoutPills_[i],
                                  .controlType = UIA_RadioButtonControlTypeId};
        pill.selectable = true;
        pill.isSelected = self->settings_.currentLayout == kLayoutIds[i];
        elements.push_back(std::move(pill));
      }
      // B37: one invoke button per listed rule, so screen-reader and
      // keyboard users can delete rules without the mouse.
      for (int i = 0; i < kRuleVisibleRows &&
                      self->ruleScroll_ + i < static_cast<int>(self->customRules_.size());
           ++i) {
        elements.push_back({.id = 60 + i,
                            .name = L"নিয়ম মুছুন: " + self->customRules_[self->ruleScroll_ + i].first,
                            .bounds = self->rcRuleDelete_[i],
                            .controlType = UIA_ButtonControlTypeId});
      }
      for (auto &element : elements) {
        // Static labels (31, 33) are not focusable; every other
        // control is in the Tab order.
        element.keyboardFocusable = element.id != 31 && element.id != 33;
        element.hasKeyboardFocus = element.id == self->focusId_;
      }
      return elements;
    };
    LRESULT result = 0;
    if (HandleAccessibilityGetObject(hwnd, wParam, lParam, L"Suborno Keyboard Layout Editor",
                                     buildElements, result)) {
      return result;
    }
  }

  switch (msg) {
  case WM_ERASEBKGND:
    return 1;
  case WM_DPICHANGED: {
    // No early return on unchanged DPI: the suggested rect still has
    // to be applied, and dpi_ may hold a work-area-capped value below
    // the system DPI that a larger monitor now allows in full.
    const UINT newDpi = HIWORD(wParam);
    const auto *suggested = reinterpret_cast<const RECT *>(lParam);
    RECT current{};
    GetWindowRect(hwnd, &current);
    const RECT wa = draw::MonitorWorkAreaForRect((suggested != nullptr) ? *suggested : current);
    self->dpi_ = draw::FitDpiForLogicalSize((newDpi != 0) ? newDpi : self->dpi_,
                                            kLayoutLogicalWidth, kLayoutLogicalHeight, wa);
    self->width_ = draw::DpiScale(kLayoutLogicalWidth, self->dpi_);
    self->height_ = draw::DpiScale(kLayoutLogicalHeight, self->dpi_);
    self->RebuildFonts();
    const RECT rc = draw::DpiChangedWindowRect(hwnd, suggested, self->width_, self->height_);
    self->width_ = rc.right - rc.left;
    self->height_ = rc.bottom - rc.top;
    auto s = [self](int px) { return draw::DpiScale(px, self->dpi_); };
    self->rcClose_ = {
        .left = self->width_ - s(38), .top = s(6), .right = self->width_ - s(6), .bottom = s(38)};
    int px = s(22);
    const int pillW = s(96);
    const int pillH = s(32);
    for (int i = 0; i < 4; ++i) {
      self->rcLayoutPills_[i] = {
          .left = px, .top = s(56), .right = px + pillW, .bottom = s(56) + pillH};
      px += pillW + s(8);
    }
    self->rcAddRuleBtn_ = {
        .left = s(438), .top = s(296), .right = self->width_ - s(24), .bottom = s(328)};
    self->rcUseLayoutBtn_ = {.left = self->width_ - s(172),
                             .top = self->height_ - s(48),
                             .right = self->width_ - s(24),
                             .bottom = self->height_ - s(16)};
    // B37 rules list geometry mirrors the creation-time rects above.
    self->rcRulePanel_ = {.left = s(24),
                          .top = s(kRulePanelTop),
                          .right = self->width_ - s(24),
                          .bottom = s(kRulePanelTop + kRuleVisibleRows * kRuleRowPitch + 4)};
    for (int i = 0; i < kRuleVisibleRows; ++i) {
      const int rowTop = kRulePanelTop + 4 + i * kRuleRowPitch;
      self->rcRuleRow_[i] = {.left = s(28),
                             .top = s(rowTop),
                             .right = self->width_ - s(44),
                             .bottom = s(rowTop + kRuleRowHeight)};
      self->rcRuleDelete_[i] = {.left = self->width_ - s(104),
                                .top = s(rowTop + 5),
                                .right = self->width_ - s(52),
                                .bottom = s(rowTop + kRuleRowHeight - 5)};
    }
    const auto place = [](HWND child, int x, int y, int w, int h, HFONT font) {
      if (child) {
        SetWindowPos(child, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
        SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
      }
    };
    place(self->edtInput_, s(24), s(124), self->width_ - s(48), s(30), self->fontUi_);
    place(self->lblRuleKey_, s(24), s(266), s(190), s(22), self->fontUi_);
    place(self->edtRuleKey_, s(24), s(296), s(190), s(32), self->fontUi_);
    place(self->lblRuleVal_, s(226), s(266), s(200), s(22), self->fontUi_);
    place(self->edtRuleVal_, s(226), s(296), s(200), s(32), self->fontBangla_);
    SetWindowPos(hwnd, nullptr, rc.left, rc.top, self->width_, self->height_,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    draw::ApplyRoundedWindowRegion(hwnd, draw::DpiScale(10, self->dpi_));
    InvalidateRect(hwnd, nullptr, TRUE);
    return 0;
  }
  case WM_DISPLAYCHANGE: {
    // Monitor unplugged/resolution changed: a window left lost or
    // clipped outside every work area is refit through the same path
    // as a DPI change (effective DPI re-capped, child controls
    // re-placed, rect fitted into the nearest work area); a
    // still-visible position, including a multi-monitor straddle, is
    // left exactly as placed.
    RECT current{};
    if (GetWindowRect(hwnd, &current) && !draw::RectMostlyVisibleOnWorkAreas(current)) {
      return WndProc(hwnd, WM_DPICHANGED, MAKELPARAM(0, GetDpiForWindow(hwnd)),
                     reinterpret_cast<LPARAM>(&current));
    }
    return 0;
  }
  case WM_CAPTURECHANGED:
    // Capture was taken away (Alt+Tab, another window, system dialog):
    // the matching WM_LBUTTONUP will never arrive here, so end any
    // drag/pressed state now instead of sticking to the mouse. Hover
    // clears too when another window took capture; our own
    // ReleaseCapture in WM_LBUTTONUP reports no new capture window
    // (lParam null) and the mouse is still over the button, so hover
    // must survive that re-entry. No ReleaseCapture here: capture is
    // already gone.
    if (reinterpret_cast<HWND>(lParam) != hwnd) {
      const bool hoverStale = lParam != 0 && self->hoverId_ != 0;
      if (self->dragging_ || self->pressedId_ != 0 || hoverStale) {
        self->dragging_ = false;
        self->pressedId_ = 0;
        if (hoverStale) {
          self->hoverId_ = 0;
        }
        InvalidateRect(hwnd, nullptr, FALSE);
      }
    }
    return 0;
  case WM_CANCELMODE:
    if (self->dragging_ || self->pressedId_ != 0 || self->hoverId_ != 0) {
      self->dragging_ = false;
      self->pressedId_ = 0;
      self->hoverId_ = 0;
      InvalidateRect(hwnd, nullptr, FALSE);
    }
    return 0;
  case WM_CTLCOLOREDIT: {
    HDC hdc = reinterpret_cast<HDC>(wParam);
    const auto &pal = suborno::tsf::GetThemePalette(self->settings_.theme);
    SetTextColor(hdc, pal.textPrimary);
    SetBkColor(hdc, pal.surfaceBg);
    return reinterpret_cast<LRESULT>(self->ctrlBgBrush_);
  }
  case WM_CTLCOLORSTATIC: {
    HDC hdc = reinterpret_cast<HDC>(wParam);
    const auto &pal = suborno::tsf::GetThemePalette(self->settings_.theme);
    SetTextColor(hdc, pal.textSecondary);
    SetBkMode(hdc, TRANSPARENT);
    return reinterpret_cast<LRESULT>(self->ctrlBgBrush_);
  }
  case WM_COMMAND:
    if (LOWORD(wParam) == IDC_LE_TEST_INPUT && HIWORD(wParam) == EN_CHANGE) {
      self->UpdateLivePreview();
      return 0;
    }
    break;
  case WM_MOUSEWHEEL: {
    POINT pt{.x = static_cast<short>(LOWORD(lParam)), .y = static_cast<short>(HIWORD(lParam))};
    ScreenToClient(hwnd, &pt);
    if (PtInRect(&self->rcRulePanel_, pt)) {
      const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
      self->ruleScroll_ += delta < 0 ? 1 : -1;
      self->ClampRuleScroll();
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    break;
  }
  case WM_MOUSEMOVE: {
    if (self->draggingRuleScroll_) {
      POINT cur{};
      GetCursorPos(&cur);
      const RECT thumb = self->RuleScrollThumbRect();
      const int trackH =
          std::max(1, static_cast<int>(self->rcRulePanel_.bottom - self->rcRulePanel_.top));
      const int maxScroll =
          std::max(0, static_cast<int>(self->customRules_.size()) - kRuleVisibleRows);
      const int travel = std::max(1, trackH - static_cast<int>(thumb.bottom - thumb.top));
      self->ruleScroll_ =
          self->ruleScrollDragStart_ + (cur.y - self->ruleScrollDragStartY_) * maxScroll / travel;
      self->ClampRuleScroll();
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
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
    if (PtInRect(&self->rcClose_, pt))
      nh = 1;
    else if (PtInRect(&self->rcAddRuleBtn_, pt))
      nh = 20;
    else if (PtInRect(&self->rcUseLayoutBtn_, pt))
      nh = 21;
    else {
      for (int i = 0; i < kRuleVisibleRows; ++i) {
        if (static_cast<int>(self->customRules_.size()) > self->ruleScroll_ + i &&
            PtInRect(&self->rcRuleDelete_[i], pt)) {
          nh = 60 + i;
          break;
        }
        if (static_cast<int>(self->customRules_.size()) > self->ruleScroll_ + i &&
            PtInRect(&self->rcRuleRow_[i], pt)) {
          nh = 50 + i;
          break;
        }
      }
      if (nh == 0) {
        for (int i = 0; i < 4; ++i) {
          if (PtInRect(&self->rcLayoutPills_[i], pt)) {
            nh = 10 + i;
            break;
          }
        }
      }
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
    if (self->hoverId_ != 0 || self->pressedId_ != 0) {
      self->hoverId_ = 0;
      self->pressedId_ = 0;
      InvalidateRect(hwnd, nullptr, FALSE);
    }
    return 0;
  case WM_LBUTTONDOWN: {
    POINT pt{.x = static_cast<short>(LOWORD(lParam)), .y = static_cast<short>(HIWORD(lParam))};
    const RECT thumb = self->RuleScrollThumbRect();
    if (!IsRectEmpty(&thumb) && PtInRect(&thumb, pt)) {
      self->draggingRuleScroll_ = true;
      POINT cur{};
      GetCursorPos(&cur);
      self->ruleScrollDragStartY_ = cur.y;
      self->ruleScrollDragStart_ = self->ruleScroll_;
      SetCapture(hwnd);
      return 0;
    }
    int hitId = 0;
    if (PtInRect(&self->rcClose_, pt)) {
      hitId = 1;
    } else if (PtInRect(&self->rcAddRuleBtn_, pt)) {
      hitId = 20;
    } else if (PtInRect(&self->rcUseLayoutBtn_, pt)) {
      hitId = 21;
    } else {
      for (int i = 0; i < kRuleVisibleRows; ++i) {
        if (static_cast<int>(self->customRules_.size()) > self->ruleScroll_ + i &&
            PtInRect(&self->rcRuleDelete_[i], pt)) {
          hitId = 60 + i;
          break;
        }
        if (static_cast<int>(self->customRules_.size()) > self->ruleScroll_ + i &&
            PtInRect(&self->rcRuleRow_[i], pt)) {
          hitId = 50 + i;
          break;
        }
      }
      if (hitId == 0) {
        for (int i = 0; i < 4; ++i) {
          if (PtInRect(&self->rcLayoutPills_[i], pt)) {
            hitId = 10 + i;
            break;
          }
        }
      }
    }
    if (hitId != 0) {
      self->pressedId_ = hitId;
      self->SetFocusId(hitId, false);
      InvalidateRect(hwnd, nullptr, FALSE);
      // Capture before activating (activation timing is unchanged:
      // still on button-down) so the matching button-up reaches this
      // window even if released outside it, ending the pressed look.
      // Close/Use Layout release capture again before hiding inside
      // ActivateId. SetCapture does not move keyboard focus.
      SetCapture(hwnd);
      self->ActivateId(hitId);
      return 0;
    }
    if (pt.y <= draw::DpiScale(42, self->dpi_)) {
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
    const bool wasDragging = self->dragging_ || self->draggingRuleScroll_;
    const bool wasPressed = self->pressedId_ != 0;
    self->dragging_ = false;
    self->draggingRuleScroll_ = false;
    self->pressedId_ = 0;
    if (GetCapture() == hwnd) {
      ReleaseCapture();
    }
    if (wasDragging || wasPressed) {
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
