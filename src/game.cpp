#include "game.h"

#include <algorithm>
#include <cstdlib>
#include <numeric>

#include "terminal.h"

namespace {

const char* const RESET = "\033[0m";
const char* const BOLD = "\033[1m";
const char* const RED = "\033[31m";
const char* const GREEN = "\033[32m";
const char* const YELLOW = "\033[33m";
const char* const MAGENTA = "\033[35m";
const char* const CYAN = "\033[36m";
const char* const WHITE = "\033[37m";
const char* const GRAY = "\033[90m";
const char* const CLEAR = "\033[H\033[2J";

struct MonsterTemplate {
    const char* name;
    char glyph;
    int hp, atk, def, gold, minFloor;
};

const MonsterTemplate kMonsters[] = {
    {"쥐", 'r', 6, 3, 0, 2, 1},       {"고블린", 'g', 10, 4, 1, 4, 1},
    {"해골 병사", 's', 14, 6, 2, 6, 2}, {"오크", 'o', 20, 7, 2, 8, 3},
    {"망령", 'w', 16, 8, 3, 10, 4},    {"트롤", 'T', 30, 9, 3, 14, 4},
};
const MonsterTemplate kBoss = {"심연의 군주", 'L', 70, 9, 3, 120, 5};

struct UpgradeDef {
    const char* name;
    const char* desc;
    int MetaProgress::*level;
    int maxLevel;
    int baseCost;
};

const UpgradeDef kUpgrades[] = {
    {"체력 단련", "시작 최대 HP +5", &MetaProgress::hpLv, 10, 20},
    {"무기 연마", "시작 공격력 +1", &MetaProgress::atkLv, 5, 40},
    {"갑옷 강화", "시작 방어력 +1", &MetaProgress::defLv, 5, 40},
    {"물약 주머니", "시작 물약 +1", &MetaProgress::potionLv, 3, 30},
};

const std::vector<Blessing>& blessingPool() {
    static const std::vector<Blessing> pool = {
        {"강인함", "최대 HP +8, HP 8 회복", [](Player& p) { p.maxHp += 8; p.hp = std::min(p.maxHp, p.hp + 8); }},
        {"날카로운 칼날", "공격력 +2", [](Player& p) { p.atk += 2; }},
        {"단단한 피부", "방어력 +1", [](Player& p) { p.def += 1; }},
        {"치명타 본능", "치명타 확률 +10%", [](Player& p) { p.critChance += 10; }},
        {"흡혈", "적 처치 시 HP +3", [](Player& p) { p.lifesteal += 3; }},
        {"탐욕", "골드 획득량 +50%", [](Player& p) { p.goldBonus += 50; }},
        {"물약 보급", "물약 +2", [](Player& p) { p.potions += 2; }},
        {"재생", "자연 회복 속도 증가", [](Player& p) { p.regenInterval = std::max(2, p.regenInterval - 3); }},
    };
    return pool;
}

// 한글 받침 여부에 따라 조사 선택 (예: 고블린을 / 쥐를)
std::string withJosa(const std::string& word, const char* withBatchim, const char* without) {
    if (word.size() >= 3) {
        auto b = reinterpret_cast<const unsigned char*>(word.data() + word.size() - 3);
        if ((b[0] & 0xF0) == 0xE0) {
            int cp = ((b[0] & 0x0F) << 12) | ((b[1] & 0x3F) << 6) | (b[2] & 0x3F);
            if (cp >= 0xAC00 && cp <= 0xD7A3)
                return word + ((cp - 0xAC00) % 28 ? withBatchim : without);
        }
    }
    return word + without;
}

std::string bar(int cur, int max, int width) {
    int filled = max > 0 ? std::clamp(cur * width / max, 0, width) : 0;
    return std::string(filled, '#') + std::string(width - filled, '-');
}

int sign(int v) { return (v > 0) - (v < 0); }

}  // namespace

Game::Game() : rng_(std::random_device{}()) {}

int Game::roll(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng_); }

void Game::log(const std::string& msg) {
    log_.push_back(msg);
    while (log_.size() > 5) log_.pop_front();
}

void Game::run() {
    meta_.load(kSavePath);
    while (hub()) {
        RunResult r = playRun();
        finishRun(r);
        if (r == RunResult::Exit || !showRunSummary(r)) break;
    }
    meta_.save(kSavePath);
}

// ───────────────────────────── 거점 (영구 강화 상점) ─────────────────────────────

bool Game::hub() {
    while (true) {
        std::string o = CLEAR;
        o += std::string(BOLD) + MAGENTA +
             "\n   ▄▀▄ █▀▄ █ █ ▄▀▀ ▄▀▀   █▀▄ █▀▀ █   █ █ █▀▀\n"
             "   █▀█ █▀▄  █  ▀▀█ ▀▀█   █ █ █▀▀ █   ▀▄▀ █▀▀\n"
             "   ▀ ▀ ▀▀   ▀  ▀▀  ▀▀    ▀▀  ▀▀▀ ▀▀▀  ▀  ▀▀▀\n" + RESET;
        o += "\n   심연 탐험 — 지하 5층의 군주를 쓰러뜨려라. 죽어도 영혼은 남는다.\n\n";
        o += std::string("   ") + CYAN + "영혼 조각: " + std::to_string(meta_.shards) + RESET +
             "    최고 기록: 지하 " + std::to_string(meta_.bestFloor) + "층" +
             "    도전 " + std::to_string(meta_.runs) + "회 / 클리어 " + std::to_string(meta_.wins) + "회\n\n";
        o += std::string("   ") + BOLD + "[ 영구 강화 ]" + RESET + "\n";
        for (int i = 0; i < 4; ++i) {
            const auto& u = kUpgrades[i];
            int lv = meta_.*u.level;
            o += "   [" + std::to_string(i + 1) + "] " + u.name + "  Lv " + std::to_string(lv) + "/" +
                 std::to_string(u.maxLevel) + "  (" + u.desc + ")  ";
            o += lv >= u.maxLevel ? std::string(GRAY) + "최대" + RESET
                                  : "비용 " + std::to_string(u.baseCost * (lv + 1));
            o += "\n";
        }
        o += "\n   [Enter/Space] 탐험 시작    [q] 종료\n";
        if (!hubMessage_.empty()) o += "\n   " + hubMessage_ + "\n";
        term::draw(o);

        int k = term::getKey();
        if (k < 0 || k == 'q' || k == 'Q') return false;
        if (k == '\n' || k == '\r' || k == ' ') {
            hubMessage_.clear();
            return true;
        }
        if (k >= '1' && k <= '4') {
            const auto& u = kUpgrades[k - '1'];
            int& lv = meta_.*u.level;
            int cost = u.baseCost * (lv + 1);
            if (lv >= u.maxLevel) {
                hubMessage_ = std::string(u.name) + "은(는) 이미 최대 레벨이다.";
            } else if (meta_.shards < cost) {
                hubMessage_ = std::string(RED) + "영혼 조각이 부족하다. (필요: " + std::to_string(cost) + ")" + RESET;
            } else {
                meta_.shards -= cost;
                ++lv;
                meta_.save(kSavePath);
                hubMessage_ = std::string(GREEN) + u.name + " 강화 완료! (Lv " + std::to_string(lv) + ")" + RESET;
            }
        }
    }
}

// ───────────────────────────── 한 번의 탐험(런) ─────────────────────────────

RunResult Game::playRun() {
    player_ = Player{};
    player_.maxHp = 30 + 5 * meta_.hpLv;
    player_.hp = player_.maxHp;
    player_.atk = 5 + meta_.atkLv;
    player_.def = 1 + meta_.defLv;
    player_.potions = 1 + meta_.potionLv;

    floor_ = 1;
    turn_ = 0;
    bossDefeated_ = false;
    log_.clear();
    ++meta_.runs;
    meta_.save(kSavePath);

    newFloor();
    log("심연에 발을 들였다. 계단(>)을 찾아 아래로 내려가라.");

    while (true) {
        render();
        int k = term::getKey();
        if (k < 0) return RunResult::Exit;

        bool acted = false;
        switch (k) {
            case 'w': case 'W': case 'k': case term::KEY_UP:    acted = tryMove(0, -1); break;
            case 's': case 'S': case 'j': case term::KEY_DOWN:  acted = tryMove(0, 1); break;
            case 'a': case 'A': case 'h': case term::KEY_LEFT:  acted = tryMove(-1, 0); break;
            case 'd': case 'D': case 'l': case term::KEY_RIGHT: acted = tryMove(1, 0); break;
            case 'p': case 'P': acted = drinkPotion(); break;
            case '.': case ' ': acted = true; break;
            case '>':
                if (map_.at(player_.x, player_.y) == Tile::Stairs) {
                    if (!descend()) return RunResult::Exit;
                } else {
                    log("여기에는 계단이 없다.");
                }
                break;
            case 'q': case 'Q':
                log(std::string(YELLOW) + "정말 탐험을 포기할까? (y/n)" + RESET);
                render();
                k = term::getKey();
                if (k < 0) return RunResult::Exit;
                if (k == 'y' || k == 'Y') return RunResult::Abandoned;
                log("마음을 다잡았다.");
                break;
        }

        if (bossDefeated_) return RunResult::Victory;
        if (acted) {
            ++turn_;
            if (turn_ % player_.regenInterval == 0 && player_.hp < player_.maxHp) ++player_.hp;
            monstersTurn();
            if (player_.hp <= 0) return RunResult::Died;
        }
    }
}

void Game::finishRun(RunResult r) {
    // 골드는 영혼 조각으로 환산된다. 승리하면 전부, 실패하면 절반.
    int fromGold = r == RunResult::Victory ? player_.gold : player_.gold / 2;
    lastEarned_ = fromGold + floor_ * 3 + (r == RunResult::Victory ? 50 : 0);
    meta_.shards += lastEarned_;
    meta_.bestFloor = std::max(meta_.bestFloor, floor_);
    if (r == RunResult::Victory) ++meta_.wins;
    meta_.save(kSavePath);
}

bool Game::showRunSummary(RunResult r) {
    std::string o = CLEAR;
    o += "\n\n   ";
    switch (r) {
        case RunResult::Victory:
            o += std::string(BOLD) + YELLOW + "★ 심연의 군주를 쓰러뜨렸다! 탐험 성공! ★" + RESET; break;
        case RunResult::Died:
            o += std::string(BOLD) + RED + "당신은 지하 " + std::to_string(floor_) + "층에서 쓰러졌다..." + RESET; break;
        default:
            o += std::string(GRAY) + "탐험을 포기하고 지상으로 돌아왔다." + RESET; break;
    }
    o += "\n\n";
    o += "   도달한 층    : 지하 " + std::to_string(floor_) + "층\n";
    o += "   처치한 적    : " + std::to_string(player_.kills) + "\n";
    o += "   모은 골드    : " + std::to_string(player_.gold) + "\n";
    o += "   진행한 턴    : " + std::to_string(turn_) + "\n\n";
    o += std::string("   ") + CYAN + "획득한 영혼 조각: +" + std::to_string(lastEarned_) + RESET +
         "  (보유: " + std::to_string(meta_.shards) + ")\n\n";
    o += "   아무 키나 눌러 거점으로 돌아가기...\n";
    term::draw(o);
    return term::getKey() >= 0;
}

// ───────────────────────────── 층 생성과 이동 ─────────────────────────────

bool Game::itemAt(int x, int y) const {
    return std::any_of(items_.begin(), items_.end(), [&](const Item& i) { return i.x == x && i.y == y; });
}

bool Game::randomSpawnPoint(int& x, int& y) {
    const auto& rooms = map_.rooms();
    for (int tries = 0; tries < 200; ++tries) {
        const Rect& r = rooms[roll(1, static_cast<int>(rooms.size()) - 1)];  // 시작 방은 제외
        x = r.x + roll(0, r.w - 1);
        y = r.y + roll(0, r.h - 1);
        if (map_.at(x, y) == Tile::Floor && !occupied(x, y) && !itemAt(x, y)) return true;
    }
    return false;
}

void Game::newFloor() {
    map_.generate(rng_);
    monsters_.clear();
    items_.clear();

    const auto& rooms = map_.rooms();
    player_.x = rooms.front().cx();
    player_.y = rooms.front().cy();

    const Rect& last = rooms.back();
    if (floor_ < kMaxFloor) {
        map_.set(last.cx(), last.cy(), Tile::Stairs);
    } else {
        const auto& b = kBoss;
        monsters_.push_back({b.name, b.glyph, last.cx(), last.cy(), b.hp, b.hp, b.atk, b.def, b.gold, true, false});
        log(std::string(MAGENTA) + "공기가 무겁다... 이 층 어딘가에 군주가 있다." + RESET);
    }

    // 현재 층에 맞는 몬스터만 등장 (너무 약한 몬스터는 제외)
    std::vector<const MonsterTemplate*> pool;
    for (const auto& t : kMonsters)
        if (t.minFloor <= floor_ && t.minFloor >= floor_ - 2) pool.push_back(&t);

    int count = 3 + floor_ * 2;
    for (int i = 0; i < count; ++i) {
        int x, y;
        if (!randomSpawnPoint(x, y)) break;
        const auto& t = *pool[roll(0, static_cast<int>(pool.size()) - 1)];
        int extra = floor_ - t.minFloor;
        int hp = t.hp + t.hp * extra * 15 / 100;
        monsters_.push_back({t.name, t.glyph, x, y, hp, hp, t.atk + extra / 2, t.def, t.gold, false, false});
    }

    int potions = roll(1, 2);
    for (int i = 0; i < potions; ++i) {
        int x, y;
        if (randomSpawnPoint(x, y)) items_.push_back({Item::Kind::Potion, x, y, 1});
    }
    int piles = roll(3, 5);
    for (int i = 0; i < piles; ++i) {
        int x, y;
        if (randomSpawnPoint(x, y)) items_.push_back({Item::Kind::Gold, x, y, roll(2, 5) + floor_ * 2});
    }

    map_.computeFov(player_.x, player_.y, kSightRadius);
}

bool Game::descend() {
    // 축복 3개 중 하나를 고른다
    const auto& pool = blessingPool();
    std::vector<int> idx(pool.size());
    std::iota(idx.begin(), idx.end(), 0);
    std::shuffle(idx.begin(), idx.end(), rng_);

    while (true) {
        std::string o = CLEAR;
        o += "\n\n   " + std::string(BOLD) + CYAN + "지하 " + std::to_string(floor_) +
             "층 돌파! 심연이 당신에게 축복을 내린다." + RESET + "\n\n";
        o += "   하나를 선택하라:\n\n";
        for (int i = 0; i < 3; ++i) {
            const auto& b = pool[idx[i]];
            o += "   [" + std::to_string(i + 1) + "] " + BOLD + b.name + RESET + " — " + b.desc + "\n\n";
        }
        o += "   현재: HP " + std::to_string(player_.hp) + "/" + std::to_string(player_.maxHp) +
             "  공격 " + std::to_string(player_.atk) + "  방어 " + std::to_string(player_.def) +
             "  치명 " + std::to_string(player_.critChance) + "%  물약 " + std::to_string(player_.potions) + "\n";
        term::draw(o);

        int k = term::getKey();
        if (k < 0) return false;
        if (k >= '1' && k <= '3') {
            const auto& b = pool[idx[k - '1']];
            b.apply(player_);
            ++floor_;
            player_.hp = std::min(player_.maxHp, player_.hp + player_.maxHp / 5);
            newFloor();
            log("'" + b.name + "'의 축복을 받았다. 지하 " + std::to_string(floor_) + "층에 도착했다.");
            return true;
        }
    }
}

// ───────────────────────────── 행동과 전투 ─────────────────────────────

Monster* Game::monsterAt(int x, int y) {
    for (auto& m : monsters_)
        if (m.x == x && m.y == y) return &m;
    return nullptr;
}

bool Game::occupied(int x, int y) const {
    if (player_.x == x && player_.y == y) return true;
    return std::any_of(monsters_.begin(), monsters_.end(), [&](const Monster& m) { return m.x == x && m.y == y; });
}

bool Game::tryMove(int dx, int dy) {
    int nx = player_.x + dx, ny = player_.y + dy;
    if (Monster* m = monsterAt(nx, ny)) {
        attackMonster(*m);
        monsters_.erase(std::remove_if(monsters_.begin(), monsters_.end(), [](const Monster& mm) { return mm.hp <= 0; }),
                        monsters_.end());
        return true;
    }
    if (!map_.walkable(nx, ny)) return false;  // 벽에 부딪히면 턴 소모 없음

    player_.x = nx;
    player_.y = ny;
    map_.computeFov(player_.x, player_.y, kSightRadius);
    pickupItems();
    if (map_.at(nx, ny) == Tile::Stairs) log(std::string(CYAN) + "내려가는 계단이다. '>' 키로 내려간다." + RESET);
    return true;
}

void Game::attackMonster(Monster& m) {
    int dmg = std::max(1, player_.atk - m.def + roll(-1, 1));
    bool crit = roll(1, 100) <= player_.critChance;
    if (crit) dmg *= 2;
    m.hp -= dmg;
    m.awake = true;
    log((crit ? std::string(YELLOW) + "치명타! " + RESET : std::string()) + withJosa(m.name, "을", "를") +
        " 공격해 " + std::to_string(dmg) + " 피해를 입혔다.");

    if (m.hp <= 0) {
        int gain = m.gold * (100 + player_.goldBonus) / 100;
        player_.gold += gain;
        ++player_.kills;
        std::string msg = withJosa(m.name, "을", "를") + " 쓰러뜨렸다! (+" + std::to_string(gain) + "G)";
        if (player_.lifesteal > 0) {
            player_.hp = std::min(player_.maxHp, player_.hp + player_.lifesteal);
            msg += " 흡혈 +" + std::to_string(player_.lifesteal);
        }
        log(std::string(GREEN) + msg + RESET);
        if (m.boss) bossDefeated_ = true;
    }
}

void Game::monstersTurn() {
    for (auto& m : monsters_) {
        int dist = std::abs(m.x - player_.x) + std::abs(m.y - player_.y);
        if (dist == 1) {
            int dmg = std::max(1, m.atk - player_.def + roll(-1, 1));
            std::string prefix;
            if (m.boss && roll(1, 4) == 1) {
                dmg = dmg * 3 / 2;
                prefix = std::string(MAGENTA) + "[심연의 일격] " + RESET;
            }
            player_.hp -= dmg;
            log(prefix + std::string(RED) + withJosa(m.name, "이", "가") + " 공격했다! " + std::to_string(dmg) +
                " 피해." + RESET);
            if (player_.hp <= 0) {
                log(std::string(RED) + BOLD + "당신은 쓰러졌다..." + RESET);
                return;
            }
            continue;
        }

        if (map_.isVisible(m.x, m.y)) m.awake = true;
        else if (dist > 15) m.awake = false;  // 너무 멀어지면 추적을 포기

        if (m.awake) {
            stepToward(m);
        } else if (roll(1, 4) == 1) {
            static const int dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            const auto& d = dirs[roll(0, 3)];
            int nx = m.x + d[0], ny = m.y + d[1];
            if (map_.walkable(nx, ny) && !occupied(nx, ny)) { m.x = nx; m.y = ny; }
        }
    }
}

void Game::stepToward(Monster& m) {
    int ddx = player_.x - m.x, ddy = player_.y - m.y;
    int sx = sign(ddx), sy = sign(ddy);
    // 더 멀리 떨어진 축을 먼저 좁힌다
    int tries[2][2] = {{sx, 0}, {0, sy}};
    if (std::abs(ddy) > std::abs(ddx)) std::swap(tries[0], tries[1]);
    for (const auto& t : tries) {
        if (t[0] == 0 && t[1] == 0) continue;
        int nx = m.x + t[0], ny = m.y + t[1];
        if (map_.walkable(nx, ny) && !occupied(nx, ny)) {
            m.x = nx;
            m.y = ny;
            return;
        }
    }
}

void Game::pickupItems() {
    for (auto it = items_.begin(); it != items_.end();) {
        if (it->x != player_.x || it->y != player_.y) { ++it; continue; }
        if (it->kind == Item::Kind::Potion) {
            ++player_.potions;
            log(std::string(GREEN) + "회복 물약을 주웠다." + RESET);
        } else {
            int gain = it->amount * (100 + player_.goldBonus) / 100;
            player_.gold += gain;
            log(std::string(YELLOW) + std::to_string(gain) + " 골드를 주웠다." + RESET);
        }
        it = items_.erase(it);
    }
}

bool Game::drinkPotion() {
    if (player_.potions <= 0) {
        log("물약이 없다!");
        return false;
    }
    if (player_.hp >= player_.maxHp) {
        log("이미 체력이 가득 차 있다.");
        return false;
    }
    int heal = std::max(10, player_.maxHp * 40 / 100);
    player_.hp = std::min(player_.maxHp, player_.hp + heal);
    --player_.potions;
    log(std::string(GREEN) + "물약을 마셨다. HP +" + std::to_string(heal) + RESET);
    return true;
}

// ───────────────────────────── 화면 출력 ─────────────────────────────

void Game::render() {
    std::string o;
    o.reserve(16384);
    o += CLEAR;
    o += std::string(" ") + BOLD + "심연 탐험" + RESET + "  |  지하 " + std::to_string(floor_) + "층 / " +
         std::to_string(kMaxFloor);
    if (floor_ == kMaxFloor) o += std::string("  ") + MAGENTA + "— 군주의 영역" + RESET;
    o += "\n";

    const char* current = nullptr;
    auto put = [&](const char* color, char ch) {
        if (color != current) { o += RESET; o += color; current = color; }
        o += ch;
    };

    for (int y = 0; y < Map::kHeight; ++y) {
        o += ' ';
        for (int x = 0; x < Map::kWidth; ++x) {
            Tile t = map_.at(x, y);
            char tileCh = t == Tile::Wall ? '#' : t == Tile::Stairs ? '>' : '.';

            if (x == player_.x && y == player_.y) {
                put("\033[1;33m", '@');
            } else if (map_.isVisible(x, y)) {
                const Monster* m = nullptr;
                for (const auto& mm : monsters_) if (mm.x == x && mm.y == y) { m = &mm; break; }
                const Item* item = nullptr;
                for (const auto& ii : items_) if (ii.x == x && ii.y == y) { item = &ii; break; }

                if (m) put(m->boss ? "\033[1;35m" : RED, m->glyph);
                else if (item) put(item->kind == Item::Kind::Potion ? GREEN : YELLOW,
                                   item->kind == Item::Kind::Potion ? '!' : '$');
                else put(t == Tile::Stairs ? "\033[1;36m" : WHITE, tileCh);
            } else if (map_.isExplored(x, y)) {
                put(GRAY, tileCh);
            } else {
                put(RESET, ' ');
            }
        }
        o += RESET;
        current = nullptr;
        o += '\n';
    }

    const char* hpColor = player_.hp * 2 > player_.maxHp ? GREEN : player_.hp * 4 > player_.maxHp ? YELLOW : RED;
    o += std::string(" HP ") + hpColor + "[" + bar(player_.hp, player_.maxHp, 15) + "] " +
         std::to_string(std::max(0, player_.hp)) + "/" + std::to_string(player_.maxHp) + RESET;
    o += "  공격 " + std::to_string(player_.atk) + "  방어 " + std::to_string(player_.def) + "  치명 " +
         std::to_string(player_.critChance) + "%  물약 " + std::to_string(player_.potions) + "  골드 " +
         std::to_string(player_.gold) + "  턴 " + std::to_string(turn_) + "\n";

    std::string nearby;
    for (const auto& m : monsters_) {
        if (!map_.isVisible(m.x, m.y)) continue;
        nearby += std::string(" ") + (m.boss ? MAGENTA : RED) + m.glyph + RESET + " " + m.name + "(" +
                  std::to_string(m.hp) + "/" + std::to_string(m.maxHp) + ")";
    }
    o += " 시야:" + (nearby.empty() ? std::string(" 없음") : nearby) + "\n";
    o += std::string(" ") + GRAY + std::string(60, '-') + RESET + "\n";

    for (size_t i = 0; i < 5; ++i) {
        o += " ";
        if (i < log_.size()) o += log_[i];
        o += "\n";
    }
    o += std::string(" ") + GRAY + "이동 WASD/HJKL/방향키 · 공격은 적에게 이동 · p 물약 · . 대기 · > 내려가기 · q 포기" +
         RESET + "\n";
    term::draw(o);
}
