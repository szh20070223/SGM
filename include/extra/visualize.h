#ifndef EXTRA_VISUALIZE_H
#define EXTRA_VISUALIZE_H
// ============================================================
//  visualize.h —— 控制台 ASCII 图表（C · 扩展层）
//
//  设计：
//    - 纯输出工具，不依赖业务数据；输入是名称/数值对或分数列表；
//    - 所有 chart 方法返回 std::string，便于屏幕显示和单元测试；
//    - 中英混排对齐复用 B 的 ui.h（disp_width / pad_left / pad_right）；
//    - 柱子默认用 '*'，符合课程"用星号画图"的要求。
// ============================================================

#include <string>
#include <utility>
#include <vector>

namespace extra {

class Visualizer {
public:
    Visualizer();

    Visualizer& set_bar_width(int width);
    Visualizer& set_bar_char(char ch);
    Visualizer& set_palette(const std::string& chars);
    Visualizer& set_precision(int digits);

    int bar_width() const { return bar_width_; }
    char bar_char() const { return bar_char_; }
    int precision() const { return precision_; }

    // 横向柱状图：适合各科平均分、及格率对比
    std::string bar_chart(const std::vector<std::pair<std::string, double>>& items,
                          const std::string& title = "") const;

    // 圆环饼图：适合优秀/良好/中等/及格/不及格占比
    std::string pie_chart(const std::vector<std::pair<std::string, double>>& items,
                          const std::string& title = "",
                          int radius = 8) const;

    // 直方图：适合看一次考试成绩的分数分布
    std::string histogram(const std::vector<double>& values,
                          int bins,
                          const std::string& title = "") const;

private:
    int bar_width_ = 30;
    char bar_char_ = '*';
    std::string palette_ = "*#+=-~o%";
    int precision_ = 2;
};

} // namespace extra

#endif // EXTRA_VISUALIZE_H
