#pragma once
// Only reclaim a strip that matches Explorer's bottom taskbar on the primary display.
// Keep all unrelated work-area edges, and never persist SPI changes to the Windows profile.
static bool bottomStrip(RECT work, RECT task, int width, int height) {
  return task.left <= 1 && task.right >= width - 1 && abs(task.bottom - height) <= 2 && task.top > work.top &&
         task.top < height && abs(work.bottom - task.top) <= 2;
}
static bool taskRect(HWND w, RECT &r) {
  APPBARDATA ab = {};
  ab.cbSize = sizeof ab;
  if (SHAppBarMessage(ABM_GETTASKBARPOS, &ab) && ab.uEdge == ABE_BOTTOM) {
    r = ab.rc;
    return true;
  }
  return w && GetWindowRect(w, &r);
}
static int savedBottom = -1, savedHeight = 0;
static void rememberArea(int b, int h) {
  savedBottom = b;
  savedHeight = h;
  wchar_t buf[64];
  StringCchPrintfW(buf, 64, L"%d %d", b, h);
  WritePrivateProfileStringW(L"Desktop", L"WorkAreaBackup", b < 0 ? nullptr : buf, ini);
}
static void readArea() {
  wchar_t buf[64];
  GetPrivateProfileStringW(L"Desktop", L"WorkAreaBackup", L"", buf, 64, ini);
  if (swscanf(buf, L"%d %d", &savedBottom, &savedHeight) != 2)
    savedBottom = -1;
}
// Resize only maximized primary-screen windows at the previous workspace edge.
// Retain invisible resize borders and never activate, restore or reorder a window.
struct EdgeChange {
  int from, to;
};
static BOOL CALLBACK fitMaximized(HWND w, LPARAM lp) {
  auto &edge = *reinterpret_cast<EdgeChange *>(lp);
  if (!IsWindowVisible(w) || !IsZoomed(w) || IsIconic(w) ||
      MonitorFromWindow(w, MONITOR_DEFAULTTONULL) != MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY))
    return TRUE;
  RECT frame = {}, outer = {};
  if (!GetWindowRect(w, &outer) ||
      FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &frame, sizeof frame)))
    return TRUE;
  int delta = edge.to - frame.bottom;
  if (abs(frame.bottom - edge.from) > 2 || !delta || outer.bottom - outer.top + delta <= 0)
    return TRUE;
  SetWindowPos(w, nullptr, 0, 0, outer.right - outer.left, outer.bottom - outer.top + delta,
               SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_ASYNCWINDOWPOS);
  return TRUE;
}
static bool applyArea(RECT area, int from) {
  // Broadcasting WM_SETTINGCHANGE causes Explorer to reserve the same strip again.
  if (!SystemParametersInfoW(SPI_SETWORKAREA, 0, &area, 0))
    return false;
  EdgeChange edge = {from, area.bottom};
  EnumWindows(fitMaximized, reinterpret_cast<LPARAM>(&edge));
  return true;
}
static bool attemptedStrip = false;
static void releaseStrip(HWND w) {
  RECT area = {}, task = {};
  int h = GetSystemMetrics(SM_CYSCREEN), width = GetSystemMetrics(SM_CXSCREEN);
  if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0) || area.bottom >= h)
    return;
  if (attemptedStrip)
    return;
  if (!taskRect(w, task) || !bottomStrip(area, task, width, h))
    return;
  if (savedBottom != area.bottom || savedHeight != h)
    rememberArea(area.bottom, h);
  area.bottom = h;
  attemptedStrip = true;
  applyArea(area, savedBottom);
}
static void restoreStrip() {
  attemptedStrip = false;
  if (savedBottom < 0)
    return;
  RECT area = {}, task = {};
  int h = GetSystemMetrics(SM_CYSCREEN), width = GetSystemMetrics(SM_CXSCREEN);
  if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0))
    return;
  if (area.bottom == h) {
    int b = savedHeight == h ? savedBottom : -1;
    if (taskRect(FindWindowW(L"Shell_TrayWnd", nullptr), task) && task.left <= 1 && task.right >= width - 1 &&
        abs(task.bottom - h) <= 2 && task.top < h && task.top > area.top) {
      if (b < 0 || abs(b - task.top) > 2)
        b = task.top;
    }
    if (b > area.top && b < h) {
      area.bottom = b;
      if (!applyArea(area, h))
        return;
    }
  } else if (area.bottom == savedBottom) {
    EdgeChange edge = {h, savedBottom};
    EnumWindows(fitMaximized, reinterpret_cast<LPARAM>(&edge));
  }
  rememberArea(-1, 0);
}
