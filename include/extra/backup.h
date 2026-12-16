#ifndef EXTRA_BACKUP_H
#define EXTRA_BACKUP_H
// ============================================================
//  backup.h —— 数据备份与恢复（C · 扩展层，自定义需求 1）
//
//  备份：
//    - 复制当前 GradeSystem::data_dir() 下全部 *.json（学生 / 教师 /
//      管理员 / 班级 / 科目 / 日志，以及任何额外 JSON）；
//    - 自动创建 backups/<YYYYMMDD_HHMMSS>/，并在目录内写 backup_info.txt；
//    - 不修改 data/，不依赖数据库或第三方库。
//  恢复：
//    - 只允许恢复 backups 目录内的备份；
//    - 先校验备份中的六个核心 JSON 能被 GradeSystem 加载；
//    - 覆盖 data/ 下所有 JSON 后调用 sys.load(SYS.data_dir())；
//    - 调用方负责危险操作确认和恢复后的审计日志。
// ============================================================

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "GradeSystem.h"

namespace extra {

struct BackupInfo {
    std::string name;
    std::string path;
    std::size_t json_files = 0;
    std::uintmax_t bytes = 0;
};

class BackupManager {
public:
    explicit BackupManager(std::string backup_root = "backups");

    const std::string& backup_root() const { return backup_root_; }
    void set_backup_root(const std::string& dir) { backup_root_ = dir; }

    // 创建备份。label 非空时目录名为 "<label>_<时间戳>"
    // （菜单恢复前自动做安全备份时用 "pre_restore"）。
    // 成功返回备份目录路径，失败返回空串并填 error。
    std::string create_backup(const GradeSystem& sys, std::string& error,
                              const std::string& label = "") const;

    // 按最后修改时间倒序列出备份目录。
    std::vector<BackupInfo> list_backups() const;

    // 恢复备份并调用 sys.load(sys.data_dir())。
    // 成功后 sys 内所有对象都会被重建，调用方不得再使用恢复前的
    // Admin* / Student* / Teacher* 裸指针或引用（run_admin_menu 的
    // Admin& 引用在恢复后要重新用 find_admin 查找）。
    bool restore_backup(GradeSystem& sys, const std::string& backup_dir,
                        std::string& error) const;

private:
    bool validate_backup(const std::string& backup_dir, std::string& error) const;
    bool is_inside_backup_root(const std::string& backup_dir) const;

    std::string backup_root_;
};

} // namespace extra

#endif // EXTRA_BACKUP_H
