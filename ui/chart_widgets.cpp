#include "chart_widgets.h"

#include <QColor>
#include <QFont>
#include <QFontMetrics>
#include <QPainter>
#include <QPalette>
#include <QSizePolicy>

#include <algorithm>
#include <cstddef>

namespace {

const QColor kPalette[] = {
    QColor(0x4e, 0x79, 0xa7), QColor(0xf2, 0x8e, 0x2b), QColor(0xe1, 0x57, 0x59),
    QColor(0x76, 0xb7, 0xb2), QColor(0x59, 0xa1, 0x4f), QColor(0xed, 0xc9, 0x48),
    QColor(0xb0, 0x7a, 0xa1), QColor(0xff, 0x9d, 0xa7), QColor(0x9c, 0x75, 0x5f),
    QColor(0x9e, 0x9e, 0x9e)
};
constexpr int kPaletteCount = static_cast<int>(sizeof(kPalette) / sizeof(kPalette[0]));

QString value_text_for(const ChartItem& item) {
    return item.value_text.isEmpty() ? QString::number(item.value, 'g', 5) : item.value_text;
}

void draw_empty(QPainter& p, const QRect& area) {
    p.setPen(QColor(0x80, 0x80, 0x80));
    p.setFont(QFont());
    p.drawText(area, Qt::AlignCenter, QStringLiteral("（无数据）"));
}

} // namespace

BarChartWidget::BarChartWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(300, 200);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void BarChartWidget::set_chart(const QString& title, const std::vector<ChartItem>& items,
                               double max_value) {
    title_ = title;
    items_ = items;
    max_value_ = max_value > 0.0 ? max_value : 1.0;
    update();
}

void BarChartWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), palette().color(QPalette::Base));

    QFont titleFont = font();
    titleFont.setBold(true);
    p.setFont(titleFont);
    p.setPen(QColor(0x22, 0x22, 0x22));
    p.drawText(QRect(8, 6, width() - 16, 26), Qt::AlignHCenter | Qt::AlignVCenter, title_);

    const int left = 54, right = 16, top = 40, bottom = 34;
    const QRect plot(left, top, std::max(10, width() - left - right),
                     std::max(10, height() - top - bottom));

    QFont small = font();
    small.setBold(false);
    small.setPointSize(std::max(7, small.pointSize() - 1));
    p.setFont(small);

    const int ticks = 4;
    for (int i = 0; i <= ticks; ++i) {
        const double v = max_value_ * i / ticks;
        const int y = plot.bottom() - static_cast<int>(plot.height() * i / ticks);
        p.setPen(QColor(0xe0, 0xe0, 0xe0));
        p.drawLine(plot.left(), y, plot.right(), y);
        p.setPen(QColor(0x60, 0x60, 0x60));
        p.drawText(QRect(0, y - 8, left - 8, 16), Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(v, 'f', v >= 10 ? 0 : 1));
    }
    p.setPen(QColor(0x99, 0x99, 0x99));
    p.drawLine(plot.bottomLeft(), plot.bottomRight());
    p.drawLine(plot.bottomLeft(), plot.topLeft());

    if (items_.empty()) {
        draw_empty(p, plot);
        return;
    }

    const int n = static_cast<int>(items_.size());
    const double slot = static_cast<double>(plot.width()) / n;
    const double bar_w = std::min(64.0, std::max(6.0, slot * 0.55));

    p.setFont(small);
    for (int i = 0; i < n; ++i) {
        const ChartItem& it = items_[static_cast<std::size_t>(i)];
        const double ratio = std::min(1.0, std::max(0.0, it.value / max_value_));
        const int bar_h = static_cast<int>(plot.height() * ratio);
        const double cx = plot.left() + slot * (i + 0.5);
        const int x = static_cast<int>(cx - bar_w / 2.0);
        const int y = plot.bottom() - bar_h;

        p.setPen(Qt::NoPen);
        p.setBrush(kPalette[i % kPaletteCount]);
        p.drawRoundedRect(QRectF(x, y, bar_w, bar_h), 3, 3);

        p.setPen(QColor(0x33, 0x33, 0x33));
        p.drawText(QRectF(x - 14, y - 20, bar_w + 28, 18),
                   Qt::AlignHCenter | Qt::AlignVCenter, value_text_for(it));

        const QRectF label_rect(cx - slot / 2.0, plot.bottom() + 4, slot, bottom - 6);
        p.setPen(QColor(0x44, 0x44, 0x44));
        const QString label = p.fontMetrics().elidedText(
            it.label, Qt::ElideRight, static_cast<int>(std::max(10.0, slot - 2)));
        p.drawText(label_rect, Qt::AlignHCenter | Qt::AlignTop, label);
    }
}

PieChartWidget::PieChartWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(300, 200);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void PieChartWidget::set_chart(const QString& title, const std::vector<ChartItem>& items) {
    title_ = title;
    items_ = items;
    update();
}

void PieChartWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), palette().color(QPalette::Base));

    QFont titleFont = font();
    titleFont.setBold(true);
    p.setFont(titleFont);
    p.setPen(QColor(0x22, 0x22, 0x22));
    p.drawText(QRect(8, 6, width() - 16, 26), Qt::AlignHCenter | Qt::AlignVCenter, title_);

    double total = 0.0;
    for (const auto& it : items_) total += it.value;
    const QRect area(12, 40, width() - 24, height() - 48);
    if (items_.empty() || total <= 0.0) {
        draw_empty(p, area);
        return;
    }

    QFont small = font();
    small.setBold(false);
    small.setPointSize(std::max(7, small.pointSize() - 1));
    p.setFont(small);

    const int legend_w = std::min(180, std::max(110, area.width() / 2));
    const QRect pie_area(area.left(), area.top(), area.width() - legend_w - 12, area.height());
    const int diameter = std::max(20, std::min(pie_area.width(), pie_area.height()) - 8);
    const QRect pie_rect(pie_area.left() + (pie_area.width() - diameter) / 2,
                         pie_area.top() + (pie_area.height() - diameter) / 2,
                         diameter, diameter);

    double start = 90.0 * 16.0;      // Qt 的角度单位是 1/16 度，12 点钟方向开始
    for (std::size_t i = 0; i < items_.size(); ++i) {
        const double frac = items_[i].value / total;
        if (frac <= 0.0) continue;
        const int span = static_cast<int>(-360.0 * 16.0 * frac);
        p.setPen(QColor(0xff, 0xff, 0xff));
        p.setBrush(kPalette[i % kPaletteCount]);
        p.drawPie(pie_rect, static_cast<int>(start), span);
        start += span;
    }

    int ly = area.top() + 8;
    for (std::size_t i = 0; i < items_.size(); ++i) {
        const double pct = items_[i].value / total * 100.0;
        const QRect sw(area.left() + area.width() - legend_w, ly + 4, 12, 12);
        p.setPen(Qt::NoPen);
        p.setBrush(kPalette[i % kPaletteCount]);
        p.drawRect(sw);
        p.setPen(QColor(0x33, 0x33, 0x33));
        const QString text = items_[i].label + QStringLiteral("  ") + value_text_for(items_[i]) +
                             QStringLiteral("（%1%）").arg(QString::number(pct, 'f', 1));
        p.drawText(QRect(sw.right() + 6, ly, legend_w - 24, 20),
                   Qt::AlignLeft | Qt::AlignVCenter, text);
        ly += 22;
    }
}
