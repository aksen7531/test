#pragma once
#include <string>

// 런이 끝나도 유지되는 영구 성장 데이터 (로그라이트의 핵심)
struct MetaProgress {
    int shards = 0;     // 영혼 조각: 영구 강화에 쓰는 화폐
    int hpLv = 0;
    int atkLv = 0;
    int defLv = 0;
    int potionLv = 0;
    int bestFloor = 0;
    int runs = 0;
    int wins = 0;

    bool load(const std::string& path);
    bool save(const std::string& path) const;
};
