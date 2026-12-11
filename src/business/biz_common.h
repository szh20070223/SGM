#ifndef BIZ_COMMON_H
#define BIZ_COMMON_H
// ============================================================
//  biz_common.h —— 业务层共用的小查询（B 负责）
//
//  说明：A 的 GradeSystem 目前没有“班级 / 科目”的增删接口，
//  所以这里全部从实际数据（学生）里反推，保证菜单在数据不全时也不崩。
// ============================================================

#include <string>
#include <vector>

#include "GradeSystem.h"
#include "model.h"
#include "ranking.h"

// 数据里出现过的班级 id（按首次出现顺序，去重）
std::vector<std::string> class_ids_of(const GradeSystem& sys);

// 某个老师能操作的班级：
//   - teach_class_ids 非空 -> 直接用它
//   - 为空（还没配置）      -> 放开为该老师的全部班级；再没有就返回空
std::vector<std::string> classes_for_teacher(const GradeSystem& sys, const Teacher& t);

// 某班全部学生；class_id 为空时返回全校学生
std::vector<Student*> students_in_class(const GradeSystem& sys, const std::string& class_id);

// 班级显示名：能在 sys.classes() 里找到就叫“班级名”，否则退回 id
std::string class_label(const GradeSystem& sys, const std::string& class_id);

// 这批学生在某次考试里出现过的科目（去重）
std::vector<std::string> subjects_in_exam(const std::vector<Student*>& students,
                                          const std::string& exam_name);

// 把 sys 里登记的公共科目与给定列表合并去重
std::vector<std::string> merge_subjects(const std::vector<std::string>& sys_subjects,
                                        const std::vector<std::string>& extra);

// 打印排名表（学生端/教师端共用）
// highlight 不为空时，会在该学生那一行加 “>>” 和 “← 我” 标记
void print_rank_table(const std::vector<RankEntry>& ranks, const Student* highlight);

#endif // BIZ_COMMON_H
