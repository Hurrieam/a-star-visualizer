#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <random>
#include <sstream>
#include <iostream>
#include "../src/astar.h"

using namespace astar;

// Separate legacy writer, matching 395eb19's SaveMap field order and ABI.
enum CellType
{
    CELL_EMPTY,
    CELL_WALL,
    CELL_START,
    CELL_END,
    CELL_PATH,
    CELL_VISITED,
    CELL_OPEN
};
std::string legacy(POINT start, POINT end)
{
    CellType grid[30][40] = {};
    grid[1][2] = CELL_WALL;
    grid[7][6] = CELL_OPEN;
    grid[7][7] = CELL_VISITED;
    grid[7][8] = CELL_PATH;
    if (start.x >= 0) grid[start.y][start.x] = CELL_START;
    if (end.x >= 0) grid[end.y][end.x] = CELL_END;
    std::ostringstream out;
    out.write(reinterpret_cast<const char *>(grid), sizeof grid);
    out.write(reinterpret_cast<const char *>(&start), sizeof start);
    out.write(reinterpret_cast<const char *>(&end), sizeof end);
    return out.str();
}

void files()
{
    Map m;
    for (auto bytes : {legacy({-1, -1}, {-1, -1}), legacy({0, 0}, {-1, -1}), legacy({-1, -1}, {39, 29}),
                       legacy({2, 5}, {39, 29})})
    {
        assert(bytes.size() == 4816);
        std::istringstream input(bytes);
        assert(load(input, m));
        assert(m.cells[42] == Wall && m.cells[287] == Visited && m.cells[288] == Path &&
               m.cells[286] == Open);
        std::ostringstream output;
        assert(save(output, m) && output.str() == bytes);
    }
    assert(m.start == 202 && m.end == 1199);
    auto valid = legacy({2, 5}, {39, 29});
    const auto before = m.cells;
    auto reject = [&](std::string bytes) {
        std::istringstream in(bytes);
        assert(!load(in, m));
        assert(m.cells == before && m.start == 202 && m.end == 1199);
    };
    reject("");
    reject(valid.substr(0, 4815));
    reject(valid + "x");
    for (auto k : {0, 4800, 4804, 4808, 4812})
    {
        auto bad = valid;
        bad[k] = 100;
        reject(bad);
    }
    valid[0] = CELL_START;
    reject(valid);
    m.edit(10, Start);
    assert(m.start == 10 && m.cells[202] == Empty);
    m.edit(1199, Empty);
    assert(m.end == -1);
}

int dijkstra(const Map &map)
{
    using Item = std::pair<int, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> todo;
    todo.push({0, map.start});
    bool seen[Count] = {};
    while (!todo.empty())
    {
        auto [cost, i] = todo.top();
        todo.pop();
        if (seen[i]) continue;
        seen[i] = true;
        if (i == map.end) return cost;
        int x = i % Width, y = i / Width;
        for (int r = std::max(0, y - 1); r <= std::min(Height - 1, y + 1); ++r)
        {
            for (int c = std::max(0, x - 1); c <= std::min(Width - 1, x + 1); ++c)
            {
                int j = r * Width + c;
                if (seen[j] || map.cells[j] == Wall) continue;
                if (map.cells[r * Width + x] == Wall && map.cells[y * Width + c] == Wall) continue;
                todo.push({cost + (x == c || y == r ? 10 : 14), j});
            }
        }
    }
    return -1;
}

int main()
{
    files();
    Search s;
    auto check = [&](Map m, int expected) {
        s.begin(m);
        int ticks = 0;
        while (s.active() && ticks++ < 2 * Count)
            s.step(m);
        assert(s.phase == (expected < 0 ? Phase::Blocked : Phase::Found));
        assert(s.distance == expected && s.expanded <= Count);
        assert(m.cells[m.start] == Start && m.cells[m.end] == End);
    };
    Map m;
    m.edit(0, Start);
    m.edit(41, End);
    m.edit(1, Wall);
    check(m, 14);
    m.edit(40, Wall);
    check(m, -1);
    m.edit(40, Empty);
    m.edit(40, End);
    check(m, 10);
    std::mt19937 rng(2025);
    for (int i = 0; i < 200; ++i)
    {
        Map sample;
        sample.edit(0, Start);
        sample.edit(Count - 1, End);
        for (int j = 1; j < Count - 1; ++j)
            if (int(rng() % 100) < i % 60) sample.edit(j, Wall);
        check(sample, dijkstra(sample));
    }
    std::cout << "Legacy maps, invalid inputs and 203 path tests passed\n";
}
