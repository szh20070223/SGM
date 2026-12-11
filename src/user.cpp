#include "model.h"

#include <chrono>
#include <cstdint>
#include <random>
#include <string>

// ============================================================
//  密码存储（课程项目级，不引入第三方 crypto 依赖）
//
//  格式：fnv1a$<迭代次数>$<salt:16 位十六进制>$<digest:16 位十六进制>
//  做法：salt 随机，digest = 迭代 N 次 FNV-1a(salt + 明文) 的结果，
//        比对用常量时间，避免时序侧信道。
//
//  说明：FNV-1a 不是密码学安全的 KDF，这里只是"不存明文、有盐、有迭代"的
//        课程实现；真实生产应换 bcrypt / scrypt / argon2 / PBKDF2。
//        迭代次数随密文一起存，方便以后调高而不破坏旧数据。
// ============================================================
namespace {

constexpr std::uint64_t kFnvOffset = 1469598103934665603ULL;  // FNV-1a 64 位偏移基
constexpr std::uint64_t kFnvPrime  = 1099511628211ULL;        // FNV-1a 64 位质数
constexpr int kHashRounds = 10000;                            // 迭代次数
constexpr const char* kPrefix = "fnv1a";

std::uint64_t fnv1a_over(std::uint64_t seed, const std::string& text) {
    std::uint64_t h = seed;
    for (unsigned char c : text) {
        h ^= static_cast<std::uint64_t>(c);
        h *= kFnvPrime;
    }
    return h;
}

std::string to_hex(std::uint64_t value) {
    static const char* digits = "0123456789abcdef";
    std::string out(16, '0');
    for (int i = 15; i >= 0; --i) {
        out[static_cast<std::size_t>(i)] = digits[value & 0xF];
        value >>= 4;
    }
    return out;
}

std::uint64_t random_u64() {
    std::random_device rd;
    std::uint64_t seed = (static_cast<std::uint64_t>(rd()) << 32)
                       ^ static_cast<std::uint64_t>(rd());
    seed ^= static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    std::mt19937_64 gen(seed);
    return gen();
}

std::string make_digest(const std::string& pwd, const std::string& salt, int rounds) {
    std::uint64_t h = kFnvOffset;
    for (int i = 0; i < rounds; ++i) {
        h = fnv1a_over(h, salt);
        h = fnv1a_over(h, pwd);
    }
    return to_hex(h);
}

bool constant_time_equal(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    unsigned char diff = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
        diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}

} // namespace

bool User::is_hashed(const std::string& stored) {
    const std::string prefix = std::string(kPrefix) + "$";
    return stored.size() > prefix.size() &&
           stored.compare(0, prefix.size(), prefix) == 0;
}

std::string User::hash_password(const std::string& pwd) {
    const std::string salt = to_hex(random_u64());
    return std::string(kPrefix) + "$" + std::to_string(kHashRounds) + "$" +
           salt + "$" + make_digest(pwd, salt, kHashRounds);
}

void User::set_password(const std::string& pwd) {
    acc.pwd = hash_password(pwd);
}

bool User::check_password(const std::string& pwd) const {
    if (acc.pwd.empty()) return false;              // 没设密码的账号不能登录

    // 旧数据是明文：直接比对（登录成功后由 GradeSystem::login 负责升级）
    if (!is_hashed(acc.pwd)) return acc.pwd == pwd;

    // 解析 fnv1a$<rounds>$<salt>$<digest>
    const std::string prefix = std::string(kPrefix) + "$";
    const std::string body = acc.pwd.substr(prefix.size());

    const std::size_t p1 = body.find('$');
    if (p1 == std::string::npos) return false;
    const std::size_t p2 = body.find('$', p1 + 1);
    if (p2 == std::string::npos) return false;

    const std::string rounds_text = body.substr(0, p1);
    const std::string salt   = body.substr(p1 + 1, p2 - p1 - 1);
    const std::string digest = body.substr(p2 + 1);
    if (salt.empty() || digest.empty()) return false;

    int rounds = 0;
    try {
        rounds = std::stoi(rounds_text);
    } catch (const std::exception&) {
        return false;                               // 数字不合法，当作坏数据
    }
    if (rounds <= 0 || rounds > 1000000) return false;   // 防止坏数据把登录拖死

    return constant_time_equal(make_digest(pwd, salt, rounds), digest);
}

void User::add_login_record(const std::string& time) {
    acc.login_history.push_back(time);
    if (acc.login_history.size() > 50)
        acc.login_history.erase(acc.login_history.begin());
}
