#pragma once
#include <math.h>
#include <initializer_list>
// Only one small icon is supersampled at a time. All paths use a 24-unit grid.
enum Mark {
  Search,
  Calendar,
  Sound,
  LeftArrow,
  RightArrow,
  Up,
  Wifi,
  Bluetooth,
  Phones,
  Sliders,
  Mute,
  Prev,
  Play,
  Next,
  Sun,
  More,
  Check,
  Clock,
  Monitor,
  PinMark,
  ExitMark,
  CloseMark
};
static COLORREF mixColor(COLORREF a, COLORREF b, int t) {
  return RGB((GetRValue(a) * (100 - t) + GetRValue(b) * t) / 100,
             (GetGValue(a) * (100 - t) + GetGValue(b) * t) / 100,
             (GetBValue(a) * (100 - t) + GetBValue(b) * t) / 100);
}
template <class Paint> static void smooth(HDC dst, int x, int y, int size, Paint draw) {
  int n = scale(size), s = n * 4;
  if (n < 1 || n > 512)
    return;
  BITMAPINFO bi = {};
  auto &h = bi.bmiHeader;
  h.biSize = sizeof h;
  h.biWidth = s;
  h.biHeight = -s;
  h.biPlanes = 1;
  h.biBitCount = 32;
  void *raw = nullptr;
  HDC d = CreateCompatibleDC(dst);
  auto bm = CreateDIBSection(d, &bi, DIB_RGB_COLORS, &raw, nullptr, 0);
  if (!bm) {
    DeleteDC(d);
    return;
  }
  auto old = SelectObject(d, bm);
  SetStretchBltMode(d, COLORONCOLOR);
  StretchBlt(d, 0, 0, s, s, dst, scale(x), scale(y), n, n, SRCCOPY);
  draw(d, s);
  GdiFlush();
  auto pixels = (DWORD *)raw;
  for (int j = 0; j < n; j++)
    for (int i = 0; i < n; i++) {
      unsigned rb = 0, g = 0;
      for (int v = 0; v < 4; v++)
        for (int u = 0; u < 4; u++) {
          DWORD p = pixels[(4 * j + v) * s + 4 * i + u];
          rb += p & 0xff00ff;
          g += p & 0xff00;
        }
      pixels[j * n + i] = (((rb + 0x080008) >> 4) & 0xff00ff) | (((g + 0x800) >> 4) & 0xff00);
    }
  h.biWidth = n;
  h.biHeight = -n;
  SetDIBitsToDevice(dst, scale(x), scale(y), n, n, 0, 0, 0, n, pixels, &bi, DIB_RGB_COLORS);
  SelectObject(d, old);
  DeleteObject(bm);
  DeleteDC(d);
}
static void mark(HDC dst, int x, int y, int size, Mark id, COLORREF color = white) {
  smooth(dst, x, y, size, [&](HDC d, int s) {
    auto q = [&](double v) { return int(v * s / 24. + .5); };
    LOGBRUSH lb = {BS_SOLID, color, 0};
    HPEN pen =
        ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND, q(1.85), &lb, 0, nullptr);
    auto op = SelectObject(d, pen);
    auto ob = SelectObject(d, GetStockObject(NULL_BRUSH));
    auto line = [&](std::initializer_list<POINT> a) {
      POINT p[16];
      int k = 0;
      for (auto v : a)
        p[k++] = {q(v.x), q(v.y)};
      Polyline(d, p, k);
    };
    auto arc = [&](double cx, double cy, double r, double start, double end) {
      POINT p[41];
      for (int i = 0; i <= 40; i++) {
        double t = (start + (end - start) * i / 40) * 3.14159265359 / 180;
        p[i] = {q(cx + r * cos(t)), q(cy + r * sin(t))};
      }
      Polyline(d, p, 41);
    };
    auto dot = [&](double x, double y, double r) {
      auto b = SelectObject(d, GetStockObject(DC_BRUSH));
      SetDCBrushColor(d, color);
      auto p = SelectObject(d, GetStockObject(NULL_PEN));
      Ellipse(d, q(x - r), q(y - r), q(x + r), q(y + r));
      SelectObject(d, p);
      SelectObject(d, b);
    };
    switch (id) {
    case Search:
      arc(10.5, 10.5, 7, 0, 360);
      line({{16, 16}, {21, 21}});
      break;
    case Calendar:
      RoundRect(d, q(3), q(5), q(21), q(21), q(5), q(5));
      line({{7, 3}, {7, 7}});
      line({{17, 3}, {17, 7}});
      line({{4, 10}, {20, 10}});
      dot(8, 15, 1.2);
      dot(12, 15, 1.2);
      dot(16, 15, 1.2);
      break;
    case Sound:
    case Mute:
      line({{3, 9}, {7, 9}, {12, 5}, {12, 19}, {7, 15}, {3, 15}, {3, 9}});
      if (id == Sound) {
        arc(11, 12, 6, -45, 45);
        arc(11, 12, 10, -46, 46);
      } else {
        line({{16, 10}, {21, 15}});
        line({{21, 10}, {16, 15}});
      }
      break;
    case LeftArrow:
      line({{15, 5}, {8, 12}, {15, 19}});
      break;
    case RightArrow:
      line({{9, 5}, {16, 12}, {9, 19}});
      break;
    case Up:
      line({{5, 15}, {12, 8}, {19, 15}});
      break;
    case Wifi:
      arc(12, 20, 15, -132, -48);
      arc(12, 20, 10, -132, -48);
      arc(12, 20, 5, -132, -48);
      dot(12, 20, 1.4);
      break;
    case Bluetooth:
      line({{6, 7}, {18, 17}, {11, 22}, {11, 2}, {18, 7}, {6, 17}});
      break;
    case Phones:
      arc(12, 12, 9, 180, 360);
      line({{3, 12}, {3, 18}, {5, 20}, {8, 20}, {8, 13}, {3, 13}});
      line({{21, 12}, {21, 18}, {19, 20}, {16, 20}, {16, 13}, {21, 13}});
      break;
    case Sliders:
      line({{3, 7}, {6, 7}});
      arc(9, 7, 2.6, 0, 360);
      line({{12, 7}, {21, 7}});
      line({{3, 17}, {12, 17}});
      arc(15, 17, 2.6, 0, 360);
      line({{18, 17}, {21, 17}});
      break;
    case Prev:
    case Next: {
      int a = id == Prev ? 18 : 6, b = 24 - a, c = id == Prev ? 4 : 20;
      line({{a, 5}, {b + ((a - b) / 4), 12}, {a, 19}, {a, 5}});
      line({{c, 5}, {c, 19}});
      break;
    }
    case Play: {
      POINT p[] = {{q(7), q(4)}, {q(19), q(12)}, {q(7), q(20)}};
      SelectObject(d, GetStockObject(DC_BRUSH));
      SetDCBrushColor(d, color);
      Polygon(d, p, 3);
      break;
    }
    case Sun:
      arc(12, 12, 4.4, 0, 360);
      for (int i = 0; i < 8; i++) {
        double a = i * 3.14159265 / 4;
        MoveToEx(d, q(12 + 8 * cos(a)), q(12 + 8 * sin(a)), nullptr);
        LineTo(d, q(12 + 10 * cos(a)), q(12 + 10 * sin(a)));
      }
      break;
    case More:
      for (int i = 5; i <= 19; i += 7)
        dot(i, 12, 1.7);
      break;
    case Check:
      line({{5, 12}, {10, 17}, {19, 7}});
      break;
    case Clock:
      arc(12, 12, 9, 0, 360);
      line({{12, 6}, {12, 12}, {16, 14}});
      break;
    case Monitor:
      RoundRect(d, q(2), q(4), q(22), q(17), q(4), q(4));
      line({{12, 17}, {12, 21}});
      line({{8, 21}, {16, 21}});
      break;
    case PinMark:
      line({{8, 3}, {16, 3}, {15, 10}, {19, 14}, {5, 14}, {9, 10}, {8, 3}});
      line({{12, 14}, {12, 21}});
      break;
    case ExitMark:
      arc(12, 13, 8, -57, 237);
      line({{12, 2}, {12, 12}});
      break;
    case CloseMark:
      line({{6, 6}, {18, 18}});
      line({{18, 6}, {6, 18}});
      break;
    }
    SelectObject(d, op);
    SelectObject(d, ob);
    DeleteObject(pen);
  });
}
static void icon(HDC d, int x, int y, int size, HICON h) {
  if (!h)
    h = LoadIconW(nullptr, IDI_APPLICATION);
  smooth(d, x, y, size, [&](HDC target, int s) { DrawIconEx(target, 0, 0, h, s, s, 0, nullptr, DI_NORMAL); });
}
// Decide contrast once per icon. Transparent black logos need a light plate on a dark dock.
static bool needsPlate(HICON h) {
  if (!h)
    return false;
  BITMAPINFO b = {};
  b.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  b.bmiHeader.biWidth = 32;
  b.bmiHeader.biHeight = -32;
  b.bmiHeader.biPlanes = 1;
  b.bmiHeader.biBitCount = 32;
  void *bits = nullptr;
  HDC d = CreateCompatibleDC(nullptr);
  auto bm = CreateDIBSection(d, &b, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (!bm) {
    DeleteDC(d);
    return false;
  }
  auto old = SelectObject(d, bm);
  ZeroMemory(bits, 4096);
  DrawIconEx(d, 0, 0, h, 32, 32, 0, nullptr, DI_NORMAL);
  GdiFlush();
  int ink = 0, dark = 0;
  for (int i = 0; i < 1024; i++) {
    DWORD c = ((DWORD *)bits)[i];
    if ((c >> 24) < 150)
      continue;
    ink++;
    if (((c >> 16) & 255) * 3 + ((c >> 8) & 255) * 6 + (c & 255) < 840)
      dark++;
  }
  SelectObject(d, old);
  DeleteObject(bm);
  DeleteDC(d);
  return ink > 0 && dark * 100 > ink * 74;
}
