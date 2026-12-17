// ============================================================
//  import_export.cpp —— 管理员端导入 / 导出与报表文本（C 负责）
//
//  职责：
//    1. 解析 TXT/CSV 学生、成绩文件，逐行给出"行号 + 原因"；
//    2. 批量数据只在最后调一次 A 的 import_*_batch（整批一次落盘）；
//    3. 生成排名/统计/学生信息/成绩单文本，屏幕与导出文件共用同一份；
//    4. 排名、统计、班级显示均复用 B 的模块，不重写算法。
// ============================================================
#include "extra/import_export.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <unordered_set>
#include <utility>
#include <vector>

#include "biz_common.h"
#include "extra/security.h"
#include "ranking.h"
#include "stats.h"
#include "ui.h"
#include "utils.h"

namespace extra {
namespace {

namespace fs = std::filesystem;

constexpr std::size_t kMaxIssues = 100;
constexpr std::size_t kMaxIdLength = 32;
constexpr std::size_t kMaxFieldLength = 60;
constexpr std::size_t kMaxDateLength = 40;
constexpr const char* kDefaultStudentPassword = "Student123";
constexpr const char* kDefaultTeacherPassword = "Teacher123";

std::string trim_copy(const std::string& text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin])) != 0)
        ++begin;
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0)
        --end;
    return text.substr(begin, end - begin);
}

std::string lower_ascii(const std::string& text) {
    std::string out = text;
    for (char& ch : out)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return out;
}

std::string clean_path_input(const std::string& path) {
    if (path.size() >= 2 && path.front() == '"' && path.back() == '"')
        return path.substr(1, path.size() - 2);
    return path;
}

bool is_valid_id(const std::string& id) {
    if (id.empty() || id.size() > kMaxIdLength) return false;
    for (unsigned char ch : id) {
        if (std::isalnum(ch) == 0 && ch != '_' && ch != '-') return false;
    }
    return true;
}

bool text_fits(const std::string& text) {
    return text.size() <= kMaxFieldLength;
}

bool parse_double(const std::string& text, double& value) {
    const std::string cleaned = trim_copy(text);
    if (cleaned.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const double parsed = std::strtod(cleaned.c_str(), &end);
    if (end != cleaned.c_str() + cleaned.size() || errno == ERANGE ||
        !std::isfinite(parsed))
        return false;
    value = parsed;
    return true;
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

// ---------------------------------------------------------------------------
// 文件读取 / CSV 解析
// ---------------------------------------------------------------------------
std::vector<std::string> split_lines(const std::string& data) {
    std::vector<std::string> lines;
    std::string current;
    for (std::size_t i = 0; i < data.size(); ++i) {
        const char ch = data[i];
        if (ch == '\r') {
            if (i + 1 < data.size() && data[i + 1] == '\n') ++i;
            lines.push_back(current);
            current.clear();
        } else if (ch == '\n') {
            lines.push_back(current);
            current.clear();
        } else {
            current += ch;
        }
    }
    if (!current.empty()) lines.push_back(current);
    return lines;
}

bool read_all_lines(const std::string& path, std::vector<std::string>& lines,
                    std::string& error) {
    std::ifstream in(fs::u8path(path), std::ios::binary);
    if (!in.is_open()) {
        error = "无法打开文件：" + path;
        return false;
    }
    std::string data((std::istreambuf_iterator<char>(in)),
                     std::istreambuf_iterator<char>());
    if (data.size() >= 3 && static_cast<unsigned char>(data[0]) == 0xEF &&
        static_cast<unsigned char>(data[1]) == 0xBB &&
        static_cast<unsigned char>(data[2]) == 0xBF)
        data.erase(0, 3);
    lines = split_lines(data);
    return true;
}

std::vector<std::string> split_csv_line(const std::string& line, char delimiter) {
    std::vector<std::string> cells;
    std::string current;
    bool in_quotes = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char ch = line[i];
        if (in_quotes) {
            if (ch == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    current += '"';
                    ++i;
                } else {
                    in_quotes = false;
                }
            } else {
                current += ch;
            }
        } else if (ch == '"' && trim_copy(current).empty()) {
            in_quotes = true;
        } else if (ch == delimiter) {
            cells.push_back(trim_copy(current));
            current.clear();
        } else {
            current += ch;
        }
    }
    cells.push_back(trim_copy(current));
    return cells;
}

char detect_delimiter(const std::vector<std::string>& lines) {
    for (const std::string& raw : lines) {
        const std::string line = trim_copy(raw);
        if (line.empty() || line.front() == '#') continue;
        const std::size_t tabs = static_cast<std::size_t>(
            std::count(line.begin(), line.end(), '\t'));
        const std::size_t commas = static_cast<std::size_t>(
            std::count(line.begin(), line.end(), ','));
        if (tabs > commas) return '\t';
        return ',';
    }
    return ',';
}

bool is_header_cell(const std::string& cell) {
    const std::string key = lower_ascii(trim_copy(cell));
    return key == "学号" || key == "id" || key == "stu_id" ||
           key == "student_id" || key == "学生学号";
}

bool is_teacher_header_cell(const std::string& cell) {
    const std::string key = lower_ascii(trim_copy(cell));
    return key == "工号" || key == "id" || key == "teacher_id" ||
           key == "teacherid" || key == "tid" || key == "教师工号";
}

// 把 "语文/数学" 这样的多值单元格拆成去空白、去重后的列表
std::vector<std::string> split_multi_value(const std::string& cell) {
    std::vector<std::string> out;
    std::string cur;
    auto flush = [&] {
        const std::string v = trim_copy(cur);
        cur.clear();
        if (!v.empty() && std::find(out.begin(), out.end(), v) == out.end())
            out.push_back(v);
    };
    for (char ch : cell) {
        if (ch == '/') flush();
        else cur.push_back(ch);
    }
    flush();
    return out;
}

// 允许 Excel 另存时末尾多出的空列，但只在去掉空列后能落到合法列数时才收下。
void trim_to_allowed_columns(std::vector<std::string>& cells,
                             const std::vector<std::size_t>& allowed) {
    if (std::find(allowed.begin(), allowed.end(), cells.size()) != allowed.end())
        return;
    std::vector<std::size_t> targets = allowed;
    std::sort(targets.begin(), targets.end(), std::greater<std::size_t>());
    for (std::size_t target : targets) {
        if (target >= cells.size()) continue;
        bool rest_empty = true;
        for (std::size_t i = target; i < cells.size(); ++i) {
            if (!cells[i].empty()) {
                rest_empty = false;
                break;
            }
        }
        if (rest_empty) {
            cells.resize(target);
            return;
        }
    }
}

void add_issue(ImportReport& report, std::size_t line, const std::string& message) {
    if (report.issues.size() >= kMaxIssues) return;
    report.issues.push_back({line, message});
}

std::string join_reasons(const std::vector<std::string>& reasons) {
    std::string out;
    for (const std::string& reason : reasons) {
        if (reason.empty()) continue;
        if (!out.empty()) out += "；";
        out += reason;
    }
    return out;
}

// ---------------------------------------------------------------------------
// 报表公共小工具
// ---------------------------------------------------------------------------
std::string scope_label(const GradeSystem& sys, const std::string& class_id) {
    if (class_id.empty()) return "全校";
    const std::string label = class_label(sys, class_id);
    if (label == class_id) return class_id;
    return label + " (" + class_id + ")";
}

struct RankingSet {
    std::vector<RankEntry> ranks;
    std::string label;
    std::string kind_text;
};

// 排名结果统一由这里生成，屏幕 / 导出共用。
bool build_ranking(const std::vector<Student*>& students,
                   const std::string& exam_name,
                   RankingKind kind,
                   const std::string& subject,
                   bool descend,
                   RankingSet& out) {
    if (exam_name.empty()) return false;
    RankManager ranker;
    out = RankingSet{};
    switch (kind) {
        case RankingKind::Total:
            out.ranks = ranker.rank_total(students, exam_name, descend);
            out.label = "总分";
            out.kind_text = "总分";
            return true;
        case RankingKind::Average:
            out.ranks = ranker.rank_average(students, exam_name, descend);
            out.label = "平均分";
            out.kind_text = "平均分";
            return true;
        case RankingKind::Subject:
            if (subject.empty()) return false;
            out.ranks = ranker.rank_subject(students, exam_name, subject, descend);
            out.label = subject;
            out.kind_text = "单科 " + subject;
            return true;
    }
    return false;
}

std::string ranking_kind_file_part(RankingKind kind) {
    switch (kind) {
        case RankingKind::Total: return "total";
        case RankingKind::Average: return "average";
        case RankingKind::Subject: return "subject";
    }
    return "total";
}

} // namespace

// ============================================================
//  ImportReport
// ============================================================
bool ImportReport::ok() const {
    return file_ok && !aborted && data_rows > 0 && bad_rows == 0 &&
           imported == data_rows;
}

std::string ImportReport::summary() const {
    std::ostringstream out;
    if (!file_ok) {
        out << "导入失败：" << error;
        return out.str();
    }

    out << "导入 " << path << "：";
    if (data_rows == 0) {
        out << "没有数据行";
        if (skipped_lines > 0)
            out << "（跳过表头/空行/注释 " << skipped_lines << " 行）";
    } else if (aborted) {
        out << "全或无模式：发现 " << bad_rows << " 行问题，本批未导入任何数据";
    } else {
        out << "成功导入 " << imported << " 行";
        if (bad_rows > 0) out << "，问题行 " << bad_rows << " 行";
        if (skipped_lines > 0)
            out << "，跳过表头/空行/注释 " << skipped_lines << " 行";
    }

    if (!issues.empty()) {
        out << "\n  问题明细（最多显示 " << kMaxIssues << " 条）：";
        for (const ImportIssue& issue : issues) {
            if (issue.line == 0)
                out << "\n    （整批）：" << issue.message;
            else
                out << "\n    第 " << issue.line << " 行：" << issue.message;
        }
    }
    return out.str();
}

// ============================================================
//  DataImporter
// ============================================================
const char* DataImporter::default_student_password() {
    return kDefaultStudentPassword;
}

const char* DataImporter::default_teacher_password() {
    return kDefaultTeacherPassword;
}

ImportReport DataImporter::import_students(GradeSystem& sys,
                                           const std::string& path,
                                           bool skip_bad) const {
    ImportReport report;
    report.path = clean_path_input(path);

    std::vector<std::string> lines;
    if (!read_all_lines(report.path, lines, report.error)) {
        report.file_ok = false;
        return report;
    }

    const char delimiter = detect_delimiter(lines);
    std::vector<Student> batch;
    std::vector<std::size_t> batch_lines;
    std::unordered_set<std::string> seen_ids;
    std::set<std::size_t> bad_lines;

    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::size_t line_no = i + 1;
        const std::string line = trim_copy(lines[i]);
        if (line.empty() || line.front() == '#') {
            ++report.skipped_lines;
            continue;
        }

        std::vector<std::string> cells = split_csv_line(line, delimiter);
        if (!cells.empty() && is_header_cell(cells[0])) {
            ++report.skipped_lines;
            continue;
        }

        ++report.data_rows;
        trim_to_allowed_columns(cells, {3, 6, 7});
        if (cells.size() != 3 && cells.size() != 6 && cells.size() != 7) {
            add_issue(report, line_no,
                      "列数应为 3（学号,姓名,班级）、6（学号,姓名,性别,年级,班级,电话）"
                      "或 7（最后一列为初始密码），实际 " +
                          std::to_string(cells.size()) + " 列");
            bad_lines.insert(line_no);
            continue;
        }

        const std::string id = cells[0];
        const std::string name = cells[1];
        std::string gender;
        std::string grade;
        std::string class_id;
        std::string phone;
        std::string password;
        if (cells.size() == 3) {
            class_id = cells[2];
        } else {
            gender = cells[2];
            grade = cells[3];
            class_id = cells[4];
            phone = cells[5];
            if (cells.size() == 7) password = cells[6];
        }

        std::vector<std::string> reasons;
        if (!is_valid_id(id))
            reasons.push_back("学号不合法（1~32 位字母/数字/_/-）：" + id);
        if (name.empty() || !text_fits(name))
            reasons.push_back("姓名不能为空且不能超过 60 字节");
        if (!text_fits(gender)) reasons.push_back("性别过长（最多 60 字节）");
        if (!text_fits(grade)) reasons.push_back("年级过长（最多 60 字节）");
        if (!text_fits(phone)) reasons.push_back("电话过长（最多 60 字节）");
        if (!class_id.empty() && sys.find_class(class_id) == nullptr)
            reasons.push_back("班级不存在：" + class_id);
        if (id.empty() == false && seen_ids.count(id) != 0)
            reasons.push_back("文件内学号重复：" + id);
        if (id.empty() == false && sys.find_student(id) != nullptr)
            reasons.push_back("学号已存在：" + id);

        if (password.empty()) password = kDefaultStudentPassword;
        const std::string password_error = PasswordPolicy::validate(password);
        if (!password_error.empty())
            reasons.push_back("初始密码不合格（" + password_error + "）");

        const std::string reason = join_reasons(reasons);
        if (!reason.empty()) {
            add_issue(report, line_no, reason);
            bad_lines.insert(line_no);
            continue;
        }

        Student student;
        student.acc.id = id;
        student.acc.name = name;
        student.acc.pwd = password;   // A 的 add/import 会负责加盐哈希
        student.gender = gender;
        student.grade = grade;
        student.class_id = class_id;
        student.phone = phone;
        batch.push_back(std::move(student));
        batch_lines.push_back(line_no);
        seen_ids.insert(id);
    }

    if (!skip_bad && !bad_lines.empty()) {
        report.aborted = true;
        report.bad_rows = bad_lines.size();
        report.imported = 0;
        return report;
    }

    if (!batch.empty()) {
        ImportResult core_result;
        (void)sys.import_students_batch(batch, core_result, skip_bad);
        report.imported = core_result.imported;
        for (const import_error& err : core_result.errors) {
            std::size_t line = 0;
            if (!err.key.empty() && err.index < batch_lines.size())
                line = batch_lines[err.index];
            std::string message = err.reason;
            if (!err.key.empty()) message = err.key + "：" + message;
            add_issue(report, line, message);
            if (line > 0) bad_lines.insert(line);
        }
        if (!skip_bad && report.imported == 0 && !core_result.errors.empty())
            report.aborted = true;
    }

    report.bad_rows = bad_lines.size();
    if (!skip_bad && report.imported == 0 && report.bad_rows > 0)
        report.aborted = true;
    return report;
}

ImportReport DataImporter::import_teachers(GradeSystem& sys,
                                          const std::string& path,
                                          bool skip_bad) const {
    ImportReport report;
    report.path = clean_path_input(path);

    std::vector<std::string> lines;
    if (!read_all_lines(report.path, lines, report.error)) {
        report.file_ok = false;
        return report;
    }

    const char delimiter = detect_delimiter(lines);
    std::vector<Teacher> batch;
    std::vector<std::size_t> batch_lines;
    std::unordered_set<std::string> seen_ids;
    std::set<std::size_t> bad_lines;

    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::size_t line_no = i + 1;
        const std::string line = trim_copy(lines[i]);
        if (line.empty() || line.front() == '#') {
            ++report.skipped_lines;
            continue;
        }

        std::vector<std::string> cells = split_csv_line(line, delimiter);
        if (!cells.empty() && is_teacher_header_cell(cells[0])) {
            ++report.skipped_lines;
            continue;
        }

        ++report.data_rows;
        trim_to_allowed_columns(cells, {3, 4, 5});
        if (cells.size() < 3 || cells.size() > 5) {
            add_issue(report, line_no,
                      "列数应为 3（工号,姓名,初始密码）、4（再加任教科目）"
                      "或 5（再加任教班级），实际 " +
                          std::to_string(cells.size()) + " 列");
            bad_lines.insert(line_no);
            continue;
        }

        const std::string id = cells[0];
        const std::string name = cells[1];
        std::string password = cells[2];
        const std::vector<std::string> subjects =
            cells.size() >= 4 ? split_multi_value(cells[3]) : std::vector<std::string>{};
        const std::vector<std::string> classes =
            cells.size() >= 5 ? split_multi_value(cells[4]) : std::vector<std::string>{};

        std::vector<std::string> reasons;
        if (!is_valid_id(id))
            reasons.push_back("工号不合法（1~32 位字母/数字/_/-）：" + id);
        if (name.empty() || !text_fits(name))
            reasons.push_back("姓名不能为空且不能超过 60 字节");
        for (const auto& subj : subjects) {
            if (!text_fits(subj)) {
                reasons.push_back("任教科目过长：" + subj);
                break;
            }
        }
        for (const auto& cid : classes) {
            if (!text_fits(cid)) reasons.push_back("任教班级过长：" + cid);
            else if (sys.find_class(cid) == nullptr)
                reasons.push_back("任教班级不存在：" + cid);
        }
        if (!id.empty() && seen_ids.count(id) != 0)
            reasons.push_back("文件内工号重复：" + id);
        if (!id.empty() && sys.find_teacher(id) != nullptr)
            reasons.push_back("工号已存在：" + id);

        if (password.empty()) password = kDefaultTeacherPassword;
        const std::string password_error = PasswordPolicy::validate(password);
        if (!password_error.empty())
            reasons.push_back("初始密码不合格（" + password_error + "）");

        const std::string reason = join_reasons(reasons);
        if (!reason.empty()) {
            add_issue(report, line_no, reason);
            bad_lines.insert(line_no);
            continue;
        }

        Teacher teacher;
        teacher.acc.id = id;
        teacher.acc.name = name;
        teacher.acc.pwd = password;   // A 的 import_teachers_batch 负责加盐哈希
        teacher.subjects = subjects;
        teacher.teach_class_ids = classes;
        batch.push_back(std::move(teacher));
        batch_lines.push_back(line_no);
        seen_ids.insert(id);
    }

    if (!skip_bad && !bad_lines.empty()) {
        report.aborted = true;
        report.bad_rows = bad_lines.size();
        report.imported = 0;
        return report;
    }

    if (!batch.empty()) {
        ImportResult core_result;
        (void)sys.import_teachers_batch(batch, core_result, skip_bad);
        report.imported = core_result.imported;
        for (const import_error& err : core_result.errors) {
            std::size_t line = 0;
            if (!err.key.empty() && err.index < batch_lines.size())
                line = batch_lines[err.index];
            std::string message = err.reason;
            if (!err.key.empty()) message = err.key + "：" + message;
            add_issue(report, line, message);
            if (line > 0) bad_lines.insert(line);
        }
        if (!skip_bad && report.imported == 0 && !core_result.errors.empty())
            report.aborted = true;
    }

    report.bad_rows = bad_lines.size();
    if (!skip_bad && report.imported == 0 && report.bad_rows > 0)
        report.aborted = true;
    return report;
}

ImportReport DataImporter::import_scores(GradeSystem& sys,
                                         const std::string& path,
                                         bool skip_bad) const {
    ImportReport report;
    report.path = clean_path_input(path);

    std::vector<std::string> lines;
    if (!read_all_lines(report.path, lines, report.error)) {
        report.file_ok = false;
        return report;
    }

    const char delimiter = detect_delimiter(lines);
    std::vector<score_row> batch;
    std::vector<std::size_t> batch_lines;
    std::unordered_set<std::string> seen_keys;
    std::set<std::size_t> bad_lines;

    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::size_t line_no = i + 1;
        const std::string line = trim_copy(lines[i]);
        if (line.empty() || line.front() == '#') {
            ++report.skipped_lines;
            continue;
        }

        std::vector<std::string> cells = split_csv_line(line, delimiter);
        if (!cells.empty() && is_header_cell(cells[0])) {
            ++report.skipped_lines;
            continue;
        }

        ++report.data_rows;
        trim_to_allowed_columns(cells, {4, 5});
        if (cells.size() != 4 && cells.size() != 5) {
            add_issue(report, line_no,
                      "列数应为 5（学号,考试名称,考试日期,科目,成绩）或 "
                      "4（学号,考试名称,科目,成绩），实际 " +
                          std::to_string(cells.size()) + " 列");
            bad_lines.insert(line_no);
            continue;
        }

        score_row row;
        row.stu_id = cells[0];
        row.exam_name = cells[1];
        if (cells.size() == 5) {
            row.exam_date = cells[2];
            row.subject = cells[3];
            const std::string score_text = cells[4];
            if (!parse_double(score_text, row.score)) {
                add_issue(report, line_no, "成绩不是合法数字：" + score_text);
                bad_lines.insert(line_no);
                continue;
            }
        } else {
            row.subject = cells[2];
            const std::string score_text = cells[3];
            if (!parse_double(score_text, row.score)) {
                add_issue(report, line_no, "成绩不是合法数字：" + score_text);
                bad_lines.insert(line_no);
                continue;
            }
        }

        std::vector<std::string> reasons;
        if (!is_valid_id(row.stu_id))
            reasons.push_back("学号不合法：" + row.stu_id);
        if (row.exam_name.empty() || !text_fits(row.exam_name))
            reasons.push_back("考试名称不能为空且不能超过 60 字节");
        if (!text_fits(row.exam_date) || row.exam_date.size() > kMaxDateLength)
            reasons.push_back("考试日期过长（最多 40 字节）");
        if (row.subject.empty() || !text_fits(row.subject))
            reasons.push_back("科目名称不能为空且不能超过 60 字节");
        if (row.score < 0.0 || row.score > 100.0)
            reasons.push_back("成绩超出 0~100 范围：" + fmt1(row.score));
        if (sys.find_student(row.stu_id) == nullptr)
            reasons.push_back("学号不存在：" + row.stu_id);

        const std::string key = row.stu_id + '\x1f' + row.exam_name + '\x1f' +
                                row.subject;
        if (seen_keys.count(key) != 0)
            reasons.push_back("文件内重复：同一学生 / 同一考试 / 同一科目");

        const std::string reason = join_reasons(reasons);
        if (!reason.empty()) {
            add_issue(report, line_no, reason);
            bad_lines.insert(line_no);
            continue;
        }

        batch.push_back(row);
        batch_lines.push_back(line_no);
        seen_keys.insert(key);
    }

    if (!skip_bad && !bad_lines.empty()) {
        report.aborted = true;
        report.bad_rows = bad_lines.size();
        report.imported = 0;
        return report;
    }

    if (!batch.empty()) {
        ImportResult core_result;
        (void)sys.import_scores_batch(batch, core_result, skip_bad);
        report.imported = core_result.imported;
        for (const import_error& err : core_result.errors) {
            std::size_t line = 0;
            if (!err.key.empty() && err.index < batch_lines.size())
                line = batch_lines[err.index];
            std::string message = err.reason;
            if (!err.key.empty()) message = err.key + "：" + message;
            add_issue(report, line, message);
            if (line > 0) bad_lines.insert(line);
        }
        if (!skip_bad && report.imported == 0 && !core_result.errors.empty())
            report.aborted = true;
    }

    report.bad_rows = bad_lines.size();
    if (!skip_bad && report.imported == 0 && report.bad_rows > 0)
        report.aborted = true;
    return report;
}

// ============================================================
//  DataExporter —— 报告文本
// ============================================================
DataExporter::DataExporter(std::string export_root)
    : export_root_(std::move(export_root)) {}

std::string DataExporter::student_list_report(const GradeSystem& sys,
                                              const std::string& class_id) {
    std::ostringstream out;
    const std::vector<Student*> students = students_in_class(sys, class_id);

    out << "==================== 学生信息 ====================\n";
    out << "范围: " << scope_label(sys, class_id)
        << "    生成时间: " << now_string() << "\n";
    out << "共 " << students.size() << " 人\n";
    if (students.empty()) {
        out << "（没有符合条件的学生）\n";
        out << "==================================================\n";
        return out.str();
    }

    const std::array<std::string, 7> header = {
        "学号", "姓名", "性别", "年级", "班级", "电话", "状态"};
    std::array<std::size_t, 7> widths{};
    for (std::size_t i = 0; i < header.size(); ++i)
        widths[i] = disp_width(header[i]);

    std::vector<std::array<std::string, 7>> rows;
    rows.reserve(students.size());
    for (const Student* s : students) {
        std::array<std::string, 7> row = {
            s->acc.id,
            s->acc.name.empty() ? "-" : s->acc.name,
            s->gender.empty() ? "-" : s->gender,
            s->grade.empty() ? "-" : s->grade,
            s->class_id.empty() ? "-" : class_label(sys, s->class_id),
            s->phone.empty() ? "-" : s->phone,
            s->acc.disabled ? "已禁用" : "正常"};
        for (std::size_t i = 0; i < row.size(); ++i)
            widths[i] = std::max(widths[i], disp_width(row[i]));
        rows.push_back(std::move(row));
    }

    auto print_row = [&](const std::array<std::string, 7>& row) {
        for (std::size_t i = 0; i < row.size(); ++i) {
            if (i > 0) out << "  ";
            out << pad_right(row[i], widths[i]);
        }
        out << '\n';
    };

    print_row(header);
    std::size_t line_width = 0;
    for (std::size_t i = 0; i < widths.size(); ++i)
        line_width += widths[i] + (i > 0 ? 2 : 0);
    out << std::string(line_width, '-') << '\n';
    for (const auto& row : rows) print_row(row);
    out << "==================================================\n";
    return out.str();
}

std::string DataExporter::score_sheet_report(const GradeSystem& sys,
                                             const std::string& class_id,
                                             const std::string& exam_name) {
    std::ostringstream out;
    const std::vector<Student*> students = students_in_class(sys, class_id);

    out << "==================== 成绩单 ====================\n";
    out << "范围: " << scope_label(sys, class_id)
        << "    考试: " << (exam_name.empty() ? "（未指定）" : exam_name)
        << "    生成时间: " << now_string() << "\n";
    if (students.empty()) {
        out << "（没有符合条件的学生）\n";
        out << "================================================\n";
        return out.str();
    }
    if (exam_name.empty()) {
        out << "缺少考试名称。\n";
        out << "================================================\n";
        return out.str();
    }

    std::string exam_date;
    for (const Student* s : students) {
        const exam_record* record = find_exam(*s, exam_name);
        if (record != nullptr && !record->date.empty()) {
            exam_date = record->date;
            break;
        }
    }
    if (!exam_date.empty()) out << "考试日期: " << exam_date << "\n";

    const std::vector<std::string> subjects = subjects_in_exam(students, exam_name);
    if (subjects.empty()) {
        out << "（这次考试没有成绩数据）\n";
        out << "================================================\n";
        return out.str();
    }

    std::size_t id_width = disp_width("学号");
    std::size_t name_width = disp_width("姓名");
    std::size_t class_width = disp_width("班级");
    for (const Student* s : students) {
        id_width = std::max(id_width, disp_width(s->acc.id));
        name_width = std::max(name_width, disp_width(s->acc.name));
        const std::string label = s->class_id.empty() ? "-" : class_label(sys, s->class_id);
        class_width = std::max(class_width, disp_width(label));
    }

    std::vector<std::size_t> subject_widths;
    subject_widths.reserve(subjects.size());
    for (const std::string& subject : subjects)
        subject_widths.push_back(std::max<std::size_t>(9, disp_width(subject)));

    auto print_text = [&](const std::string& value, std::size_t width) {
        out << pad_right(value, width) << "  ";
    };
    auto print_num = [&](const std::string& value, std::size_t width) {
        out << pad_left(value, width) << "  ";
    };

    print_text("学号", id_width);
    print_text("姓名", name_width);
    print_text("班级", class_width);
    for (std::size_t i = 0; i < subjects.size(); ++i)
        print_num(subjects[i], subject_widths[i]);
    print_num("总分", 9);
    print_num("平均", 9);
    out << '\n';

    for (const Student* s : students) {
        const std::string label = s->class_id.empty() ? "-" : class_label(sys, s->class_id);
        print_text(s->acc.id, id_width);
        print_text(s->acc.name, name_width);
        print_text(label, class_width);
        for (std::size_t i = 0; i < subjects.size(); ++i) {
            bool found = false;
            const double score = subject_score(*s, exam_name, subjects[i], &found);
            print_num(found ? fmt1(score) : "-", subject_widths[i]);
        }
        const bool took = has_exam(*s, exam_name);
        print_num(took ? fmt1(total_score(*s, exam_name)) : "-", 9);
        print_num(took ? fmt1(average_score(*s, exam_name)) : "-", 9);
        out << '\n';
    }

    out << "共 " << students.size() << " 人，科目 " << subjects.size() << " 门\n";
    out << "================================================\n";
    return out.str();
}

std::string DataExporter::ranking_report(const GradeSystem& sys,
                                         const std::string& class_id,
                                         const std::string& exam_name,
                                         RankingKind kind,
                                         const std::string& subject,
                                         bool descend) {
    std::ostringstream out;
    const std::vector<Student*> students = students_in_class(sys, class_id);

    out << "==================== 排名表 ====================\n";
    out << "范围: " << scope_label(sys, class_id)
        << "    考试: " << (exam_name.empty() ? "（未指定）" : exam_name)
        << "    生成时间: " << now_string() << "\n";
    out << "排序: " << (descend ? "降序" : "升序") << "\n";

    RankingSet result;
    if (!build_ranking(students, exam_name, kind, subject, descend, result)) {
        out << "缺少排名所需参数（考试名称/科目）。\n";
        out << "================================================\n";
        return out.str();
    }
    out << "排名方式: " << result.kind_text << "\n";
    if (students.empty()) {
        out << "（没有符合条件的学生）\n";
        out << "================================================\n";
        return out.str();
    }
    if (result.ranks.empty()) {
        out << "（没有可排名的数据：这些学生没有参加该次考试）\n";
        out << "================================================\n";
        return out.str();
    }

    print_rank_table(out, result.ranks, nullptr, result.label);
    out << "共 " << result.ranks.size() << " 人（仅统计参加该次考试的学生）\n";
    out << "================================================\n";
    return out.str();
}

std::string DataExporter::statistics_report(const GradeSystem& sys,
                                            const std::string& class_id,
                                            const std::string& exam_name) {
    std::ostringstream out;
    const std::vector<Student*> students = students_in_class(sys, class_id);

    out << "==================== 成绩统计 ====================\n";
    out << "范围: " << scope_label(sys, class_id)
        << "    考试: " << (exam_name.empty() ? "（未指定）" : exam_name)
        << "    生成时间: " << now_string() << "\n";

    if (exam_name.empty()) {
        out << "缺少考试名称。\n";
        out << "================================================\n";
        return out.str();
    }
    if (students.empty()) {
        out << "（没有符合条件的学生）\n";
        out << "================================================\n";
        return out.str();
    }

    StatsManager manager;
    const StatsReport report = manager.compute(students, exam_name);
    if (report.student_count == 0 || report.subjects.empty()) {
        out << "（没有可统计的数据：这些学生没有参加该次考试）\n";
        out << "================================================\n";
        return out.str();
    }

    out << "参加人数: " << report.student_count << "\n";
    out << pad_right("科目", 12) << pad_left("人数", 6)
        << pad_left("平均", 8) << pad_left("最高", 8)
        << pad_left("最低", 8) << pad_left("及格", 7)
        << pad_left("不及格", 8) << pad_left("及格率", 10) << '\n';

    for (const SubjectStats& s : report.subjects) {
        out << pad_right(s.subject, 12)
            << pad_left(std::to_string(s.count), 6)
            << pad_left(fmt1(s.mean), 8)
            << pad_left(fmt1(s.max_score), 8)
            << pad_left(fmt1(s.min_score), 8)
            << pad_left(std::to_string(s.pass_count), 7)
            << pad_left(std::to_string(s.fail_count), 8)
            << pad_left(fmt1(s.pass_rate * 100.0) + "%", 10) << '\n';
    }
    out << pad_right("总分", 12)
        << pad_left(std::to_string(report.student_count), 6)
        << pad_left(fmt1(report.total_mean), 8)
        << pad_left(fmt1(report.total_max), 8)
        << pad_left(fmt1(report.total_min), 8) << '\n';
    out << "（及格线 " << fmt1(StatsManager::pass_line()) << " 分）\n";
    out << "================================================\n";
    return out.str();
}

std::string DataExporter::log_report(const std::vector<log_entry>& entries,
                                     const std::string& title) {
    std::ostringstream out;
    out << "==================== 操作日志 ====================\n";
    out << "范围: " << (title.empty() ? "全部" : title)
        << "    共 " << entries.size() << " 条    生成时间: " << now_string()
        << "\n";
    if (entries.empty()) {
        out << "（没有符合条件的日志）\n";
        out << "================================================\n";
        return out.str();
    }

    std::size_t user_width = disp_width("账号");
    std::size_t role_width = disp_width("角色");
    std::size_t action_width = disp_width("动作");
    for (const log_entry& entry : entries) {
        user_width = std::max(user_width, disp_width(entry.user_id));
        role_width = std::max(role_width, disp_width(entry.role));
        action_width = std::max(action_width, disp_width(entry.action));
    }
    user_width = std::max<std::size_t>(user_width, 8);
    role_width = std::max<std::size_t>(role_width, 4);
    action_width = std::max<std::size_t>(action_width, 6);

    out << pad_right("时间", 19) << "  " << pad_right("账号", user_width) << "  "
        << pad_right("角色", role_width) << "  "
        << pad_right("动作", action_width) << "  详情\n";
    for (const log_entry& entry : entries) {
        out << pad_right(entry.time, 19) << "  "
            << pad_right(entry.user_id, user_width) << "  "
            << pad_right(entry.role, role_width) << "  "
            << pad_right(entry.action, action_width) << "  " << entry.detail
            << '\n';
    }
    out << "================================================\n";
    return out.str();
}

// ============================================================
//  DataExporter —— 写文件
// ============================================================
ExportResult DataExporter::write_text(const std::string& category,
                                      const std::string& base,
                                      const std::string& content,
                                      const std::string& extension) const {
    ExportResult result;
    const fs::path dir = fs::u8path(export_root_) / category;
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) {
        result.error = "无法创建目录 " + dir.u8string() + "：" + ec.message();
        return result;
    }

    const std::string stamp = now_stamp();
    fs::path file = dir / (base + "_" + stamp + extension);
    int suffix = 1;
    while (fs::exists(file, ec)) {
        file = dir / (base + "_" + stamp + "_" + std::to_string(suffix++) +
                      extension);
    }

    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        result.error = "无法写入文件：" + file.u8string();
        return result;
    }
    static const char kBom[] = "\xEF\xBB\xBF";
    out.write(kBom, 3);
    out << content;
    out.flush();
    if (!out.good()) {
        result.error = "写入文件时出错：" + file.u8string();
        return result;
    }
    out.close();
    result.ok = true;
    result.path = file.u8string();
    return result;
}

ExportResult DataExporter::export_students(const GradeSystem& sys,
                                           const std::string& class_id) const {
    if (!class_id.empty() && sys.find_class(class_id) == nullptr) {
        ExportResult result;
        result.error = "班级不存在：" + class_id;
        return result;
    }
    if (students_in_class(sys, class_id).empty()) {
        ExportResult result;
        result.error = "没有可导出的学生";
        return result;
    }
    return write_text("students", "students",
                      student_list_report(sys, class_id), ".txt");
}

ExportResult DataExporter::export_scores(const GradeSystem& sys,
                                         const std::string& class_id,
                                         const std::string& exam_name) const {
    ExportResult result;
    if (!class_id.empty() && sys.find_class(class_id) == nullptr) {
        result.error = "班级不存在：" + class_id;
        return result;
    }
    if (exam_name.empty()) {
        result.error = "请先选择考试";
        return result;
    }
    const std::vector<Student*> students = students_in_class(sys, class_id);
    if (students.empty()) {
        result.error = "没有可导出的学生";
        return result;
    }
    if (subjects_in_exam(students, exam_name).empty()) {
        result.error = "这次考试没有成绩数据";
        return result;
    }
    return write_text("scores", "scores",
                      score_sheet_report(sys, class_id, exam_name), ".txt");
}

ExportResult DataExporter::export_ranking(const GradeSystem& sys,
                                          const std::string& class_id,
                                          const std::string& exam_name,
                                          RankingKind kind,
                                          const std::string& subject,
                                          bool descend) const {
    ExportResult result;
    if (!class_id.empty() && sys.find_class(class_id) == nullptr) {
        result.error = "班级不存在：" + class_id;
        return result;
    }
    if (exam_name.empty()) {
        result.error = "请先选择考试";
        return result;
    }
    const std::vector<Student*> students = students_in_class(sys, class_id);
    if (students.empty()) {
        result.error = "没有可导出的学生";
        return result;
    }
    RankingSet set;
    if (!build_ranking(students, exam_name, kind, subject, descend, set)) {
        result.error = "缺少排名所需参数（考试名称/科目）";
        return result;
    }
    if (set.ranks.empty()) {
        result.error = "没有可排名的数据";
        return result;
    }
    const std::string base = "ranking_" + ranking_kind_file_part(kind) +
                             (descend ? "_desc" : "_asc");
    return write_text("rankings", base,
                      ranking_report(sys, class_id, exam_name, kind, subject, descend),
                      ".txt");
}

ExportResult DataExporter::export_statistics(const GradeSystem& sys,
                                             const std::string& class_id,
                                             const std::string& exam_name) const {
    ExportResult result;
    if (!class_id.empty() && sys.find_class(class_id) == nullptr) {
        result.error = "班级不存在：" + class_id;
        return result;
    }
    if (exam_name.empty()) {
        result.error = "请先选择考试";
        return result;
    }
    const std::vector<Student*> students = students_in_class(sys, class_id);
    if (students.empty()) {
        result.error = "没有可导出的学生";
        return result;
    }
    StatsManager manager;
    const StatsReport report = manager.compute(students, exam_name);
    if (report.student_count == 0 || report.subjects.empty()) {
        result.error = "这次考试没有可统计的数据";
        return result;
    }
    return write_text("stats", "statistics",
                      statistics_report(sys, class_id, exam_name), ".txt");
}

ExportResult DataExporter::export_logs(const std::vector<log_entry>& entries,
                                       const std::string& title) const {
    ExportResult result;
    if (entries.empty()) {
        result.error = "没有可导出的日志";
        return result;
    }
    return write_text("logs", "logs", log_report(entries, title), ".txt");
}

ExportResult DataExporter::write_student_template() const {
    std::ostringstream out;
    out << "学号,姓名,性别,年级,班级,电话,初始密码\r\n";
    out << "# 7 列格式：学号,姓名,性别,年级,班级,电话,初始密码\r\n";
    out << "# 也支持 3 列：学号,姓名,班级；此时性别/年级/电话为空\r\n";
    out << "# 初始密码留空或使用 3/6 列格式时，默认密码为 " 
        << DataImporter::default_student_password() << "\r\n";
    out << "# 密码要求：" << PasswordPolicy::description() << "\r\n";
    out << "# 班级必须先在系统中存在；以 # 开头的行会被忽略\r\n";
    return write_text("templates", "students_template", out.str(), ".csv");
}

ExportResult DataExporter::write_teacher_template() const {
    std::ostringstream out;
    out << "工号,姓名,初始密码,任教科目,任教班级\r\n";
    out << "# 5 列格式：工号,姓名,初始密码,任教科目,任教班级\r\n";
    out << "# 也支持 3 列（工号,姓名,初始密码）或 4 列（再加任教科目）\r\n";
    out << "# 任教科目 / 任教班级有多个时用 / 分隔，如 语文/数学、C1/C2\r\n";
    out << "# 初始密码留空时默认密码为 " << DataImporter::default_teacher_password() << "\r\n";
    out << "# 密码要求：" << PasswordPolicy::description() << "\r\n";
    out << "# 任教班级必须是已存在的班级编号；工号不能重复；以 # 开头的行会被忽略\r\n";
    return write_text("templates", "teachers_template", out.str(), ".csv");
}

ExportResult DataExporter::write_score_template() const {
    std::ostringstream out;
    out << "学号,考试名称,考试日期,科目,成绩\r\n";
    out << "# 5 列格式：学号,考试名称,考试日期,科目,成绩\r\n";
    out << "# 也支持 4 列：学号,考试名称,科目,成绩；日期留空 = 当天\r\n";
    out << "# 考试日期可留空；成绩范围 0~100\r\n";
    out << "# 学号必须已存在；同一文件内（学号,考试,科目）不能重复\r\n";
    out << "# 以 # 开头的行会被忽略\r\n";
    return write_text("templates", "scores_template", out.str(), ".csv");
}

} // namespace extra
