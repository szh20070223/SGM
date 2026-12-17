#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

#include <set>

#include "export.h"
#include "ranking.h"
#include "stats.h"
#include "tabs.h"

// ============================================================
//  学生端：个人信息
// ============================================================
StudentInfoTab::StudentInfoTab(GradeSystem& sys, const std::string& stu_id,
                               QWidget* parent)
    : RefreshableTab(parent), sys_(sys), stu_id_(stu_id) {
    auto* form = new QFormLayout;
    const char* names[] = {"学号", "姓名", "性别", "年级", "班级", "电话", "状态", "最近登录"};
    for (int i = 0; i < 8; ++i) {
        value_[i] = new QLabel(QStringLiteral("—"), this);
        form->addRow(QString::fromUtf8(names[i]), value_[i]);
    }
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addStretch();
    refresh();
}

void StudentInfoTab::refresh() {
    const Student* s = sys_.find_student(stu_id_);
    if (s == nullptr) return;
    value_[0]->setText(qs(s->acc.id));
    value_[1]->setText(qs(s->acc.name));
    value_[2]->setText(s->gender.empty() ? QStringLiteral("（未填）") : qs(s->gender));
    value_[3]->setText(s->grade.empty() ? QStringLiteral("（未填）") : qs(s->grade));
    value_[4]->setText(s->class_id.empty() ? QStringLiteral("（未分班）")
                                           : qs(class_label(sys_, s->class_id)));
    value_[5]->setText(s->phone.empty() ? QStringLiteral("（未填）") : qs(s->phone));
    value_[6]->setText(s->acc.disabled ? QStringLiteral("已禁用") : QStringLiteral("正常"));
    value_[7]->setText(s->acc.login_history.empty() ? QStringLiteral("—")
                                                    : qs(s->acc.login_history.back()));
}

// ============================================================
//  学生端：成绩（平均分 / 绩点）
// ============================================================
StudentScoresTab::StudentScoresTab(GradeSystem& sys, const std::string& stu_id,
                                   QWidget* parent)
    : RefreshableTab(parent), sys_(sys), stu_id_(stu_id) {
    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(QStringLiteral("考试：")));
    exam_combo_ = new QComboBox(this);
    top->addWidget(exam_combo_);
    top->addStretch();

    summary_ = new QLabel(this);
    table_ = make_table({"考试", "科目", "分数", "绩点"}, this);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(summary_);
    layout->addWidget(table_, 1);

    connect(exam_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { recompute(); });
    refresh();
}

void StudentScoresTab::refresh() {
    const Student* s = sys_.find_student(stu_id_);
    if (s == nullptr) return;
    const std::string keep = combo_key(exam_combo_);
    QSignalBlocker blocker(exam_combo_);
    exam_combo_->clear();
    exam_combo_->addItem(QStringLiteral("全部考试"), QString());
    for (const auto& e : s->grades)
        exam_combo_->addItem(qs(e.exam_name), qs(e.exam_name));
    const int idx = exam_combo_->findData(qs(keep));
    exam_combo_->setCurrentIndex(idx >= 0 ? idx : 0);
    recompute();
}

void StudentScoresTab::recompute() {
    const Student* s = sys_.find_student(stu_id_);
    if (s == nullptr) {
        table_->setRowCount(0);
        return;
    }
    const std::string exam = combo_key(exam_combo_);
    table_->setRowCount(0);
    int row = 0;
    for (const auto& e : s->grades) {
        if (!exam.empty() && e.exam_name != exam) continue;
        for (const auto& g : e.grades) {
            table_->insertRow(row);
            set_cell(table_, row, 0, qs(e.exam_name));
            set_cell(table_, row, 1, qs(g.subject));
            set_cell(table_, row, 2, qfmt(g.score));
            set_cell(table_, row, 3, qfmt(grade_point(g.score)));
            ++row;
        }
    }
    if (exam.empty()) {
        summary_->setText(QStringLiteral("总平均绩点（4.0 制）：%1")
                              .arg(qfmt(gpa_overall(*s))));
    } else {
        summary_->setText(QStringLiteral("%1 ｜ 总分 %2 ｜ 平均分 %3 ｜ 本场平均绩点 %4")
                              .arg(qs(exam), qfmt(total_score(*s, exam)),
                                   qfmt(average_score(*s, exam)),
                                   qfmt(gpa_for_exam(*s, exam))));
    }
}

// ============================================================
//  学生端：登录记录
// ============================================================
StudentLoginTab::StudentLoginTab(GradeSystem& sys, const std::string& stu_id,
                                 QWidget* parent)
    : RefreshableTab(parent), sys_(sys), stu_id_(stu_id) {
    list_ = new QListWidget(this);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(QStringLiteral("登录记录（最新在前，最多保留 50 条）"), this));
    layout->addWidget(list_, 1);
    refresh();
}

void StudentLoginTab::refresh() {
    list_->clear();
    const Student* s = sys_.find_student(stu_id_);
    if (s == nullptr) return;
    for (auto it = s->acc.login_history.rbegin(); it != s->acc.login_history.rend(); ++it)
        list_->addItem(qs(*it));
    if (list_->count() == 0) list_->addItem(QStringLiteral("（暂无登录记录）"));
}

// ============================================================
//  学生端：导出个人成绩报表
// ============================================================
StudentExportTab::StudentExportTab(GradeSystem& sys, const std::string& stu_id,
                                   QWidget* parent)
    : RefreshableTab(parent), sys_(sys), stu_id_(stu_id) {
    auto* form = new QFormLayout;
    exam_combo_ = new QComboBox(this);
    subject_combo_ = new QComboBox(this);
    form->addRow(QStringLiteral("考试范围"), exam_combo_);
    form->addRow(QStringLiteral("科目范围"), subject_combo_);

    auto* button = new QPushButton(QStringLiteral("导出报表到 exports/"), this);
    result_ = new QLabel(this);
    result_->setWordWrap(true);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(button);
    layout->addWidget(result_);
    layout->addStretch();

    connect(button, &QPushButton::clicked, this, [this] {
        const Student* s = sys_.find_student(stu_id_);
        if (s == nullptr) {
            result_->setText(QStringLiteral("学生不存在"));
            return;
        }
        std::string path;
        if (export_student_report(*s, combo_key(exam_combo_), combo_key(subject_combo_), path)) {
            result_->setText(QStringLiteral("导出成功：%1").arg(qs(path)));
            sys_.append_log(stu_id_, "学生", "export_scores", "导出个人成绩报表：" + path);
            sys_.save();
        } else {
            result_->setText(QStringLiteral("导出失败：没有可导出的数据，或文件无法创建。"));
        }
    });
    refresh();
}

void StudentExportTab::refresh() {
    const Student* s = sys_.find_student(stu_id_);
    if (s == nullptr) return;
    {
        QSignalBlocker blocker(exam_combo_);
        exam_combo_->clear();
        exam_combo_->addItem(QStringLiteral("全部考试"), QString());
        for (const auto& e : s->grades)
            exam_combo_->addItem(qs(e.exam_name), qs(e.exam_name));
    }
    {
        const std::string keep = combo_key(subject_combo_);
        std::set<std::string> subjects;
        for (const auto& e : s->grades)
            for (const auto& g : e.grades) subjects.insert(g.subject);
        QSignalBlocker blocker(subject_combo_);
        subject_combo_->clear();
        subject_combo_->addItem(QStringLiteral("全部科目"), QString());
        for (const auto& subj : subjects)
            subject_combo_->addItem(qs(subj), qs(subj));
        const int idx = subject_combo_->findData(qs(keep));
        subject_combo_->setCurrentIndex(idx >= 0 ? idx : 0);
    }
}
