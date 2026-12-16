// ============================================================
//  visualize.cpp —— 控制台 ASCII 图表（C 负责 · extra 层）
// ============================================================
#include "extra/visualize.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <string>

#include "ui.h"

namespace extra {
namespace {

constexpr double kTwoPi = 6.28318530717958647692;

std::string fixed_number(double value, int precision) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(precision) << value;
    return out.str();
}

std::string repeat_char(char ch, int count) {
    if (count <= 0) return {};
    return std::string(static_cast<std::size_t>(count), ch);
}

std::string trim_right_space(std::string text) {
    while (!text.empty() && text.back() == ' ') text.pop_back();
    return text;
}

std::ostream& print_title(std::ostream& out, const std::string& title) {
    if (!title.empty()) out << title << '\n';
    return out;
}

} // namespace

Visualizer::Visualizer() = default;

Visualizer& Visualizer::set_bar_width(int width) {
    bar_width_ = std::max(1, std::min(width, 200));
    return *this;
}

Visualizer& Visualizer::set_bar_char(char ch) {
    if (ch != '\0' && ch != '\n' && ch != '\r') bar_char_ = ch;
    return *this;
}

Visualizer& Visualizer::set_palette(const std::string& chars) {
    std::string cleaned;
    for (char ch : chars) {
        if (ch != ' ' && ch != '\n' && ch != '\r') cleaned += ch;
    }
    if (!cleaned.empty()) palette_ = cleaned;
    return *this;
}

Visualizer& Visualizer::set_precision(int digits) {
    precision_ = std::max(0, std::min(digits, 6));
    return *this;
}

std::string Visualizer::bar_chart(
    const std::vector<std::pair<std::string, double>>& items,
    const std::string& title) const {
    std::ostringstream out;
    print_title(out, title);

    if (items.empty()) {
        out << "  （无数据）\n";
        return out.str();
    }

    double max_value = 0.0;
    std::size_t label_width = 0;
    for (const auto& item : items) {
        if (std::isfinite(item.second)) max_value = std::max(max_value, item.second);
        label_width = std::max(label_width, disp_width(item.first));
    }
    if (max_value <= 0.0) max_value = 1.0;

    for (const auto& item : items) {
        const double value = std::isfinite(item.second) ? item.second : 0.0;
        int length = 0;
        if (value > 0.0) {
            length = static_cast<int>(std::lround(value / max_value * bar_width_));
            length = std::max(1, std::min(length, bar_width_));
        }
        out << "  " << pad_right(item.first, label_width) << " |"
            << repeat_char(bar_char_, length) << ' '
            << pad_left(fixed_number(value, precision_), 8) << '\n';
    }
    return out.str();
}

std::string Visualizer::pie_chart(
    const std::vector<std::pair<std::string, double>>& items,
    const std::string& title,
    int radius) const {
    std::ostringstream out;
    print_title(out, title);

    std::vector<std::pair<std::string, double>> slices;
    double total = 0.0;
    for (const auto& item : items) {
        if (std::isfinite(item.second) && item.second > 0.0) {
            slices.push_back(item);
            total += item.second;
        }
    }
    if (slices.empty() || total <= 0.0) {
        out << "  （无数据）\n";
        return out.str();
    }

    const int r = std::max(3, std::min(radius, 20));
    const int cols = 2 * r + 1;
    const int rows = r + 1;

    std::vector<char> symbols(slices.size());
    for (std::size_t i = 0; i < slices.size(); ++i)
        symbols[i] = palette_[i % palette_.size()];

    std::vector<double> cumulative(slices.size(), 0.0);
    double accumulated = 0.0;
    for (std::size_t i = 0; i < slices.size(); ++i) {
        accumulated += slices[i].second / total;
        cumulative[i] = accumulated;
    }

    for (int y = 0; y < rows; ++y) {
        const double ny =
            (static_cast<double>(y) + 0.5 - rows * 0.5) / (rows * 0.5);
        std::string line;
        for (int x = 0; x < cols; ++x) {
            const double nx =
                (static_cast<double>(x) + 0.5 - cols * 0.5) / (r + 0.5);
            const double distance = std::sqrt(nx * nx + ny * ny);
            if (distance > 1.0 || distance < 0.42) {
                line += ' ';
                continue;
            }
            double angle = std::atan2(nx, -ny);   // 0 在正上方，顺时针
            if (angle < 0.0) angle += kTwoPi;
            const double fraction = angle / kTwoPi;
            std::size_t index = 0;
            while (index + 1 < cumulative.size() && fraction > cumulative[index])
                ++index;
            line += symbols[index];
        }
        out << "  " << trim_right_space(line) << '\n';
    }

    std::size_t name_width = 0;
    for (const auto& slice : slices)
        name_width = std::max(name_width, disp_width(slice.first));

    for (std::size_t i = 0; i < slices.size(); ++i) {
        const double percent = slices[i].second / total * 100.0;
        out << "  " << symbols[i] << ' ' << pad_right(slices[i].first, name_width)
            << ' ' << pad_left(fixed_number(percent, 1), 5) << "%"
            << "  (" << fixed_number(slices[i].second, 0) << ")\n";
    }
    return out.str();
}

std::string Visualizer::histogram(const std::vector<double>& values,
                                  int bins,
                                  const std::string& title) const {
    std::ostringstream out;
    print_title(out, title);

    std::vector<double> data;
    data.reserve(values.size());
    for (double value : values) {
        if (std::isfinite(value)) data.push_back(value);
    }
    if (data.empty()) {
        out << "  （无数据）\n";
        return out.str();
    }

    const int bin_count = std::max(1, std::min(bins, 30));
    const auto minmax = std::minmax_element(data.begin(), data.end());
    double low = *minmax.first;
    double high = *minmax.second;
    if (high - low < 1e-9) {
        low -= 0.5;
        high += 0.5;
    }
    const double step = (high - low) / bin_count;

    std::vector<std::size_t> counts(static_cast<std::size_t>(bin_count), 0);
    for (double value : data) {
        int index = static_cast<int>((value - low) / step);
        index = std::max(0, std::min(index, bin_count - 1));
        counts[static_cast<std::size_t>(index)] += 1;
    }

    std::size_t max_count = 0;
    for (std::size_t count : counts) max_count = std::max(max_count, count);
    if (max_count == 0) max_count = 1;

    const int kBarWidth = 24;
    for (int i = 0; i < bin_count; ++i) {
        const double start = low + step * i;
        const double end = (i + 1 == bin_count) ? high : low + step * (i + 1);
        const int bar_length = static_cast<int>(std::lround(
            static_cast<double>(counts[static_cast<std::size_t>(i)]) /
            static_cast<double>(max_count) * kBarWidth));
        std::string range = "[" + fixed_number(start, 1) + ", " +
                            fixed_number(end, 1) +
                            (i + 1 == bin_count ? "]" : ")");
        out << "  " << pad_right(range, 18) << " |"
            << repeat_char(bar_char_, bar_length) << ' '
            << counts[static_cast<std::size_t>(i)] << '\n';
    }
    return out.str();
}

} // namespace extra
