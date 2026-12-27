// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Suborno IME Authors

#include "ThemeDraw.h"
#include "../../src/core/unicode/Unicode.h"
#include "UiStrings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <commctrl.h>
#include <d2d1.h>
#include <dwrite.h>
#include <shellapi.h>
#include <utility>

namespace suborno::app::draw {

namespace {
bool g_uiLanguageEnglish = true; // English is the default UI language
} // namespace

void SetUiLanguageEnglish(bool english) noexcept {
  g_uiLanguageEnglish = english;
}

bool UiLanguageEnglish() noexcept {
  return g_uiLanguageEnglish;
}

const wchar_t *UiText(const wchar_t *text) {
  if (text == nullptr || !g_uiLanguageEnglish) {
    return text;
  }
  const auto &table = UiStringTable();
  const auto it = table.find(std::wstring_view(text));
  return it == table.end() ? text : it->second;
}

std::wstring Utf8ToWide(std::string_view utf8) {
  const std::u16string u16 = suborno::engine::unicode::Utf8ToUtf16(utf8);
  return std::wstring(reinterpret_cast<const wchar_t *>(u16.data()), u16.size());
}

std::string WideToUtf8(std::wstring_view wide) {
  const std::u16string_view u16(reinterpret_cast<const char16_t *>(wide.data()), wide.size());
  return suborno::engine::unicode::Utf16ToUtf8(u16);
}

namespace {

bool ReadRegistryString(HKEY root, const wchar_t *subKey, const wchar_t *value, std::wstring &out) {
  DWORD bytes = 0;
  if (RegGetValueW(root, subKey, value, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, nullptr,
                   &bytes) != ERROR_SUCCESS ||
      bytes == 0) {
    return false;
  }
  std::wstring buffer(bytes / sizeof(wchar_t), L'\0');
  if (RegGetValueW(root, subKey, value, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr,
                   buffer.data(), &bytes) != ERROR_SUCCESS) {
    return false;
  }
  while (!buffer.empty() && buffer.back() == L'\0') {
    buffer.pop_back();
  }
  out = buffer;
  return !out.empty();
}

} // namespace

bool OpenPdfInDefaultBrowser(const std::wstring &pdfPath) {
  if (pdfPath.empty() || GetFileAttributesW(pdfPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
    return false;
  }
  // Default browser = the https UserChoice ProgId's open command.
  // ShellExecute on the .pdf alone would go to whatever PDF handler
  // is registered, which is not always the browser the owner asked
  // for (2026-12-27: Guide opens the PDF in the default browser).
  std::wstring progId;
  std::wstring command;
  if (ReadRegistryString(HKEY_CURRENT_USER,
                         L"Software\\Microsoft\\Windows\\Shell\\Associations\\"
                         L"UrlAssociations\\https\\UserChoice",
                         L"ProgId", progId) &&
      ReadRegistryString(HKEY_CLASSES_ROOT, (progId + L"\\shell\\open\\command").c_str(), nullptr,
                         command)) {
    std::wstring expanded(MAX_PATH * 2, L'\0');
    const DWORD expandedLen = ExpandEnvironmentStringsW(command.c_str(), expanded.data(),
                                                        static_cast<DWORD>(expanded.size()));
    if (expandedLen > 0 && expandedLen <= expanded.size()) {
      expanded.resize(expandedLen - 1);
      command = expanded;
    }
    // Hand the browser a real file:/// URL, never the raw path:
    // Chrome/Edge reject a bare "C:\Program Files\..." argument
    // with ERR_INVALID_URL (owner PC 2026-12-28), and a placeholder
    // that is already quoted ("%1") must not gain a second pair of
    // quotes. Percent-encode everything outside the URL-safe set so
    // spaces and non-ASCII folder names survive.
    std::wstring fileUrl = L"file:///";
    for (const unsigned char byte : WideToUtf8(pdfPath)) {
      const char ch = static_cast<char>(byte);
      const bool safe = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                        (ch >= '0' && ch <= '9') || ch == '/' || ch == ':' || ch == '-' ||
                        ch == '.' || ch == '_' || ch == '~';
      if (ch == '\\') {
        fileUrl += L'/';
      } else if (safe) {
        fileUrl += static_cast<wchar_t>(ch);
      } else {
        constexpr wchar_t kHex[] = L"0123456789ABCDEF";
        fileUrl += L'%';
        fileUrl += kHex[(byte >> 4) & 0xF];
        fileUrl += kHex[byte & 0xF];
      }
    }
    const std::size_t placeholder = command.find(L"%1");
    if (placeholder != std::wstring::npos) {
      const bool alreadyQuoted = placeholder > 0 && command[placeholder - 1] == L'"' &&
                                 placeholder + 2 < command.size() &&
                                 command[placeholder + 2] == L'"';
      command.replace(placeholder, 2, alreadyQuoted ? fileUrl : L"\"" + fileUrl + L"\"");
    } else {
      command += L" \"" + fileUrl + L"\"";
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring mutableCommand = command;
    if (CreateProcessW(nullptr, mutableCommand.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                       &startup, &process) != FALSE) {
      CloseHandle(process.hThread);
      CloseHandle(process.hProcess);
      return true;
    }
  }
  const auto opened = reinterpret_cast<INT_PTR>(
      ShellExecuteW(nullptr, L"open", pdfPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
  return opened > 32;
}

BufferedPaint::BufferedPaint(HWND, HDC targetDc, const RECT &rc) : targetDc_(targetDc), rc_(rc) {
  const int w = std::max(1L, rc.right - rc.left);
  const int h = std::max(1L, rc.bottom - rc.top);
  memDc_ = CreateCompatibleDC(targetDc);
  bmp_ = memDc_ ? CreateCompatibleBitmap(targetDc, w, h) : nullptr;
  if (!memDc_ || !bmp_) {
    // GDI allocation failure must not blank the window (the old code
    // selected a null bitmap and blitted undefined pixels). Fall back
    // to painting directly on the target DC: some flicker, never a
    // white/empty surface.
    if (bmp_) {
      DeleteObject(bmp_);
      bmp_ = nullptr;
    }
    if (memDc_) {
      DeleteDC(memDc_);
    }
    memDc_ = targetDc;
    return;
  }
  oldBmp_ = static_cast<HBITMAP>(SelectObject(memDc_, bmp_));
}

BufferedPaint::~BufferedPaint() {
  if (!bmp_) {
    return; // Direct-paint fallback: nothing to blit or release.
  }
  const int w = std::max(1L, rc_.right - rc_.left);
  const int h = std::max(1L, rc_.bottom - rc_.top);
  BitBlt(targetDc_, rc_.left, rc_.top, w, h, memDc_, 0, 0, SRCCOPY);
  SelectObject(memDc_, oldBmp_);
  DeleteObject(bmp_);
  DeleteDC(memDc_);
}

void ApplyRoundedWindowRegion(HWND hwnd, int radiusPx) {
  if (!hwnd)
    return;
  RECT rc{};
  GetWindowRect(hwnd, &rc);
  const int w = rc.right - rc.left;
  const int h = rc.bottom - rc.top;
  if (w <= 0 || h <= 0)
    return;
  HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, radiusPx * 2, radiusPx * 2);
  SetWindowRgn(hwnd, rgn, TRUE);
}

RECT MonitorWorkAreaForRect(const RECT &rc) {
  HMONITOR hMon = MonitorFromRect(&rc, MONITOR_DEFAULTTONEAREST);
  MONITORINFO mi{};
  mi.cbSize = sizeof(MONITORINFO);
  if (hMon && GetMonitorInfoW(hMon, &mi) && mi.rcWork.right > mi.rcWork.left &&
      mi.rcWork.bottom > mi.rcWork.top) {
    return mi.rcWork;
  }
  RECT wa{.left = 0,
          .top = 0,
          .right = GetSystemMetrics(SM_CXSCREEN),
          .bottom = GetSystemMetrics(SM_CYSCREEN)};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
  return wa;
}

void FitRectToWorkArea(RECT &rc, const RECT &workArea) {
  const int waW = workArea.right - workArea.left;
  const int waH = workArea.bottom - workArea.top;
  if (waW <= 0 || waH <= 0) {
    return;
  }
  const int w = std::clamp(static_cast<int>(rc.right - rc.left), 1, waW);
  const int h = std::clamp(static_cast<int>(rc.bottom - rc.top), 1, waH);
  rc.left = std::clamp(static_cast<int>(rc.left), static_cast<int>(workArea.left),
                       static_cast<int>(workArea.right) - w);
  rc.top = std::clamp(static_cast<int>(rc.top), static_cast<int>(workArea.top),
                      static_cast<int>(workArea.bottom) - h);
  rc.right = rc.left + w;
  rc.bottom = rc.top + h;
}

void FitRectToMonitorWorkArea(RECT &rc) {
  FitRectToWorkArea(rc, MonitorWorkAreaForRect(rc));
}

void ClampRectToMonitorWorkArea(RECT &rc) {
  const RECT wa = MonitorWorkAreaForRect(rc);
  const int waW = wa.right - wa.left;
  const int waH = wa.bottom - wa.top;
  if (waW <= 0 || waH <= 0) {
    return;
  }
  const int w = rc.right - rc.left;
  const int h = rc.bottom - rc.top;
  // Oversized rects anchor to the work-area origin; clamping the far
  // edge first and the near edge second (the old order) pushed them
  // back out past the far edge.
  rc.left = (w >= waW) ? wa.left
                       : std::clamp(static_cast<int>(rc.left), static_cast<int>(wa.left),
                                    static_cast<int>(wa.right) - w);
  rc.top = (h >= waH) ? wa.top
                      : std::clamp(static_cast<int>(rc.top), static_cast<int>(wa.top),
                                   static_cast<int>(wa.bottom) - h);
  rc.right = rc.left + w;
  rc.bottom = rc.top + h;
}

namespace {

// Intersections of `target` with each monitor work area, kept so the
// covered area can be measured as a union: mirrored or overlapping
// work areas must not count the same pixels twice (a window only 60%
// inside a mirrored pair would otherwise sum to 120% and look fully
// visible, so display-change recovery would never pull it back).
// Fixed capacity, no allocation on a display-change path; work areas
// beyond the cap are ignored, which can only under-count coverage and
// trigger the safe refit, never a false "visible".
constexpr size_t kMaxWorkAreaHits = 64;

struct WorkAreaCoverage {
  RECT target{};
  std::array<RECT, kMaxWorkAreaHits> hits{};
  size_t hitCount = 0;
};

BOOL CALLBACK CollectWorkAreaHits(HMONITOR hMon, HDC /*hdc*/, LPRECT /*rcMon*/, LPARAM lParam) {
  auto *coverage = reinterpret_cast<WorkAreaCoverage *>(lParam);
  MONITORINFO mi{};
  mi.cbSize = sizeof(MONITORINFO);
  if (GetMonitorInfoW(hMon, &mi) == FALSE) {
    return TRUE;
  }
  RECT hit{};
  if (IntersectRect(&hit, &coverage->target, &mi.rcWork) != FALSE &&
      coverage->hitCount < kMaxWorkAreaHits) {
    coverage->hits[coverage->hitCount++] = hit;
  }
  return TRUE;
}

// Exact union area of the hits by x-coordinate compression: between
// two adjacent distinct x edges the set of covering rects is
// constant, so merge the y-intervals of the rects spanning that slab.
long long WorkAreaUnionArea(const WorkAreaCoverage &coverage) {
  std::array<LONG, 2 * kMaxWorkAreaHits> xs{};
  size_t xCount = 0;
  for (size_t i = 0; i < coverage.hitCount; ++i) {
    xs[xCount++] = coverage.hits[i].left;
    xs[xCount++] = coverage.hits[i].right;
  }
  std::sort(xs.data(), xs.data() + xCount);
  const size_t uniqueXCount =
      static_cast<size_t>(std::unique(xs.data(), xs.data() + xCount) - xs.data());

  long long total = 0;
  std::array<std::pair<LONG, LONG>, kMaxWorkAreaHits> spans{};
  for (size_t slab = 0; slab + 1 < uniqueXCount; ++slab) {
    size_t spanCount = 0;
    for (size_t i = 0; i < coverage.hitCount; ++i) {
      const RECT &hit = coverage.hits[i];
      if (hit.left <= xs[slab] && hit.right >= xs[slab + 1]) {
        spans[spanCount++] = {hit.top, hit.bottom};
      }
    }
    std::sort(spans.data(), spans.data() + spanCount);
    long long coveredY = 0;
    LONG mergedTop = 0;
    LONG mergedBottom = 0;
    bool merging = false;
    for (size_t i = 0; i < spanCount; ++i) {
      if (!merging || spans[i].first > mergedBottom) {
        if (merging) {
          coveredY += static_cast<long long>(mergedBottom - mergedTop);
        }
        mergedTop = spans[i].first;
        mergedBottom = spans[i].second;
        merging = true;
      } else {
        mergedBottom = std::max(mergedBottom, spans[i].second);
      }
    }
    if (merging) {
      coveredY += static_cast<long long>(mergedBottom - mergedTop);
    }
    total += static_cast<long long>(xs[slab + 1] - xs[slab]) * coveredY;
  }
  return total;
}

} // namespace

bool RectMostlyVisibleOnWorkAreas(const RECT &rc) {
  const long long area =
      static_cast<long long>(rc.right - rc.left) * static_cast<long long>(rc.bottom - rc.top);
  if (area <= 0) {
    return false;
  }
  WorkAreaCoverage coverage{};
  coverage.target = rc;
  EnumDisplayMonitors(nullptr, nullptr, CollectWorkAreaHits, reinterpret_cast<LPARAM>(&coverage));
  // Fully (or near-fully, e.g. a taskbar-gap straddle) visible: the
  // user's position is valid, do not touch it. The union of hits is a
  // subset of rc, so it cannot exceed area; the clamp only guards
  // against arithmetic surprises.
  const long long covered = std::min(WorkAreaUnionArea(coverage), area);
  return covered * 100 >= area * 99;
}

UINT FitDpiForLogicalSize(UINT dpi, int logicalW, int logicalH, const RECT &workArea) {
  if (dpi == 0) {
    dpi = 96;
  }
  const int waW = workArea.right - workArea.left;
  const int waH = workArea.bottom - workArea.top;
  if (logicalW <= 0 || logicalH <= 0 || waW <= 0 || waH <= 0) {
    return dpi;
  }
  const int maxDpi = std::min(MulDiv(waW, 96, logicalW), MulDiv(waH, 96, logicalH));
  return std::min(dpi, static_cast<UINT>(std::max(48, maxDpi)));
}

RECT DpiChangedWindowRect(HWND hwnd, const RECT *suggested, int width, int height) {
  RECT anchor{};
  const bool haveSuggested = suggested != nullptr && suggested->right > suggested->left &&
                             suggested->bottom > suggested->top;
  if (haveSuggested) {
    anchor = *suggested;
  } else if (hwnd == nullptr || !GetWindowRect(hwnd, &anchor)) {
    anchor = RECT{.left = 0, .top = 0, .right = width, .bottom = height};
  }
  RECT rc{.left = anchor.left,
          .top = anchor.top,
          .right = anchor.left + std::max(1, width),
          .bottom = anchor.top + std::max(1, height)};
  // Fit against the suggested rect's monitor, not the resized rect's:
  // the system already chose that monitor for the DPI change.
  FitRectToWorkArea(rc, MonitorWorkAreaForRect(anchor));
  return rc;
}

namespace {

// Shared Direct2D/DirectWrite factories, created once. GDI RoundRect
// has no anti-aliasing (jagged corners, uneven 1px borders) and GDI
// DrawText shapes Bangla poorly at small sizes -- that was the
// "border sharp na, text crisp na" root cause. Shapes and text now
// render through a Direct2D DC render target bound to the paint HDC
// at 96 DPI (origin-translated, see BindTarget) so coordinates stay physical pixels; the 1px border
// is inset by half a pixel so it snaps onto the pixel grid instead of straddling two rows. Any
// failure falls back to the old GDI path.

template <typename T> class ComPtr {
public:
  ComPtr() = default;
  ~ComPtr() {
    Reset();
  }
  ComPtr(const ComPtr &) = delete;
  ComPtr &operator=(const ComPtr &) = delete;
  ComPtr(ComPtr &&other) noexcept : ptr_(other.ptr_) {
    other.ptr_ = nullptr;
  }
  ComPtr &operator=(ComPtr &&other) noexcept {
    if (this != &other) {
      Reset();
      ptr_ = other.ptr_;
      other.ptr_ = nullptr;
    }
    return *this;
  }
  void Reset() {
    if (ptr_ != nullptr) {
      ptr_->Release();
      ptr_ = nullptr;
    }
  }
  T *Get() const noexcept {
    return ptr_;
  }
  T *operator->() const noexcept {
    return ptr_;
  }
  explicit operator bool() const noexcept {
    return ptr_ != nullptr;
  }
  T **GetAddressOf() noexcept {
    return &ptr_;
  }

private:
  T *ptr_ = nullptr;
};

struct CrispFactories {
  ComPtr<ID2D1Factory> d2d;
  ComPtr<IDWriteFactory> dwrite;
  bool tried = false;
};

CrispFactories &Factories() {
  static CrispFactories factories;
  if (!factories.tried) {
    factories.tried = true;
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factories.d2d.GetAddressOf());
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                        reinterpret_cast<IUnknown **>(factories.dwrite.GetAddressOf()));
  }
  return factories;
}

D2D1_COLOR_F ToColorF(COLORREF col) noexcept {
  return D2D1::ColorF(GetRValue(col) / 255.0F, GetGValue(col) / 255.0F, GetBValue(col) / 255.0F,
                      1.0F);
}

// DC render target covering rc (plus a small margin for AA edges),
// or nullptr when Direct2D is unavailable.
ID2D1DCRenderTarget *BindTarget(HDC hdc, const RECT &rc) {
  CrispFactories &factories = Factories();
  if (!factories.d2d) {
    return nullptr;
  }
  const D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
      D2D1_RENDER_TARGET_TYPE_DEFAULT,
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96.0F, 96.0F,
      D2D1_RENDER_TARGET_USAGE_GDI_COMPATIBLE);
  // Cache one DC render target per thread and re-BindDC it: creating
  // a fresh DCRenderTarget for every shape/text (dozens per paint,
  // Welcome animation repainting at timer rate) storms CPU/GPU on a
  // 4 GB / old-i3 PC and can hang the desktop (owner report
  // 2026-12-27: install then PC hang / black screen). BindDC below
  // re-points the cached target at the caller's DC and rect.
  thread_local ComPtr<ID2D1DCRenderTarget> cachedTarget;
  if (!cachedTarget &&
      (FAILED(factories.d2d->CreateDCRenderTarget(&props, cachedTarget.GetAddressOf())) ||
       !cachedTarget)) {
    return nullptr;
  }
  ID2D1DCRenderTarget *target = cachedTarget.Get();
  RECT bind = rc;
  InflateRect(&bind, 2, 2);
  if (FAILED(target->BindDC(hdc, &bind))) {
    cachedTarget.Reset();
    return nullptr;
  }
  // BindDC makes the bind rect's top-left the render-target origin,
  // so without this translation every shape/text lands at
  // bind.left + x (double offset) -- the CI screenshot bug where
  // Settings content shifted right and labels vanished.
  target->SetTransform(
      D2D1::Matrix3x2F::Translation(static_cast<float>(-bind.left), static_cast<float>(-bind.top)));
  target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
  target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
  return target;
}

} // namespace

void FillRoundRect(HDC hdc, const RECT &rc, int radiusPx, COLORREF fillCol, COLORREF borderCol,
                   int borderWidth) {
  if (auto target = BindTarget(hdc, rc)) {
    const float half = borderWidth > 0 ? borderWidth / 2.0F : 0.0F;
    // The stroke is centred on the shape edge: inset by half the
    // stroke and shrink the radius by the same amount, so the outer
    // edge of the border lands exactly on rc (and on the window
    // region). Keeping the full radius made the painted corner half
    // a pixel rounder than the region, which anti-aliased into the
    // blurry pill border on the PC screenshot. Clamp to half the
    // smaller side so pill radii stay true semicircles.
    const float maxRadius =
        std::min(static_cast<float>(rc.right - rc.left), static_cast<float>(rc.bottom - rc.top)) /
        2.0F;
    const float radius = std::clamp(static_cast<float>(radiusPx) - half, 0.0F, maxRadius);
    const D2D1_ROUNDED_RECT shape = D2D1::RoundedRect(
        D2D1::RectF(static_cast<float>(rc.left) + half, static_cast<float>(rc.top) + half,
                    static_cast<float>(rc.right) - half, static_cast<float>(rc.bottom) - half),
        radius, radius);
    target->BeginDraw();
    ComPtr<ID2D1SolidColorBrush> fill;
    if (SUCCEEDED(target->CreateSolidColorBrush(ToColorF(fillCol), fill.GetAddressOf())) && fill) {
      target->FillRoundedRectangle(shape, fill.Get());
    }
    if (borderWidth > 0) {
      ComPtr<ID2D1SolidColorBrush> border;
      if (SUCCEEDED(target->CreateSolidColorBrush(ToColorF(borderCol), border.GetAddressOf())) &&
          border) {
        target->DrawRoundedRectangle(shape, border.Get(), static_cast<float>(borderWidth));
      }
    }
    if (SUCCEEDED(target->EndDraw())) {
      return;
    }
  }
  HBRUSH br = CreateSolidBrush(fillCol);
  HBRUSH oldBr = static_cast<HBRUSH>(SelectObject(hdc, br));
  HPEN pen = (borderWidth > 0) ? CreatePen(PS_SOLID, borderWidth, borderCol)
                               : static_cast<HPEN>(GetStockObject(NULL_PEN));
  HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, pen));
  RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, radiusPx * 2, radiusPx * 2);
  SelectObject(hdc, oldBr);
  SelectObject(hdc, oldPen);
  DeleteObject(br);
  if (borderWidth > 0)
    DeleteObject(pen);
}

void StrokeLine(HDC hdc, float x1, float y1, float x2, float y2, COLORREF col, float width) {
  const RECT rc{.left = static_cast<int>(std::min(x1, x2)) - 2,
                .top = static_cast<int>(std::min(y1, y2)) - 2,
                .right = static_cast<int>(std::max(x1, x2)) + 3,
                .bottom = static_cast<int>(std::max(y1, y2)) + 3};
  if (auto target = BindTarget(hdc, rc)) {
    target->BeginDraw();
    ComPtr<ID2D1SolidColorBrush> brush;
    if (SUCCEEDED(target->CreateSolidColorBrush(ToColorF(col), brush.GetAddressOf())) && brush) {
      target->DrawLine(D2D1::Point2F(x1, y1), D2D1::Point2F(x2, y2), brush.Get(), width);
    }
    if (SUCCEEDED(target->EndDraw())) {
      return;
    }
  }
  HPEN pen = CreatePen(PS_SOLID, std::max(1, static_cast<int>(std::lround(width))), col);
  HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, pen));
  MoveToEx(hdc, static_cast<int>(std::lround(x1)), static_cast<int>(std::lround(y1)), nullptr);
  LineTo(hdc, static_cast<int>(std::lround(x2)), static_cast<int>(std::lround(y2)));
  SelectObject(hdc, oldPen);
  DeleteObject(pen);
}

void StrokeEllipse(HDC hdc, const RECT &rc, COLORREF col, float width) {
  if (auto target = BindTarget(hdc, rc)) {
    const D2D1_ELLIPSE shape = D2D1::Ellipse(
        D2D1::Point2F((rc.left + rc.right) / 2.0F, (rc.top + rc.bottom) / 2.0F),
        (rc.right - rc.left) / 2.0F - width / 2.0F, (rc.bottom - rc.top) / 2.0F - width / 2.0F);
    target->BeginDraw();
    ComPtr<ID2D1SolidColorBrush> brush;
    if (SUCCEEDED(target->CreateSolidColorBrush(ToColorF(col), brush.GetAddressOf())) && brush) {
      target->DrawEllipse(shape, brush.Get(), width);
    }
    if (SUCCEEDED(target->EndDraw())) {
      return;
    }
  }
  HPEN pen = CreatePen(PS_SOLID, std::max(1, static_cast<int>(std::lround(width))), col);
  HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, pen));
  HBRUSH oldBr = static_cast<HBRUSH>(SelectObject(hdc, GetStockObject(NULL_BRUSH)));
  Ellipse(hdc, rc.left, rc.top, rc.right, rc.bottom);
  SelectObject(hdc, oldBr);
  SelectObject(hdc, oldPen);
  DeleteObject(pen);
}

void FillEllipse(HDC hdc, const RECT &rc, COLORREF col) {
  if (auto target = BindTarget(hdc, rc)) {
    const D2D1_ELLIPSE shape =
        D2D1::Ellipse(D2D1::Point2F((rc.left + rc.right) / 2.0F, (rc.top + rc.bottom) / 2.0F),
                      (rc.right - rc.left) / 2.0F, (rc.bottom - rc.top) / 2.0F);
    target->BeginDraw();
    ComPtr<ID2D1SolidColorBrush> brush;
    if (SUCCEEDED(target->CreateSolidColorBrush(ToColorF(col), brush.GetAddressOf())) && brush) {
      target->FillEllipse(shape, brush.Get());
    }
    if (SUCCEEDED(target->EndDraw())) {
      return;
    }
  }
  HBRUSH br = CreateSolidBrush(col);
  HPEN pen = CreatePen(PS_SOLID, 1, col);
  HBRUSH oldBr = static_cast<HBRUSH>(SelectObject(hdc, br));
  HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, pen));
  Ellipse(hdc, rc.left, rc.top, rc.right, rc.bottom);
  SelectObject(hdc, oldPen);
  SelectObject(hdc, oldBr);
  DeleteObject(pen);
  DeleteObject(br);
}

int DrawTextCrisp(HDC hdc, const wchar_t *text, RECT *rc, UINT flags) {
  text = UiText(text);
  if (hdc == nullptr || text == nullptr || rc == nullptr || (flags & DT_CALCRECT) != 0) {
    return DrawTextW(hdc, text, -1, rc, flags);
  }
  CrispFactories &factories = Factories();
  LOGFONTW lf{};
  HFONT font = static_cast<HFONT>(GetCurrentObject(hdc, OBJ_FONT));
  if (!factories.dwrite || font == nullptr || GetObjectW(font, sizeof(lf), &lf) == 0) {
    return DrawTextW(hdc, text, -1, rc, flags);
  }
  const float fontSize = static_cast<float>(std::max(1L, std::labs(lf.lfHeight)));
  // Bangla line height is ~1.6x the em size (matras above, descenders
  // below). Callers pass row/button-height rects (24-32px) that are
  // shorter than one Bangla line, and D2D1_DRAW_TEXT_OPTIONS_CLIP cut
  // the glyph tops/bottoms off -- the clipped Settings title, toggle
  // labels and button text on the PC screenshot. Single-line text
  // therefore gets a layout box of kBanglaLineFactor em, centred on
  // the caller's rect, and the render target binds to the expanded
  // box so nothing is clipped vertically.
  constexpr float kBanglaLineFactor = 1.7F;
  const float boxHeight = static_cast<float>(std::max(1L, rc->bottom - rc->top));
  const bool singleLine = (flags & DT_SINGLELINE) != 0 || (flags & DT_WORDBREAK) == 0;
  const float layoutHeight =
      singleLine ? std::max(boxHeight, fontSize * kBanglaLineFactor) : boxHeight;
  const float originY = static_cast<float>(rc->top) - (layoutHeight - boxHeight) / 2.0F;
  RECT bindRc = *rc;
  const int expandY = static_cast<int>((layoutHeight - boxHeight) / 2.0F) + 2;
  InflateRect(&bindRc, 2, expandY);
  auto target = BindTarget(hdc, bindRc);
  if (!target) {
    return DrawTextW(hdc, text, -1, rc, flags);
  }
  const auto weight = static_cast<DWRITE_FONT_WEIGHT>(std::clamp<LONG>(lf.lfWeight, 100, 950));
  ComPtr<IDWriteTextFormat> format;
  if (FAILED(factories.dwrite->CreateTextFormat(
          lf.lfFaceName, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
          fontSize, L"bn-BD", format.GetAddressOf())) ||
      !format) {
    return DrawTextW(hdc, text, -1, rc, flags);
  }
  format->SetTextAlignment((flags & DT_CENTER) != 0  ? DWRITE_TEXT_ALIGNMENT_CENTER
                           : (flags & DT_RIGHT) != 0 ? DWRITE_TEXT_ALIGNMENT_TRAILING
                                                     : DWRITE_TEXT_ALIGNMENT_LEADING);
  format->SetParagraphAlignment((flags & DT_VCENTER) != 0  ? DWRITE_PARAGRAPH_ALIGNMENT_CENTER
                                : (flags & DT_BOTTOM) != 0 ? DWRITE_PARAGRAPH_ALIGNMENT_FAR
                                                           : DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
  format->SetWordWrapping((flags & DT_WORDBREAK) != 0 ? DWRITE_WORD_WRAPPING_WRAP
                                                      : DWRITE_WORD_WRAPPING_NO_WRAP);
  // DT_END_ELLIPSIS was silently ignored before, so a label wider
  // than its button was hard-clipped at both ends instead of ending
  // in an ellipsis. Implement the trimming the call sites asked for.
  ComPtr<IDWriteInlineObject> ellipsis;
  if ((flags & DT_END_ELLIPSIS) != 0 &&
      SUCCEEDED(
          factories.dwrite->CreateEllipsisTrimmingSign(format.Get(), ellipsis.GetAddressOf())) &&
      ellipsis) {
    const DWRITE_TRIMMING trimming{
        .granularity = DWRITE_TRIMMING_GRANULARITY_CHARACTER, .delimiter = 0, .delimiterCount = 0};
    format->SetTrimming(&trimming, ellipsis.Get());
  }
  const float width = static_cast<float>(std::max(1L, rc->right - rc->left));
  ComPtr<IDWriteTextLayout> layout;
  if (FAILED(factories.dwrite->CreateTextLayout(text, static_cast<UINT32>(lstrlenW(text)),
                                                format.Get(), width, layoutHeight,
                                                layout.GetAddressOf())) ||
      !layout) {
    return DrawTextW(hdc, text, -1, rc, flags);
  }
  ComPtr<ID2D1SolidColorBrush> brush;
  target->BeginDraw();
  const HRESULT brushHr =
      target->CreateSolidColorBrush(ToColorF(GetTextColor(hdc)), brush.GetAddressOf());
  if (SUCCEEDED(brushHr) && brush) {
    // No CLIP option: the layout box already carries the full Bangla
    // line height; clipping to it is what cut the glyphs.
    target->DrawTextLayout(D2D1::Point2F(static_cast<float>(rc->left), originY), layout.Get(),
                           brush.Get(), D2D1_DRAW_TEXT_OPTIONS_NONE);
  }
  if (FAILED(target->EndDraw()) || FAILED(brushHr)) {
    return DrawTextW(hdc, text, -1, rc, flags);
  }
  return static_cast<int>(boxHeight);
}

namespace {

// Blend a brand colour toward mid grey for the inactive (English
// mode) logo, keeping the red/green identity readable but muted.
COLORREF MuteBrandColor(COLORREF col) noexcept {
  const auto mix = [](BYTE channel) {
    return static_cast<BYTE>((static_cast<int>(channel) + 128) / 2);
  };
  return RGB(mix(GetRValue(col)), mix(GetGValue(col)), mix(GetBValue(col)));
}

} // namespace

void DrawSubornoLogo(HDC hdc, const RECT &rc, bool active, const suborno::tsf::ThemePalette &pal,
                     bool roundOnly) {
  const int w = static_cast<int>(rc.right - rc.left);
  const int h = static_cast<int>(rc.bottom - rc.top);
  const int d = std::min(w, h);
  if (d <= 0) {
    return;
  }
  const int left = static_cast<int>(rc.left) + (w - d) / 2;
  const int top = static_cast<int>(rc.top) + (h - d) / 2;
  const RECT circle{.left = left, .top = top, .right = left + d, .bottom = top + d};

  // One logo everywhere (owner 2026-12-28, gemini-svg.svg): light
  // rounded square (#F4F5F6, inset 28/512, radius 108/512), thin
  // red/green outer ring, white ring, red left / green right split
  // circle (r 172/512) and a big white স centred. Fixed colours in
  // every theme and identical to the desktop .ico artwork
  // (resources/icons/suborno.svg), so Top Bar, Settings, About,
  // Welcome, menu, tray and desktop icon all match.
  static_cast<void>(pal);
  COLORREF red = RGB(229, 26, 34);  // logo red #E51A22
  COLORREF green = RGB(0, 106, 78); // logo green #006A4E
  COLORREF tile = RGB(244, 245, 246);
  if (!active) {
    red = MuteBrandColor(red);
    green = MuteBrandColor(green);
    tile = MuteBrandColor(tile);
  }

  // Direct2D anti-aliased shapes: GDI Ellipse/FillRgn left jagged
  // stair edges at Top Bar size (22px). Geometry is the SVG's
  // 512-unit viewBox scaled onto the square rect.
  const float u = d / 512.0F;
  const float cx = left + d / 2.0F;
  const float cy = top + d / 2.0F;
  bool drewLogo = false;
  if (auto target = BindTarget(hdc, circle)) {
    target->BeginDraw();
    ComPtr<ID2D1SolidColorBrush> redBrush;
    ComPtr<ID2D1SolidColorBrush> greenBrush;
    ComPtr<ID2D1SolidColorBrush> whiteBrush;
    ComPtr<ID2D1SolidColorBrush> tileBrush;
    CrispFactories &logoFactories = Factories();
    if (logoFactories.d2d &&
        SUCCEEDED(target->CreateSolidColorBrush(ToColorF(red), redBrush.GetAddressOf())) &&
        SUCCEEDED(target->CreateSolidColorBrush(ToColorF(green), greenBrush.GetAddressOf())) &&
        SUCCEEDED(target->CreateSolidColorBrush(ToColorF(RGB(255, 255, 255)),
                                                whiteBrush.GetAddressOf())) &&
        SUCCEEDED(target->CreateSolidColorBrush(ToColorF(tile), tileBrush.GetAddressOf())) &&
        redBrush && greenBrush && whiteBrush && tileBrush) {
      if (!roundOnly) {
        const D2D1_RECT_F tileRc =
            D2D1::RectF(left + 28.0F * u, top + 28.0F * u, left + 484.0F * u, top + 484.0F * u);
        target->FillRoundedRectangle(D2D1::RoundedRect(tileRc, 108.0F * u, 108.0F * u),
                                     tileBrush.Get());
      }
      // Half-disc path: arc from top to bottom plus the diameter.
      const auto halfDisc = [&](float radius, bool leftHalf, ID2D1SolidColorBrush *brush) {
        ComPtr<ID2D1PathGeometry> path;
        ComPtr<ID2D1GeometrySink> sink;
        if (FAILED(logoFactories.d2d->CreatePathGeometry(path.GetAddressOf())) || !path ||
            FAILED(path->Open(sink.GetAddressOf())) || !sink) {
          return;
        }
        sink->BeginFigure(D2D1::Point2F(cx, cy - radius), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddArc(D2D1::ArcSegment(
            D2D1::Point2F(cx, cy + radius), D2D1::SizeF(radius, radius), 0.0F,
            leftHalf ? D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE : D2D1_SWEEP_DIRECTION_CLOCKWISE,
            D2D1_ARC_SIZE_SMALL));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        if (SUCCEEDED(sink->Close())) {
          target->FillGeometry(path.Get(), brush);
        }
      };
      if (roundOnly) {
        // Top Bar: the split disc alone fills the rect -- no light
        // tile, no white ring behind it (owner 2026-12-28).
        halfDisc(d / 2.0F, true, redBrush.Get());
        halfDisc(d / 2.0F, false, greenBrush.Get());
      } else {
        // Thin outer ring (r 204 stroke 5): half discs under the white
        // ring (r 188 stroke 26, outer edge 201) leave the 5-unit ring.
        halfDisc(206.5F * u, true, redBrush.Get());
        halfDisc(206.5F * u, false, greenBrush.Get());
        target->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 201.0F * u, 201.0F * u),
                            whiteBrush.Get());
        halfDisc(172.0F * u, true, redBrush.Get());
        halfDisc(172.0F * u, false, greenBrush.Get());
      }
      drewLogo = SUCCEEDED(target->EndDraw());
    } else {
      target->EndDraw();
    }
  }
  if (!drewLogo) {
    // GDI fallback: same shapes, coarser edges.
    if (!roundOnly) {
      FillRoundRect(hdc, circle, std::max(2, d * 108 / 512), tile, tile, 1);
    }
    const auto discRect = [&](int radiusUnits) {
      const int r = d * radiusUnits / 512;
      return RECT{.left = left + d / 2 - r,
                  .top = top + d / 2 - r,
                  .right = left + d / 2 + r,
                  .bottom = top + d / 2 + r};
    };
    if (!roundOnly) {
      FillEllipse(hdc, discRect(207), green);
      FillEllipse(hdc, discRect(201), RGB(255, 255, 255));
    }
    const RECT inner = roundOnly ? circle : discRect(172);
    FillEllipse(hdc, inner, green);
    const int saved = SaveDC(hdc);
    IntersectClipRect(hdc, inner.left, inner.top, left + d / 2, inner.bottom);
    FillEllipse(hdc, inner, red);
    RestoreDC(hdc, saved);
  }

  // White dental স as a vector path, centred on its ink box.
  // Font text centred the Bangla line box (matra space above,
  // descender space below), so the glyph itself sat high in the
  // disc with empty space underneath (owner About screenshot
  // 2026-12-27). Its ink box is x 27..101, y 31.6..98.4; mapping
  // the ink-box centre onto the logo centre and scaling the ink
  // width to the SVG's 170/512 of the tile puts the স exactly in
  // the middle at every size -- Top Bar, Settings, About,
  // Welcome, menu and tray alike.
  constexpr float kSaInkCentreX = 64.0F; // (27 + 101) / 2
  constexpr float kSaInkCentreY = 65.0F; // (31.6 + 98.4) / 2
  constexpr float kSaInkWidth = 74.0F;   // 101 - 27
  const D2D1_POINT_2F centre =
      D2D1::Point2F((circle.left + circle.right) / 2.0F, (circle.top + circle.bottom) / 2.0F);
  // স ink width is 170/344 of the split-disc diameter; roundOnly
  // makes the disc fill the rect, so the স grows with it.
  const float discDiameter = roundOnly ? static_cast<float>(d) : d * 344.0F / 512.0F;
  const float saScale = (discDiameter * 170.0F / 344.0F) / kSaInkWidth;
  const auto P = [&](float x, float y) {
    return D2D1::Point2F(centre.x + (x - kSaInkCentreX) * saScale,
                         centre.y + (y - kSaInkCentreY) * saScale);
  };
  bool drewSa = false;
  CrispFactories &factories = Factories();
  if (factories.d2d) {
    if (auto target = BindTarget(hdc, circle)) {
      ComPtr<ID2D1PathGeometry> path;
      ComPtr<ID2D1GeometrySink> sink;
      if (SUCCEEDED(factories.d2d->CreatePathGeometry(path.GetAddressOf())) && path &&
          SUCCEEDED(path->Open(sink.GetAddressOf())) && sink) {
        sink->SetFillMode(D2D1_FILL_MODE_ALTERNATE);
        sink->BeginFigure(P(88.5F, 98.4F), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(P(80.2F, 94.8F));
        sink->AddLine(P(80.2F, 70.1F));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(78.6F, 66.6F), P(77.3F, 64.8F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(76.1F, 63.1F), P(74.3F, 63.1F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(72.5F, 63.1F), P(70.9F, 65.2F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(69.2F, 67.2F), P(66.1F, 73.1F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(62.8F, 79.3F), P(59.7F, 82.4F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(56.6F, 85.4F), P(52.1F, 85.4F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(46.5F, 85.4F), P(42.3F, 80.3F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(38.1F, 75.2F), P(34.7F, 67.4F)));
        sink->AddLine(P(39.7F, 64.7F));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(42.2F, 69.0F), P(44.0F, 70.4F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(45.9F, 71.8F), P(48.2F, 71.8F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(51.3F, 71.8F), P(53.6F, 68.7F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(55.9F, 65.6F), P(58.6F, 60.1F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(57.0F, 53.3F), P(52.8F, 50.9F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(48.6F, 48.4F), P(43.2F, 48.4F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(41.5F, 48.4F), P(40.0F, 48.5F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(38.6F, 48.7F), P(37.6F, 48.9F)));
        sink->AddLine(P(27.0F, 31.6F));
        sink->AddLine(P(96.6F, 31.6F));
        sink->AddLine(P(101.0F, 38.9F));
        sink->AddLine(P(89.3F, 38.9F));
        sink->AddLine(P(89.3F, 98.2F));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->BeginFigure(P(69.5F, 49.2F), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(72.9F, 49.2F), P(75.5F, 51.9F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(78.0F, 54.6F), P(80.7F, 60.6F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(80.5F, 57.4F), P(80.4F, 54.2F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(80.3F, 51.0F), P(80.3F, 48.0F)));
        sink->AddLine(P(80.3F, 38.9F));
        sink->AddLine(P(50.7F, 38.9F));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(55.7F, 40.9F), P(58.4F, 44.5F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(61.1F, 48.2F), P(62.0F, 53.7F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(64.1F, 50.9F), P(65.9F, 50.0F)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(67.8F, 49.2F), P(69.5F, 49.2F)));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        if (SUCCEEDED(sink->Close())) {
          target->BeginDraw();
          ComPtr<ID2D1SolidColorBrush> brush;
          if (SUCCEEDED(target->CreateSolidColorBrush(ToColorF(RGB(255, 255, 255)),
                                                      brush.GetAddressOf())) &&
              brush) {
            target->FillGeometry(path.Get(), brush.Get());
          }
          drewSa = SUCCEEDED(target->EndDraw());
        }
      }
    }
  }
  if (drewSa) {
    return;
  }
  // Direct2D unavailable: font fallback, nudged down by the line
  // box's empty descender space so the glyph still sits centred.
  const int ptSize = std::max(7, (d * 45) / 100); // 230/512 em
  HFONT font = CreateUiFont(96, ptSize, FW_BOLD, L"Nirmala UI");
  if (font == nullptr) {
    return;
  }
  HFONT oldFont = static_cast<HFONT>(SelectObject(hdc, font));
  const int oldBkMode = SetBkMode(hdc, TRANSPARENT);
  const COLORREF oldTextColor = SetTextColor(hdc, RGB(255, 255, 255));
  RECT textRc = circle;
  OffsetRect(&textRc, 0, std::max(1, d / 10));
  DrawTextCrisp(hdc, L"\u09B8", &textRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  SetTextColor(hdc, oldTextColor);
  SetBkMode(hdc, oldBkMode);
  SelectObject(hdc, oldFont);
  DeleteObject(font);
}

void DrawSubornoLogo(HDC hdc, const RECT &rc, bool active) {
  // The logo colours are fixed BD flag colours for every caller;
  // the palette argument is kept only for signature compatibility.
  suborno::tsf::ThemePalette pal{};
  DrawSubornoLogo(hdc, rc, active, pal);
}

void DrawShieldBornoBadge(HDC hdc, const RECT &rc, COLORREF /*badgeCol*/, bool activeState) {
  DrawSubornoLogo(hdc, rc, activeState);
}

void DrawGearIcon(HDC hdc, const RECT &rc, COLORREF col) {
  const int cx = (rc.left + rc.right) / 2;
  const int cy = (rc.top + rc.bottom) / 2;
  const int s = std::min(rc.right - rc.left, rc.bottom - rc.top);
  if (s <= 0) {
    return;
  }
  // Stroke-drawn like DrawCrossIcon: an outer ring, eight teeth and a
  // centre hole, all in one pen colour.
  const double outerR = std::max(4.0, s * 0.46);
  const double ringR = outerR * 0.72;
  const double holeR = std::max(1.5, outerR * 0.26);
  const float stroke = std::max(1.5F, s / 11.0F);

  constexpr double kPi = 3.14159265358979323846;
  for (int i = 0; i < 8; ++i) {
    const double angle = -kPi / 2.0 + i * (kPi / 4.0);
    const double cosA = std::cos(angle);
    const double sinA = std::sin(angle);
    StrokeLine(hdc, static_cast<float>(cx + ringR * cosA), static_cast<float>(cy + ringR * sinA),
               static_cast<float>(cx + outerR * cosA), static_cast<float>(cy + outerR * sinA), col,
               stroke);
  }
  const int ring = static_cast<int>(std::lround(ringR));
  StrokeEllipse(hdc, RECT{cx - ring, cy - ring, cx + ring, cy + ring}, col, stroke);
  const int hole = static_cast<int>(std::lround(holeR));
  StrokeEllipse(hdc, RECT{cx - hole, cy - hole, cx + hole, cy + hole}, col, stroke);
}

void DrawWrenchIcon(HDC hdc, const RECT &rc, COLORREF col) {
  DrawGearIcon(hdc, rc, col);
}

void DrawCrossIcon(HDC hdc, const RECT &rc, COLORREF col) {
  const float cx = (rc.left + rc.right) / 2.0F;
  const float cy = (rc.top + rc.bottom) / 2.0F;
  const int s = std::min(rc.right - rc.left, rc.bottom - rc.top);
  const float r = static_cast<float>(std::max(4, s / 4));
  const float stroke = std::max(1.5F, s / 11.0F);
  StrokeLine(hdc, cx - r, cy - r, cx + r, cy + r, col, stroke);
  StrokeLine(hdc, cx + r, cy - r, cx - r, cy + r, col, stroke);
}

void DrawMinusIcon(HDC hdc, const RECT &rc, COLORREF col) {
  const int cx = (rc.left + rc.right) / 2;
  const int cy = (rc.top + rc.bottom) / 2;
  const int r = std::max(4, static_cast<int>(std::min(rc.right - rc.left, rc.bottom - rc.top) / 4));
  HPEN pen = CreatePen(PS_SOLID, 1, col);
  HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, pen));
  MoveToEx(hdc, cx - r, cy, nullptr);
  LineTo(hdc, cx + r + 1, cy);
  SelectObject(hdc, oldPen);
  DeleteObject(pen);
}

void DrawPlusIcon(HDC hdc, const RECT &rc, COLORREF col) {
  const int cx = (rc.left + rc.right) / 2;
  const int cy = (rc.top + rc.bottom) / 2;
  const int r = std::max(4, static_cast<int>(std::min(rc.right - rc.left, rc.bottom - rc.top) / 4));
  HPEN pen = CreatePen(PS_SOLID, 1, col);
  HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, pen));
  MoveToEx(hdc, cx - r, cy, nullptr);
  LineTo(hdc, cx + r + 1, cy);
  MoveToEx(hdc, cx, cy - r, nullptr);
  LineTo(hdc, cx, cy + r + 1);
  SelectObject(hdc, oldPen);
  DeleteObject(pen);
}

void DrawChevronDown(HDC hdc, const RECT &rc, COLORREF col) {
  const float cx = (rc.left + rc.right) / 2.0F;
  const float cy = (rc.top + rc.bottom) / 2.0F;
  const int s = std::min(rc.right - rc.left, rc.bottom - rc.top);
  const float u = std::max(2.0F, s / 4.0F);
  const float stroke = std::max(1.5F, s / 11.0F);
  StrokeLine(hdc, cx - u, cy - u / 2.0F, cx, cy + u / 2.0F, col, stroke);
  StrokeLine(hdc, cx, cy + u / 2.0F, cx + u, cy - u / 2.0F, col, stroke);
}

void DrawChevronRight(HDC hdc, const RECT &rc, COLORREF col) {
  const float cx = (rc.left + rc.right) / 2.0F;
  const float cy = (rc.top + rc.bottom) / 2.0F;
  const int s = std::min(rc.right - rc.left, rc.bottom - rc.top);
  const float u = std::max(1.0F, s / 8.0F);
  const float stroke = std::max(1.5F, s / 11.0F);
  StrokeLine(hdc, cx - u, cy - 2.0F * u, cx + u, cy, col, stroke);
  StrokeLine(hdc, cx + u, cy, cx - u, cy + 2.0F * u, col, stroke);
}

void DrawCheckmark(HDC hdc, const RECT &rc, COLORREF col) {
  const float cx = (rc.left + rc.right) / 2.0F;
  const float cy = (rc.top + rc.bottom) / 2.0F;
  const float s = static_cast<float>(std::min(rc.right - rc.left, rc.bottom - rc.top));
  if (s <= 0.0F) {
    return;
  }
  // One stroked path with round caps/joins: two separate lines with
  // flat caps overlapped at the vertex and read as a thick, uneven
  // tick on the PC screenshot. Stroke is ~1/12 of the box (floor
  // 1.5px), not the old s/9 that ballooned in tall menu rows.
  const float stroke = std::clamp(s / 12.0F, 1.5F, 2.5F);
  const D2D1_POINT_2F p0 = D2D1::Point2F(cx - 0.32F * s, cy + 0.02F * s);
  const D2D1_POINT_2F p1 = D2D1::Point2F(cx - 0.10F * s, cy + 0.24F * s);
  const D2D1_POINT_2F p2 = D2D1::Point2F(cx + 0.36F * s, cy - 0.28F * s);
  CrispFactories &factories = Factories();
  if (factories.d2d) {
    if (auto target = BindTarget(hdc, rc)) {
      ComPtr<ID2D1PathGeometry> path;
      ComPtr<ID2D1GeometrySink> sink;
      ComPtr<ID2D1StrokeStyle> style;
      const D2D1_STROKE_STYLE_PROPERTIES styleProps = D2D1::StrokeStyleProperties(
          D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND,
          10.0F, D2D1_DASH_STYLE_SOLID, 0.0F);
      if (SUCCEEDED(factories.d2d->CreatePathGeometry(path.GetAddressOf())) && path &&
          SUCCEEDED(path->Open(sink.GetAddressOf())) && sink &&
          SUCCEEDED(
              factories.d2d->CreateStrokeStyle(styleProps, nullptr, 0, style.GetAddressOf())) &&
          style) {
        sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLine(p1);
        sink->AddLine(p2);
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        if (SUCCEEDED(sink->Close())) {
          target->BeginDraw();
          ComPtr<ID2D1SolidColorBrush> brush;
          if (SUCCEEDED(target->CreateSolidColorBrush(ToColorF(col), brush.GetAddressOf())) &&
              brush) {
            target->DrawGeometry(path.Get(), brush.Get(), stroke, style.Get());
          }
          if (SUCCEEDED(target->EndDraw())) {
            return;
          }
        }
      }
    }
  }
  StrokeLine(hdc, p0.x, p0.y, p1.x, p1.y, col, stroke);
  StrokeLine(hdc, p1.x, p1.y, p2.x, p2.y, col, stroke);
}

void DrawCheckBox(HDC hdc, const RECT &boxRc, bool checked, bool hovered,
                  const suborno::tsf::ThemePalette &pal, bool pressed, bool disabled) {
  const COLORREF bg = disabled  ? pal.surfaceDisabled
                      : pressed ? pal.surfaceActive
                      : hovered ? pal.surfaceHover
                                : pal.checkBoxBg;
  const COLORREF bd = disabled  ? pal.subtleBorder
                      : checked ? pal.textSecondary
                                : pal.checkBoxBorder;
  FillRoundRect(hdc, boxRc, 4, bg, bd, 1);
  if (checked) {
    DrawCheckmark(hdc, boxRc, disabled ? pal.textDisabled : pal.checkTick);
  }
}

void DrawDropdown(HDC hdc, const RECT &rc, const wchar_t *text, bool hovered, bool open, HFONT font,
                  UINT dpi, const suborno::tsf::ThemePalette &pal, bool pressed, bool disabled) {
  const COLORREF bg = disabled            ? pal.surfaceDisabled
                      : pressed           ? pal.surfaceActive
                      : (hovered || open) ? pal.surfaceHover
                                          : pal.surfaceBg;
  const COLORREF bd = disabled ? pal.subtleBorder : open ? pal.textSecondary : pal.border;
  FillRoundRect(hdc, rc, DpiScale(6, dpi), bg, bd, 1);

  SetBkMode(hdc, TRANSPARENT);
  SetTextColor(hdc, disabled ? pal.textDisabled : pal.textPrimary);
  HFONT oldF = static_cast<HFONT>(SelectObject(hdc, font));
  RECT textRc{.left = rc.left + DpiScale(12, dpi),
              .top = rc.top,
              .right = rc.right - DpiScale(28, dpi),
              .bottom = rc.bottom};
  DrawTextCrisp(hdc, text ? text : L"", &textRc,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
  SelectObject(hdc, oldF);

  RECT chevRc{.left = rc.right - DpiScale(24, dpi),
              .top = rc.top,
              .right = rc.right - DpiScale(6, dpi),
              .bottom = rc.bottom};
  DrawChevronDown(hdc, chevRc, disabled ? pal.textDisabled : pal.textPrimary);
}

void DrawSlider(HDC hdc, const RECT &trackRc, int minVal, int maxVal, int val, bool hovered,
                bool dragging, UINT dpi, const suborno::tsf::ThemePalette &pal, bool disabled) {
  const int cy = (trackRc.top + trackRc.bottom) / 2;
  const int trackH = DpiScale(4, dpi);
  RECT bar{.left = trackRc.left,
           .top = cy - trackH / 2,
           .right = trackRc.right,
           .bottom = cy + trackH / 2};
  const COLORREF trackCol = disabled ? pal.surfaceDisabled : pal.sliderTrack;
  FillRoundRect(hdc, bar, trackH, trackCol, trackCol, 0);

  const int span = std::max(1, maxVal - minVal);
  const int clamped = std::clamp(val, minVal, maxVal);
  const int usableW = std::max(1L, trackRc.right - trackRc.left);
  const int thumbX = trackRc.left + MulDiv(clamped - minVal, usableW, span);

  // Filled portion in accent so position reads at a glance.
  if (!disabled && thumbX > trackRc.left) {
    RECT filled{.left = trackRc.left, .top = bar.top, .right = thumbX, .bottom = bar.bottom};
    FillRoundRect(hdc, filled, trackH, pal.accent, pal.accent, 0);
  }
  // Thumb: Direct2D anti-aliased fill + crisp 1px ring, never the
  // jagged GDI Ellipse (owner: slider icon sharp/crisp/clean).
  const int radius = DpiScale((!disabled && (hovered || dragging)) ? 8 : 7, dpi);
  const RECT thumbRc{thumbX - radius, cy - radius, thumbX + radius, cy + radius};
  FillEllipse(hdc, thumbRc, disabled ? pal.textDisabled : pal.sliderThumb);
  StrokeEllipse(hdc, thumbRc, disabled ? pal.subtleBorder : pal.border, 1.0F);
}

HoverTooltip::~HoverTooltip() {
  Destroy();
}

void HoverTooltip::Destroy() {
  if (tip_) {
    DestroyWindow(tip_);
    tip_ = nullptr;
  }
  owner_ = nullptr;
  toolCount_ = 0;
}

void HoverTooltip::SetTools(HWND owner, HINSTANCE hInst, const RECT *rects,
                            const wchar_t *const *texts, size_t count) {
  if (!owner) {
    return;
  }
  if (!tip_ || owner_ != owner) {
    Destroy();
    tip_ = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr,
                           WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT, CW_USEDEFAULT,
                           CW_USEDEFAULT, CW_USEDEFAULT, owner, nullptr, hInst, nullptr);
    if (!tip_) {
      return;
    }
    owner_ = owner;
    // Match the usual Windows hover delay instead of appearing instantly.
    SendMessageW(tip_, TTM_SETDELAYTIME, TTDT_INITIAL, 600);
    SendMessageW(tip_, TTM_SETMAXTIPWIDTH, 0, 320);
  }
  for (size_t i = 0; i < toolCount_; ++i) {
    TOOLINFOW ti{};
    ti.cbSize = sizeof(ti);
    ti.hwnd = owner;
    ti.uId = static_cast<UINT_PTR>(i + 1);
    SendMessageW(tip_, TTM_DELTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
  }
  toolCount_ = 0;
  for (size_t i = 0; i < count; ++i) {
    if (!texts[i] || IsRectEmpty(&rects[i])) {
      continue;
    }
    TOOLINFOW ti{};
    ti.cbSize = sizeof(ti);
    ti.uFlags = TTF_SUBCLASS;
    ti.hwnd = owner;
    ti.uId = static_cast<UINT_PTR>(toolCount_ + 1);
    ti.rect = rects[i];
    ti.lpszText = const_cast<wchar_t *>(UiText(texts[i]));
    if (SendMessageW(tip_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&ti))) {
      ++toolCount_;
    }
  }
}

} // namespace suborno::app::draw
