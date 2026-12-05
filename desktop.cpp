// Core Shift Desktop Native, 2026-12-05. GPL-3.0-only.
// Win32/GDI desktop shell. No browser runtime, resident helper or working-set trimming.
#define _WIN32_WINNT 0x0A00
#define NTDDI_VERSION 0x0A000004
#define _UNICODE
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <propsys.h>
#include <strsafe.h>
#include <stdint.h>
#include <stdio.h>
#include <wchar.h>
#include "audio.h"
#include "tray.h"

constexpr int MAXAPP = 48, MAXPIN = 24, MAXWIN = 32;
constexpr UINT TRAY = WM_APP + 1, PANEL = WM_APP + 2, OPTIONS = WM_APP + 3, REVEAL = WM_APP + 4,
               AUDIO = WM_APP + 5, STATUS = WM_APP + 6;
constexpr COLORREF bg = RGB(15, 22, 34), tile = RGB(36, 45, 60), hot = RGB(48, 66, 88),
                   blue = RGB(82, 158, 255), white = RGB(241, 246, 255), muted = RGB(171, 186, 205);
static HWND dock, notch, tip, bar, prefs, splash;
static bool showLogo = true;
static ULONGLONG splashStart;
static int sizeMode = 1, tone = 0;
static const COLORREF palette[] = {RGB(102, 174, 255), RGB(73, 218, 187), RGB(184, 154, 255),
                                   RGB(255, 170, 93), RGB(255, 137, 174)};
static COLORREF accent = palette[0];
static int dockPercent() { return sizeMode == 0 ? 100 : sizeMode == 1 ? 120 : 145; }
static void showPreferences();
static HINSTANCE inst;
static HFONT normal, bold, small, heading;
static HICON logo;
static UINT trayCreated;
static bool expanded, menuOpen, dragVol, hideBar = true, smart = true, clock24 = true, keepOpen,
                                         barWasVisible, quitting;
static int dpi = 96, sw, sh, bottom, hover = -1, nh = -1, vol = 0, first = 0, slots = 1;
static bool mutedAudio;
static ULONGLONG revealUntil, barUntil, leaveAt;
static wchar_t ini[MAX_PATH], clockText[32], dateText[96];
static int scale(int v) { return MulDiv(v, dpi, 96); }
static int dockDpi() { return MulDiv(dpi, dockPercent(), 100); }
static int ds(int v) { return MulDiv(v, dockDpi(), 96); }
static int dl(int v) { return MulDiv(v, 96, dockDpi()); }
static int logical(int v) { return MulDiv(v, 96, dpi); }
static bool same(const wchar_t *a, const wchar_t *b) { return lstrcmpiW(a, b) == 0; }
template <size_t N> static void copy(wchar_t (&d)[N], const wchar_t *s) { StringCchCopyW(d, N, s ? s : L""); }
static void save(const wchar_t *k, bool v) {
  WritePrivateProfileStringW(L"Desktop", k, v ? L"1" : L"0", ini);
}
static bool pref(const wchar_t *k, bool v) { return GetPrivateProfileIntW(L"Desktop", k, v, ini) != 0; }
#include "workarea.h"
static bool autoNotch = true, dragHeader = false, movedHeader = false;
static int notchPos = 500, notchTop = 0, dragStart = 0, dragLeft = 0;
static int clampPos(int p) { return p < 0 ? 0 : p > 1000 ? 1000 : p; }
static int notchLeft(int width) { return MulDiv(sw - scale(width), notchPos, 1000); }
static bool onNotchEdge(POINT p) {
  int left = notchLeft(144);
  return p.x >= left && p.x < left + scale(144) && p.y >= notchTop && p.y < notchTop + scale(4);
}
struct Pin {
  wchar_t path[MAX_PATH], args[512];
};
static Pin pins[MAXPIN];
static int np;
struct App {
  wchar_t path[MAX_PATH], name[128];
  HWND win[MAXWIN];
  int n, pin;
  HICON icon;
  bool plate;
};
static App apps[MAXAPP], nextApps[MAXAPP];
static int count, nnext;
static int find(App *a, int n, const wchar_t *p) {
  for (int i = 0; i < n; i++)
    if (same(a[i].path, p))
      return i;
  return -1;
}
static const wchar_t *base(const wchar_t *p) {
  auto q = wcsrchr(p, L'\\');
  return q ? q + 1 : p;
}
static void pinsSave() {
  wchar_t key[32];
  WritePrivateProfileStringW(L"Pins", nullptr, nullptr, ini);
  for (int i = 0; i < np; i++) {
    StringCchPrintfW(key, 32, L"Path%d", i);
    WritePrivateProfileStringW(L"Pins", key, pins[i].path, ini);
    StringCchPrintfW(key, 32, L"Args%d", i);
    WritePrivateProfileStringW(L"Pins", key, pins[i].args, ini);
  }
  save(L"Initialized", true);
}
static void addPin(const wchar_t *p, const wchar_t *args = L"") {
  if (np >= MAXPIN || !p[0] || GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES)
    return;
  for (int i = 0; i < np; i++)
    if (same(pins[i].path, p))
      return;
  copy(pins[np].path, p);
  copy(pins[np].args, args);
  np++;
}
static void load() {
  wchar_t dir[MAX_PATH];
  GetEnvironmentVariableW(L"APPDATA", dir, MAX_PATH);
  StringCchCatW(dir, MAX_PATH, L"\\CoreShiftNative");
  CreateDirectoryW(dir, nullptr);
  StringCchPrintfW(ini, MAX_PATH, L"%s\\desktop.ini", dir);
  HANDLE f = CreateFileW(ini, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (f != INVALID_HANDLE_VALUE) {
    WORD bom = 0xfeff;
    DWORD n;
    WriteFile(f, &bom, 2, &n, nullptr);
    CloseHandle(f);
  }
  sizeMode = GetPrivateProfileIntW(L"Desktop", L"DockSize", 1, ini);
  tone = GetPrivateProfileIntW(L"Desktop", L"Accent", 0, ini);
  if (sizeMode < 0 || sizeMode > 2)
    sizeMode = 1;
  if (tone < 0 || tone > 4)
    tone = 0;
  accent = palette[tone];
  readArea();
  showLogo = pref(L"StartupLogo", true);
  keepOpen = pref(L"KeepOpen", false);
  autoNotch = pref(L"AutoNotch", true) && !keepOpen;
  notchPos = clampPos(GetPrivateProfileIntW(L"Desktop", L"NotchPos", 500, ini));
  smart = pref(L"Smart", true);
  hideBar = pref(L"HideTaskbar", true);
  clock24 = pref(L"Clock24", true);
  if (!pref(L"Initialized", false)) {
    wchar_t p[MAX_PATH];
    GetWindowsDirectoryW(p, MAX_PATH);
    StringCchCatW(p, MAX_PATH, L"\\explorer.exe");
    addPin(p);
    ExpandEnvironmentStringsW(L"%ProgramFiles%\\BraveSoftware\\Brave-Browser\\Application\\brave.exe", p,
                              MAX_PATH);
    addPin(p);
    pinsSave();
  } else
    for (int i = 0; i < MAXPIN; i++) {
      wchar_t k[32], p[MAX_PATH], a[512];
      StringCchPrintfW(k, 32, L"Path%d", i);
      GetPrivateProfileStringW(L"Pins", k, L"", p, MAX_PATH, ini);
      StringCchPrintfW(k, 32, L"Args%d", i);
      GetPrivateProfileStringW(L"Pins", k, L"", a, 512, ini);
      addPin(p, a);
    }
}
static void run(const wchar_t *p, const wchar_t *a = nullptr) {
  if ((INT_PTR)ShellExecuteW(nullptr, L"open", p, a && *a ? a : nullptr, nullptr, SW_SHOWNORMAL) <= 32)
    MessageBoxW(dock, L"Uygulama açılamadı.", L"Core Shift", MB_OK | MB_ICONWARNING);
}
static void chord(WORD a, WORD b = 0, WORD c = 0) {
  WORD k[] = {a, b, c};
  int n = c ? 3 : b ? 2 : 1;
  INPUT in[6] = {};
  for (int i = 0; i < 2 * n; i++) {
    in[i].type = INPUT_KEYBOARD;
    in[i].ki.wVk = k[i < n ? i : 2 * n - 1 - i];
    in[i].ki.dwFlags = i < n ? 0 : KEYEVENTF_KEYUP;
  }
  SendInput(2 * n, in, sizeof(INPUT));
}
static BOOL CALLBACK collect(HWND w, LPARAM) {
  if (!IsWindowVisible(w) || w == dock || w == notch || w == tip || w == GetShellWindow() ||
      !GetWindowTextLengthW(w))
    return TRUE;
  LONG_PTR ex = GetWindowLongPtrW(w, GWL_EXSTYLE);
  if ((ex & WS_EX_TOOLWINDOW) || (!(ex & WS_EX_APPWINDOW) && GetWindow(w, GW_OWNER)))
    return TRUE;
  DWORD cloak = 0;
  DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloak, sizeof cloak);
  if (cloak)
    return TRUE;
  DWORD pid = 0;
  GetWindowThreadProcessId(w, &pid);
  if (pid == GetCurrentProcessId())
    return TRUE;
  HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!h)
    return TRUE;
  wchar_t p[MAX_PATH];
  DWORD len = MAX_PATH;
  BOOL ok = QueryFullProcessImageNameW(h, 0, p, &len);
  CloseHandle(h);
  if (!ok)
    return TRUE;
  auto exe = base(p);
  if (same(exe, L"ShellExperienceHost.exe") || same(exe, L"SearchHost.exe") ||
      same(exe, L"StartMenuExperienceHost.exe") || same(exe, L"TextInputHost.exe"))
    return TRUE;
  int i = find(nextApps, nnext, p);
  if (i < 0) {
    if (nnext >= MAXAPP)
      return TRUE;
    i = nnext++;
    copy(nextApps[i].path, p);
    nextApps[i].pin = -1;
  }
  App &a = nextApps[i];
  if (a.n < MAXWIN)
    a.win[a.n++] = w;
  return TRUE;
}
static bool needsPlate(HICON);
static bool monochromeApp(const App &a) {
  return same(base(a.path), L"ChatGPT.exe") || same(base(a.path), L"Codex.exe");
}
static HICON iconFor(App &a) {
  HICON icon = nullptr;
  // Some packaged clients expose only a small caption icon. Read their installed artwork on demand.
  if (monochromeApp(a)) {
    wchar_t path[1024];
    if (SUCCEEDED(StringCchCopyW(path, 1024, a.path))) {
      auto slash = wcsrchr(path, L'\\');
      if (slash &&
          SUCCEEDED(StringCchCopyW(slash, 1024 - (slash - path), L"\\resources\\chatgpt-app-light.ico"))) {
        icon = (HICON)LoadImageW(nullptr, path, IMAGE_ICON, 256, 256, LR_LOADFROMFILE);
        if (icon)
          return icon;
      }
    }
  }
  // Prefer the high-resolution group in the application resource over a caption-sized icon.
  if (!monochromeApp(a) &&
      PrivateExtractIconsW(a.path, 0, 128, 128, &icon, nullptr, 1, LR_DEFAULTCOLOR) == 1 && icon)
    return icon;
  DWORD_PTR v = 0;
  if (a.n)
    SendMessageTimeoutW(a.win[0], WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 35, &v);
  if (v)
    icon = CopyIcon((HICON)v);
  if (!icon)
    ExtractIconExW(a.path, 0, &icon, nullptr, 1);
  return icon;
}
static void layout();
static void refresh() {
  ZeroMemory(nextApps, sizeof nextApps);
  nnext = np;
  for (int i = 0; i < np; i++) {
    copy(nextApps[i].path, pins[i].path);
    nextApps[i].pin = i;
  }
  EnumWindows(collect, 0);
  // Keep running apps in stable positions when focus changes.
  int pos = np;
  for (int i = 0; i < count; i++) {
    int j = find(nextApps, nnext, apps[i].path);
    if (j < pos)
      continue;
    App tmp = nextApps[pos];
    nextApps[pos] = nextApps[j];
    nextApps[j] = tmp;
    pos++;
  }
  for (int i = 0; i < nnext; i++) {
    App &a = nextApps[i];
    int old = find(apps, count, a.path);
    if (old >= 0) {
      a.icon = apps[old].icon;
      a.plate = apps[old].plate;
      apps[old].icon = nullptr;
    }
    if (!a.icon) {
      a.icon = iconFor(a);
      a.plate = needsPlate(a.icon);
    }
    copy(a.name, base(a.path));
    auto ext = wcsrchr(a.name, L'.');
    if (ext)
      *ext = 0;
    if (same(a.name, L"explorer"))
      copy(a.name, L"Dosya Gezgini");
    if (same(a.name, L"brave"))
      copy(a.name, L"Brave");
  }
  for (int i = 0; i < count; i++)
    if (apps[i].icon)
      DestroyIcon(apps[i].icon);
  bool resized = count != nnext;
  count = nnext;
  CopyMemory(apps, nextApps, sizeof apps);
  if (resized)
    layout();
  InvalidateRect(dock, nullptr, FALSE);
}
static void activate(HWND w) {
  if (!IsWindow(w))
    return;
  if (IsIconic(w))
    ShowWindowAsync(w, SW_RESTORE);
  HWND popup = GetLastActivePopup(w);
  if (popup != w && IsWindowVisible(popup) && !IsWindowEnabled(w))
    w = popup;
  if (!SetForegroundWindow(w) && GetForegroundWindow() != w)
    SwitchToThisWindow(w, TRUE);
}
static HWND cycle(const App &a, HWND fg) {
  if (!a.n)
    return nullptr;
  bool found = false;
  HWND low = a.win[0], next = nullptr;
  for (int i = 0; i < a.n; i++) {
    HWND w = a.win[i];
    if (w == fg)
      found = true;
    if ((UINT_PTR)w < (UINT_PTR)low)
      low = w;
    if ((UINT_PTR)w > (UINT_PTR)fg && (!next || (UINT_PTR)w < (UINT_PTR)next))
      next = w;
  }
  return found ? (next ? next : low) : a.win[0];
}
static void appClick(int i, bool fresh) {
  if (i < 0 || i >= count)
    return;
  App &a = apps[i];
  HWND fg = GetForegroundWindow();
  if (fresh || !a.n) {
    run(a.path, a.pin >= 0 ? pins[a.pin].args : nullptr);
    return;
  }
  HWND w = cycle(a, fg);
  if (a.n == 1 && fg == w && !IsIconic(w))
    ShowWindowAsync(w, SW_MINIMIZE);
  else
    activate(w);
}
#include <math.h>
static COLORREF mixColor(COLORREF, COLORREF, int);
// Blend the fractional edge of each rounded corner into the underlying surface.
static void box(HDC d, int x, int y, int w, int h, int r, COLORREF c) {
  int l = scale(x), t = scale(y), right = scale(x + w), bottom = scale(y + h);
  if (right <= l || bottom <= t)
    return;
  int radius = scale(r);
  if (radius * 2 > right - l)
    radius = (right - l) / 2;
  if (radius * 2 > bottom - t)
    radius = (bottom - t) / 2;
  SetDCBrushColor(d, c);
  auto span = [&](int a, int b, int u, int v) {
    RECT rc = {a, b, u, v};
    FillRect(d, &rc, (HBRUSH)GetStockObject(DC_BRUSH));
  };
  span(l, t + radius, right, bottom - radius);
  if (!radius)
    return;
  COLORREF surround[2][2] = {{GetPixel(d, l, t), GetPixel(d, right - 1, t)},
                             {GetPixel(d, l, bottom - 1), GetPixel(d, right - 1, bottom - 1)}};
  for (int k = 0; k < radius; k++) {
    double dy = radius - k - 0.5, edge = radius - sqrt(radius * radius - dy * dy);
    int inset = int(edge), coverage = int((1 + inset - edge) * 100 + 0.5);
    for (int side = 0; side < 2; side++) {
      int row = side ? bottom - 1 - k : t + k;
      span(l + inset + 1, row, right - inset - 1, row + 1);
      SetPixelV(d, l + inset, row, mixColor(surround[side][0], c, coverage));
      SetPixelV(d, right - inset - 1, row, mixColor(surround[side][1], c, coverage));
    }
  }
}
static void label(HDC d, int x, int y, int w, int h, LPCWSTR t, HFONT font, COLORREF c = white,
                  bool left = false) {
  RECT r = {scale(x), scale(y), scale(x + w), scale(y + h)};
  auto prev = SelectObject(d, font);
  SetTextColor(d, c);
  SetBkMode(d, TRANSPARENT);
  DrawTextW(d, t, -1, &r,
            DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX | (left ? DT_LEFT : DT_CENTER));
  SelectObject(d, prev);
}
#include "artwork.h"
static Mark glyph[] = {Search, Search, Calendar, Sound, Up};
static const wchar_t *names[] = {L"Başlat · sağ tık: Core Shift", L"Ara", L"Takvim ve bildirimler",
                                 L"Ses çıkışı · tekerlek: ses · orta tık: sessiz", L"Sistem tepsisi"};
constexpr int fixed = 5;
static int visible() { return count < slots ? count : slots; }
static int dw() { return 16 + fixed * 46 + (count ? 10 + visible() * 46 : 0); }
static int dockHit(int x) {
  if (x < 8)
    return -1;
  x -= 8;
  if (x < fixed * 46)
    return x / 46;
  x -= fixed * 46 + 10;
  return x >= 0 && x < visible() * 46 ? fixed + first + x / 46 : -1;
}
static void drawDock(HDC d) {
  int saved = dpi;
  dpi = dockDpi();
  HWND fg = GetForegroundWindow();
  for (int i = 0; i < fixed + visible(); i++) {
    int id = i < fixed ? i : i + first, x = 9 + i * 46 + (i >= fixed ? 10 : 0);
    bool active = false;
    if (i >= fixed) {
      App &a = apps[id - fixed];
      for (int j = 0; j < a.n; j++)
        if (a.win[j] == fg)
          active = true;
    }
    COLORREF surface = id == hover ? mixColor(tile, accent, 25) : active ? mixColor(tile, accent, 17) : tile;
    box(d, x, 6, 39, 39, 12, mixColor(surface, white, 10));
    box(d, x, 7, 39, 38, 12, surface);
    if (!i)
      icon(d, x + 2, 9, 35, logo);
    else if (i < fixed)
      mark(d, x + 7, 14, 24, glyph[i], id == hover ? accent : white);
    else {
      App &a = apps[id - fixed];
      if (a.plate || monochromeApp(a)) {
        box(d, x + 4, 11, 31, 30, 9, RGB(242, 245, 250));
        icon(d, x + 7, 14, 25, a.icon);
      } else
        icon(d, x + 5, 11, 29, a.icon);
      if (a.n)
        box(d, x + (active ? 7 : 14), 48, active ? 24 : 10, 3, 2, accent);
      if (a.n > 1) {
        wchar_t n[8];
        StringCchPrintfW(n, 8, L"%d", a.n);
        box(d, x + 26, 3, 16, 16, 8, blue);
        label(d, x + 26, 3, 16, 16, n, small, bg);
      }
    }
  }
  if (count)
    box(d, 8 + fixed * 46, 12, 1, 28, 0, hot);
  if (first)
    box(d, 8 + fixed * 46 + 4, 21, 2, 10, 1, blue);
  if (first + slots < count)
    box(d, dw() - 8, 21, 2, 10, 1, accent);
  dpi = saved;
}
#include "calendar.h"
constexpr UINT SHOWCAL = WM_APP + 30, COLLAPSE = WM_APP + 31;
static bool waitForLeave = false;
static int notchHit(int x, int y) {
  if (!expanded)
    return 0;
  if (y < 42 && x >= 304)
    return closePanel;
  if (calendarOpen)
    return calendarHit(x, y);
  if (y < 40)
    return x >= 40 && x < 214 ? 11 : x >= 214 ? closePanel : -1;
  if (y >= 48 && y < 88)
    return x < 178 ? 1 : 2;
  if (y >= 96 && y < 136)
    return x < 178 ? 3 : 4;
  if (y >= 146 && y < 184)
    return x < 50 ? 5 : x >= 293 ? 7 : 6;
  if (y >= 194 && y < 232)
    return x < 72 ? 8 : x < 124 ? 9 : x < 176 ? 10 : x < 230 ? 11 : x < 284 ? 12 : 13;
  return -1;
}
static void drawNotch(HDC d) {
  if (!expanded) {
    label(d, 0, 0, 144, 34, clockText, bold);
    return;
  }
  if (calendarOpen) {
    drawCalendar(d);
    return;
  }
  icon(d, 17, 10, 22, logo);
  label(d, 48, 5, 166, 32, dateText, normal, nh == 11 ? white : accent, true);
  notchHeader(d);
  const wchar_t *titles[] = {L"Wi-Fi ve ağ", L"Bluetooth", L"Ses çıkışı", L"Hızlı ayarlar"};
  const Mark icons[] = {Wifi, Bluetooth, Phones, Sliders};
  for (int i = 0; i < 4; i++) {
    int x = 16 + (i % 2) * 166, y = 48 + (i / 2) * 48;
    box(d, x, y, 158, 40, 12, nh == i + 1 ? hot : i == 2 ? mixColor(bg, accent, 32) : tile);
    mark(d, x + 12, y + 10, 20, icons[i], i == 2 ? white : accent);
    label(d, x + 43, y, 106, 40, titles[i], normal, white, true);
  }
  mark(d, 23, 155, 20, mutedAudio ? Mute : Sound);
  box(d, 56, 162, 174, 6, 3, hot);
  box(d, 56, 162, 174 * vol / 100, 6, 3, mutedAudio ? muted : accent);
  box(d, 50 + 174 * vol / 100, 159, 12, 12, 6, white);
  wchar_t pct[16];
  StringCchPrintfW(pct, 16, L"%d%%", vol);
  label(d, 237, 146, 48, 38, pct, normal);
  box(d, 298, 148, 40, 34, 10, nh == 7 ? hot : tile);
  mark(d, 308, 155, 20, Phones, accent);
  const Mark controls[] = {Prev, Play, Next, Calendar, Sun, More};
  for (int i = 0; i < 6; i++) {
    int x = 17 + i * 54;
    box(d, x, 194, 48, 36, 10, nh == 8 + i ? hot : tile);
    mark(d, x + 14, 202, 20, controls[i], i == 1 ? accent : white);
  }
}
static wchar_t tipText[168];
static void paint(HWND w) {
  PAINTSTRUCT ps;
  HDC dc = BeginPaint(w, &ps);
  RECT r;
  GetClientRect(w, &r);
  HDC d = CreateCompatibleDC(dc);
  HBITMAP bm = CreateCompatibleBitmap(dc, r.right, r.bottom);
  auto old = SelectObject(d, bm);
  SetDCBrushColor(d, bg);
  FillRect(d, &r, (HBRUSH)GetStockObject(DC_BRUSH));
  if (w == splash) {
    icon(d, 56, 16, 88, logo);
    label(d, 0, 108, 200, 30, L"Core Shift", heading);
    label(d, 0, 139, 200, 20, L"Desktop", normal, accent);
  } else if (w == dock)
    drawDock(d);
  else if (w == notch)
    drawNotch(d);
  else
    label(d, 5, 0, logical(r.right) - 10, 28, tipText, normal);
  BitBlt(dc, 0, 0, r.right, r.bottom, d, 0, 0, SRCCOPY);
  SelectObject(d, old);
  DeleteObject(bm);
  DeleteDC(d);
  EndPaint(w, &ps);
}
static void place(HWND w, int x, int y, int width, int height, int radius, int side) {
  int a = scale(width), b = scale(height), r = scale(radius);
  HRGN region = CreateRoundRectRgn(0, side < 0 ? -r : 0, a + 1, b + 1 + (side > 0 ? r : 0), 2 * r, 2 * r);
  if (!SetWindowRgn(w, region, FALSE))
    DeleteObject(region);
  SetWindowPos(w, HWND_TOPMOST, x, y, a, b, SWP_NOACTIVATE);
  InvalidateRect(w, nullptr, FALSE);
}
static void layout() {
  sw = GetSystemMetrics(SM_CXSCREEN);
  sh = GetSystemMetrics(SM_CYSCREEN);
  RECT work;
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
  bottom = hideBar ? sh : work.bottom;
  slots = (dl(sw) - fixed * 46 - 56) / 46;
  if (slots < 1)
    slots = 1;
  if (first + slots > count)
    first = count - slots;
  if (first < 0)
    first = 0;
  int nw = expanded ? 356 : 144;
  notchTop = work.top;
  place(notch, notchLeft(nw), notchTop, nw, expanded ? (calendarOpen ? calHeight : 246) : 35, 19, -1);
  int saved = dpi;
  dpi = dockDpi();
  place(dock, (sw - scale(dw())) / 2, bottom - scale(54), dw(), 54, 19, 1);
  dpi = saved;
}
static void showTip(int id) {
  if (id < 0 || id >= fixed + count) {
    ShowWindow(tip, SW_HIDE);
    return;
  }
  copy(tipText, id < fixed ? names[id] : apps[id - fixed].name);
  RECT r;
  GetWindowRect(dock, &r);
  int i = id < fixed ? id : id - first;
  int width = 24 + (int)wcslen(tipText) * 7;
  if (width > 330)
    width = 330;
  int x = r.left + ds(28 + i * 46 + (id >= fixed ? 10 : 0)) - scale(width) / 2;
  if (x < 0)
    x = 0;
  if (x + scale(width) > sw)
    x = sw - scale(width);
  place(tip, x, r.top - scale(34), width, 28, 8, 0);
  ShowWindow(tip, SW_SHOWNOACTIVATE);
}
static void clockUpdate() {
  SYSTEMTIME t;
  GetLocalTime(&t);
  wchar_t tmp[32];
  GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &t, clock24 ? L"HH:mm" : L"h:mm tt", tmp, 32);
  GetDateFormatEx(L"tr-TR", 0, &t, L"dd MMMM dddd", dateText, 96, nullptr);
  static SYSTEMTIME last = {};
  bool changed = t.wDay != last.wDay || t.wMonth != last.wMonth || t.wYear != last.wYear;
  if (changed && calendarOpen && yearShown == last.wYear && monthShown == last.wMonth &&
      dayShown == last.wDay)
    todayPage();
  last = t;
  if (changed || !same(tmp, clockText)) {
    copy(clockText, tmp);
    if (notch)
      InvalidateRect(notch, nullptr, FALSE);
  }
}
static void expand(bool v) {
  if (expanded == v)
    return;
  expanded = v;
  if (!v)
    calendarOpen = false;
  nh = -1;
  leaveAt = 0;
  if (v)
    volume(vol, mutedAudio);
  layout();
}
static void tray(bool add) {
  NOTIFYICONDATAW n = {};
  n.cbSize = sizeof n;
  n.hWnd = dock;
  n.uID = 1;
  n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
  n.uCallbackMessage = TRAY;
  n.hIcon = logo;
  copy(n.szTip, L"Core Shift Desktop Native");
  Shell_NotifyIconW(add ? NIM_ADD : NIM_DELETE, &n);
}
static void restoreBar() {
  restoreStrip();
  if (barWasVisible || pref(L"RestoreTaskbar", false)) {
    HWND w = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (w)
      ShowWindowAsync(w, SW_SHOWNOACTIVATE);
    save(L"RestoreTaskbar", false);
  }
  barWasVisible = false;
}
static bool flyoutVisible() {
  return IsWindowVisible(FindWindowW(L"TopLevelWindowForOverflowXamlIsland", nullptr)) ||
         IsWindowVisible(FindWindowW(L"NotifyIconOverflowWindow", nullptr));
}
static void syncBar() {
  HWND w = FindWindowW(L"Shell_TrayWnd", nullptr);
  if (!w)
    return;
  if (w != bar) {
    attemptedStrip = false;
    bar = w;
    barWasVisible = IsWindowVisible(w) || pref(L"RestoreTaskbar", false);
  }
  if (barUntil && GetTickCount64() > barUntil + 2000)
    barUntil = 0;
  if (barUntil && flyoutVisible())
    barUntil = GetTickCount64() + 400;
  if (!hideBar || GetTickCount64() < barUntil)
    return;
  if (IsWindowVisible(bar)) {
    if (!pref(L"RestoreTaskbar", false))
      save(L"RestoreTaskbar", true);
    barWasVisible = true;
    ShowWindowAsync(bar, SW_HIDE);
    SetTimer(dock, 6, 150, nullptr);
  } else
    releaseStrip(bar);
}
static void temporaryTray() {
  attemptedStrip = false;
  barUntil = GetTickCount64() + 12000;
  ShowWindow(dock, SW_HIDE);
  ShowWindow(tip, SW_HIDE);
  ShowWindowAsync(FindWindowW(L"Shell_TrayWnd", nullptr), SW_SHOWNOACTIVATE);
  SetTimer(dock, 5, 120, nullptr);
}
static int popup(HMENU m, HWND owner) {
  POINT p;
  GetCursorPos(&p);
  menuOpen = true;
  ShowWindow(tip, SW_HIDE);
  SetForegroundWindow(owner);
  int cmd = TrackPopupMenuEx(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON | TPM_WORKAREA, p.x, p.y,
                             owner, nullptr);
  PostMessageW(owner, WM_NULL, 0, 0);
  DestroyMenu(m);
  menuOpen = false;
  leaveAt = GetTickCount64() + 350;
  return cmd;
}
static void item(HMENU m, int id, LPCWSTR t, bool checked = false) {
  AppendMenuW(m, MF_STRING | (checked ? MF_CHECKED : 0), id, t);
}
static void sep(HMENU m) { AppendMenuW(m, MF_SEPARATOR, 0, nullptr); }
static void audioMenu(HWND w) {
  Outputs o = {};
  o.read();
  HMENU m = CreatePopupMenu();
  AppendMenuW(m, MF_DISABLED, 0, L"Ses çıkışı");
  for (int i = 0; i < o.n; i++)
    item(m, 100 + i, o.name[i], i == o.active);
  sep(m);
  item(m, 1, L"Windows ses paneli     Win+Ctrl+V");
  item(m, 2, L"Ses düzeyi karıştırıcısı");
  item(m, 3, L"Ses ayarları");
  int cmd = popup(m, w);
  if (cmd >= 100 && cmd < 100 + o.n && !selectOutput(o.id[cmd - 100]))
    MessageBoxW(w, L"Çıkış değiştirilemedi. Windows ses panelini kullanın.", L"Core Shift", MB_ICONWARNING);
  o.clear();
  if (cmd == 1)
    chord(VK_LWIN, VK_CONTROL, 'V');
  if (cmd == 2)
    run(L"ms-settings:apps-volume");
  if (cmd == 3)
    run(L"ms-settings:sound");
  volume(vol, mutedAudio);
  InvalidateRect(notch, nullptr, FALSE);
}
#include "preferences.h"
static void options(HWND owner) {
  HMENU m = CreatePopupMenu();
  AppendMenuW(m, MF_DISABLED, 0, L"Core Shift Desktop   ·   Native 1.1");
  item(m, 11, L"Görünüm ve ayarlar…");
  SetMenuDefaultItem(m, 11, FALSE);
  sep(m);
  item(m, 1, L"Dock'u otomatik gizle", smart);
  item(m, 2, L"Windows görev çubuğunu gizle", hideBar);
  item(m, 3, L"24 saat biçimi", clock24);
  item(m, 4, L"Çentiği açık tut", keepOpen);
  sep(m);
  item(m, 5, L"Ses çıkışı");
  item(m, 6, L"Sistem tepsisini göster");
  item(m, 7, L"Görev görünümü");
  item(m, 8, L"Masaüstünü göster");
  sep(m);
  item(m, 9, L"Kullanım ve kısayollar");
  item(m, 10, L"Core Shift’ten çık");
  switch (popup(m, owner)) {
  case 11:
    showPreferences();
    break;
  case 1:
    smart = !smart;
    save(L"Smart", smart);
    revealUntil = 0;
    break;
  case 2:
    hideBar = !hideBar;
    save(L"HideTaskbar", hideBar);
    barUntil = 0;
    if (!hideBar)
      restoreBar();
    else
      syncBar();
    layout();
    break;
  case 3:
    clock24 = !clock24;
    save(L"Clock24", clock24);
    clockUpdate();
    break;
  case 4:
    togglePin();
    break;
  case 5:
    audioMenu(owner);
    break;
  case 6:
    temporaryTray();
    break;
  case 7:
    chord(VK_LWIN, VK_TAB);
    break;
  case 8:
    chord(VK_LWIN, 'D');
    break;
  case 9:
    MessageBoxW(owner,
                L"Alt kenar: dock’u göster\nÜst saat: denetim merkezi\nHoparlör: çıkış seç • tekerlek: ses • "
                L"orta tuş: sessiz\nUygulamaya sağ tık: pencere seç veya sabitle\nEXE dosyasını dock’a "
                L"sürükleyerek ekleyebilirsin.\nYukarı ok: Windows sistem tepsisini geçici "
                L"göster\nCtrl+Alt+F12: görev çubuğunu geri getir\n\nCore Shift Desktop Native 1.1 • GPL-3.0",
                L"Core Shift", MB_OK);
    break;
  case 10:
    PostMessageW(dock, WM_CLOSE, 0, 0);
    break;
  }
}
static void appMenu(int i) {
  if (i < 0 || i >= count)
    return;
  App a = apps[i];
  HMENU m = CreatePopupMenu();
  for (int j = 0; j < a.n; j++) {
    wchar_t text[192] = {};
    GetWindowTextW(a.win[j], text, 192);
    item(m, 100 + j, text, GetForegroundWindow() == a.win[j]);
  }
  if (a.n)
    sep(m);
  item(m, 1, L"Yeni pencere");
  item(m, 2, a.pin < 0 ? L"Dock’a sabitle" : L"Sabitlemeyi kaldır");
  if (a.pin > 0)
    item(m, 3, L"Sola taşı");
  if (a.pin >= 0 && a.pin + 1 < np)
    item(m, 4, L"Sağa taşı");
  if (a.n)
    item(m, 5, L"Öndeki pencereyi kapat");
  int cmd = popup(m, dock);
  if (cmd >= 100 && cmd < 100 + a.n)
    activate(a.win[cmd - 100]);
  if (cmd == 1)
    run(a.path, a.pin >= 0 ? pins[a.pin].args : nullptr);
  if (cmd == 2) {
    if (a.pin < 0)
      addPin(a.path);
    else {
      for (int j = a.pin; j + 1 < np; j++)
        pins[j] = pins[j + 1];
      np--;
    }
  }
  if (cmd == 3 || cmd == 4) {
    int j = a.pin + (cmd == 3 ? -1 : 1);
    Pin p = pins[j];
    pins[j] = pins[a.pin];
    pins[a.pin] = p;
  }
  if (cmd == 5 && a.n && IsWindow(a.win[0]))
    PostMessageW(a.win[0], WM_CLOSE, 0, 0);
  if (cmd >= 2 && cmd <= 4)
    pinsSave();
  refresh();
}
static void dockClick(int id) {
  ShowWindow(tip, SW_HIDE);
  switch (id) {
  case 0:
    chord(VK_LWIN);
    break;
  case 1:
    chord(VK_LWIN, 'S');
    break;
  case 2:
    chord(VK_LWIN, 'N');
    break;
  case 3:
    audioMenu(dock);
    break;
  case 4:
    temporaryTray();
    break;
  default:
    appClick(id - fixed, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
  }
}
static void setVol(int x) {
  int v = (x - 56) * 100 / 174;
  if (v < 0)
    v = 0;
  if (v > 100)
    v = 100;
  volume(vol, mutedAudio, v);
  InvalidateRect(notch, nullptr, FALSE);
}
static void calendarPage(bool open) {
  calendarOpen = open;
  if (open)
    todayPage();
  nh = -1;
  layout();
}
static void dismissPanel() {
  if (keepOpen) {
    keepOpen = false;
    save(L"KeepOpen", false);
    if (prefs)
      InvalidateRect(prefs, nullptr, FALSE);
  }
  if (GetCapture() == notch)
    ReleaseCapture();
  dragVol = false;
  expand(false);
  // Resizing under the pointer can generate another WM_MOUSEMOVE.
  POINT p;
  RECT r;
  waitForLeave = GetCursorPos(&p) && GetWindowRect(notch, &r) && PtInRect(&r, p);
}
static void notchClick(int id) {
  if (id == closePanel) {
    dismissPanel();
    return;
  }
  if (calendarOpen && id != 0) {
    if (id == calBack)
      calendarPage(false);
    else if (id == calPrev || id == calNext)
      moveMonth(id == calPrev ? -1 : 1);
    else if (id == calToday)
      todayPage();
    else if (id > calDay && id <= calDay + monthDays(yearShown, monthShown))
      dayShown = id - calDay;
    InvalidateRect(notch, nullptr, FALSE);
    return;
  }
  switch (id) {
  case 0:
    waitForLeave = false;
    expand(true);
    break;
  case 1:
    run(L"ms-settings:network-wifi");
    break;
  case 2:
    run(L"ms-settings:bluetooth");
    break;
  case 3:
  case 7:
    audioMenu(notch);
    break;
  case 4:
    chord(VK_LWIN, 'A');
    break;
  case 5:
    volume(vol, mutedAudio, -1, true);
    break;
  case 8:
    chord(VK_MEDIA_PREV_TRACK);
    break;
  case 9:
    chord(VK_MEDIA_PLAY_PAUSE);
    break;
  case 10:
    chord(VK_MEDIA_NEXT_TRACK);
    break;
  case 11:
    calendarPage(true);
    break;
  case 12:
    run(L"ms-settings:display");
    break;
  case 13:
    options(notch);
    break;
  }
  InvalidateRect(notch, nullptr, FALSE);
}
static bool inside(HWND w, POINT p, int pad = 0) {
  RECT r;
  GetWindowRect(w, &r);
  InflateRect(&r, pad, pad);
  return PtInRect(&r, p) != FALSE;
}
static void tick() {
  POINT p;
  GetCursorPos(&p);
  ULONGLONG now = GetTickCount64();
  if (waitForLeave && !inside(notch, p) && !onNotchEdge(p))
    waitForLeave = false;
  if (menuOpen || dragVol || dragHeader)
    return;
  if (expanded && !keepOpen) {
    if (inside(notch, p, 4))
      leaveAt = 0;
    else if (!leaveAt)
      leaveAt = now + 320;
    else if (now >= leaveAt)
      expand(false);
  }
  HWND fg = GetForegroundWindow();
  RECT r = {};
  if (fg)
    GetWindowRect(fg, &r);
  wchar_t cls[64] = {};
  if (fg)
    GetClassNameW(fg, cls, 64);
  // Some applications cache the old work area when restored from the taskbar.
  // Check once on activation or maximize, never continuously resize a window.
  static HWND lastMax = nullptr;
  HWND currentMax = fg && IsZoomed(fg) ? fg : nullptr;
  if (currentMax != lastMax) {
    lastMax = currentMax;
    RECT area = {};
    if (currentMax && hideBar && savedBottom > 0 && savedHeight == sh &&
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0) && area.bottom == sh) {
      EdgeChange edge = {savedBottom, sh};
      fitMaximized(currentMax, reinterpret_cast<LPARAM>(&edge));
    }
  }
  bool desktop = fg == GetShellWindow() || same(cls, L"WorkerW") || same(cls, L"Progman");
  bool full = fg && !desktop && fg != dock && fg != notch && r.left <= 0 && r.top <= 0 && r.right >= sw &&
              r.bottom >= sh && !IsZoomed(fg);
  bool edge = p.y >= bottom - 3 && p.y < bottom && p.x >= 0 && p.x < sw;
  if (edge || (IsWindowVisible(dock) && inside(dock, p, 4)))
    revealUntil = now + 600;
  bool overlap = fg && !desktop && fg != dock && fg != notch && r.bottom > bottom - ds(54) &&
                 r.left < (sw + ds(dw())) / 2 && r.right > (sw - ds(dw())) / 2;
  bool show = now >= barUntil && ((!full && (!smart || !overlap)) || now < revealUntil);
  if (show != !!IsWindowVisible(dock)) {
    ShowWindow(dock, show ? SW_SHOWNOACTIVATE : SW_HIDE);
    if (!show)
      ShowWindow(tip, SW_HIDE);
  }
  bool edgeTop = onNotchEdge(p);
  if (!expanded && !waitForLeave && edgeTop && (autoNotch || full))
    expand(true);
  bool top = expanded || (!autoNotch && !full);
  if (top != !!IsWindowVisible(notch))
    ShowWindow(notch, top ? SW_SHOWNOACTIVATE : SW_HIDE);
}
static void fonts(bool preserve = false) {
  if (!preserve)
    dpi = GetDpiForSystem();
  auto make = [](int size, int weight, LPCWSTR face) {
    return CreateFontW(-scale(size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                       face);
  };
  if (normal) {
    DeleteObject(normal);
    DeleteObject(bold);
    DeleteObject(small);
    DeleteObject(heading);
  }
  normal = make(14, 500, L"Segoe UI");
  bold = make(15, 650, L"Segoe UI");
  small = make(11, 700, L"Segoe UI");
  heading = make(21, 650, L"Segoe UI");
}
static void CALLBACK shellEvent(HWINEVENTHOOK, DWORD, HWND w, LONG obj, LONG child, DWORD, DWORD) {
  if (!w || obj != OBJID_WINDOW || child || w == dock || w == notch || w == tip)
    return;
  SetTimer(dock, 3, 100, nullptr);
}
static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == trayCreated && trayCreated && w == dock) {
    tray(true);
    bar = nullptr;
    syncBar();
    layout();
    return 0;
  }
  switch (msg) {
  case WM_MOUSEACTIVATE:
    return MA_NOACTIVATE;
  case WM_ERASEBKGND:
    return 1;
  case WM_PAINT:
    paint(w);
    return 0;
  case WM_DISPLAYCHANGE:
    attemptedStrip = false;
    [[fallthrough]];
  case WM_DPICHANGED:
    if (w == dock && notch && tip) {
      PostMessageW(dock, WM_APP + 8, 0, 0);
    }
    return 0;
  case WM_APP + 8:
    fonts();
    layout();
    if (prefs) {
      RECT r = {0, 0, scale(PW), scale(PH)};
      AdjustWindowRectExForDpi(&r, GetWindowLongW(prefs, GWL_STYLE), FALSE, 0, dpi);
      SetWindowPos(prefs, nullptr, 0, 0, r.right - r.left, r.bottom - r.top,
                   SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER);
      InvalidateRect(prefs, nullptr, FALSE);
    }
    return 0;
  case WM_SETTINGCHANGE:
    if (w == dock && tip && wp == SPI_SETWORKAREA)
      layout();
    break;
  case WM_HOTKEY:
    hideBar = false;
    save(L"HideTaskbar", false);
    restoreBar();
    layout();
    return 0;
  case WM_TIMER:
    if (w == splash) {
      auto elapsed = GetTickCount64() - splashStart;
      if (elapsed >= 1500) {
        KillTimer(w, 10);
        splash = nullptr;
        DestroyWindow(w);
      } else {
        BYTE a = elapsed < 160    ? BYTE(255 * elapsed / 160)
                 : elapsed > 1200 ? BYTE(255 * (1500 - elapsed) / 300)
                                  : 255;
        SetLayeredWindowAttributes(w, 0, a, LWA_ALPHA);
      }
      return 0;
    }
    if (wp == 6) {
      KillTimer(w, 6);
      if (hideBar && !barUntil && bar && !IsWindowVisible(bar))
        releaseStrip(bar);
      return 0;
    }
    if (wp == 1)
      tick();
    if (wp == 2) {
      clockUpdate();
      syncBar();
      if (expanded && !calendarOpen && !dragVol) {
        int old = vol;
        bool m = mutedAudio;
        volume(vol, mutedAudio);
        if (old != vol || m != mutedAudio)
          InvalidateRect(notch, nullptr, FALSE);
      }
    }
    if (wp == 3 || wp == 4) {
      if (wp == 3)
        KillTimer(w, 3);
      if (!menuOpen)
        refresh();
    }
    if (wp == 5) {
      KillTimer(w, 5);
      if (openOverflow(bar))
        barUntil = GetTickCount64() + 1200;
      else
        chord(VK_LWIN, 'B');
    }
    return 0;
  case WM_MOUSEMOVE: {
    TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, w, 0};
    TrackMouseEvent(&t);
    int x = logical(GET_X_LPARAM(lp)), y = logical(GET_Y_LPARAM(lp));
    if (w == dock) {
      int id = dockHit(dl(GET_X_LPARAM(lp)));
      if (hover != id) {
        hover = id;
        showTip(id);
        InvalidateRect(w, nullptr, FALSE);
      }
    }
    if (w == notch && dragHeader) {
      POINT pt;
      GetCursorPos(&pt);
      int dx = pt.x - dragStart;
      if (abs(dx) >= GetSystemMetrics(SM_CXDRAG))
        movedHeader = true;
      if (movedHeader) {
        int width = expanded ? 356 : 144, span = sw - scale(width);
        notchPos = span > 0 ? clampPos(MulDiv(dragLeft + dx, 1000, span)) : 500;
        SetWindowPos(notch, nullptr, notchLeft(width), notchTop, 0, 0,
                     SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
        SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
      }
      return 0;
    }
    if (w == notch) {
      if (!expanded && waitForLeave)
        return 0;
      if (!expanded)
        expand(true);
      if (dragVol)
        setVol(x);
      int id = notchHit(x, y);
      if (nh != id) {
        nh = id;
        InvalidateRect(w, nullptr, FALSE);
      }
    }
    return 0;
  }
  case WM_MOUSELEAVE:
    if (w == dock) {
      hover = -1;
      ShowWindow(tip, SW_HIDE);
    }
    if (w == notch) {
      nh = -1;
    }
    InvalidateRect(w, nullptr, FALSE);
    return 0;
  case WM_LBUTTONDOWN:
    if (w == notch && logical(GET_Y_LPARAM(lp)) < 40 && (!expanded || logical(GET_X_LPARAM(lp)) < 304)) {
      POINT pt;
      RECT rect;
      GetCursorPos(&pt);
      GetWindowRect(w, &rect);
      dragStart = pt.x;
      dragLeft = rect.left;
      movedHeader = false;
      dragHeader = true;
      SetCapture(w);
      return 0;
    }
    if (w == notch && notchHit(logical(GET_X_LPARAM(lp)), logical(GET_Y_LPARAM(lp))) == 6) {
      dragVol = true;
      SetCapture(w);
      setVol(logical(GET_X_LPARAM(lp)));
    }
    return 0;
  case WM_CAPTURECHANGED:
    if (dragHeader && movedHeader) {
      numberPref(L"NotchPos", notchPos);
      if (prefs)
        InvalidateRect(prefs, nullptr, FALSE);
    }
    dragHeader = false;
    dragVol = false;
    return 0;
  case WM_LBUTTONUP:
    if (w == notch && dragHeader) {
      bool moved = movedHeader;
      ReleaseCapture();
      if (moved)
        return 0;
    }
    if (dragVol) {
      ReleaseCapture();
      dragVol = false;
      return 0;
    }
    if (w == dock)
      dockClick(dockHit(dl(GET_X_LPARAM(lp))));
    if (w == notch)
      notchClick(notchHit(logical(GET_X_LPARAM(lp)), logical(GET_Y_LPARAM(lp))));
    return 0;
  case WM_MBUTTONUP:
    if (w == notch && calendarOpen) {
      todayPage();
      InvalidateRect(w, nullptr, FALSE);
      return 0;
    }
    volume(vol, mutedAudio, -1, true);
    InvalidateRect(notch, nullptr, FALSE);
    return 0;
  case WM_MOUSEWHEEL: {
    int step = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1 : -1;
    if (w == notch && calendarOpen) {
      moveMonth(-step);
      nh = -1;
      InvalidateRect(w, nullptr, FALSE);
      return 0;
    }
    if (w == dock && hover != 3 && count > slots) {
      first -= step;
      layout();
      showTip(-1);
    } else if (w == notch || hover == 3) {
      if (volume(vol, mutedAudio)) {
        int v = vol + step * 2;
        volume(vol, mutedAudio, v < 0 ? 0 : v);
        InvalidateRect(notch, nullptr, FALSE);
      }
    }
    return 0;
  }
  case WM_RBUTTONUP: {
    int id = w == dock ? dockHit(dl(GET_X_LPARAM(lp))) : -1;
    if (id >= fixed)
      appMenu(id - fixed);
    else
      options(w);
    return 0;
  }
  case WM_DROPFILES: {
    HDROP h = (HDROP)wp;
    UINT n = DragQueryFileW(h, 0xffffffff, nullptr, 0);
    for (UINT i = 0; i < n; i++) {
      wchar_t p[MAX_PATH];
      if (DragQueryFileW(h, i, p, MAX_PATH)) {
        auto ext = wcsrchr(p, L'.');
        if (ext && same(ext, L".exe"))
          addPin(p);
      }
    }
    DragFinish(h);
    pinsSave();
    refresh();
    return 0;
  }
  case TRAY:
    if (lp == WM_LBUTTONUP)
      showPreferences();
    else if (lp == WM_RBUTTONUP)
      options(dock);
    return 0;
  case STATUS:
    return 0x10000 | (IsWindowVisible(dock) ? 1 : 0) | (IsWindowVisible(notch) ? 2 : 0) | (expanded ? 4 : 0) |
           (menuOpen ? 8 : 0) | (calendarOpen ? 16 : 0) | (count << 8);
  case COLLAPSE:
    notchClick(closePanel);
    return 0;
  case SHOWCAL:
  case PANEL:
    expand(true);
    calendarPage(msg == SHOWCAL);
    leaveAt = GetTickCount64() + 5000;
    ShowWindow(notch, SW_SHOWNOACTIVATE);
    return 0;
  case REVEAL:
    revealUntil = GetTickCount64() + 5000;
    tick();
    return 0;
  case AUDIO:
    audioMenu(dock);
    return 0;
  case OPTIONS:
    showPreferences();
    return 0;
  case WM_QUERYENDSESSION:
    return TRUE;
  case WM_ENDSESSION:
    if (wp)
      restoreBar();
    return 0;
  case WM_CLOSE:
    if (w == notch)
      dismissPanel();
    if (w == dock && !quitting) {
      quitting = true;
      restoreBar();
      tray(false);
      PostQuitMessage(0);
    }
    return 0;
  }
  return DefWindowProcW(w, msg, wp, lp);
}
// Render the exact GDI painting routines into a small test fixture.
static int renderTest(bool high) {
  fonts();
  if (high) {
    dpi = 192;
    fonts(true);
  }
  logo = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, 128, 128, LR_DEFAULTCOLOR);
  clockUpdate();
  volume(vol, mutedAudio);
  nnext = 0;
  EnumWindows(collect, 0);
  count = nnext;
  slots = 6;
  CopyMemory(apps, nextApps, sizeof apps);
  for (int i = 0; i < count; i++) {
    apps[i].icon = iconFor(apps[i]);
    apps[i].plate = needsPlate(apps[i].icon);
  }
  expanded = true;
  int width = scale(886), height = scale(710);
  BITMAPINFO bi = {};
  auto &h = bi.bmiHeader;
  h.biSize = sizeof h;
  h.biWidth = width;
  h.biHeight = -height;
  h.biPlanes = 1;
  h.biBitCount = 32;
  void *pixels = nullptr;
  HDC d = CreateCompatibleDC(nullptr);
  auto bitmap = CreateDIBSection(d, &bi, DIB_RGB_COLORS, &pixels, nullptr, 0);
  if (!bitmap)
    return 6;
  auto prev = SelectObject(d, bitmap);
  RECT r = {0, 0, width, height};
  SetDCBrushColor(d, bg);
  FillRect(d, &r, (HBRUSH)GetStockObject(DC_BRUSH));
  SetViewportOrgEx(d, scale(18), scale(18), nullptr);
  drawPreferences(d);
  SetViewportOrgEx(d, scale(508), scale(42), nullptr);
  calendarOpen = true;
  todayPage();
  drawNotch(d);
  SetViewportOrgEx(d, (width - ds(dw())) / 2, scale(628), nullptr);
  drawDock(d);
  GdiFlush();
  BITMAPFILEHEADER file = {};
  file.bfType = 0x4d42;
  file.bfOffBits = sizeof file + sizeof h;
  file.bfSize = file.bfOffBits + width * height * 4;
  FILE *f = fopen("native-preview.bmp", "wb");
  if (!f)
    return 7;
  fwrite(&file, sizeof file, 1, f);
  fwrite(&h, sizeof h, 1, f);
  fwrite(pixels, width * height * 4, 1, f);
  fclose(f);
  SelectObject(d, prev);
  DeleteObject(bitmap);
  DeleteDC(d);
  return 0;
}
static int test() {
  App a = {};
  a.n = 3;
  a.win[0] = (HWND)30;
  a.win[1] = (HWND)10;
  a.win[2] = (HWND)20;
  if (cycle(a, (HWND)77) != (HWND)30 || cycle(a, (HWND)30) != (HWND)10 || cycle(a, (HWND)10) != (HWND)20)
    return 2;
  count = 4;
  slots = 2;
  first = 1;
  for (int density : {96, 120, 144, 192, 288}) {
    dpi = density;
    for (sizeMode = 0; sizeMode < 3; sizeMode++) {
      for (int i = 0; i < fixed + visible(); i++)
        if (dockHit(dl(ds(28 + i * 46 + (i >= fixed ? 10 : 0)))) != i + (i >= fixed ? first : 0))
          return 10;
      for (int i = 0; i < 18; i++) {
        int x = i < 3                ? 207 + i * 87
                : i < 8              ? 215 + (i - 3) * 48
                : i >= 13 && i <= 15 ? 207 + (i - 13) * 87
                                     : 400;
        int y = i < 3 ? 138 : i < 8 ? 192 : i < 13 ? 289 + (i - 8) * 38 : i < 16 ? 482 : 550;
        if (i == 16)
          x = 120;
        if (preferenceAt(logical(scale(x)), logical(scale(y))) != i)
          return 11;
      }
    }
  }
  dpi = 96;
  sw = 1920;
  notchTop = 0;
  for (int pos : {0, 500, 1000}) {
    notchPos = pos;
    if (notchLeft(356) < 0 || notchLeft(356) + 356 > sw || !onNotchEdge({notchLeft(144) + 72, 1}) ||
        onNotchEdge({notchLeft(144) + 72, 20}))
      return 20;
  }
  if (!bottomStrip({0, 0, 1920, 1032}, {0, 1032, 1920, 1080}, 1920, 1080) ||
      bottomStrip({0, 0, 1920, 980}, {0, 1032, 1920, 1080}, 1920, 1080))
    return 21;
  puts("Notch positions, edge activation and taskbar strip checks passed.");
  sizeMode = 1;
  printf("Dock and settings hit tests passed at 5 DPI scales and 3 sizes.\n");
  if (dockHit(20) != 0 || dockHit(264) != 6 || dockHit(310) != 7)
    return 3;
  expanded = true;
  if (notchHit(310, 164) != 7 || notchHit(140, 163) != 6)
    return 4;
  if (notchHit(325, 21) != closePanel || notchHit(259, 21) != closePanel)
    return 19;
  if (notchHit(80, 22) != 11 || notchHit(203, 205) != 11)
    return 12;
  calendarOpen = true;
  if (monthDays(1900, 2) != 28 || monthDays(2000, 2) != 29 || monthStart(2026, 12) != 1)
    return 13;
  yearShown = 2023;
  monthShown = 12;
  dayShown = 31;
  moveMonth(1);
  moveMonth(1);
  if (yearShown != 2024 || monthShown != 2 || dayShown != 29)
    return 14;
  for (yearShown = 2000; yearShown < 2400; yearShown++)
    for (monthShown = 1; monthShown <= 12; monthShown++) {
      int start = monthStart(yearShown, monthShown);
      SYSTEMTIME firstDate = {}, verified = {};
      FILETIME ft = {};
      firstDate.wYear = yearShown;
      firstDate.wMonth = monthShown;
      firstDate.wDay = 1;
      if (!SystemTimeToFileTime(&firstDate, &ft) || !FileTimeToSystemTime(&ft, &verified) ||
          start != (verified.wDayOfWeek + 6) % 7)
        return 17;
      for (int cell = 0; cell < 42; cell++) {
        int day = cell - start + 1;
        if (notchHit(40 + cell % 7 * 46, 129 + cell / 7 * 30) !=
            (day > 0 && day <= monthDays(yearShown, monthShown) ? calDay + day : -1))
          return 15;
      }
    }
  if (notchHit(325, 21) != closePanel || notchHit(259, 21) != closePanel)
    return 18;
  if (notchHit(30, 22) != calBack || notchHit(277, 60) != calPrev || notchHit(315, 60) != calNext ||
      notchHit(290, 318) != calToday)
    return 16;
  calendarOpen = false;
  puts("Calendar navigation, leap years and 4800 month grids passed.");
  Outputs o = {};
  o.read();
  printf("Audio outputs: %d, default index: %d\n", o.n, o.active);
  o.clear();
  if (!volume(vol, mutedAudio))
    return 5;
  nnext = 0;
  EnumWindows(collect, 0);
  int brave = 0;
  for (int i = 0; i < nnext; i++)
    if (same(base(nextApps[i].path), L"brave.exe"))
      brave += nextApps[i].n;
  printf("Visible app groups: %d, Brave windows: %d\n", nnext, brave);
  return 0;
}
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, LPWSTR arg, int) {
  inst = h;
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  if (same(arg, L"--render-test") || same(arg, L"--render-2x"))
    return renderTest(same(arg, L"--render-2x"));
  if (same(arg, L"--test"))
    return test();
  if (same(arg, L"--geometry")) {
    RECT work = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    printf("Screen=%d work=%ld\n", GetSystemMetrics(SM_CYSCREEN), work.bottom);
    EnumWindows(
        [](HWND w, LPARAM) -> BOOL {
          RECT r = {};
          DWORD cloaked = 0;
          DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof cloaked);
          if (IsWindowVisible(w) && IsZoomed(w) && !IsIconic(w) && !cloaked &&
              MonitorFromWindow(w, MONITOR_DEFAULTTONULL) ==
                  MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY) &&
              SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r)))
            printf("Maximized visible frame bottom=%ld\n", r.bottom);
          return TRUE;
        },
        0);
    return 0;
  }
  if (same(arg, L"--version")) {
    puts("Core Shift Desktop Native 1.3.0");
    return 0;
  }
  const wchar_t *cls = L"CoreShiftNativeWindow";
  HWND old = FindWindowW(cls, L"Core Shift Dock");
  if (same(arg, L"--status")) {
    DWORD_PTR bits = 0;
    if (!old || !SendMessageTimeoutW(old, STATUS, 0, 0, SMTO_ABORTIFHUNG, 1500, &bits) || !(bits & 0x10000))
      return 8;
    RECT area = {}, nr = {}, tr = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    GetWindowRect(FindWindowW(cls, L"Core Shift Çentik"), &nr);
    taskRect(FindWindowW(L"Shell_TrayWnd", nullptr), tr);
    printf("Startup logo visible=%d\n", !!IsWindowVisible(FindWindowW(cls, L"Core Shift Startup")));
    printf("Screen height=%ld work bottom=%ld taskbar top=%ld notch left=%ld\n",
           (long)GetSystemMetrics(SM_CYSCREEN), area.bottom, tr.top, nr.left);
    printf("Dock visible=%d, notch visible=%d, expanded=%d, menu=%d, calendar=%d, app groups=%d\n",
           !!(bits & 1), !!(bits & 2), !!(bits & 4), !!(bits & 8), !!(bits & 16), int((bits >> 8) & 255));
    return 0;
  }
  if (same(arg, L"--restore")) {
    if (!old) {
      load();
      restoreBar();
    }
    if (old)
      PostMessageW(old, WM_HOTKEY, 1, 0);
    ShowWindowAsync(FindWindowW(L"Shell_TrayWnd", nullptr), SW_SHOWNOACTIVATE);
    return 0;
  }
  UINT action = same(arg, L"--collapse")   ? COLLAPSE
                : same(arg, L"--calendar") ? SHOWCAL
                : same(arg, L"--quit")     ? WM_CLOSE
                : same(arg, L"--panel")    ? PANEL
                : same(arg, L"--dock")     ? REVEAL
                : same(arg, L"--audio")    ? AUDIO
                                           : OPTIONS;
  if (old) {
    PostMessageW(old, action, 0, 0);
    return 0;
  }
  if (same(arg, L"--quit") || action == COLLAPSE)
    return 0;
  HANDLE lock = CreateMutexW(nullptr, FALSE, L"Local\\CoreShiftNativeDesktop");
  if (!lock || GetLastError() == ERROR_ALREADY_EXISTS)
    return 0;
  load();
  fonts();
  logo = (HICON)LoadImageW(h, MAKEINTRESOURCEW(1), IMAGE_ICON, 128, 128, LR_DEFAULTCOLOR);
  trayCreated = RegisterWindowMessageW(L"TaskbarCreated");
  WNDCLASSW wc = {};
  wc.hInstance = h;
  wc.lpfnWndProc = proc;
  wc.lpszClassName = cls;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hIcon = logo;
  if (!RegisterClassW(&wc))
    return 1;
  auto window = [&](LPCWSTR title, DWORD extra) {
    return CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST | extra, cls, title, WS_POPUP,
                           0, 0, 10, 10, nullptr, nullptr, h, nullptr);
  };
  dock = window(L"Core Shift Dock", WS_EX_ACCEPTFILES);
  notch = window(L"Core Shift Çentik", 0);
  tip = window(L"Core Shift İpucu", WS_EX_TRANSPARENT);
  expanded = keepOpen;
  if (expanded)
    volume(vol, mutedAudio);
  if (!dock || !notch || !tip)
    return 1;
  if (!hideBar)
    restoreStrip();
  syncBar();
  clockUpdate();
  refresh();
  layout();
  tray(true);
  revealUntil = GetTickCount64() + 2400;
  ShowWindow(dock, SW_SHOWNOACTIVATE);
  ShowWindow(notch, autoNotch && !expanded ? SW_HIDE : SW_SHOWNOACTIVATE);
  if (showLogo && action == OPTIONS) {
    splash = window(L"Core Shift Startup", WS_EX_LAYERED | WS_EX_TRANSPARENT);
    if (splash) {
      place(splash, (sw - scale(200)) / 2, (sh - scale(178)) / 2, 200, 178, 25, 0);
      SetLayeredWindowAttributes(splash, 0, 0, LWA_ALPHA);
      splashStart = GetTickCount64();
      if (SetTimer(splash, 10, 30, nullptr))
        ShowWindow(splash, SW_SHOWNOACTIVATE);
      else {
        DestroyWindow(splash);
        splash = nullptr;
      }
    }
  }
  if (action != OPTIONS)
    PostMessageW(dock, action, 0, 0);
  RegisterHotKey(dock, 1, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_F12);
  SetTimer(dock, 1, 100, nullptr);
  SetTimer(dock, 2, 1000, nullptr);
  SetTimer(dock, 4, 8000, nullptr);
  DWORD flags = WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS;
  auto a =
      SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, shellEvent, 0, 0, flags);
  auto b = SetWinEventHook(EVENT_OBJECT_DESTROY, EVENT_OBJECT_HIDE, nullptr, shellEvent, 0, 0, flags);
  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  if (!quitting)
    restoreBar();
  if (a)
    UnhookWinEvent(a);
  if (b)
    UnhookWinEvent(b);
  UnregisterHotKey(dock, 1);
  if (prefs)
    DestroyWindow(prefs);
  DestroyWindow(tip);
  DestroyWindow(notch);
  DestroyWindow(dock);
  for (int i = 0; i < count; i++)
    if (apps[i].icon)
      DestroyIcon(apps[i].icon);
  DeleteObject(normal);
  DeleteObject(bold);
  DeleteObject(small);
  DeleteObject(heading);
  CloseHandle(lock);
  CoUninitialize();
  return 0;
}
