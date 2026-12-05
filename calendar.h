#pragma once
// A Monday-first Gregorian month. No background worker or external calendar service.
static bool calendarOpen = false;
static int yearShown, monthShown, dayShown;
constexpr int calHeight = 348, calBack = 14, calPrev = 15, calNext = 16, calToday = 17, calDay = 32;
static int monthDays(int y, int m) {
  static constexpr int lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return lengths[m - 1] + (m == 2 && y % 4 == 0 && (y % 100 != 0 || y % 400 == 0));
}
static int monthStart(int y, int m) {
  int n = y - 1, days = 365 * n + n / 4 - n / 100 + n / 400;
  for (int i = 1; i < m; i++)
    days += monthDays(y, i);
  return days % 7;
}
static void todayPage() {
  SYSTEMTIME t;
  GetLocalTime(&t);
  yearShown = t.wYear;
  monthShown = t.wMonth;
  dayShown = t.wDay;
}
static void moveMonth(int step) {
  int index = yearShown * 12 + monthShown - 1 + step;
  if (index < 1601 * 12 || index >= 10000 * 12)
    return;
  yearShown = index / 12;
  monthShown = index % 12 + 1;
  int last = monthDays(yearShown, monthShown);
  if (dayShown > last)
    dayShown = last;
}
constexpr int closePanel = 18;
static int calendarHit(int x, int y) {
  if (y < 42)
    return x < 214 ? calBack : closePanel;
  if (y >= 46 && y < 82 && x >= 256 && x < 338)
    return x < 296 ? calPrev : calNext;
  if (y >= 300 && y < 338 && x >= 247 && x < 338)
    return calToday;
  if (x < 17 || x >= 339 || y < 114 || y >= 294)
    return -1;
  int day = (y - 114) / 30 * 7 + (x - 17) / 46 - monthStart(yearShown, monthShown) + 1;
  return day >= 1 && day <= monthDays(yearShown, monthShown) ? calDay + day : -1;
}

static void notchHeader(HDC d) {
  label(d, 214, 5, 90, 32, clockText, bold);
  box(d, 310, 7, 30, 28, 9, nh == closePanel ? hot : tile);
  mark(d, 316, 12, 18, CloseMark, white);
}
static void drawCalendar(HDC d) {
  SYSTEMTIME now;
  GetLocalTime(&now);
  SYSTEMTIME selected = {};
  selected.wYear = yearShown;
  selected.wMonth = monthShown;
  selected.wDay = dayShown;
  wchar_t buf[96] = {};
  mark(d, 18, 11, 20, LeftArrow, accent);
  label(d, 46, 5, 180, 32, L"Hızlı ayarlar", normal, nh == calBack ? white : accent, true);
  notchHeader(d);
  GetDateFormatEx(L"tr-TR", 0, &selected, L"MMMM yyyy", buf, 96, nullptr);
  label(d, 22, 44, 227, 38, buf, heading, white, true);
  for (int i = 0; i < 2; i++) {
    int x = 259 + 41 * i;
    box(d, x, 48, 36, 32, 10, nh == calPrev + i ? hot : tile);
    mark(d, x + 9, 55, 18, i ? RightArrow : LeftArrow);
  }
  const wchar_t *week[] = {L"Pzt", L"Sal", L"Çar", L"Per", L"Cum", L"Cmt", L"Paz"};
  for (int i = 0; i < 7; i++)
    label(d, 17 + i * 46, 86, 46, 26, week[i], normal, i >= 5 ? accent : muted);
  box(d, 20, 112, 316, 1, 0, tile);
  int start = monthStart(yearShown, monthShown);
  for (int day = 1; day <= monthDays(yearShown, monthShown); day++) {
    int cell = start + day - 1, x = 17 + cell % 7 * 46, y = 114 + cell / 7 * 30;
    bool today = yearShown == now.wYear && monthShown == now.wMonth && day == now.wDay;
    bool chosen = day == dayShown;
    if (today || chosen || nh == calDay + day)
      box(d, x + 5, y + 1, 36, 28, 10, today ? accent : chosen ? mixColor(tile, accent, 35) : hot);
    StringCchPrintfW(buf, 96, L"%d", day);
    label(d, x, y, 46, 30, buf, today || chosen ? bold : normal,
          today                      ? bg
          : cell % 7 >= 5 && !chosen ? accent
                                     : white);
  }
  box(d, 20, 296, 316, 1, 0, tile);
  GetDateFormatEx(L"tr-TR", 0, &selected, L"d MMMM dddd", buf, 96, nullptr);
  label(d, 22, 301, 220, 36, buf, normal, white, true);
  box(d, 250, 303, 86, 32, 10, nh == calToday ? hot : tile);
  label(d, 250, 303, 86, 32, L"Bugün", bold, accent);
}

