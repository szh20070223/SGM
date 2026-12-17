#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <vector>

#include "export.h"
#include "extra/import_export.h"
#include "ranking.h"
#include "stats.h"
#include "tabs.h"

namespace {

void show_msg(QLabel* label, const QString& text) { label->setText(text); }

void fill_exam_combo(QComboBox* combo, GradeSystem& sys, const std::string& class_id) {
    const std::string keep = combo->currentText().toStdString();
    QSignalBlocker blocker(combo);
    combo->clear();
    const std::vector<Student*> sts = students_in_class(sys, class_id);
    for (const auto& name : collect_exam_names(sts))
        combo->addItem(qs(name), qs(name));
    const int idx = combo->findData(qs(keep));
    if (idx >= 0) combo->setCurrentIndex(idx);
    else if (combo->count() > 0) combo->setCurrentIndex(0);
    else if (combo->isEditable()) combo->setCurrentText(qs(keep));
}

} // namespace

// ============================================================
//  教师端：我的班级与学生
// ============================================================
TeacherClassesTab::TeacherClassesTab(GradeSystem& sys, const std::string& teacher_id,
                                     QWidget* parent)
    : RefreshableTab(parent), sys_(sys), teacher_id_(teacher_id) {
    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(QStringLiteral("班级：")));
    class_combo_ = new QComboBox(this);
    top->addWidget(class_combo_);
    top->addStretch();

    table_ = make_table({"学号", "姓名", "性别", "年级", "电话", "考试数"}, this);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(table_, 1);

    connect(class_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { reload(); });
    refresh();
}

void TeacherClassesTab::refresh() {
    const Teacher* t = sys_.find_teacher(teacher_id_);
    if (t == nullptr) return;
    fill_class_combo(class_combo_, sys_, t);
    reload();
}

void TeacherClassesTab::reload() {
    table_->setRowCount(0);
    const std::string cid = combo_key(class_combo_);
    if (cid.empty()) return;
    const std::vector<Student*> sts = students_in_class(sys_, cid);
    table_->setRowCount(static_cast<int>(sts.size()));
    for (int i = 0; i < static_cast<int>(sts.size()); ++i) {
        const Student* s = sts[static_cast<std::size_t>(i)];
        set_cell(table_, i, 0, qs(s->acc.id));
        set_cell(table_, i, 1, qs(s->acc.name));
        set_cell(table_, i, 2, s->gender.empty() ? QStringLiteral("-") : qs(s->gender));
        set_cell(table_, i, 3, s->grade.empty() ? QStringLiteral("-") : qs(s->grade));
        set_cell(table_, i, 4, s->phone.empty() ? QStringLiteral("-") : qs(s->phone));
        set_cell(table_, i, 5, QString::number(s->grades.size()));
    }
}

// ============================================================
//  教师端：检索 / 编辑学生资料
// ============================================================
TeacherSearchTab::TeacherSearchTab(GradeSystem& sys, const std::string& teacher_id,
                                   QWidget* parent)
    : RefreshableTab(parent), sys_(sys), teacher_id_(teacher_id) {
    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(QStringLiteral("班级：")));
    class_combo_ = new QComboBox(this);
    top->addWidget(class_combo_);
    top->addWidget(new QLabel(QStringLiteral("关键字：")));
    keyword_ = new QLineEdit(this);
    keyword_->setPlaceholderText(QStringLiteral("学号或姓名的部分内容，留空=全部"));
    top->addWidget(keyword_, 1);
    auto* search_btn = new QPushButton(QStringLiteral("检索"), this);
    top->addWidget(search_btn);

    table_ = make_table({"学号", "姓名", "性别", "年级", "电话"}, this);

    auto* form = new QFormLayout;
    name_ = new QLineEdit(this);
    gender_ = new QLineEdit(this);
    grade_ = new QLineEdit(this);
    phone_ = new QLineEdit(this);
    form->addRow(QStringLiteral("姓名"), name_);
    form->addRow(QStringLiteral("性别"), gender_);
    form->addRow(QStringLiteral("年级"), grade_);
    form->addRow(QStringLiteral("电话"), phone_);

    auto* save_btn = new QPushButton(QStringLiteral("保存资料"), this);
    message_ = new QLabel(this);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(table_, 1);
    layout->addLayout(form);
    auto* bottom = new QHBoxLayout;
    bottom->addWidget(save_btn);
    bottom->addWidget(message_);
    bottom->addStretch();
    layout->addLayout(bottom);

    connect(class_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { search(); });
    connect(search_btn, &QPushButton::clicked, this, [this] { search(); });
    connect(keyword_, &QLineEdit::returnPressed, this, [this] { search(); });
    connect(table_, &QTableWidget::itemSelectionChanged, this, [this] { load_selected(); });
    connect(save_btn, &QPushButton::clicked, this, [this] { save(); });
    refresh();
}

void TeacherSearchTab::refresh() {
    const Teacher* t = sys_.find_teacher(teacher_id_);
    if (t == nullptr) return;
    fill_class_combo(class_combo_, sys_, t);
    search();
}

void TeacherSearchTab::search() {
    table_->setRowCount(0);
    matched_ids_.clear();
    const std::string cid = combo_key(class_combo_);
    const QString keyword = keyword_->text().trimmed();
    const std::vector<Student*> sts = students_in_class(sys_, cid);
    for (Student* s : sts) {
        if (!keyword.isEmpty() &&
            !qs(s->acc.id).contains(keyword, Qt::CaseInsensitive) &&
            !qs(s->acc.name).contains(keyword, Qt::CaseInsensitive))
            continue;
        const int row = table_->rowCount();
        table_->insertRow(row);
        set_cell(table_, row, 0, qs(s->acc.id));
        set_cell(table_, row, 1, qs(s->acc.name));
        set_cell(table_, row, 2, s->gender.empty() ? QStringLiteral("-") : qs(s->gender));
        set_cell(table_, row, 3, s->grade.empty() ? QStringLiteral("-") : qs(s->grade));
        set_cell(table_, row, 4, s->phone.empty() ? QStringLiteral("-") : qs(s->phone));
        matched_ids_.push_back(s->acc.id);
    }
    if (table_->rowCount() > 0) table_->selectRow(0);
    else {
        name_->clear();
        gender_->clear();
        grade_->clear();
        phone_->clear();
    }
    show_msg(message_, QStringLiteral("匹配到 %1 人").arg(matched_ids_.size()));
}

void TeacherSearchTab::load_selected() {
    const int row = selected_row(table_);
    if (row < 0 || row >= static_cast<int>(matched_ids_.size())) return;
    const Student* s = sys_.find_student(matched_ids_[static_cast<std::size_t>(row)]);
    if (s == nullptr) return;
    name_->setText(qs(s->acc.name));
    gender_->setText(qs(s->gender));
    grade_->setText(qs(s->grade));
    phone_->setText(qs(s->phone));
}

void TeacherSearchTab::save() {
    const int row = selected_row(table_);
    if (row < 0 || row >= static_cast<int>(matched_ids_.size())) {
        show_msg(message_, QStringLiteral("请先选择要编辑的学生"));
        return;
    }
    const std::string id = matched_ids_[static_cast<std::size_t>(row)];
    // 先记日志，再调写方法：日志随 update_student_profile 内部的 save() 一起落盘
    sys_.append_log(teacher_id_, "教师", "edit_student", "修改学生资料: " + id);
    if (sys_.update_student_profile(id, ss(name_->text()), ss(gender_->text()),
                                    ss(grade_->text()), ss(phone_->text()))) {
        refresh();
        show_msg(message_, QStringLiteral("资料已保存。"));
    } else {
        show_msg(message_, QStringLiteral("保存失败：学生不存在或资料不合法。"));
    }
}

// ============================================================
//  教师端：录入 / 修改成绩
// ============================================================
TeacherScoreTab::TeacherScoreTab(GradeSystem& sys, const std::string& teacher_id,
                                 QWidget* parent)
    : RefreshableTab(parent), sys_(sys), teacher_id_(teacher_id) {
    auto* form = new QFormLayout;
    class_combo_ = new QComboBox(this);
    stu_combo_ = new QComboBox(this);
    exam_combo_ = new QComboBox(this);
    exam_combo_->setEditable(true);
    subject_combo_ = new QComboBox(this);
    subject_combo_->setEditable(true);
    score_ = new QDoubleSpinBox(this);
    score_->setRange(0.0, 100.0);
    score_->setDecimals(1);
    score_->setSuffix(QStringLiteral(" 分"));
    form->addRow(QStringLiteral("班级"), class_combo_);
    form->addRow(QStringLiteral("学生"), stu_combo_);
    form->addRow(QStringLiteral("考试"), exam_combo_);
    form->addRow(QStringLiteral("科目"), subject_combo_);
    form->addRow(QStringLiteral("分数"), score_);

    auto* save_btn = new QPushButton(QStringLiteral("保存成绩"), this);
    message_ = new QLabel(this);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    auto* bottom = new QHBoxLayout;
    bottom->addWidget(save_btn);
    bottom->addWidget(message_);
    bottom->addStretch();
    layout->addLayout(bottom);
    layout->addStretch();

    connect(class_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) {
                reload_students();
                reload_choices();
            });
    connect(save_btn, &QPushButton::clicked, this, [this] { save(); });
    refresh();
}

void TeacherScoreTab::refresh() {
    const Teacher* t = sys_.find_teacher(teacher_id_);
    if (t == nullptr) return;
    fill_class_combo(class_combo_, sys_, t);
    reload_students();
    reload_choices();
}

void TeacherScoreTab::reload_students() {
    const std::string keep = combo_key(stu_combo_);
    const std::vector<Student*> sts = students_in_class(sys_, combo_key(class_combo_));
    QSignalBlocker blocker(stu_combo_);
    stu_combo_->clear();
    for (const Student* s : sts)
        stu_combo_->addItem(qs(s->acc.id) + "  " + qs(s->acc.name), qs(s->acc.id));
    const int idx = stu_combo_->findData(qs(keep));
    if (idx >= 0) stu_combo_->setCurrentIndex(idx);
    else stu_combo_->setCurrentIndex(stu_combo_->count() > 0 ? 0 : -1);
}

void TeacherScoreTab::reload_choices() {
    const Teacher* t = sys_.find_teacher(teacher_id_);
    const std::string cid = combo_key(class_combo_);
    const std::vector<Student*> sts = students_in_class(sys_, cid);

    fill_exam_combo(exam_combo_, sys_, cid);

    // 科目候选：系统公共科目 + 教师任教科目 + 这次考试已有的科目
    const std::string exam = exam_combo_->currentText().toStdString();
    std::vector<std::string> subjects = sys_.subjects();
    if (t != nullptr)
        for (const auto& s : t->subjects)
            if (std::find(subjects.begin(), subjects.end(), s) == subjects.end())
                subjects.push_back(s);
    for (const auto& s : subjects_in_exam(sts, exam))
        if (std::find(subjects.begin(), subjects.end(), s) == subjects.end())
            subjects.push_back(s);

    const std::string keep = subject_combo_->currentText().toStdString();
    QSignalBlocker blocker(subject_combo_);
    subject_combo_->clear();
    for (const auto& s : subjects) subject_combo_->addItem(qs(s), qs(s));
    if (subject_combo_->findText(qs(keep)) >= 0) subject_combo_->setCurrentText(qs(keep));
    else subject_combo_->setCurrentIndex(subject_combo_->count() > 0 ? 0 : -1);
}

void TeacherScoreTab::save() {
    const std::string stu_id = combo_key(stu_combo_);
    const QString exam = exam_combo_->currentText().trimmed();
    const QString subject = subject_combo_->currentText().trimmed();
    if (stu_id.empty()) {
        show_msg(message_, QStringLiteral("请先选择学生"));
        return;
    }
    if (exam.isEmpty() || subject.isEmpty()) {
        show_msg(message_, QStringLiteral("考试名称和科目不能为空"));
        return;
    }
    if (sys_.set_score(stu_id, ss(exam), ss(subject), score_->value())) {
        sys_.append_log(teacher_id_, "教师", "record_score",
                        "录入/修改成绩：" + stu_id + " ｜ " + ss(exam) + " ｜ " + ss(subject) +
                            " = " + qfmt(score_->value()).toStdString());
        sys_.save();
        show_msg(message_, QStringLiteral("已保存：%1 ｜ %2 ｜ %3 = %4")
                              .arg(qs(stu_id), exam, subject, qfmt(score_->value())));
    } else {
        show_msg(message_, QStringLiteral("保存失败（学生不存在或分数不合法）"));
    }
}

// ============================================================
//  教师端：班级成绩统计
// ============================================================
TeacherStatsTab::TeacherStatsTab(GradeSystem& sys, const std::string& teacher_id,
                                 QWidget* parent)
    : RefreshableTab(parent), sys_(sys), teacher_id_(teacher_id) {
    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(QStringLiteral("班级：")));
    class_combo_ = new QComboBox(this);
    top->addWidget(class_combo_);
    top->addWidget(new QLabel(QStringLiteral("考试：")));
    exam_combo_ = new QComboBox(this);
    top->addWidget(exam_combo_);
    top->addStretch();

    info_ = new QLabel(this);
    table_ = make_table({"科目", "人数", "平均", "最高", "最低", "及格", "不及格", "及格率"}, this);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(info_);
    layout->addWidget(table_, 1);

    connect(class_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) {
                reload_exams();
                recompute();
            });
    connect(exam_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { recompute(); });
    refresh();
}

void TeacherStatsTab::refresh() {
    const Teacher* t = sys_.find_teacher(teacher_id_);
    if (t == nullptr) return;
    fill_class_combo(class_combo_, sys_, t);
    reload_exams();
    recompute();
}

void TeacherStatsTab::reload_exams() {
    const std::string keep = combo_key(exam_combo_);
    const std::vector<Student*> sts = students_in_class(sys_, combo_key(class_combo_));
    QSignalBlocker blocker(exam_combo_);
    exam_combo_->clear();
    for (const auto& name : collect_exam_names(sts))
        exam_combo_->addItem(qs(name), qs(name));
    const int idx = exam_combo_->findData(qs(keep));
    if (idx >= 0) exam_combo_->setCurrentIndex(idx);
    else exam_combo_->setCurrentIndex(exam_combo_->count() > 0 ? 0 : -1);
}

void TeacherStatsTab::recompute() {
    table_->setRowCount(0);
    const std::string cid = combo_key(class_combo_);
    const std::string exam = combo_key(exam_combo_);
    const std::vector<Student*> sts = students_in_class(sys_, cid);
    if (sts.empty()) {
        info_->setText(QStringLiteral("该班还没有学生"));
        return;
    }
    if (exam.empty()) {
        info_->setText(QStringLiteral("该班还没有考试数据"));
        return;
    }

    StatsManager sm;
    const StatsReport report = sm.compute(sts, exam);

    table_->setRowCount(static_cast<int>(report.subjects.size()) + 1);
    int row = 0;
    for (const auto& s : report.subjects) {
        set_cell(table_, row, 0, qs(s.subject));
        set_cell(table_, row, 1, QString::number(s.count));
        set_cell(table_, row, 2, qfmt(s.mean));
        set_cell(table_, row, 3, qfmt(s.max_score));
        set_cell(table_, row, 4, qfmt(s.min_score));
        set_cell(table_, row, 5, QString::number(s.pass_count));
        set_cell(table_, row, 6, QString::number(s.fail_count));
        set_cell(table_, row, 7, qfmt(s.pass_rate * 100.0) + QStringLiteral("%"));
        ++row;
    }
    set_cell(table_, row, 0, QStringLiteral("总分"));
    set_cell(table_, row, 1, QString::number(report.student_count));
    set_cell(table_, row, 2, qfmt(report.total_mean));
    set_cell(table_, row, 3, qfmt(report.total_max));
    set_cell(table_, row, 4, qfmt(report.total_min));
    set_cell(table_, row, 5, QString());
    set_cell(table_, row, 6, QString());
    set_cell(table_, row, 7, QString());

    info_->setText(QStringLiteral("【%1 · %2】参加人数 %3，及格线 %4 分")
                       .arg(qs(class_label(sys_, cid)), qs(exam),
                            QString::number(report.student_count),
                            qfmt(StatsManager::pass_line())));
}

// ============================================================
//  教师端：导出班级综合报表
// ============================================================
TeacherExportTab::TeacherExportTab(GradeSystem& sys, const std::string& teacher_id,
                                   QWidget* parent)
    : RefreshableTab(parent), sys_(sys), teacher_id_(teacher_id) {
    auto* form = new QFormLayout;
    class_combo_ = new QComboBox(this);
    exam_combo_ = new QComboBox(this);
    form->addRow(QStringLiteral("班级"), class_combo_);
    form->addRow(QStringLiteral("考试"), exam_combo_);

    auto* button = new QPushButton(QStringLiteral("导出班级报表到 exports/"), this);
    result_ = new QLabel(this);
    result_->setWordWrap(true);

    // 需求书要求教师可分别导出：学生信息、全科成绩单、排名表、统计报表
    auto* extra_row = new QHBoxLayout;
    auto* b_stu = new QPushButton(QStringLiteral("导出学生名单"), this);
    auto* b_scores = new QPushButton(QStringLiteral("导出成绩单"), this);
    auto* b_rank = new QPushButton(QStringLiteral("导出排名表（总分降序）"), this);
    auto* b_stats = new QPushButton(QStringLiteral("导出统计报表"), this);
    extra_row->addWidget(b_stu);
    extra_row->addWidget(b_scores);
    extra_row->addWidget(b_rank);
    extra_row->addWidget(b_stats);
    extra_row->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(button);
    layout->addLayout(extra_row);
    layout->addWidget(result_);
    layout->addStretch();

    connect(class_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { reload_exams(); });
    connect(button, &QPushButton::clicked, this, [this] { do_export(); });
    connect(b_stu, &QPushButton::clicked, this, [this] { export_extra(0); });
    connect(b_scores, &QPushButton::clicked, this, [this] { export_extra(1); });
    connect(b_rank, &QPushButton::clicked, this, [this] { export_extra(2); });
    connect(b_stats, &QPushButton::clicked, this, [this] { export_extra(3); });
    refresh();
}

void TeacherExportTab::refresh() {
    const Teacher* t = sys_.find_teacher(teacher_id_);
    if (t == nullptr) return;
    fill_class_combo(class_combo_, sys_, t);
    reload_exams();
}

void TeacherExportTab::reload_exams() {
    const std::string keep = combo_key(exam_combo_);
    const std::vector<Student*> sts = students_in_class(sys_, combo_key(class_combo_));
    QSignalBlocker blocker(exam_combo_);
    exam_combo_->clear();
    for (const auto& name : collect_exam_names(sts))
        exam_combo_->addItem(qs(name), qs(name));
    const int idx = exam_combo_->findData(qs(keep));
    if (idx >= 0) exam_combo_->setCurrentIndex(idx);
    else exam_combo_->setCurrentIndex(exam_combo_->count() > 0 ? 0 : -1);
}

void TeacherExportTab::do_export() {
    const std::string cid = combo_key(class_combo_);
    const std::string exam = combo_key(exam_combo_);
    const std::vector<Student*> sts = students_in_class(sys_, cid);
    if (sts.empty() || exam.empty()) {
        result_->setText(QStringLiteral("导出失败：该班没有学生或还没有考试数据。"));
        return;
    }
    std::string path;
    if (export_class_report(sys_, cid, exam, path)) {
        result_->setText(QStringLiteral("导出成功：%1").arg(qs(path)));
        sys_.append_log(teacher_id_, "教师", "export_report", "导出班级综合报表：" + path);
        sys_.save();
    } else {
        result_->setText(QStringLiteral("导出失败：没有可写入的数据，或文件无法创建。"));
    }
}

void TeacherExportTab::export_extra(int kind) {
    const std::string cid = combo_key(class_combo_);
    const std::string exam = combo_key(exam_combo_);
    const std::vector<Student*> sts = students_in_class(sys_, cid);
    if (cid.empty() || sts.empty()) {
        result_->setText(QStringLiteral("导出失败：请先选择有学生的班级。"));
        return;
    }
    if (kind != 0 && exam.empty()) {
        result_->setText(QStringLiteral("导出失败：该班还没有考试数据。"));
        return;
    }
    const extra::DataExporter ex;
    extra::ExportResult r;
    const char* action = "";
    const char* what = "";
    switch (kind) {
        case 0:
            r = ex.export_students(sys_, cid);
            action = "export_students";
            what = "学生名单";
            break;
        case 1:
            r = ex.export_scores(sys_, cid, exam);
            action = "export_scores";
            what = "成绩单";
            break;
        case 2:
            r = ex.export_ranking(sys_, cid, exam, extra::RankingKind::Total, "", true);
            action = "export_ranking";
            what = "排名表";
            break;
        default:
            r = ex.export_statistics(sys_, cid, exam);
            action = "export_statistics";
            what = "统计报表";
            break;
    }
    if (r.ok) {
        result_->setText(QStringLiteral("导出成功：%1").arg(qs(r.path)));
        sys_.append_log(teacher_id_, "教师", action,
                        std::string("导出班级") + what + "：" + r.path);
        sys_.save();
    } else {
        result_->setText(QStringLiteral("导出失败：%1").arg(qs(r.error)));
    }
}
