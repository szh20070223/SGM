#ifndef UI_COMMON_H
#define UI_COMMON_H

#include <QComboBox>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QString>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QWidget>

#include <initializer_list>
#include <string>
#include <vector>

#include "GradeSystem.h"
#include "biz_common.h"

// ---------- 小工具 ----------
inline QString qs(const std::string& s) { return QString::fromStdString(s); }
inline std::string ss(const QString& s) { return s.toStdString(); }

// 数字统一保留 1 位小数
inline QString qfmt(double v) { return QString::number(v, 'f', 1); }

// 下拉框当前选中项存的值（addItem(text, data) 里的 data）
inline std::string combo_key(const QComboBox* c) {
    if (c == nullptr || c->currentIndex() < 0) return {};
    return c->currentData().toString().toStdString();
}

// 所有标签页的基类：切到该页 / 数据改完后调用 refresh() 重新读 GradeSystem
class RefreshableTab : public QWidget {
public:
    explicit RefreshableTab(QWidget* parent = nullptr) : QWidget(parent) {}
    virtual void refresh() = 0;
};

// 只读表格（选中整行、不可编辑、最后列自动拉伸）
inline QTableWidget* make_table(std::initializer_list<const char*> headers, QWidget* parent) {
    auto* t = new QTableWidget(parent);
    t->setColumnCount(static_cast<int>(headers.size()));
    QStringList labels;
    for (const char* h : headers) labels << QString::fromUtf8(h);
    t->setHorizontalHeaderLabels(labels);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->verticalHeader()->setVisible(false);
    t->horizontalHeader()->setStretchLastSection(true);
    return t;
}

inline void set_cell(QTableWidget* t, int row, int col, const QString& text) {
    t->setItem(row, col, new QTableWidgetItem(text));
}

// 当前选中行（没有选中返回 -1）
inline int selected_row(const QTableWidget* t) {
    if (t == nullptr || t->selectionModel() == nullptr) return -1;
    const auto rows = t->selectionModel()->selectedRows();
    return rows.isEmpty() ? -1 : rows.first().row();
}

// 下拉框里填班级列表（保留原先选中的项）；teacher 为空时填全部班级
inline void fill_class_combo(QComboBox* combo, GradeSystem& sys, const Teacher* teacher) {
    const std::string keep = combo_key(combo);
    QSignalBlocker blocker(combo);
    combo->clear();
    if (teacher != nullptr) {
        for (const auto& cid : classes_for_teacher(sys, *teacher))
            combo->addItem(qs(class_label(sys, cid)), qs(cid));
    } else {
        for (const auto& c : sys.classes())
            combo->addItem(qs(class_label(sys, c.class_id)), qs(c.class_id));
    }
    const int idx = combo->findData(qs(keep));
    if (idx >= 0) combo->setCurrentIndex(idx);
    else if (combo->count() > 0) combo->setCurrentIndex(0);
}

// 把"逗号 / 空白分隔"的文本解析成列表（去空白、丢空项、去重）
inline std::vector<std::string> parse_list(const QString& text) {
    std::vector<std::string> out;
    const QString normalized = text.trimmed();
    if (normalized.isEmpty()) return out;
    const QStringList parts = normalized.split(
        QRegularExpression(QStringLiteral("[,，;；\\s]+")), Qt::SkipEmptyParts);
    for (const QString& p : parts) {
        const std::string s = p.trimmed().toStdString();
        if (s.empty()) continue;
        bool exists = false;
        for (const auto& x : out) if (x == s) { exists = true; break; }
        if (!exists) out.push_back(s);
    }
    return out;
}

#endif // UI_COMMON_H
