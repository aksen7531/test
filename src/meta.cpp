#include "meta.h"

#include <fstream>
#include <utility>

namespace {
const std::pair<const char*, int MetaProgress::*> kFields[] = {
    {"shards", &MetaProgress::shards},     {"hpLv", &MetaProgress::hpLv},
    {"atkLv", &MetaProgress::atkLv},       {"defLv", &MetaProgress::defLv},
    {"potionLv", &MetaProgress::potionLv}, {"bestFloor", &MetaProgress::bestFloor},
    {"runs", &MetaProgress::runs},         {"wins", &MetaProgress::wins},
};
}

bool MetaProgress::load(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::string key;
    int value;
    while (in >> key >> value) {
        for (const auto& f : kFields)
            if (key == f.first) this->*f.second = value;
    }
    return true;
}

bool MetaProgress::save(const std::string& path) const {
    std::ofstream out(path);
    if (!out) return false;
    for (const auto& f : kFields) out << f.first << ' ' << this->*f.second << '\n';
    return true;
}
