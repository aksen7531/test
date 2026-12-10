#include "map.h"

#include <algorithm>
#include <cstdlib>

void Map::generate(std::mt19937& rng) {
    auto roll = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };

    do {
        tiles_.assign(kWidth * kHeight, Tile::Wall);
        visible_.assign(kWidth * kHeight, false);
        explored_.assign(kWidth * kHeight, false);
        rooms_.clear();

        for (int attempt = 0; attempt < 80 && rooms_.size() < 9; ++attempt) {
            Rect r;
            r.w = roll(5, 12);
            r.h = roll(3, 6);
            r.x = roll(1, kWidth - r.w - 2);
            r.y = roll(1, kHeight - r.h - 2);

            bool overlaps = std::any_of(rooms_.begin(), rooms_.end(),
                                        [&](const Rect& o) { return r.intersects(o); });
            if (overlaps) continue;

            carveRoom(r);
            if (!rooms_.empty()) {
                // 직전 방과 L자 통로로 연결 → 모든 방이 이어짐을 보장
                const Rect& prev = rooms_.back();
                if (roll(0, 1) == 0) {
                    carveHTunnel(prev.cx(), r.cx(), prev.cy());
                    carveVTunnel(prev.cy(), r.cy(), r.cx());
                } else {
                    carveVTunnel(prev.cy(), r.cy(), prev.cx());
                    carveHTunnel(prev.cx(), r.cx(), r.cy());
                }
            }
            rooms_.push_back(r);
        }
    } while (rooms_.size() < 5);
}

void Map::carveRoom(const Rect& r) {
    for (int y = r.y; y < r.y + r.h; ++y)
        for (int x = r.x; x < r.x + r.w; ++x) set(x, y, Tile::Floor);
}

void Map::carveHTunnel(int x1, int x2, int y) {
    for (int x = std::min(x1, x2); x <= std::max(x1, x2); ++x) set(x, y, Tile::Floor);
}

void Map::carveVTunnel(int y1, int y2, int x) {
    for (int y = std::min(y1, y2); y <= std::max(y1, y2); ++y) set(x, y, Tile::Floor);
}

bool Map::lineOfSight(int x0, int y0, int x1, int y1) const {
    // 브레젠험 직선: 목표 칸 이전에 벽이 있으면 시야가 막힌다
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (true) {
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
        if (x0 == x1 && y0 == y1) return true;
        if (at(x0, y0) == Tile::Wall) return false;
    }
}

void Map::computeFov(int px, int py, int radius) {
    std::fill(visible_.begin(), visible_.end(), false);
    for (int y = py - radius; y <= py + radius; ++y) {
        for (int x = px - radius; x <= px + radius; ++x) {
            if (!inBounds(x, y)) continue;
            int dx = x - px, dy = y - py;
            if (dx * dx + dy * dy > radius * radius) continue;
            if ((x == px && y == py) || lineOfSight(px, py, x, y)) {
                visible_[idx(x, y)] = true;
                explored_[idx(x, y)] = true;
            }
        }
    }
}
