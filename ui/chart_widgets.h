#ifndef CHART_WIDGETS_H
#define CHART_WIDGETS_H

#include <QString>
#include <QWidget>

#include <vector>

// 一条图表数据：label 是类目名，value 是数值，value_text 非空时用它显示数字
struct ChartItem {
    QString label;
    double value = 0.0;
    QString value_text;
};

// 柱状图 / 直方图（QPainter 自绘，不依赖 QtCharts）
class BarChartWidget : public QWidget {
public:
    explicit BarChartWidget(QWidget* parent = nullptr);
    void set_chart(const QString& title, const std::vector<ChartItem>& items, double max_value);
    QSize sizeHint() const override { return QSize(380, 240); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QString title_;
    std::vector<ChartItem> items_;
    double max_value_ = 1.0;
};

// 饼图（含图例与百分比）
class PieChartWidget : public QWidget {
public:
    explicit PieChartWidget(QWidget* parent = nullptr);
    void set_chart(const QString& title, const std::vector<ChartItem>& items);
    QSize sizeHint() const override { return QSize(340, 240); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QString title_;
    std::vector<ChartItem> items_;
};

#endif // CHART_WIDGETS_H
