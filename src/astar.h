#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <istream>
#include <ostream>
#include <queue>
#include <vector>

namespace astar
{
constexpr int Width = 40, Height = 30, Count = Width * Height;
enum Cell : int32_t
{
    Empty,
    Wall,
    Start,
    End,
    Path,
    Visited,
    Open
};

struct Map
{
    std::array<Cell, Count> cells{};
    int start = -1, end = -1;

    void clearTrace()
    {
        for (auto &c : cells)
            if (c >= Path) c = Empty;
    }

    void edit(int i, Cell tool)
    {
        if (tool == Empty)
        {
            if (i == start) start = -1;
            if (i == end) end = -1;
        }
        else
        {
            if (cells[i] != Empty) return;
            if (tool == Start || tool == End)
            {
                int &pos = tool == Start ? start : end;
                if (pos >= 0) cells[pos] = Empty;
                pos = i;
            }
        }
        cells[i] = tool;
    }
};

// Legacy Win32 layout: 1200 little-endian int32 cells followed by two POINTs.
using Record = std::array<int32_t, Count + 4>;
static_assert(sizeof(Record) == 4816);

inline bool save(std::ostream &out, const Map &map)
{
    Record data{};
    std::copy(map.cells.begin(), map.cells.end(), data.begin());
    int k = Count;
    for (int pos : {map.start, map.end})
    {
        data[k++] = pos < 0 ? -1 : pos % Width;
        data[k++] = pos < 0 ? -1 : pos / Width;
    }
    return bool(out.write(reinterpret_cast<const char *>(data.data()), sizeof data));
}

inline bool load(std::istream &in, Map &map)
{
    Record data{};
    if (!in.read(reinterpret_cast<char *>(data.data()), sizeof data) ||
        in.peek() != std::istream::traits_type::eof() || in.bad())
        return false;

    Map candidate;
    for (int i = 0; i < Count; ++i)
    {
        if (data[i] < Empty || data[i] > Open) return false;
        candidate.cells[i] = Cell(data[i]);
        if (data[i] == Start || data[i] == End)
        {
            int &pos = data[i] == Start ? candidate.start : candidate.end;
            if (pos >= 0) return false;
            pos = i;
        }
    }
    // Derive indices from the grid, never index with untrusted coordinates.
    int k = Count;
    for (int pos : {candidate.start, candidate.end})
    {
        if (data[k++] != (pos < 0 ? -1 : pos % Width) || data[k++] != (pos < 0 ? -1 : pos / Width))
            return false;
    }
    map = candidate;
    return true;
}

enum class Phase
{
    Idle,
    Searching,
    Tracing,
    Found,
    Blocked
};

class Search
{
    struct Node
    {
        int index, g, f;
        bool operator<(const Node &b) const
        {
            return f == b.f ? g < b.g : f > b.f;
        }
    };
    std::priority_queue<Node> queue;
    std::array<int, Count> cost{}, parent{};
    std::vector<int> route;

    void push(int i, int g, int goal)
    {
        int dx = std::abs(i % Width - goal % Width);
        int dy = std::abs(i / Width - goal / Width);
        int h = 10 * std::max(dx, dy) + 4 * std::min(dx, dy);
        cost[i] = g;
        queue.push({i, g, g + h});
    }

  public:
    Phase phase = Phase::Idle;
    int expanded = 0, distance = -1;

    bool active() const
    {
        return phase == Phase::Searching || phase == Phase::Tracing;
    }

    void begin(Map &map)
    {
        if (map.start < 0 || map.end < 0) return;
        map.clearTrace();
        phase = Phase::Searching;
        expanded = 0;
        distance = -1;
        queue = {};
        route.clear();
        cost.fill(INT32_MAX);
        push(map.start, 0, map.end);
    }

    void step(Map &map)
    {
        if (phase == Phase::Tracing)
        {
            map.cells[route.back()] = Path;
            route.pop_back();
            if (route.empty()) phase = Phase::Found;
            return;
        }
        if (phase != Phase::Searching) return;
        while (!queue.empty() && queue.top().g != cost[queue.top().index])
            queue.pop();
        if (queue.empty())
        {
            phase = Phase::Blocked;
            return;
        }
        auto current = queue.top();
        queue.pop();
        ++expanded;
        int i = current.index;
        if (i == map.end)
        {
            distance = current.g;
            for (int j = parent[i]; j != map.start; j = parent[j])
                route.push_back(j);
            phase = route.empty() ? Phase::Found : Phase::Tracing;
            return;
        }
        if (i != map.start) map.cells[i] = Visited;
        int x = i % Width, y = i / Width;
        for (int dy = -1; dy <= 1; ++dy)
        {
            for (int dx = -1; dx <= 1; ++dx)
            {
                if (x + dx < 0 || x + dx >= Width || y + dy < 0 || y + dy >= Height) continue;
                int j = i + dx + dy * Width;
                if (map.cells[j] == Wall) continue;
                // Keep the original corner rule: both side cells must block the move.
                if (dx && dy && map.cells[i + dx] == Wall && map.cells[i + dy * Width] == Wall) continue;
                int g = current.g + (dx && dy ? 14 : 10);
                if (g >= cost[j]) continue;
                parent[j] = i;
                push(j, g, map.end);
                if (j != map.end) map.cells[j] = Open;
            }
        }
    }
};
} // namespace astar
