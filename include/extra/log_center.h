#ifndef EXTRA_LOG_CENTER_H
#define EXTRA_LOG_CENTER_H
// ============================================================
//  log_center.h —— 操作日志检索（C · 扩展层）
//
//  日志本体由 A 的 GradeSystem 维护（data/logs.json、append_log、logs、
//  recent_logs）；本模块只做“内存过滤 + 展示所需的条件描述”，
//  不另建日志文件、不读写 logs.json。
// ============================================================

#include <string>
#include <vector>

#include "model.h"

namespace extra {

struct LogFilter {
    std::string keyword;   // 时间/账号/角色/动作/详情里的关键字（不区分英文大小写）
    std::string account;   // 账号（不区分英文大小写的子串）
    std::string from;      // YYYY-MM-DD 或 YYYY-MM-DD HH:MM:SS，可空
    std::string to;        // 同上，可空

    bool empty() const;
};

class LogCenter {
public:
    // 检查时间边界格式（空串视为合法，表示不限制）。
    static bool valid_time_bound(const std::string& text);
    // 开始/结束边界都合法，且 start <= end。
    static bool valid_range(const std::string& from, const std::string& to);

    // logs 的顺序会被保留；调用方应传入 recent_logs(0)（最新在前）。
    static std::vector<log_entry> filter(const std::vector<log_entry>& logs,
                                         const LogFilter& filter);
    static bool matches(const log_entry& entry, const LogFilter& filter);

    // 打印在标题/导出文件头里的条件说明。
    static std::string description(const LogFilter& filter);
};

} // namespace extra

#endif // EXTRA_LOG_CENTER_H
