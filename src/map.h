#pragma once
#include <random>
#include <vector>

enum class Tile : unsigned char { Wall, Floor, Stairs };

struct Rect {
    int x, y, w, h;
    int cx() const { return x + w / 2; }
    int cy() const { return y + h / 2; }
    // 방 사이에 최소 한 칸의 벽을 남기기 위해 여유를 두고 검사
    bool intersects(const Rect& o) const {
        return x - 1 <= o.x + o.w && x + w >= o.x - 1 && y - 1 <= o.y + o.h && y + h >= o.y - 1;
    }
};

class Map {
public:
    static constexpr int kWidth = 60;
    static constexpr int kHeight = 21;

    void generate(std::mt19937& rng);
    void computeFov(int px, int py, int radius);

    bool inBounds(int x, int y) const { return x >= 0 && y >= 0 && x < kWidth && y < kHeight; }
    Tile at(int x, int y) const { return inBounds(x, y) ? tiles_[idx(x, y)] : Tile::Wall; }
    void set(int x, int y, Tile t) { if (inBounds(x, y)) tiles_[idx(x, y)] = t; }
    bool walkable(int x, int y) const { return at(x, y) != Tile::Wall; }
    bool isVisible(int x, int y) const { return inBounds(x, y) && visible_[idx(x, y)]; }
    bool isExplored(int x, int y) const { return inBounds(x, y) && explored_[idx(x, y)]; }
    const std::vector<Rect>& rooms() const { return rooms_; }

private:
    static int idx(int x, int y) { return y * kWidth + x; }
    void carveRoom(const Rect& r);
    void carveHTunnel(int x1, int x2, int y);
    void carveVTunnel(int y1, int y2, int x);
    bool lineOfSight(int x0, int y0, int x1, int y1) const;

    std::vector<Tile> tiles_;
    std::vector<bool> visible_;
    std::vector<bool> explored_;
    std::vector<Rect> rooms_;
};
