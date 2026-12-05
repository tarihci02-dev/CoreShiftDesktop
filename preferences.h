#pragma once
constexpr int PW = 466, PH = 576;
static int under = -1, keyboard = -1;
static const wchar_t *sizes[] = {L"Kompakt", L"Standart", L"Büyük"};
static void drawPreferences(HDC d) {
  icon(d, 23, 18, 44, logo);
  label(d, 79, 17, 300, 27, L"Core Shift", heading, white, true);
  label(d, 80, 44, 290, 18, L"Masaüstü ayarları", normal, muted, true);
  label(d, 366, 27, 74, 22, L"v1.3", normal, muted);
  label(d, 25, 81, 360, 21, L"Görünüm", bold, white, true);
  box(d, 22, 111, 422, 110, 16, tile);
  label(d, 39, 120, 122, 36, L"Dock boyutu", normal, white, true);
  box(d, 161, 121, 267, 34, 10, bg);
  for (int i = 0; i < 3; i++) {
    int x = 164 + 87 * i;
    bool on = i == sizeMode;
    if (on || under == i || keyboard == i)
      box(d, x, 124, 87, 28, 8, on ? accent : hot);
    label(d, x, 124, 87, 28, sizes[i], normal, on ? bg : white);
  }
  box(d, 39, 165, 388, 1, 0, hot);
  label(d, 39, 175, 136, 34, L"Vurgu rengi", normal, white, true);
  for (int i = 0; i < 5; i++) {
    int x = 202 + i * 48;
    if (i == tone || under == i + 3 || keyboard == i + 3)
      box(d, x - 4, 175, 34, 34, 17, i == tone ? white : muted);
    box(d, x - 2, 177, 30, 30, 15, tile);
    box(d, x, 179, 26, 26, 13, palette[i]);
    if (i == tone)
      mark(d, x + 4, 183, 18, Check, bg);
  }
  label(d, 25, 239, 360, 21, L"Dock ve çentik", bold, white, true);
  box(d, 22, 270, 422, 234, 16, tile);
  const wchar_t *row[] = {L"Dock’u otomatik gizle", L"Windows görev çubuğunu gizle",
                          L"24 saat biçimini kullan", L"Çentiği açık tut", L"Çentiği otomatik gizle"};
  bool value[] = {smart, hideBar, clock24, keepOpen, autoNotch};
  Mark glyphs[] = {Up, Monitor, Clock, PinMark, Up};
  for (int i = 0; i < 5; i++) {
    int y = 270 + i * 38;
    if (i)
      box(d, 38, y, 390, 1, 0, hot);
    if (under == 8 + i || keyboard == 8 + i)
      box(d, 28, y + 2, 410, 34, 10, hot);
    mark(d, 40, y + 9, 20, glyphs[i], muted);
    label(d, 74, y, 294, 38, row[i], normal, white, true);
    box(d, 387, y + 8, 39, 22, 11, value[i] ? accent : RGB(83, 94, 112));
    box(d, value[i] ? 406 : 390, y + 11, 16, 16, 8, value[i] ? bg : white);
  }
  box(d, 38, 460, 390, 1, 0, hot);
  label(d, 39, 462, 120, 40, L"Çentik konumu", normal, white, true);
  box(d, 161, 465, 267, 34, 10, bg);
  const wchar_t *pos[] = {L"Sol", L"Orta", L"Sağ"};
  for (int i = 0; i < 3; i++) {
    int x = 164 + i * 87;
    bool on = notchPos == i * 500;
    if (on || under == 13 + i || keyboard == 13 + i)
      box(d, x, 468, 87, 28, 8, on ? accent : hot);
    label(d, x, 468, 87, 28, pos[i], normal, on ? bg : white);
  }
  label(d, 24, 506, 422, 27, L"Üst kenara gelin. Çentiği taşımak için saati sürükleyin.", normal, muted,
        true);
  if (under == 16 || keyboard == 16)
    box(d, 22, 534, 225, 32, 9, tile);
  icon(d, 30, 539, 22, logo);
  label(d, 60, 534, 135, 32, L"Açılış logosu", normal, white, true);
  box(d, 196, 539, 39, 22, 11, showLogo ? accent : RGB(83, 94, 112));
  box(d, showLogo ? 215 : 199, 542, 16, 16, 8, showLogo ? bg : white);
  if (under == 17 || keyboard == 17)
    box(d, 304, 536, 140, 28, 9, tile);
  mark(d, 312, 541, 18, ExitMark, muted);
  label(d, 333, 534, 110, 32, L"Uygulamadan çık", normal, white);
}
static int preferenceAt(int x, int y) {
  if (y >= 121 && y < 156 && x >= 164 && x < 425)
    return (x - 164) / 87;
  if (y >= 172 && y < 212 && x >= 194 && x < 434)
    return 3 + (x - 194) / 48;
  if (y >= 270 && y < 460 && x >= 24 && x < 442)
    return 8 + (y - 270) / 38;
  if (y >= 465 && y < 499 && x >= 164 && x < 425)
    return 13 + (x - 164) / 87;
  if (y >= 534 && y < 566 && x >= 304 && x < 444)
    return 17;
  if (y >= 534 && y < 566 && x >= 22 && x < 247)
    return 16;
  return -1;
}
static void numberPref(LPCWSTR key, int value) {
  wchar_t buf[16];
  StringCchPrintfW(buf, 16, L"%d", value);
  WritePrivateProfileStringW(L"Desktop", key, buf, ini);
}
static void togglePin() {
  keepOpen = !keepOpen;
  if (keepOpen) {
    autoNotch = false;
    save(L"AutoNotch", false);
  }
  save(L"KeepOpen", keepOpen);
  expand(keepOpen);
  if (prefs)
    InvalidateRect(prefs, nullptr, FALSE);
}
static void choosePreference(int id) {
  if (id < 0)
    return;
  if (id < 3) {
    sizeMode = id;
    numberPref(L"DockSize", id);
    first = 0;
    layout();
  } else if (id < 8) {
    tone = id - 3;
    accent = palette[tone];
    numberPref(L"Accent", tone);
  } else if (id == 8) {
    smart = !smart;
    save(L"Smart", smart);
  } else if (id == 9) {
    hideBar = !hideBar;
    save(L"HideTaskbar", hideBar);
    barUntil = 0;
    if (hideBar)
      syncBar();
    else
      restoreBar();
    layout();
  } else if (id == 10) {
    clock24 = !clock24;
    save(L"Clock24", clock24);
    clockUpdate();
  } else if (id == 11) {
    togglePin();
  } else if (id == 12) {
    autoNotch = !autoNotch;
    save(L"AutoNotch", autoNotch);
    if (autoNotch) {
      keepOpen = false;
      save(L"KeepOpen", false);
      expand(false);
    }
  } else if (id >= 13 && id <= 15) {
    notchPos = (id - 13) * 500;
    numberPref(L"NotchPos", notchPos);
    layout();
  } else if (id == 16) {
    showLogo = !showLogo;
    save(L"StartupLogo", showLogo);
  } else if (id == 17) {
    PostMessageW(dock, WM_CLOSE, 0, 0);
    return;
  }
  revealUntil = GetTickCount64() + 2400;
  InvalidateRect(prefs, nullptr, FALSE);
  InvalidateRect(dock, nullptr, FALSE);
  InvalidateRect(notch, nullptr, FALSE);
}
static LRESULT CALLBACK preferencesProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
  case WM_ERASEBKGND:
    return 1;
  case WM_PAINT: {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(w, &ps);
    RECT r;
    GetClientRect(w, &r);
    HDC d = CreateCompatibleDC(dc);
    auto bm = CreateCompatibleBitmap(dc, r.right, r.bottom);
    auto prev = SelectObject(d, bm);
    SetDCBrushColor(d, bg);
    FillRect(d, &r, (HBRUSH)GetStockObject(DC_BRUSH));
    drawPreferences(d);
    BitBlt(dc, 0, 0, r.right, r.bottom, d, 0, 0, SRCCOPY);
    SelectObject(d, prev);
    DeleteObject(bm);
    DeleteDC(d);
    EndPaint(w, &ps);
    return 0;
  }
  case WM_MOUSEMOVE: {
    TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, w, 0};
    TrackMouseEvent(&t);
    int id = preferenceAt(logical(GET_X_LPARAM(lp)), logical(GET_Y_LPARAM(lp)));
    if (id != under) {
      under = id;
      keyboard = -1;
      InvalidateRect(w, nullptr, FALSE);
    }
    SetCursor(LoadCursorW(nullptr, id >= 0 ? IDC_HAND : IDC_ARROW));
    return 0;
  }
  case WM_MOUSELEAVE:
    under = -1;
    InvalidateRect(w, nullptr, FALSE);
    return 0;
  case WM_LBUTTONUP:
    choosePreference(preferenceAt(logical(GET_X_LPARAM(lp)), logical(GET_Y_LPARAM(lp))));
    return 0;
  case WM_KEYDOWN:
    if (wp == VK_ESCAPE) {
      DestroyWindow(w);
      return 0;
    }
    if (wp == VK_TAB || wp == VK_RIGHT || wp == VK_DOWN || wp == VK_LEFT || wp == VK_UP) {
      bool back = wp == VK_LEFT || wp == VK_UP || (wp == VK_TAB && (GetKeyState(VK_SHIFT) & 0x8000));
      keyboard = keyboard < 0 ? (back ? 17 : 0) : (keyboard + (back ? 17 : 1)) % 18;
      under = -1;
      InvalidateRect(w, nullptr, FALSE);
      return 0;
    }
    if (wp == VK_RETURN || wp == VK_SPACE) {
      choosePreference(keyboard);
      return 0;
    }
    break;
  case WM_DESTROY:
    prefs = nullptr;
    under = keyboard = -1;
    return 0;
  }
  return DefWindowProcW(w, msg, wp, lp);
}
static void showPreferences() {
  if (!prefs) {
    WNDCLASSW wc = {};
    wc.hInstance = inst;
    wc.lpfnWndProc = preferencesProc;
    wc.lpszClassName = L"CoreShiftPreferences";
    wc.hIcon = logo;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r = {0, 0, scale(PW), scale(PH)};
    AdjustWindowRectExForDpi(&r, style, FALSE, 0, dpi);
    int width = r.right - r.left, height = r.bottom - r.top;
    prefs = CreateWindowExW(0, wc.lpszClassName, L"Core Shift Ayarları", style, (sw - width) / 2,
                            (sh - height) / 2, width, height, nullptr, nullptr, inst, nullptr);
    if (!prefs)
      return;
    BOOL dark = TRUE;
    DwmSetWindowAttribute(prefs, 20, &dark, sizeof dark);
    COLORREF c = bg;
    DwmSetWindowAttribute(prefs, 35, &c, sizeof c);
  }
  ShowWindow(prefs, SW_RESTORE);
  SetForegroundWindow(prefs);
  InvalidateRect(prefs, nullptr, FALSE);
}
