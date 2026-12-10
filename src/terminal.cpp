#include "terminal.h"

#include <cstdio>
#include <cstdlib>

#ifdef _WIN32
#include <conio.h>
#include <windows.h>
#else
#include <csignal>
#include <poll.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace term {

#ifdef _WIN32

void init() {
    SetConsoleOutputCP(CP_UTF8);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(out, &mode)) {
        SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
    std::fputs("\033[?25l", stdout);
}

void shutdown() { std::fputs("\033[0m\033[?25h\n", stdout); }

int getKey() {
    int c = _getch();
    if (c == 0 || c == 224) {
        switch (_getch()) {
            case 72: return KEY_UP;
            case 80: return KEY_DOWN;
            case 75: return KEY_LEFT;
            case 77: return KEY_RIGHT;
            default: return 0;
        }
    }
    return c;
}

#else

namespace {
termios g_original;
bool g_rawMode = false;

void restore() {
    if (g_rawMode) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_original);
        g_rawMode = false;
    }
    const char reset[] = "\033[0m\033[?25h\n";
    (void)!write(STDOUT_FILENO, reset, sizeof(reset) - 1);
}

void onSignal(int) {
    restore();
    _exit(1);
}
}  // namespace

void init() {
    // 표준 입력이 터미널일 때만 raw 모드로 전환 (파이프 입력으로도 테스트 가능)
    if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &g_original) == 0) {
        termios raw = g_original;
        raw.c_lflag &= ~(ICANON | ECHO);
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
        g_rawMode = true;
    }
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
    std::fputs("\033[?25l", stdout);
}

void shutdown() {
    std::fflush(stdout);
    restore();
}

int getKey() {
    unsigned char c;
    if (read(STDIN_FILENO, &c, 1) != 1) return -1;
    if (c == 27) {
        // 방향키는 ESC [ A 같은 시퀀스로 들어온다
        pollfd p{STDIN_FILENO, POLLIN, 0};
        if (poll(&p, 1, 30) > 0) {
            unsigned char s[2];
            if (read(STDIN_FILENO, &s[0], 1) == 1 && (s[0] == '[' || s[0] == 'O') &&
                read(STDIN_FILENO, &s[1], 1) == 1) {
                switch (s[1]) {
                    case 'A': return KEY_UP;
                    case 'B': return KEY_DOWN;
                    case 'C': return KEY_RIGHT;
                    case 'D': return KEY_LEFT;
                }
            }
            return 0;
        }
    }
    return c;
}

#endif

void draw(const std::string& frame) {
    std::fwrite(frame.data(), 1, frame.size(), stdout);
    std::fflush(stdout);
}

}  // namespace term
