// ============================================================
//  log_center.cpp —— 操作日志检索（C 负责 · extra 层）
// ============================================================
#include "extra/log_center.h"

#include <cctype>
#include <string>
#include <vector>

namespace extra {
namespace {

std::string lower_ascii(const std::string& text) {
    std::string out = text;
    for (char& ch : out)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return out;
}

bool contains_ci(const std::string& text, const std::string& key) {
    if (key.empty()) return true;
    return lower_ascii(text).find(lower_ascii(key)) != std::string::npos;
}

std::string normalize_from(const std::string& text) {
    if (text.size() == 10) return text + " 00:00:00";
    return text;
}

std::string normalize_to(const std::string& text) {
    if (text.size() == 10) return text + " 23:59:59";
    return text;
}

} // namespace

bool LogFilter::empty() const {
    return keyword.empty() && account.empty() && from.empty() && to.empty();
}

bool LogCenter::valid_time_bound(const std::string& text) {
    if (text.empty()) return true;
    if (text.size() != 10 && text.size() != 19) return false;
    if (text[4] != '-' || text[7] != '-') return false;
    if (text.size() == 19) {
        if (text[10] != ' ' || text[13] != ':' || text[16] != ':') return false;
    }
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (i == 4 || i == 7) continue;
        if (text.size() == 19 && (i == 10 || i == 13 || i == 16)) continue;
        if (std::isdigit(static_cast<unsigned char>(text[i])) == 0) return false;
    }
    return true;
}

bool LogCenter::valid_range(const std::string& from, const std::string& to) {
    if (!valid_time_bound(from) || !valid_time_bound(to)) return false;
    if (from.empty() || to.empty()) return true;
    return normalize_from(from) <= normalize_to(to);
}

bool LogCenter::matches(const log_entry& entry, const LogFilter& filter) {
    if (!filter.keyword.empty()) {
        const bool hit = contains_ci(entry.time, filter.keyword) ||
                         contains_ci(entry.user_id, filter.keyword) ||
                         contains_ci(entry.role, filter.keyword) ||
                         contains_ci(entry.action, filter.keyword) ||
                         contains_ci(entry.detail, filter.keyword);
        if (!hit) return false;
    }
    if (!filter.account.empty() &&
        !contains_ci(entry.user_id, filter.account))
        return false;

    const std::string time = entry.time;   // YYYY-MM-DD HH:MM:SS
    if (!filter.from.empty() && valid_time_bound(filter.from) &&
        time < normalize_from(filter.from))
        return false;
    if (!filter.to.empty() && valid_time_bound(filter.to) &&
        time > normalize_to(filter.to))
        return false;
    return true;
}

std::vector<log_entry> LogCenter::filter(const std::vector<log_entry>& logs,
                                         const LogFilter& filter) {
    std::vector<log_entry> out;
    out.reserve(logs.size());
    for (const log_entry& entry : logs) {
        if (matches(entry, filter)) out.push_back(entry);
    }
    return out;
}

std::string LogCenter::description(const LogFilter& filter) {
    if (filter.empty()) return "全部日志";
    std::string out;
    auto append = [&out](const std::string& piece) {
        if (!out.empty()) out += "，";
        out += piece;
    };
    if (!filter.keyword.empty()) append("关键字=" + filter.keyword);
    if (!filter.account.empty()) append("账号=" + filter.account);
    if (!filter.from.empty()) append("起始=" + filter.from);
    if (!filter.to.empty()) append("截止=" + filter.to);
    return out;
}

} // namespace extra
