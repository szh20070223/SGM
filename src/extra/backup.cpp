// ============================================================
//  backup.cpp —— 数据备份与恢复（C 负责 · extra 层）
// ============================================================
#include "extra/backup.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "utils.h"

namespace extra {
namespace {

namespace fs = std::filesystem;

const std::array<const char*, 6> kCoreFiles = {
    "students.json", "teachers.json", "admins.json",
    "classes.json",  "subjects.json", "logs.json"};

std::string lower_ascii(const std::string& text) {
    std::string out = text;
    for (char& ch : out)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return out;
}

std::string now_stamp() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    std::ostringstream out;
    out << std::put_time(&local, "%Y%m%d_%H%M%S");
    return out.str();
}

std::string sanitize_label(const std::string& label) {
    std::string out;
    for (unsigned char ch : label) {
        if (std::isalnum(ch) != 0 || ch == '_' || ch == '-')
            out.push_back(static_cast<char>(ch));
        else
            out.push_back('_');
        if (out.size() >= 32) break;
    }
    return out;
}

bool is_json_file(const fs::path& path) {
    return lower_ascii(path.extension().u8string()) == ".json";
}

bool list_json_files(const fs::path& dir, std::vector<fs::path>& files,
                     std::string& error) {
    files.clear();
    std::error_code ec;
    fs::directory_iterator it(dir, ec);
    if (ec) {
        error = "无法读取目录 " + dir.u8string() + "：" + ec.message();
        return false;
    }
    for (const fs::directory_entry& entry : it) {
        if (!entry.is_regular_file(ec)) {
            ec.clear();
            continue;
        }
        if (is_json_file(entry.path())) files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end(),
              [](const fs::path& a, const fs::path& b) {
                  return a.filename().u8string() < b.filename().u8string();
              });
    return true;
}

void write_manifest(const fs::path& backup_dir, const fs::path& data_dir,
                    const std::vector<fs::path>& files) {
    std::ofstream out(backup_dir / "backup_info.txt", std::ios::binary);
    if (!out) return;
    out << "\xEF\xBB\xBF";
    out << "DeepSeek Harness SGM 数据备份说明\r\n";
    out << "创建时间: " << now_string() << "\r\n";
    out << "源数据目录: " << data_dir.u8string() << "\r\n";
    out << "JSON 文件数: " << files.size() << "\r\n";
    out << "文件列表:\r\n";
    for (const fs::path& file : files) {
        std::error_code ec;
        const std::uintmax_t size = fs::file_size(file, ec);
        out << "  " << file.filename().u8string() << "  ("
            << (ec ? std::string("?") : std::to_string(size)) << " bytes)\r\n";
    }
    out << "\r\n# 本文件只用于说明，不参与恢复；恢复时只复制 *.json。\r\n";
}

} // namespace

BackupManager::BackupManager(std::string backup_root)
    : backup_root_(std::move(backup_root)) {}

// ============================================================
//  创建备份
// ============================================================
std::string BackupManager::create_backup(const GradeSystem& sys, std::string& error,
                                         const std::string& label) const {
    error.clear();
    std::error_code ec;
    const fs::path data_dir = fs::u8path(sys.data_dir());
    if (!fs::is_directory(data_dir, ec)) {
        error = "数据目录不存在，无法备份：" + data_dir.u8string();
        return "";
    }

    for (const char* name : kCoreFiles) {
        if (!fs::is_regular_file(data_dir / name, ec)) {
            error = "数据目录缺少 " + std::string(name) + "，请先启动并保存一次系统";
            return "";
        }
    }

    std::vector<fs::path> files;
    std::string list_error;
    if (!list_json_files(data_dir, files, list_error)) {
        error = list_error;
        return "";
    }
    if (files.empty()) {
        error = "数据目录下没有可备份的 JSON 文件";
        return "";
    }

    const fs::path root = fs::u8path(backup_root_);
    fs::create_directories(root, ec);
    if (ec) {
        error = "无法创建备份目录 " + root.u8string() + "：" + ec.message();
        return "";
    }

    const std::string clean_label = sanitize_label(label);
    const std::string base =
        (clean_label.empty() ? "" : clean_label + "_") + now_stamp();
    fs::path backup_dir = root / base;
    int suffix = 1;
    while (fs::exists(backup_dir, ec)) {
        backup_dir = root / (base + "_" + std::to_string(suffix++));
    }

    fs::create_directories(backup_dir, ec);
    if (ec) {
        error = "无法创建备份目录 " + backup_dir.u8string() + "：" + ec.message();
        return "";
    }

    for (const fs::path& file : files) {
        const fs::path target = backup_dir / file.filename();
        fs::copy_file(file, target, fs::copy_options::overwrite_existing, ec);
        if (ec) {
            error = "复制 " + file.filename().u8string() + " 失败：" + ec.message();
            std::error_code ignored;
            fs::remove_all(backup_dir, ignored);
            return "";
        }
    }

    write_manifest(backup_dir, data_dir, files);
    return backup_dir.u8string();
}

// ============================================================
//  列出备份
// ============================================================
std::vector<BackupInfo> BackupManager::list_backups() const {
    std::vector<BackupInfo> result;
    std::error_code ec;
    const fs::path root = fs::u8path(backup_root_);
    if (!fs::is_directory(root, ec)) return result;

    using TimePoint = fs::file_time_type;
    std::vector<std::pair<TimePoint, BackupInfo>> items;
    for (const fs::directory_entry& entry : fs::directory_iterator(root, ec)) {
        if (ec) break;
        if (!entry.is_directory(ec)) {
            ec.clear();
            continue;
        }
        std::vector<fs::path> files;
        std::string ignored;
        if (!list_json_files(entry.path(), files, ignored)) continue;
        if (files.empty()) continue;

        BackupInfo info;
        info.name = entry.path().filename().u8string();
        info.path = entry.path().u8string();
        info.json_files = files.size();
        for (const fs::path& file : files) {
            std::error_code size_ec;
            const std::uintmax_t size = fs::file_size(file, size_ec);
            if (!size_ec) info.bytes += size;
        }
        std::error_code time_ec;
        const TimePoint modified = entry.last_write_time(time_ec);
        items.emplace_back(time_ec ? TimePoint{} : modified, std::move(info));
    }

    std::sort(items.begin(), items.end(),
              [](const auto& a, const auto& b) {
                  if (a.first != b.first) return a.first > b.first;
                  return a.second.name > b.second.name;
              });
    result.reserve(items.size());
    for (auto& item : items) result.push_back(std::move(item.second));
    return result;
}

// ============================================================
//  校验与恢复
// ============================================================
bool BackupManager::is_inside_backup_root(const std::string& backup_dir) const {
    std::error_code ec;
    const fs::path root = fs::weakly_canonical(fs::u8path(backup_root_), ec);
    if (ec) return false;
    const fs::path target = fs::weakly_canonical(fs::u8path(backup_dir), ec);
    if (ec) return false;

    const std::string relative = target.lexically_relative(root).generic_u8string();
    if (relative.empty() || relative == ".") return false;
    if (relative.rfind("..", 0) == 0) return false;
    if (relative.size() >= 2 && relative[0] == '.' && relative[1] == '.')
        return false;
    return true;
}

bool BackupManager::validate_backup(const std::string& backup_dir,
                                    std::string& error) const {
    if (!is_inside_backup_root(backup_dir)) {
        error = "只允许恢复 backups 目录内的备份：" + backup_dir;
        return false;
    }

    const fs::path dir = fs::u8path(backup_dir);
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) {
        error = "备份目录不存在：" + backup_dir;
        return false;
    }
    for (const char* name : kCoreFiles) {
        if (!fs::is_regular_file(dir / name, ec)) {
            error = "备份不完整，缺少 " + std::string(name);
            return false;
        }
    }

    // 把六个 JSON 复制到临时目录，用真正的 GradeSystem::load 验证一次，
    // 这样不会往备份目录写 .bak，也不会碰到当前正在使用的数据。
    // 优先用系统临时目录；某些受限环境不允许写系统临时目录，退回备份根目录
    // 下的 .validation_tmp（校验完会删除子目录）。
    const std::string stamp = now_stamp();
    std::vector<fs::path> temp_bases;
    std::error_code temp_ec;
    const fs::path system_temp = fs::temp_directory_path(temp_ec);
    if (!temp_ec) temp_bases.push_back(system_temp);
    temp_bases.push_back(fs::u8path(backup_root_) / ".validation_tmp");

    fs::path temp_dir;
    std::string last_temp_error;
    for (const fs::path& base : temp_bases) {
        std::error_code mk_ec;
        fs::create_directories(base, mk_ec);
        if (mk_ec) {
            last_temp_error = mk_ec.message();
            continue;
        }
        for (int i = 0; i < 1000 && temp_dir.empty(); ++i) {
            const fs::path candidate =
                base / ("sgm_backup_check_" + stamp + "_" + std::to_string(i));
            std::error_code exists_ec;
            if (fs::exists(candidate, exists_ec)) continue;
            std::error_code create_ec;
            fs::create_directories(candidate, create_ec);
            if (!create_ec)
                temp_dir = candidate;
            else
                last_temp_error = create_ec.message();
        }
        if (!temp_dir.empty()) break;
    }
    if (temp_dir.empty()) {
        error = "无法创建临时校验目录：" + last_temp_error;
        return false;
    }

    for (const char* name : kCoreFiles) {
        fs::copy_file(dir / name, temp_dir / name,
                      fs::copy_options::overwrite_existing, ec);
        if (ec) {
            error = "读取备份文件失败：" + std::string(name) + "：" + ec.message();
            std::error_code ignored;
            fs::remove_all(temp_dir, ignored);
            return false;
        }
    }

    GradeSystem probe;
    const bool loaded = probe.load(temp_dir.u8string());
    std::error_code ignored;
    fs::remove_all(temp_dir, ignored);
    if (!loaded) {
        error = "备份中的 JSON 数据无法被 GradeSystem 加载（文件可能损坏）";
        return false;
    }
    return true;
}

bool BackupManager::restore_backup(GradeSystem& sys, const std::string& backup_dir,
                                   std::string& error) const {
    error.clear();
    if (!validate_backup(backup_dir, error)) return false;

    std::error_code ec;
    const fs::path src = fs::u8path(backup_dir);
    const fs::path data_dir = fs::u8path(sys.data_dir());
    fs::create_directories(data_dir, ec);
    if (ec) {
        error = "无法创建数据目录：" + ec.message();
        return false;
    }

    std::vector<fs::path> backup_files;
    if (!list_json_files(src, backup_files, error)) return false;

    // 先收集当前 data/ 下的 JSON，再统一删除（不能在遍历中删除）。
    std::vector<fs::path> current_files;
    std::string list_error;
    if (!list_json_files(data_dir, current_files, list_error)) {
        error = list_error;
        return false;
    }
    for (const fs::path& file : current_files) {
        fs::remove(file, ec);
        if (ec) {
            error = "无法移除当前数据文件 " + file.filename().u8string() + "：" +
                    ec.message();
            return false;
        }
    }

    for (const fs::path& file : backup_files) {
        fs::copy_file(file, data_dir / file.filename(),
                      fs::copy_options::overwrite_existing, ec);
        if (ec) {
            error = "写入恢复文件 " + file.filename().u8string() + " 失败：" +
                    ec.message();
            return false;
        }
    }

    if (!sys.load(sys.data_dir())) {
        error = "恢复后的数据加载失败，请检查备份文件或使用恢复前的安全备份";
        return false;
    }
    return true;
}

} // namespace extra
