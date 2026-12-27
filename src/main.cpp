#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <filesystem>
#include <fstream>
#include <optional>
#include <random>
#include <sstream>
#include "view.h"
#ifdef _MSC_VER
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "comdlg32.lib")
#endif

namespace
{
using namespace ui;
State app;
float scale = 1;
int left = 0, top = 0, previous = -1;
bool dragging = false;
constexpr UINT_PTR Timer = 1;

constexpr auto Title = L"A* 寻路可视化";
std::optional<Map> baseline;
bool modified = false;

void updateTitle(HWND hwnd, bool reset = false)
{
    // Compare terrain only. Search animation never counts as a user edit.
    Map terrain = app.map;
    terrain.clearTrace();
    if (reset) baseline = terrain;
    bool changed = !baseline || terrain.cells != baseline->cells;
    if (changed != modified)
    {
        modified = changed;
        SetWindowTextW(hwnd, modified ? L"* A* 寻路可视化" : Title);
    }
}

Map randomMap()
{
    static std::mt19937 rng(std::random_device{}());
    Map m;
    std::bernoulli_distribution wall(0.30);
    m.edit(int(rng() % 10 * Width + rng() % 13), Start);
    m.edit(Count - 1 - int(rng() % 10 * Width + rng() % 13), End);
    for (int i = 0; i < Count; ++i)
        if (wall(rng)) m.edit(i, Wall);
    return m;
}

Map startupMap()
{
    Map m;
    Search check;
    do
    {
        m = randomMap();
        check.begin(m);
        while (check.phase == Phase::Searching) check.step(m);
    } while (check.phase == Phase::Blocked);
    m.clearTrace();
    return m;
}

// Never truncate a user's existing map before the new record is complete.
bool writeMap(const std::wstring &path, const Map &map)
{
    std::ostringstream out;
    if (!save(out, map)) return false;
    const auto data = out.str();
    const auto temp = path + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    HANDLE file =
        CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = WriteFile(file, data.data(), DWORD(data.size()), &written, nullptr) && written == data.size() &&
              FlushFileBuffers(file);
    ok = CloseHandle(file) && ok;
    if (ok && MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(temp.c_str());
    return false;
}

bool saveCurrent(HWND hwnd, const std::wstring &path)
{
    if (!writeMap(path, app.map)) return false;
    updateTitle(hwnd, true);
    return true;
}

void fileDialog(HWND hwnd, bool saving)
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t path[32768] = {};
    if (saving)
        swprintf_s(path, L"map_%04d-%02d-%02d_%02d-%02d-%02d.bin", t.wYear, t.wMonth, t.wDay, t.wHour,
                   t.wMinute, t.wSecond);
    OPENFILENAMEW dlg{};
    dlg.lStructSize = sizeof dlg;
    dlg.hwndOwner = hwnd;
    dlg.lpstrFile = path;
    dlg.nMaxFile = DWORD(std::size(path));
    dlg.lpstrFilter = L"地图文件 (*.bin)\0*.bin\0所有文件 (*.*)\0*.*\0";
    dlg.lpstrDefExt = L"bin";
    dlg.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | (saving ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (!(saving ? GetSaveFileNameW(&dlg) : GetOpenFileNameW(&dlg)))
    {
        if (CommDlgExtendedError()) MessageBoxW(hwnd, L"无法打开文件选择窗口。", L"文件操作", MB_ICONERROR);
        return;
    }
    if (saving)
    {
        if (!saveCurrent(hwnd, path))
            MessageBoxW(hwnd, L"写入失败，请检查磁盘空间和写入权限。", L"保存地图", MB_ICONERROR);
    }
    else
    {
        std::ifstream file(std::filesystem::path(path), std::ios::binary);
        if (load(file, app.map))
        {
            app.search = {};
            updateTitle(hwnd, true);
        }
        else
            MessageBoxW(hwnd, L"无法读取地图。请检查文件权限、地图大小和起终点数据。\n当前地图已保留。",
                        L"打开地图", MB_ICONERROR);
    }
}

void syncTimer(HWND hwnd)
{
    if (!app.search.active() || app.paused)
        KillTimer(hwnd, Timer);
    else if (!SetTimer(hwnd, Timer, 110 - app.speed * 10, nullptr))
    {
        app.paused = true;
        MessageBoxW(hwnd, L"无法启动定时器，请稍后点击继续。", L"寻路暂停", MB_ICONERROR);
    }
}

void action(HWND hwnd, int a)
{
    if (!app.enabled(a) || dragging) return;
    switch (a)
    {
    case Load:
    case Save:
        fileDialog(hwnd, a == Save);
        break;
    case About:
        MessageBoxW(hwnd,
                    L"A* 寻路可视化\nhurrieam © 2025\n\n1–4  选择工具　　右键  擦除\nS  开始　 P  "
                    L"暂停或继续　 T  停止\nCtrl+O  打开　 Ctrl+S  保存\n\n直走代价 10，斜走代价 14。",
                    L"关于", MB_ICONINFORMATION);
        break;
    case WallTool:
    case Origin:
    case Target:
    case Eraser:
        app.tool = a;
        break;
    case Random:
    case Clear:
        app.map = a == Random ? randomMap() : Map{};
        app.search = {};
        updateTitle(hwnd);
        break;
    case Run:
        app.search.begin(app.map);
        app.paused = false;
        break;
    case Pause:
        app.paused = !app.paused;
        break;
    case Stop:
        app.search = {};
        app.map.clearTrace();
        app.paused = false;
        break;
    }
    syncTimer(hwnd);
    InvalidateRect(hwnd, nullptr, FALSE);
}

void stroke(int i, Cell tool)
{
    if (i < 0 || app.search.active())
    {
        previous = -1;
        return;
    }
    if (previous == i) return;
    if (previous < 0)
    {
        app.map.clearTrace();
        app.search = {};
        previous = i;
    }
    int x = previous % Width, y = previous / Width;
    int dx = i % Width - x, dy = i / Width - y;
    int steps = std::max(1, std::max(abs(dx), abs(dy)));
    for (int k = 1; k <= steps; ++k)
    {
        int xx = x + MulDiv(k, dx, steps), yy = y + MulDiv(k, dy, steps);
        app.map.edit(yy * Width + xx, tool);
    }
    previous = i;
}

void mouse(HWND hwnd, UINT msg, LPARAM lp)
{
    static Cell pen;
    static bool right;
    int x = int(std::floor((GET_X_LPARAM(lp) - left) / scale));
    int y = int(std::floor((GET_Y_LPARAM(lp) - top) / scale));
    int hit = None;
    for (int a = 0; a < Actions; ++a)
    {
        const auto &b = buttons[a];
        if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h && app.enabled(a)) hit = a;
    }
    int cell = -1;
    if (!app.search.active() && x >= X && x < X + 800 && y >= Y && y < Y + 600)
        cell = (y - Y) / CellSize * Width + (x - X) / CellSize;
    bool redraw = app.hover != hit || app.cell != cell || msg != WM_MOUSEMOVE;
    app.hover = hit;
    app.cell = cell;
    SetCursor(LoadCursorW(nullptr, hit != None ? IDC_HAND : cell >= 0 ? IDC_CROSS : IDC_ARROW));
    if (msg == WM_MOUSEMOVE)
    {
        TRACKMOUSEEVENT track{sizeof track, TME_LEAVE, hwnd, 0};
        TrackMouseEvent(&track);
    }
    else if (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN)
    {
        if (GetCapture() == hwnd) return;
        right = msg == WM_RBUTTONDOWN;
        app.focus = None;
        if (cell >= 0)
        {
            dragging = true;
            pen = right ? Empty : tools[app.tool - WallTool];
            SetCapture(hwnd);
        }
        else if (!right && hit != None)
        {
            app.pressed = hit;
            SetCapture(hwnd);
        }
    }
    if (dragging && cell != previous)
    {
        stroke(cell, pen);
        updateTitle(hwnd);
    }
    if (app.pressed == Speed)
    {
        const auto &b = buttons[Speed];
        int value = std::clamp(1 + MulDiv(x - b.x - 9, 9, b.w - 18), 1, 10);
        if (value != app.speed)
        {
            app.speed = value;
            syncTimer(hwnd);
            redraw = true;
        }
    }
    if ((msg == WM_LBUTTONUP || msg == WM_RBUTTONUP) && right == (msg == WM_RBUTTONUP) &&
        GetCapture() == hwnd)
    {
        int pressed = app.pressed;
        ReleaseCapture();
        if (hit == pressed && hit != None && hit != Speed) action(hwnd, hit);
    }
    if (redraw) InvalidateRect(hwnd, nullptr, FALSE);
}

void key(HWND hwnd, int code)
{
    if (GetCapture() == hwnd) return;
    if (GetKeyState(VK_CONTROL) & 0x8000)
    {
        if (code == 'S') action(hwnd, Save);
        if (code == 'O') action(hwnd, Load);
    }
    else if (code == VK_TAB)
    {
        bool back = GetKeyState(VK_SHIFT) & 0x8000;
        if (app.focus == None && back) app.focus = 0;
        do
        {
            app.focus = (app.focus + (back ? Actions - 1 : 1)) % Actions;
        } while (!app.enabled(app.focus));
    }
    else if (code == VK_RETURN || code == VK_SPACE)
        action(hwnd, app.focus);
    else if (code >= '1' && code <= '4')
        action(hwnd, WallTool + code - '1');
    else if (code == 'S')
        action(hwnd, Run);
    else if (code == 'P')
        action(hwnd, Pause);
    else if (code == 'T')
        action(hwnd, Stop);
    else if (code == VK_LEFT || code == VK_RIGHT)
    {
        app.speed = std::clamp(app.speed + (code == VK_LEFT ? -1 : 1), 1, 10);
        syncTimer(hwnd);
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_CREATE:
        app.map = startupMap();
        baseline.reset();
        updateTitle(hwnd);
        return 0;
    case WM_GETMINMAXINFO: {
        auto limits = reinterpret_cast<MINMAXINFO *>(lp);
        limits->ptMinTrackSize = {760, 540};
        return 0;
    }
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED)
        {
            scale = std::min(LOWORD(lp) / float(W), HIWORD(lp) / float(H));
            left = int((LOWORD(lp) - W * scale) / 2);
            top = int((HIWORD(lp) - H * scale) / 2);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT bounds;
        GetClientRect(hwnd, &bounds);
        if (bounds.right && bounds.bottom)
        {
            Bitmap buffer(bounds.right, bounds.bottom, PixelFormat32bppPARGB);
            {
                Graphics g(&buffer);
                g.TranslateTransform(REAL(left), REAL(top));
                g.ScaleTransform(scale, scale);
                Canvas(g, app).draw();
            }
            Graphics screen(dc);
            screen.DrawImage(&buffer, 0, 0, bounds.right, bounds.bottom);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_TIMER:
        if (wp == Timer && !app.paused && app.search.active() && IsWindowEnabled(hwnd))
        {
            app.search.step(app.map);
            if (!app.search.active()) syncTimer(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MOUSEMOVE:
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
        mouse(hwnd, msg, lp);
        return 0;
    case WM_CAPTURECHANGED:
        dragging = false;
        previous = -1;
        app.pressed = None;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_MOUSELEAVE:
        app.cell = app.hover = None;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_KEYDOWN:
        if (!(lp & (1L << 30)) || wp == VK_LEFT || wp == VK_RIGHT) key(hwnd, int(wp));
        return 0;
    case WM_CLOSE:
        if (!modified || MessageBoxW(hwnd, L"地图有未保存的更改，确定放弃更改并退出吗？", L"退出寻路可视化",
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES)
            DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, Timer);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
    SetProcessDPIAware();
    GdiplusStartupInput input;
    ULONG_PTR token;
    if (GdiplusStartup(&token, &input, nullptr) != Ok) return 1;
    WNDCLASSW wc{};
    wc.hInstance = instance;
    wc.lpfnWndProc = windowProc;
    wc.lpszClassName = L"AStarVisualizer";
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    RegisterClassW(&wc);
    RECT area{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    int aw = area.right - area.left, ah = area.bottom - area.top;
    HDC dc = GetDC(nullptr);
    float ratio =
        std::min({GetDeviceCaps(dc, LOGPIXELSX) / 96.f, (aw - 36) / float(W), (ah - 64) / float(H)});
    ReleaseDC(nullptr, dc);
    RECT rect{0, 0, LONG(W * ratio), LONG(H * ratio)};
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
    int w = rect.right - rect.left, h = rect.bottom - rect.top;
    HWND hwnd =
        CreateWindowW(wc.lpszClassName, Title, WS_OVERLAPPEDWINDOW, area.left + (aw - w) / 2,
                      area.top + (ah - h) / 2, w, h, nullptr, nullptr, instance, nullptr);
    if (hwnd)
    {
        ShowWindow(hwnd, show);
        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0) > 0)
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    GdiplusShutdown(token);
    return hwnd ? 0 : 1;
}
