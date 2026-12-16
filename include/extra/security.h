#ifndef EXTRA_SECURITY_H
#define EXTRA_SECURITY_H
// ============================================================
//  security.h —— 密码强度策略（C · 扩展层）
//
//  自定义需求 2「登录安全增强」中 C 能落地的部分：
//    - 管理员新建 / 重置密码、批量初始化密码时统一做强度校验；
//    - 控制台给出"强 / 中 / 弱"的提示。
//
//  待 A 在 core 的 modify_password / reset_password / login 中接入同一套策略。
//  策略与 core 无关，纯函数、无状态，A 也可以直接复用。
// ============================================================

#include <string>

namespace extra {

class PasswordPolicy {
public:
    // 合格返回空串；否则返回一句中文原因。
    static std::string validate(const std::string& password);

    // "强" / "中" / "弱"，用于控制台提示（不参与合格判定）。
    static std::string strength_label(const std::string& password);

    // 策略的一句话说明（打印在输入提示里）。
    static const char* description();
};

} // namespace extra

#endif // EXTRA_SECURITY_H
