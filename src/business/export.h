#ifndef EXPORT_H
#define EXPORT_H
// ============================================================
//  export.h —— 成绩报表导出（B 负责，学生个人 / 教师班级）
//
//  约定：
//  - 输出目录固定为运行目录下的 exports/（不存在时自动创建）
//  - 文件为 UTF-8（带 BOM，Windows 记事本打开不乱码）
//  - 文件名自动带入时间戳，避免重复导出互相覆盖
// ============================================================

#include <string>

#include "GradeSystem.h"
#include "model.h"

// 导出某个学生的成绩报表。
//   exam_filter    为空 = 全部考试；否则只导出该次考试
//   subject_filter 为空 = 全部科目；否则只导出该科目
// 成功返回 true，out_path 为生成的文件路径；失败返回 false。
bool export_student_report(const Student& stu,
                           const std::string& exam_filter,
                           const std::string& subject_filter,
                           std::string& out_path);

// 导出某个班的综合报表（学生信息 + 成绩单 + 排名 + 统计）。
//   exam_name 不能为空（调用方先让用户选好考试）。
bool export_class_report(const GradeSystem& sys,
                         const std::string& class_id,
                         const std::string& exam_name,
                         std::string& out_path);

#endif // EXPORT_H
