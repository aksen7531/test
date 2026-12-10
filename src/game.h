#pragma once
#include <deque>
#include <functional>
#include <random>
#include <string>
#include <vector>

#include "map.h"
#include "meta.h"

struct Player {
    int x = 0, y = 0;
    int hp = 0, maxHp = 0;
    int atk = 0, def = 0;
    int potions = 0;
    int gold = 0;
    int critChance = 5;     // %
    int lifesteal = 0;      // 처치 시 회복량
    int goldBonus = 0;      // %
    int regenInterval = 10; // N턴마다 HP 1 회복
    int kills = 0;
};

struct Monster {
    std::string name;
    char glyph;
    int x, y;
    int hp, maxHp, atk, def, gold;
    bool boss = false;
    bool awake = false;
};

struct Item {
    enum class Kind { Potion, Gold };
    Kind kind;
    int x, y;
    int amount;
};

// 층을 내려갈 때마다 고르는 이번 런 한정 강화
struct Blessing {
    std::string name;
    std::string desc;
    std::function<void(Player&)> apply;
};

enum class RunResult { Died, Victory, Abandoned, Exit };

class Game {
public:
    Game();
    void run();

private:
    bool hub();
    RunResult playRun();
    void finishRun(RunResult r);
    bool showRunSummary(RunResult r);
    void newFloor();
    bool descend();
    void render();

    bool tryMove(int dx, int dy);
    void attackMonster(Monster& m);
    void monstersTurn();
    void stepToward(Monster& m);
    void pickupItems();
    bool drinkPotion();

    Monster* monsterAt(int x, int y);
    bool occupied(int x, int y) const;
    bool itemAt(int x, int y) const;
    bool randomSpawnPoint(int& x, int& y);
    int roll(int lo, int hi);
    void log(const std::string& msg);

    static constexpr int kMaxFloor = 5;
    static constexpr int kSightRadius = 8;
    static constexpr const char* kSavePath = "abyss_save.txt";

    std::mt19937 rng_;
    MetaProgress meta_;
    Map map_;
    Player player_;
    std::vector<Monster> monsters_;
    std::vector<Item> items_;
    std::deque<std::string> log_;
    int floor_ = 1;
    int turn_ = 0;
    bool bossDefeated_ = false;
    int lastEarned_ = 0;
    std::string hubMessage_;
};
