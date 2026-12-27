#pragma once
#include <gdiplus.h>
#include <string>
#include "astar.h"

namespace ui
{
using namespace astar;
using namespace Gdiplus;
constexpr int W = 1192, H = 784, X = 44, Y = 112, CellSize = 20;
constexpr UINT white = 0xffffff, ink = 0x19243c, muted = 0x5b6982, border = 0xdbe2ef, purple = 0x6046df,
               soft = 0xeeeaff, bg = 0xf3f5fa;
constexpr UINT colors[] = {white, 0x34415c, 0x009e80, 0xe94f65, 0xffb630, 0xcbdfff, 0x83dfd1};

enum Action
{
    None = -1,
    Load,
    Save,
    About,
    WallTool,
    Origin,
    Target,
    Eraser,
    Random,
    Clear,
    Speed,
    Run,
    Pause,
    Stop,
    Actions
};
struct Button
{
    int x, y, w, h;
    const wchar_t *name;
};
constexpr Button buttons[] = {
    {844, 16, 122, 40, L"打开地图"}, {978, 16, 122, 40, L"保存地图"},  {1112, 16, 56, 40, L"关于"},
    {904, 150, 116, 44, L"墙壁"},    {1032, 150, 116, 44, L"起点"},    {904, 204, 116, 44, L"终点"},
    {1032, 204, 116, 44, L"擦除"},   {904, 268, 116, 38, L"随机地图"}, {1032, 268, 116, 38, L"清空地图"},
    {904, 435, 244, 30, L""},        {904, 484, 244, 46, L"开始寻路"}, {904, 542, 116, 40, L"暂停"},
    {1032, 542, 116, 40, L"停止"}};
constexpr Cell tools[] = {Wall, Start, End, Empty};
struct State
{
    Map map;
    Search search;
    bool paused = false;
    int speed = 5, tool = WallTool, hover = None, pressed = None, focus = None, cell = -1;
    bool enabled(int a) const
    {
        if (a == Pause) return search.active();
        if (a == Stop)
            return search.phase != Phase::Idle ||
                   std::any_of(map.cells.begin(), map.cells.end(), [](Cell c) { return c >= Path; });
        if (a == Run) return !search.active() && map.start >= 0 && map.end >= 0;
        if (a == Load || (a >= WallTool && a <= Clear)) return !search.active();
        return a >= 0 && a < Actions;
    }
    const wchar_t *status() const
    {
        if (paused) return L"已暂停";
        switch (search.phase)
        {
        case Phase::Searching:
            return L"搜索中";
        case Phase::Tracing:
            return L"绘制路径";
        case Phase::Found:
            return L"已找到路径";
        case Phase::Blocked:
            return L"无可行路径";
        default:
            return map.start < 0 ? L"请设置起点" : map.end < 0 ? L"请设置终点" : L"就绪";
        }
    }
};

inline Color rgb(UINT c)
{
    return Color(c | 0xff000000);
}

class Canvas
{
    Graphics &g;
    const State &s;
    FontFamily font{L"Microsoft YaHei UI"};

    void box(int x, int y, int w, int h, int r, UINT fill, UINT stroke = 0)
    {
        GraphicsPath p;
        int d = 2 * r;
        p.AddArc(x, y, d, d, 180, 90);
        p.AddArc(x + w - d, y, d, d, 270, 90);
        p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
        p.AddArc(x, y + h - d, d, d, 90, 90);
        p.CloseFigure();
        SolidBrush brush(rgb(fill));
        g.FillPath(&brush, &p);
        if (stroke)
        {
            Pen pen(rgb(stroke));
            g.DrawPath(&pen, &p);
        }
    }
    void label(int x, int cy, int w, const std::wstring &str, int size = 15, UINT color = ink,
               bool bold = false, StringAlignment align = StringAlignmentNear)
    {
        Font f(font.IsAvailable() ? &font : FontFamily::GenericSansSerif(), REAL(size),
               bold ? FontStyleBold : FontStyleRegular, UnitPixel);
        SolidBrush brush(rgb(color));
        StringFormat format;
        format.SetAlignment(align);
        format.SetLineAlignment(StringAlignmentCenter);
        format.SetFormatFlags(StringFormatFlagsNoWrap);
        g.DrawString(str.c_str(), -1, &f, RectF(REAL(x), REAL(cy - 21), REAL(w), 42), &format, &brush);
    }
    void line(int x, int y, int xx, int yy, UINT color, int width = 1)
    {
        Pen pen(rgb(color), REAL(width));
        pen.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
        g.DrawLine(&pen, x, y, xx, yy);
    }
    void marker(int x, int y, Cell cell)
    {
        if (cell == Empty)
        {
            line(x - 7, y + 2, x + 1, y - 6, muted, 3);
            line(x + 1, y - 6, x + 7, y, muted, 3);
            line(x + 7, y, x + 1, y + 6, muted, 3);
            line(x - 7, y + 2, x - 3, y + 6, muted, 3);
            line(x - 3, y + 6, x + 7, y + 6, muted, 2);
        }
        else if (cell == Start || cell == End)
        {
            box(x - 8, y - 8, 16, 16, 8, colors[cell]);
            box(x - 3, y - 3, 6, 6, cell == Start ? 3 : 1, white);
        }
        else
            box(x - 7, y - 7, 14, 14, 3, colors[cell]);
    }
    void board()
    {
        box(24, 92, 840, 668, 16, white, border);
        g.SetSmoothingMode(SmoothingModeNone);
        SolidBrush brush(rgb(white));
        for (int i = 0; i < Count; ++i)
        {
            Cell c = s.map.cells[i];
            if (c == Start || c == End || (c == Empty && i != s.cell)) continue;
            brush.SetColor(rgb(c == Empty ? soft : colors[c]));
            g.FillRectangle(&brush, X + i % Width * CellSize, Y + i / Width * CellSize, CellSize, CellSize);
        }
        Pen grid(rgb(0xdfe5ef));
        for (int x = X; x <= X + 800; x += CellSize)
            g.DrawLine(&grid, x, Y, x, Y + 600);
        for (int y = Y; y <= Y + 600; y += CellSize)
            g.DrawLine(&grid, X, y, X + 800, y);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        for (int i : {s.map.start, s.map.end})
            if (i >= 0) marker(X + i % Width * CellSize + 10, Y + i / Width * CellSize + 10, s.map.cells[i]);
        const wchar_t *names[] = {L"起点", L"终点", L"墙壁", L"待探索", L"已访问", L"路径"};
        int x = 54, k = 0;
        for (Cell c : {Start, End, Wall, Open, Visited, Path})
        {
            marker(x, 736, c);
            label(x + 14, 736, 68, names[k++], 14, muted);
            x += 96;
        }
        label(682, 736, 162, L"40 × 30  网格", 14, muted, false, StringAlignmentFar);
    }
    void control(int a)
    {
        auto [x, y, w, h, name] = buttons[a];
        bool enabled = s.enabled(a), selected = a == s.tool, primary = a == Run && enabled;
        bool over = s.hover == a && enabled;
        int cy = y + h / 2;
        if (a == Speed)
        {
            int knob = x + 9 + (w - 18) * (s.speed - 1) / 9;
            line(x + 9, cy, x + w - 9, cy, border, 6);
            line(x + 9, cy, knob, cy, purple, 6);
            box(knob - 9, cy - 9, 18, 18, 9, purple);
            box(knob - 4, cy - 4, 8, 8, 4, white);
        }
        else
        {
            UINT fill = primary ? (over ? 0x5037c9 : purple) : selected ? soft : over ? 0xf5f3ff : white;
            UINT fg = !enabled ? 0x929eb1 : primary ? white : selected || over ? purple : ink;
            if (s.pressed == a) fill = primary ? 0x4028b0 : 0xe6e2ff;
            box(x, y, w, h, 9, fill, selected || over || primary ? purple : border);
            if (a >= WallTool && a <= Eraser)
            {
                marker(x + 32, cy, tools[a - WallTool]);
                label(x + 50, cy, 64, name, 15, fg, selected);
            }
            else if (a == Run)
            {
                SolidBrush play(rgb(fg));
                Point points[] = {{x + 66, cy - 7}, {x + 66, cy + 7}, {x + 77, cy}};
                g.FillPolygon(&play, points, 3);
                label(x + 87, cy, 140,
                      s.search.phase == Phase::Found || s.search.phase == Phase::Blocked ? L"重新寻路" : name,
                      17, fg, true);
            }
            else
            {
                if (a == Pause && s.paused) name = L"继续";
                if (a == Stop && !s.search.active()) name = L"清除轨迹";
                label(x, cy, w, name, 15, fg, false, StringAlignmentCenter);
            }
        }
        if (s.focus == a)
        {
            Pen pen(rgb(ink));
            pen.SetDashStyle(DashStyleDot);
            g.DrawRectangle(&pen, x - 3, y - 3, w + 6, h + 6);
        }
    }

  public:
    Canvas(Graphics &graphics, const State &state) : g(graphics), s(state)
    {
    }
    void draw()
    {
        g.Clear(rgb(bg));
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        SolidBrush head(rgb(white));
        g.FillRectangle(&head, 0, 0, W, 72);
        line(0, 72, W, 72, border);
        box(24, 15, 42, 42, 12, purple);
        line(35, 45, 35, 35, white, 3);
        line(35, 35, 54, 35, white, 3);
        line(54, 35, 54, 26, white, 3);
        box(31, 41, 8, 8, 4, white);
        box(50, 22, 8, 8, 4, white);
        label(78, 36, 244, L"A* 寻路可视化", 23, ink, true);
        board();
        box(884, 92, 284, 234, 16, white, border);
        label(904, 122, 240, L"地图编辑", 18, ink, true);
        box(884, 342, 284, 260, 16, white, border);
        label(904, 374, 126, L"寻路控制", 18, ink, true);
        bool blocked = s.search.phase == Phase::Blocked;
        box(1042, 360, 106, 28, 14, blocked ? 0xffebef : soft);
        label(1042, 374, 106, s.status(), 14, blocked ? 0xb12241 : purple, true, StringAlignmentCenter);
        label(904, 419, 150, L"演示速度", 15, muted);
        label(1040, 419, 108, std::to_wstring(s.speed) + L" / 10", 15, purple, true, StringAlignmentFar);
        box(884, 618, 284, 142, 16, white, border);
        label(904, 648, 244, L"搜索统计", 18, ink, true);
        line(1026, 679, 1026, 738, border);
        label(904, 688, 114, L"已扩展节点", 14, muted);
        label(1046, 688, 104, L"路径代价", 14, muted);
        label(904, 721, 114, std::to_wstring(s.search.expanded), 24, ink, true);
        label(1046, 721, 104, s.search.distance < 0 ? L"—" : std::to_wstring(s.search.distance), 24, ink,
              true);
        for (int i = 0; i < Actions; ++i)
            control(i);
    }
};
} // namespace ui
