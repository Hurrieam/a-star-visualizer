#include "../src/main.cpp"
#include <cassert>
#include <iostream>
int main()
{
    WNDCLASSW wc{};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpfnWndProc = windowProc;
    wc.lpszClassName = L"MapSmokeTest";
    assert(RegisterClassW(&wc));
    HWND h = CreateWindowW(wc.lpszClassName, Title, WS_OVERLAPPEDWINDOW, 0, 0, 1200, 800, nullptr, nullptr,
                           wc.hInstance, nullptr);
    assert(h);
    SendMessageW(h, WM_SIZE, 0, MAKELPARAM(W, H));
    auto click = [&](int x, int y) {
        SendMessageW(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
        SendMessageW(h, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
    };
    auto starred = [&]() {
        wchar_t title[64]{};
        GetWindowTextW(h, title, 64);
        return title[0] == L'*';
    };
    assert(modified && starred());
    Map generated = app.map;
    assert(generated.cells != startupMap().cells);
    auto probe = generated;
    Search check;
    check.begin(probe);
    while (check.active()) check.step(probe);
    assert(check.phase == Phase::Found);
    auto path = std::wstring(L"测试地图-") + std::to_wstring(GetCurrentProcessId()) + L".bin";
    assert(!std::filesystem::exists(path));
    assert(saveCurrent(h, path) && !modified && !starred());
    app.map = {};
    app.map.edit(42, Start);
    app.map.edit(1199, End);
    updateTitle(h, true);
    click(1010, 505);
    assert(app.search.active());
    SendMessageW(h, WM_TIMER, Timer, 0);
    click(955, 557);
    SendMessageW(h, WM_TIMER, Timer, 0);
    assert(app.paused && app.search.expanded == 1);
    click(49, 118);
    assert(app.map.cells[0] == Empty);
    key(h, 'P');
    assert(!app.paused);
    key(h, 'T');
    assert(!app.search.active() && !starred());
    click(49, 118);
    assert(app.map.cells[0] == Wall && starred());
    SendMessageW(h, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(49, 118));
    SendMessageW(h, WM_RBUTTONUP, 0, MAKELPARAM(49, 118));
    assert(!starred());
    SendMessageW(h, WM_SIZE, 0, MAKELPARAM(W * 2, H * 2));
    click(139, 236);
    assert(app.map.cells[1] == Wall && starred());
    assert(!saveCurrent(h, L"") && starred());
    assert(saveCurrent(h, path) && !starred());
    action(h, Clear);
    assert(starred());
    app.map = generated;
    assert(saveCurrent(h, path) && !starred());
    std::ifstream in(std::filesystem::path(path), std::ios::binary);
    assert(load(in, app.map) && app.map.cells == generated.cells);
    in.close();
    assert(DeleteFileW(path.c_str()));
    key(h, 'S');
    SendMessageW(h, WM_TIMER, Timer, 0);
    assert(!modified && !starred());
    SendMessageW(h, WM_CLOSE, 0, 0);
    assert(!IsWindow(h));
    std::cout << "UI and Unicode save smoke tests passed\n";
}
