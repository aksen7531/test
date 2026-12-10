#pragma once
#include <string>

// 최소한의 터미널 제어: 한 글자씩 입력받기, ANSI 색상 출력
namespace term {

enum Key { KEY_UP = 1000, KEY_DOWN, KEY_LEFT, KEY_RIGHT };

void init();
void shutdown();
int getKey();  // 입력이 끝나면(EOF) -1
void draw(const std::string& frame);

}  // namespace term
