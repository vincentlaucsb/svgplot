#pragma once

#include "legend/types.hpp"

#include <chrono>
#include <optional>
#include <utility>
#include <variant>
#include <string>
#include <vector>

namespace svgplot {

enum class TickMode {
    Auto,
    Continuous,
    Integer,
};

struct Point {
    double x{};
    double y{};
};

using Date = std::chrono::sys_days;

enum class YAxis { Left, Right };
enum class BottomAxisType { Auto, Numeric, Category, Date };
enum class BarLayout { Grouped, Stacked };

struct SeriesStyle {
    std::string color;
    YAxis y_axis = YAxis::Left;
};

using ObservationKey = std::variant<double, std::string, Date>;

struct Observation {
    ObservationKey key;
    double value;

    Observation(double x, double y) : key(x), value(y) {}
    Observation(std::string x, double y) : key(std::move(x)), value(y) {}
    Observation(Date x, double y) : key(x), value(y) {}
};

struct Bounds {
    double min{};
    double max{};
};

struct DateBounds {
    Date min;
    Date max;
};

enum class TickFormat { Auto, Number, Percent, Date, IsoDate };

struct BottomAxisOptions {
    BottomAxisType type = BottomAxisType::Auto;
    std::string label;
    std::vector<std::string> categories;
    int ticks = 0;
    std::optional<std::variant<Bounds, DateBounds>> domain;
    TickFormat format = TickFormat::Auto;
};

struct ValueAxisOptions {
    std::string label;
    std::string color;
    int ticks = 0;
    TickMode tick_mode = TickMode::Auto;
    std::optional<Bounds> domain;
    TickFormat format = TickFormat::Auto;
};

struct CartesianAxes {
    BottomAxisOptions bottom;
    ValueAxisOptions left;
    ValueAxisOptions right;
};

inline BottomAxisOptions date_axis(BottomAxisOptions axis = {}) {
    axis.type = BottomAxisType::Date;
    return axis;
}

struct AxisTick {
    double value;
    std::string label;
};

struct Margins {
    double left = 72.0;
    double right = 28.0;
    double top = 54.0;
    double bottom = 66.0;
};

struct BaseChartOptions {
    std::string title;
    double title_gap = 18.0;
    double header_gap = 12.0;
};

struct ChartOptions : BaseChartOptions {
    double width = 720.0;
    double height = 420.0;
    Margins margins{};
    std::string x_label;
    std::string y_label;
    int x_ticks = 5;
    int y_ticks = 5;
    TickMode y_tick_mode = TickMode::Auto;
    LegendOptions legend{};
    std::optional<Bounds> x_domain;
    std::vector<AxisTick> x_tick_labels;
    CartesianAxes axes{};
};

} // namespace svgplot
