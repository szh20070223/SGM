#include "ui.h"

#include <cctype>
#include <cstdio>
#include <iostream>
#include <sstream>

bool read_line(std::string& out) {
    if (!std::getline(std::cin, out)) return false;
    while (!out.empty() && (out.back() == '\r' || out.back() == '\n'))
        out.pop_back();
    return true;
}

bool ask_line(const std::string& prompt, std::string& out) {
    std::cout << prompt;
    if (!read_line(out)) return false;
    return !out.empty();
}

bool ask_line_default(const std::string& prompt, const std::string& def,
                      std::string& out) {
    std::cout << prompt << " [" << def << "]: ";
    std::string line;
    if (!read_line(line)) return false;
    out = line.empty() ? def : line;
    return true;
}

bool ask_int(const std::string& prompt, int& out) {
    while (true) {
        std::cout << prompt;
        std::string line;
        if (!read_line(line)) return false;
        if (line.empty()) continue;
        std::istringstream iss(line);
        int v = 0;
        char rest = 0;
        if (iss >> v && !(iss >> rest)) { out = v; return true; }
        std::cout << "  ! 请输入整数。\n";
    }
}

bool ask_double(const std::string& prompt, double& out) {
    while (true) {
        std::cout << prompt;
        std::string line;
        if (!read_line(line)) return false;
        if (line.empty()) continue;
        std::istringstream iss(line);
        double v = 0.0;
        char rest = 0;
        if (iss >> v && !(iss >> rest)) { out = v; return true; }
        std::cout << "  ! 请输入数字。\n";
    }
}

int choose_from(const std::string& title, const std::vector<std::string>& options) {
    if (options.empty()) {
        std::cout << "（没有可选项）\n";
        return 0;
    }
    std::cout << '\n' << title << '\n';
    for (std::size_t i = 0; i < options.size(); ++i)
        std::cout << "  " << (i + 1) << ". " << options[i] << '\n';
    std::cout << "  0. 返回\n";

    while (true) {
        int n = 0;
        if (!ask_int("请选择: ", n)) return 0;
        if (n == 0) return 0;
        if (n >= 1 && n <= static_cast<int>(options.size())) return n;
        std::cout << "  ! 超出范围，请重新选择。\n";
    }
}

void pause() {
    std::cout << "\n按回车继续...";
    std::string dummy;
    if (!read_line(dummy)) return;
    std::cout << '\n';
}

bool ask_yes_no(const std::string& prompt, bool default_yes) {
    std::cout << prompt << (default_yes ? " (Y/n): " : " (y/N): ");
    while (true) {
        std::string line;
        if (!read_line(line)) return false;
        if (line.empty()) return default_yes;
        const char c = static_cast<char>(std::tolower(static_cast<unsigned char>(line[0])));
        if (c == 'y') return true;
        if (c == 'n') return false;
        std::cout << "  ! 请输入 y 或 n。\n";
    }
}

std::size_t disp_width(const std::string& s) {
    std::size_t w = 0;
    std::size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) { ++w; i += 1; }
        else if ((c >> 5) == 0x06) { ++w; i += 2; }        // 2 字节（拉丁字母扩展）
        else if ((c >> 4) == 0x0E) { w += 2; i += 3; }     // 3 字节（中文常用）
        else if ((c >> 3) == 0x1E) { w += 2; i += 4; }     // 4 字节（emoji 等）
        else { ++w; i += 1; }
    }
    return w;
}

std::string pad_right(const std::string& s, std::size_t width) {
    const std::size_t w = disp_width(s);
    if (w >= width) return s;
    return s + std::string(width - w, ' ');
}

std::string pad_left(const std::string& s, std::size_t width) {
    const std::size_t w = disp_width(s);
    if (w >= width) return s;
    return std::string(width - w, ' ') + s;
}

std::string fmt1(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.1f", v);
    return buf;
}
