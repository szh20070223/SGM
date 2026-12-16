#ifndef EXTRA_CORE_COMPAT_H
#define EXTRA_CORE_COMPAT_H
// ============================================================
//  core_compat.h —— 对 A 尚未提供 / 后续会补的 core 接口做编译期探测
//
//  为什么这么写：
//    当前 209f1bf 的 GradeSystem 还没有 all_admins()、unlock_account()、
//    clear_logs() 等方法。C 不能修改 A 的头文件，又要先把菜单写出来。
//    这里用 C++17 if constexpr + void_t 做"有就调用、没有就提示"：
//      - A 按接口清单把方法加进来后，C 的菜单自动生效，无需改 C 的业务代码；
//      - A 没加时，代码仍能编译，菜单会明确提示缺哪个接口。
//
//  对应 A 需要补的签名见 docs/C-对A的接口清单.md。
// ============================================================

#include <cstddef>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "model.h"

namespace extra {
namespace core_compat {

// ---- 探测辅助 ----
template <typename T, typename = void>
struct has_all_admins : std::false_type {};
template <typename T>
struct has_all_admins<T, std::void_t<decltype(std::declval<T&>().all_admins())>>
    : std::true_type {};

template <typename T, typename = void>
struct has_unlock_account : std::false_type {};
template <typename T>
struct has_unlock_account<
    T, std::void_t<decltype(std::declval<T&>().unlock_account(
           std::declval<Role>(), std::declval<const std::string&>()))>>
    : std::true_type {};

template <typename T, typename = void>
struct has_is_locked : std::false_type {};
template <typename T>
struct has_is_locked<
    T, std::void_t<decltype(std::declval<T&>().is_locked(
           std::declval<Role>(), std::declval<const std::string&>()))>>
    : std::true_type {};

template <typename T, typename = void>
struct has_failed_login_attempts : std::false_type {};
template <typename T>
struct has_failed_login_attempts<
    T, std::void_t<decltype(std::declval<T&>().failed_login_attempts(
           std::declval<Role>(), std::declval<const std::string&>()))>>
    : std::true_type {};

template <typename T, typename = void>
struct has_clear_logs : std::false_type {};
template <typename T>
struct has_clear_logs<T, std::void_t<decltype(std::declval<T&>().clear_logs())>>
    : std::true_type {};

// ---- 统一包装：supported 告诉调用方 core 到底有没有这个能力 ----

// A 应补：const std::vector<std::unique_ptr<Admin>>& all_admins() const;
template <typename T>
bool collect_admins(T& sys, std::vector<Admin*>& out) {
    out.clear();
    if constexpr (has_all_admins<T>::value) {
        const auto& list = sys.all_admins();
        for (const auto& p : list) {
            if (p) out.push_back(p.get());
        }
        return true;
    } else {
        (void)sys;
        return false;
    }
}

// A 应补：bool unlock_account(Role r, const std::string& id);
template <typename T>
bool call_unlock_account(T& sys, Role role, const std::string& id, bool& supported) {
    if constexpr (has_unlock_account<T>::value) {
        supported = true;
        return sys.unlock_account(role, id);
    } else {
        supported = false;
        (void)sys;
        (void)role;
        (void)id;
        return false;
    }
}

// A 应补：bool is_locked(Role r, const std::string& id) const;
template <typename T>
bool query_is_locked(T& sys, Role role, const std::string& id, bool& supported) {
    if constexpr (has_is_locked<T>::value) {
        supported = true;
        return sys.is_locked(role, id);
    } else {
        supported = false;
        (void)sys;
        (void)role;
        (void)id;
        return false;
    }
}

// A 应补：int failed_login_attempts(Role r, const std::string& id) const;
template <typename T>
long long query_failed_login_attempts(T& sys, Role role, const std::string& id,
                                       bool& supported) {
    if constexpr (has_failed_login_attempts<T>::value) {
        supported = true;
        return static_cast<long long>(sys.failed_login_attempts(role, id));
    } else {
        supported = false;
        (void)sys;
        (void)role;
        (void)id;
        return 0;
    }
}

// A 应补：bool clear_logs();
template <typename T>
bool call_clear_logs(T& sys, bool& supported) {
    if constexpr (has_clear_logs<T>::value) {
        supported = true;
        return sys.clear_logs();
    } else {
        supported = false;
        (void)sys;
        return false;
    }
}

} // namespace core_compat
} // namespace extra

#endif // EXTRA_CORE_COMPAT_H
