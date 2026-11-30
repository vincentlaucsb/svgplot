#pragma once

#include "legend/types.hpp"

#include <chrono>
#include <concepts>
#include <initializer_list>
#include <type_traits>
#include <optional>
#include <stdexcept>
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
enum class BarOrientation { Vertical, Horizontal };
enum class ValueAxis { Primary, Secondary };

namespace detail {

// Default construction leaves the setting absent. Assignment and aggregate
// initialization record explicit values, including an empty label or Auto.
template <typename T, bool = std::is_class_v<T>>
class AxisSetting {
public:
    AxisSetting() = default;
    AxisSetting(T value) : value_(value), specified_(true) {}
    AxisSetting& operator=(T value) {
        value_ = value;
        specified_ = true;
        return *this;
    }

    AxisSetting& operator+=(T value) requires std::integral<T> { return *this = value_ + value; }
    AxisSetting& operator-=(T value) requires std::integral<T> { return *this = value_ - value; }
    AxisSetting& operator++() requires std::integral<T> { return *this += 1; }
    AxisSetting& operator--() requires std::integral<T> { return *this -= 1; }
    T operator++(int) requires std::integral<T> {
        const auto previous = value_;
        ++*this;
        return previous;
    }
    T operator--(int) requires std::integral<T> {
        const auto previous = value_;
        --*this;
        return previous;
    }

    operator T() const { return value_; }
    T get() const { return value_; }
    bool specified() const { return specified_; }

private:
    T value_{};
    bool specified_ = false;
};

template <typename T>
class AxisSetting<T, true> : public T {
public:
    AxisSetting() = default;

    template <typename U> requires (!std::same_as<std::remove_cvref_t<U>, AxisSetting> &&
                                    std::constructible_from<T, U&&>)
    AxisSetting(U&& value) : T(std::forward<U>(value)), specified_(true) {}

    AxisSetting(std::initializer_list<typename T::value_type> values)
        requires std::constructible_from<T, std::initializer_list<typename T::value_type>>
        : T(values), specified_(true) {}

    template <typename U> requires (!std::same_as<std::remove_cvref_t<U>, AxisSetting> &&
                                    std::is_assignable_v<T&, U&&>)
    AxisSetting& operator=(U&& value) {
        get() = std::forward<U>(value);
        specified_ = true;
        return *this;
    }

    AxisSetting& operator=(std::initializer_list<typename T::value_type> values)
        requires std::is_assignable_v<T&, std::initializer_list<typename T::value_type>>
    {
        get() = values;
        specified_ = true;
        return *this;
    }

    void clear() requires requires(T& value) { value.clear(); } {
        T::clear();
        specified_ = true;
    }

    void reset() requires requires(T& value) { value.reset(); } {
        T::reset();
        specified_ = true;
    }

    const T& get() const { return *this; }
    T& get() { return *this; }
    bool specified() const { return specified_; }

private:
    bool specified_ = false;
};

} // namespace detail

struct SeriesStyle {
    std::string color;
    YAxis y_axis = YAxis::Left;
};

struct CartesianSeriesStyle {
    std::string color;
    std::optional<YAxis> y_axis;
    std::optional<ValueAxis> value_axis;

    operator SeriesStyle() const {
        if (!value_axis) return {color, y_axis.value_or(YAxis::Left)};
        const auto side = *value_axis == ValueAxis::Secondary ? YAxis::Right : YAxis::Left;
        if (y_axis && *y_axis != side) {
            throw std::invalid_argument("Conflicting series options y_axis and value_axis");
        }
        return {color, side};
    }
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
    bool operator==(const Bounds&) const = default;
};

struct DateBounds {
    Date min;
    Date max;
    bool operator==(const DateBounds&) const = default;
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

struct CartesianKeyAxisOptions {
    detail::AxisSetting<BottomAxisType> type;
    detail::AxisSetting<std::string> label;
    detail::AxisSetting<std::vector<std::string>> categories;
    detail::AxisSetting<int> ticks;
    detail::AxisSetting<std::optional<std::variant<Bounds, DateBounds>>> domain;
    detail::AxisSetting<TickFormat> format;
    detail::AxisSetting<std::string> color;
    detail::AxisSetting<TickMode> tick_mode;
};

struct CartesianValueAxisOptions {
    detail::AxisSetting<std::string> label;
    detail::AxisSetting<std::string> color;
    detail::AxisSetting<int> ticks;
    detail::AxisSetting<TickMode> tick_mode;
    detail::AxisSetting<std::optional<Bounds>> domain;
    detail::AxisSetting<TickFormat> format;
    detail::AxisSetting<BottomAxisType> type;
    detail::AxisSetting<std::vector<std::string>> categories;
    detail::AxisSetting<std::optional<std::variant<Bounds, DateBounds>>> key_domain;
};

struct CartesianAxisDeclarations {
    CartesianKeyAxisOptions bottom;
    CartesianValueAxisOptions left;
    CartesianValueAxisOptions right;
    CartesianValueAxisOptions top;
    CartesianKeyAxisOptions key;
    CartesianValueAxisOptions value;
    CartesianValueAxisOptions secondary_value;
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

// Opt in to presence-aware physical and role names. Non-default axis
// settings added by helpers taking ChartOptions& still participate in merging.
struct CartesianChartOptions : ChartOptions {
    CartesianAxisDeclarations axes{};
};

} // namespace svgplot
