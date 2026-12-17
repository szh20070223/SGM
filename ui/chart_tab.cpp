#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "chart_widgets.h"
#include "ranking.h"
#include "tabs.h"

ScoreChartTab::ScoreChartTab(GradeSystem& sys, const std::string& teacher_id, bool admin_mode,
                             QWidget* parent)
    : RefreshableTab(parent), sys_(sys), teacher_id_(teacher_id), admin_mode_(admin_mode) {
    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(QStringLiteral("班级：")));
    class_combo_ = new QComboBox(this);
    top->addWidget(class_combo_);
    top->addWidget(new QLabel(QStringLiteral("考试：")));
    exam_combo_ = new QComboBox(this);
    top->addWidget(exam_combo_);
    top->addWidget(new QLabel(QStringLiteral("科目：")));
    subject_combo_ = new QComboBox(this);
    top->addWidget(subject_combo_);
    top->addStretch();

    summary_ = new QLabel(this);
    summary_->setWordWrap(true);
    bar_ = new BarChartWidget(this);
    pie_ = new PieChartWidget(this);
    hist_ = new BarChartWidget(this);

    auto* charts_top = new QHBoxLayout;
    charts_top->addWidget(bar_, 1);
    charts_top->addWidget(pie_, 1);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(summary_);
    layout->addLayout(charts_top, 1);
    layout->addWidget(hist_, 1);

    connect(class_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) {
                reload_exams();
                reload_subjects();
                recompute();
            });
    connect(exam_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) {
                reload_subjects();
                recompute();
            });
    connect(subject_combo_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { recompute(); });
    refresh();
}

void ScoreChartTab::refresh() {
    const std::string keep = combo_key(class_combo_);
    {
        QSignalBlocker blocker(class_combo_);
        class_combo_->clear();
        if (admin_mode_) {
            class_combo_->addItem(QStringLiteral("全校"), QString());
            for (const auto& c : sys_.classes())
                class_combo_->addItem(qs(class_label(sys_, c.class_id)), qs(c.class_id));
        } else {
            const Teacher* t = sys_.find_teacher(teacher_id_);
            if (t != nullptr) {
                for (const auto& cid : classes_for_teacher(sys_, *t))
                    class_combo_->addItem(qs(class_label(sys_, cid)), qs(cid));
            }
        }
        const int idx = class_combo_->findData(qs(keep));
        class_combo_->setCurrentIndex(idx >= 0 ? idx
                                               : (class_combo_->count() > 0 ? 0 : -1));
    }
    reload_exams();
    reload_subjects();
    recompute();
}

void ScoreChartTab::reload_exams() {
    const std::string keep = combo_key(exam_combo_);
    const std::vector<Student*> sts = students_in_class(sys_, combo_key(class_combo_));
    QSignalBlocker blocker(exam_combo_);
    exam_combo_->clear();
    for (const auto& name : collect_exam_names(sts))
        exam_combo_->addItem(qs(name), qs(name));
    const int idx = exam_combo_->findData(qs(keep));
    exam_combo_->setCurrentIndex(idx >= 0 ? idx
                                          : (exam_combo_->count() > 0 ? 0 : -1));
}

void ScoreChartTab::reload_subjects() {
    const std::string keep = combo_key(subject_combo_);
    const std::vector<Student*> sts = students_in_class(sys_, combo_key(class_combo_));
    const std::string exam = combo_key(exam_combo_);
    QSignalBlocker blocker(subject_combo_);
    subject_combo_->clear();
    subject_combo_->addItem(QStringLiteral("全部科目"), QString());
    for (const auto& subject : subjects_in_exam(sts, exam))
        subject_combo_->addItem(qs(subject), qs(subject));
    const int idx = subject_combo_->findData(qs(keep));
    subject_combo_->setCurrentIndex(idx >= 0 ? idx : 0);
}

void ScoreChartTab::recompute() {
    const std::string cid = combo_key(class_combo_);
    const std::string exam = combo_key(exam_combo_);
    const std::string subject_filter = combo_key(subject_combo_);
    const std::vector<Student*> sts = students_in_class(sys_, cid);

    if (exam.empty()) {
        summary_->setText(QStringLiteral("该范围还没有考试数据。"));
        bar_->set_chart(QStringLiteral("各科平均分"), {}, 100.0);
        pie_->set_chart(QStringLiteral("及格情况"), {});
        hist_->set_chart(QStringLiteral("成绩分布"), {}, 1.0);
        return;
    }

    std::map<std::string, std::vector<double>> by_subject;
    std::vector<double> selected;
    int participants = 0;
    for (Student* s : sts) {
        const exam_record* rec = find_exam(*s, exam);
        if (rec == nullptr) continue;
        ++participants;
        for (const auto& g : rec->grades) {
            by_subject[g.subject].push_back(g.score);
            if (subject_filter.empty() || g.subject == subject_filter)
                selected.push_back(g.score);
        }
    }

    // 1) 各科平均分柱状图
    std::vector<ChartItem> bar_items;
    for (const auto& kv : by_subject) {
        if (kv.second.empty()) continue;
        double sum = 0.0;
        for (double v : kv.second) sum += v;
        const double mean = sum / static_cast<double>(kv.second.size());
        ChartItem item;
        item.label = qs(kv.first);
        item.value = mean;
        item.value_text = qfmt(mean);
        bar_items.push_back(item);
    }
    bar_->set_chart(QStringLiteral("各科平均分"), bar_items, 100.0);

    // 2) 及格情况饼图
    int pass = 0;
    int fail = 0;
    for (double v : selected) {
        if (v >= 60.0) ++pass;
        else ++fail;
    }
    std::vector<ChartItem> pie_items;
    pie_items.push_back({QStringLiteral("及格（≥60）"), static_cast<double>(pass),
                         QString::number(pass) + QStringLiteral(" 条")});
    pie_items.push_back({QStringLiteral("不及格（<60）"), static_cast<double>(fail),
                         QString::number(fail) + QStringLiteral(" 条")});
    pie_->set_chart(QStringLiteral("及格情况"), pie_items);

    // 3) 成绩分布直方图：0~59 / 60~69 / 70~79 / 80~89 / 90~100
    int bins[5] = {0, 0, 0, 0, 0};
    for (double v : selected) {
        if (v < 60.0) ++bins[0];
        else if (v < 70.0) ++bins[1];
        else if (v < 80.0) ++bins[2];
        else if (v < 90.0) ++bins[3];
        else ++bins[4];
    }
    const char* bin_labels[5] = {"0~59", "60~69", "70~79", "80~89", "90~100"};
    std::vector<ChartItem> hist_items;
    int max_bin = 1;
    for (int i = 0; i < 5; ++i) max_bin = std::max(max_bin, bins[i]);
    for (int i = 0; i < 5; ++i) {
        ChartItem item;
        item.label = QString::fromUtf8(bin_labels[i]);
        item.value = static_cast<double>(bins[i]);
        item.value_text = QString::number(bins[i]);
        hist_items.push_back(item);
    }
    hist_->set_chart(subject_filter.empty()
                         ? QStringLiteral("成绩分布（全部科目）")
                         : QStringLiteral("成绩分布：%1").arg(qs(subject_filter)),
                     hist_items, static_cast<double>(max_bin));

    // 汇总文字
    double sum = 0.0;
    double mx = 0.0;
    double mn = 0.0;
    if (!selected.empty()) {
        mx = mn = selected.front();
        for (double v : selected) {
            sum += v;
            mx = std::max(mx, v);
            mn = std::min(mn, v);
        }
    }
    const QString scope = cid.empty() ? QStringLiteral("全校") : qs(class_label(sys_, cid));
    QString msg = QStringLiteral("【%1 · %2】参加考试 %3 人")
                      .arg(scope, qs(exam))
                      .arg(participants);
    if (!subject_filter.empty())
        msg += QStringLiteral(" ｜ 科目：%1").arg(qs(subject_filter));
    if (!selected.empty()) {
        msg += QStringLiteral(" ｜ 成绩条数 %1 ｜ 平均分 %2 ｜ 最高分 %3 ｜ 最低分 %4 ｜ 及格率 %5%")
                   .arg(selected.size())
                   .arg(qfmt(sum / static_cast<double>(selected.size())))
                   .arg(qfmt(mx))
                   .arg(qfmt(mn))
                   .arg(qfmt(pass * 100.0 / static_cast<double>(selected.size())));
    } else {
        msg += QStringLiteral(" ｜ 没有成绩数据");
    }
    summary_->setText(msg);
}
