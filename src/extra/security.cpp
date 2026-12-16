// ============================================================
//  security.cpp —— 密码强度策略（C 负责 · extra 层）
// ============================================================
#include "extra/security.h"

#include <cctype>

namespace extra {

std::string PasswordPolicy::validate(const std::string& password) {
    if (password.size() < 8) return "密码至少 8 位";
    if (password.size() > 64) return "密码不能超过 64 位";

    bool has_letter = false;
    bool has_digit = false;
    for (unsigned char ch : password) {
        if (std::isspace(ch) != 0) return "密码不能包含空格、制表符等空白字符";
        if (std::isalpha(ch) != 0) has_letter = true;
        if (std::isdigit(ch) != 0) has_digit = true;
    }
    if (!has_letter) return "密码至少包含一个字母";
    if (!has_digit) return "密码至少包含一个数字";
    return "";
}

std::string PasswordPolicy::strength_label(const std::string& password) {
    if (!validate(password).empty()) return "弱";

    int classes = 0;
    bool lower = false;
    bool upper = false;
    bool digit = false;
    bool symbol = false;
    for (unsigned char ch : password) {
        if (std::islower(ch) != 0) lower = true;
        else if (std::isupper(ch) != 0) upper = true;
        else if (std::isdigit(ch) != 0) digit = true;
        else if (std::isspace(ch) == 0) symbol = true;
    }
    classes = static_cast<int>(lower) + static_cast<int>(upper) +
              static_cast<int>(digit) + static_cast<int>(symbol);

    if (password.size() >= 12 && classes >= 3) return "强";
    if (password.size() >= 8 && classes >= 2) return "中";
    return "弱";
}

const char* PasswordPolicy::description() {
    return "至少 8 位，同时包含字母和数字，不能有空白字符";
}

} // namespace extra
