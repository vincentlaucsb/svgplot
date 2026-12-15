#pragma once

#include "../bar_chart/bounds.hpp"
#include "../bar_chart/labels.hpp"
#include "../bar_chart/styles.hpp"
#include "../chart.hpp"
#include "../core/colors.hpp"
#include "../core/rendering.hpp"
#include "../legend/legend.hpp"
#include "../line_chart/bounds.hpp"
#include "../line_chart/styles.hpp"
#include "observations.hpp"
#include "palette.hpp"

#include <array>
#include <limits>
#include <optional>
#include <string_view>
#include <tuple>

namespace svgplot::detail {

template <typename T>
inline bool axis_field_configured(const AxisSetting<T>& field) {
    return field.specified() || field.get() != T{};
}

inline bool configured(const CartesianValueAxisOptions& axis) {
    return axis_field_configured(axis.label) || axis_field_configured(axis.color) ||
        axis_field_configured(axis.ticks) || axis_field_configured(axis.tick_mode) ||
        axis_field_configured(axis.domain) || axis_field_configured(axis.format) ||
        axis_field_configured(axis.type) || axis_field_configured(axis.categories) ||
        axis_field_configured(axis.key_domain);
}

inline bool configured(const CartesianKeyAxisOptions& axis) {
    return axis_field_configured(axis.type) || axis_field_configured(axis.label) ||
        axis_field_configured(axis.categories) || axis_field_configured(axis.ticks) ||
        axis_field_configured(axis.domain) || axis_field_configured(axis.format) ||
        axis_field_configured(axis.color) || axis_field_configured(axis.tick_mode);
}

inline bool has_shared_axes(const CartesianAxisDeclarations& axes) {
    return configured(axes.bottom) || configured(axes.left) || configured(axes.right) ||
           configured(axes.top) || configured(axes.key) || configured(axes.value) ||
           configured(axes.secondary_value);
}

template <typename T>
inline void merge_axis_field(AxisSetting<T>& side, const AxisSetting<T>& role,
                             std::string_view side_name, std::string_view role_name, std::string_view field) {
    if (!axis_field_configured(role)) return;
    if (axis_field_configured(side) && side.get() != role.get()) {
        throw std::invalid_argument("Conflicting axis options " + std::string(side_name) + "." +
            std::string(field) + " and " + std::string(role_name) + "." + std::string(field));
    }
    side = role;
}

inline void merge_key_axis_fields(CartesianKeyAxisOptions& side, const CartesianKeyAxisOptions& role,
                                  std::string_view side_name, std::string_view role_name) {
    merge_axis_field(side.type, role.type, side_name, role_name, "type");
    merge_axis_field(side.label, role.label, side_name, role_name, "label");
    merge_axis_field(side.categories, role.categories, side_name, role_name, "categories");
    merge_axis_field(side.ticks, role.ticks, side_name, role_name, "ticks");
    merge_axis_field(side.domain, role.domain, side_name, role_name, "domain");
    merge_axis_field(side.format, role.format, side_name, role_name, "format");
    merge_axis_field(side.color, role.color, side_name, role_name, "color");
    merge_axis_field(side.tick_mode, role.tick_mode, side_name, role_name, "tick_mode");
}

inline void merge_value_axis_fields(CartesianValueAxisOptions& side, const CartesianValueAxisOptions& role,
                                    std::string_view side_name, std::string_view role_name) {
    merge_axis_field(side.label, role.label, side_name, role_name, "label");
    merge_axis_field(side.color, role.color, side_name, role_name, "color");
    merge_axis_field(side.ticks, role.ticks, side_name, role_name, "ticks");
    merge_axis_field(side.tick_mode, role.tick_mode, side_name, role_name, "tick_mode");
    merge_axis_field(side.domain, role.domain, side_name, role_name, "domain");
    merge_axis_field(side.format, role.format, side_name, role_name, "format");
    merge_axis_field(side.type, role.type, side_name, role_name, "type");
    merge_axis_field(side.categories, role.categories, side_name, role_name, "categories");
    merge_axis_field(side.key_domain, role.key_domain, side_name, role_name, "domain");
}

inline CartesianKeyAxisOptions merge_key_axis(CartesianKeyAxisOptions side, const CartesianKeyAxisOptions& role,
                                             std::string_view side_name) {
    if (axis_field_configured(side.color) || axis_field_configured(side.tick_mode) ||
        axis_field_configured(role.color) || axis_field_configured(role.tick_mode)) {
        throw std::invalid_argument("Key axes do not support color or tick_mode");
    }
    merge_key_axis_fields(side, role, side_name, "key");
    return side;
}

inline CartesianValueAxisOptions merge_value_axis(CartesianValueAxisOptions side, const CartesianValueAxisOptions& role,
                                                 std::string_view side_name, std::string_view role_name) {
    if (axis_field_configured(side.type) || axis_field_configured(side.categories) || axis_field_configured(side.key_domain) ||
        axis_field_configured(role.type) || axis_field_configured(role.categories) || axis_field_configured(role.key_domain)) {
        throw std::invalid_argument("Value axes do not support key axis properties");
    }
    merge_value_axis_fields(side, role, side_name, role_name);
    return side;
}

// The shared planner consumes key, primary and secondary settings in its
// original bottom/left/right slots, independent of the physical layout.
inline CartesianAxisDeclarations resolve_cartesian_axes(CartesianAxisDeclarations axes, bool horizontal) {
    if (!horizontal) {
        if (configured(axes.top)) throw std::invalid_argument("The top axis requires horizontal bars");
        axes.bottom = merge_key_axis(std::move(axes.bottom), axes.key, "bottom");
        axes.left = merge_value_axis(std::move(axes.left), axes.value, "left", "value");
        axes.right = merge_value_axis(std::move(axes.right), axes.secondary_value, "right", "secondary_value");
        return axes;
    }
    if (configured(axes.right)) throw std::invalid_argument("Use top for the secondary axis of horizontal bars");
    CartesianKeyAxisOptions key{axes.left.type, std::move(axes.left.label), std::move(axes.left.categories),
        axes.left.ticks, axes.left.key_domain, axes.left.format, std::move(axes.left.color), axes.left.tick_mode};
    if (axis_field_configured(axes.left.domain)) {
        AxisSetting<std::optional<std::variant<Bounds, DateBounds>>> domain = std::nullopt;
        if (axes.left.domain) domain = *axes.left.domain;
        if (axis_field_configured(key.domain) && key.domain.get() != domain.get()) {
            throw std::invalid_argument("Conflicting axis options left.domain and left.key_domain");
        }
        key.domain = domain;
    }
    CartesianValueAxisOptions value{std::move(axes.bottom.label), std::move(axes.bottom.color), axes.bottom.ticks,
        axes.bottom.tick_mode, {}, axes.bottom.format, axes.bottom.type, std::move(axes.bottom.categories)};
    if (axes.bottom.domain) {
        const auto* bounds = std::get_if<Bounds>(&*axes.bottom.domain);
        if (!bounds) throw std::invalid_argument("The bottom value axis requires numeric bounds");
        value.domain = *bounds;
    } else if (axes.bottom.domain.specified()) {
        value.domain = std::nullopt;
    }
    axes.bottom = merge_key_axis(std::move(key), axes.key, "left");
    axes.left = merge_value_axis(std::move(value), axes.value, "bottom", "value");
    axes.right = merge_value_axis(std::move(axes.top), axes.secondary_value, "top", "secondary_value");
    return axes;
}

inline bool has_shared_axes(const CartesianAxes& axes) {
    const auto configured = [](const ValueAxisOptions& axis) {
        return !axis.label.empty() || !axis.color.empty() || axis.ticks != 0 || axis.tick_mode != TickMode::Auto ||
            axis.domain.has_value() || axis.format != TickFormat::Auto;
    };
    return axes.bottom.type != BottomAxisType::Auto || !axes.bottom.label.empty() || !axes.bottom.categories.empty() ||
        axes.bottom.ticks != 0 || axes.bottom.domain.has_value() || axes.bottom.format != TickFormat::Auto ||
        configured(axes.left) || configured(axes.right);
}

template <typename T>
inline void promote_axis_field(AxisSetting<T>& target, T& source) {
    if (source != T{}) target = std::move(source);
}

inline CartesianAxisDeclarations promote_axis_declarations(CartesianAxes axes) {
    CartesianAxisDeclarations result{};
    auto& key = result.bottom;
    promote_axis_field(key.type, axes.bottom.type);
    promote_axis_field(key.label, axes.bottom.label);
    promote_axis_field(key.categories, axes.bottom.categories);
    promote_axis_field(key.ticks, axes.bottom.ticks);
    promote_axis_field(key.domain, axes.bottom.domain);
    promote_axis_field(key.format, axes.bottom.format);
    const auto promote_value = [](CartesianValueAxisOptions& target, ValueAxisOptions& source) {
        promote_axis_field(target.label, source.label);
        promote_axis_field(target.color, source.color);
        promote_axis_field(target.ticks, source.ticks);
        promote_axis_field(target.tick_mode, source.tick_mode);
        promote_axis_field(target.domain, source.domain);
        promote_axis_field(target.format, source.format);
    };
    promote_value(result.left, axes.left);
    promote_value(result.right, axes.right);
    return result;
}

inline CartesianChartOptions cartesian_chart_options(ChartOptions options) {
    CartesianChartOptions result{};
    result.axes = promote_axis_declarations(std::exchange(options.axes, {}));
    static_cast<ChartOptions&>(result) = std::move(options);
    return result;
}

inline void merge_base_axis_declarations(CartesianChartOptions& options) {
    auto& base = static_cast<ChartOptions&>(options);
    if (!has_shared_axes(base.axes)) return;
    // Preserve settings applied by existing helpers that take ChartOptions&.
    const auto axes = promote_axis_declarations(std::exchange(base.axes, {}));
    merge_key_axis_fields(options.axes.bottom, axes.bottom, "bottom", "ChartOptions::axes.bottom");
    merge_value_axis_fields(options.axes.left, axes.left, "left", "ChartOptions::axes.left");
    merge_value_axis_fields(options.axes.right, axes.right, "right", "ChartOptions::axes.right");
}

inline std::size_t axis_index(YAxis axis) {
    return axis == YAxis::Right ? 1 : 0;
}

inline Bounds cartesian_padding(Bounds data, double portion = 0.08) {
    if (data.min != data.max) return padded(data, portion);
    const auto step = std::max(1.0, std::abs(data.min) * portion);
    const auto maximum = std::numeric_limits<double>::max();
    return {std::max(-maximum, data.min - step), std::min(maximum, data.max + step)};
}

inline Bounds uniform_axis_domain(Bounds data, int count, bool integer) {
    const auto intervals = static_cast<double>(count - 1);
    const double step_min = (data.max - data.min) / intervals;
    if (!(data.min < data.max) || !std::isfinite(data.min) || !std::isfinite(data.max)) {
        throw std::invalid_argument("Chart domain is too large");
    }
    if (!std::isfinite(step_min) || step_min == 0.0) return data;
    auto power = std::pow(10.0, std::floor(std::log10(integer ? std::max(1.0, step_min) : step_min)));
    for (int attempt = 0; attempt < 4; ++attempt, power *= 10.0) {
        for (const auto core : {1.0, 1.25, 1.5, 2.0, 2.5, 3.0, 4.0, 5.0, 6.0, 7.5, 8.0}) {
            const auto step = core * power;
            if (!std::isfinite(step) || step == 0.0 || (integer && std::trunc(step) != step)) continue;
            const auto low = count == 2 && data.min < 0.0 && data.max > 0.0
                ? (integer ? std::floor(data.min) : data.min) : std::floor(data.min / step) * step;
            const auto high = low + step * intervals;
            if (std::isfinite(high) && low < high && low <= data.min && high >= data.max) return {low, high};
        }
    }
    return data;
}

inline std::string cartesian_tick_label(double value, double step, TickFormat format = TickFormat::Auto,
                                       double origin = 0.0, bool endpoint = false) {
    static constexpr std::string_view suffix[] = {"", "k", "M", "B", "T"};
    auto unit = 0u;
    double divisor = 1.0;
    while (format == TickFormat::Auto && unit < 4 && std::abs(value) >= divisor * 1000.0) {
        ++unit;
        divisor *= 1000.0;
    }
    if (std::abs(value) >= 1e15 || (value != 0.0 && std::abs(step / divisor) < 1e-6)) {
        return observed_number(value) + (format == TickFormat::Percent ? "%" : "");
    }
    auto label = endpoint ? observed_number(value / divisor)
        : stepped_tick_number(value / divisor, step / divisor, origin / divisor);
    if (!endpoint && label.contains('.')) {
        while (label.ends_with('0')) label.pop_back();
        if (label.ends_with('.')) label.pop_back();
    }
    label += format == TickFormat::Percent ? "%" : suffix[unit];
    return label;
}

struct AxisPlan {
    bool active = false;
    bool integral = true;
    bool exact = false;
    Bounds data{std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()};
    Bounds domain;
    Bounds markers{std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()};
    double marker_radius = line_marker_radius;
    std::string color;
    std::string label;
    std::vector<AxisTick> ticks;
    double label_width = 0.0;

    void extend(double value) {
        data.min = std::min(data.min, value);
        data.max = std::max(data.max, value);
        integral &= integral_value(value);
    }
};

inline std::array<AxisPlan, 2> plan_value_axes(const ResolvedObservations& data, const CartesianChartOptions& options,
                                               bool bars, BarLayout bar_layout) {
    std::array<AxisPlan, 2> axes{};
    std::vector<BarStack> stack(bar_layout == BarLayout::Stacked ? data.categories.size() : 0);
    for (std::size_t index = 0; index < data.series.size(); ++index) {
        const auto& [series, side] = data.series[index];
        auto& axis = axes[axis_index(side)];
        if (!bars) axis.marker_radius = std::max(axis.marker_radius, marker_padding(series));
        if (!axis.active) axis.color = palette::series_color(series.color, index);
        axis.active = true;
        for (const auto& point : series.points) {
            if (bar_layout == BarLayout::Stacked) {
                const auto category = static_cast<std::size_t>(point.x);
                axis.extend(stack[category].add(point.y).end);
                axis.integral &= integral_value(point.y);
            } else {
                axis.extend(point.y);
                if (!bars) {
                    axis.markers.min = std::min(axis.markers.min, point.y);
                    axis.markers.max = std::max(axis.markers.max, point.y);
                }
            }
        }
        for (const auto& band : series.bands) {
            if (band.ranges.size() != series.points.size()) throw std::invalid_argument("line band requires one range per series point");
            for (const auto& range : band.ranges) {
                if (!std::isfinite(range.low) || !std::isfinite(range.high) || range.low > range.high) {
                    throw std::invalid_argument("line band requires finite, ordered low and high values");
                }
                axis.extend(range.low);
                axis.extend(range.high);
            }
        }
    }
    if (bar_layout == BarLayout::Stacked && axes[0].active && axes[1].active) {
        throw std::invalid_argument("Stacked bars require all series to use the same value axis");
    }
    if (!axes[0].active && !axes[1].active) axes[0].active = true;
    const std::array config{options.axes.left, options.axes.right};
    if (config[0].ticks < 0 || config[1].ticks < 0 || options.y_ticks < 1) {
        throw std::invalid_argument("Value axis tick counts must be positive");
    }
    const bool dual = axes[0].active && axes[1].active;
    const bool signed_dual = dual && bars && !config[0].domain && !config[1].domain &&
        (axes[0].data.min < 0 || axes[1].data.min < 0);
    const bool positive = axes[0].data.max > 0 || axes[1].data.max > 0;
    const bool mixed_auto = bars && ((axes[0].active && !config[0].domain &&
        axes[0].data.min < 0 && axes[0].data.max > 0) || (axes[1].active && !config[1].domain &&
        axes[1].data.min < 0 && axes[1].data.max > 0));
    // The left count controls shared grid positions when both scales are active.
    auto common_count = std::max(mixed_auto || (signed_dual && positive) ? 3 : 2,
        config[0].ticks > 0 ? config[0].ticks.get() : config[1].ticks > 0 ? config[1].ticks.get() : options.y_ticks);
    const auto negative_fraction = [](Bounds bounds) {
        if (bounds.min >= 0) return 0.0;
        const auto negative = -bounds.min;
        const auto positive = std::max(0.0, bounds.max);
        const auto factor = std::max(negative, positive);
        return (negative / factor) / (negative / factor + positive / factor);
    };
    int negative_slots = 0;
    if (signed_dual) {
        if (!positive) {
            negative_slots = common_count - 1;
        } else {
            const auto largest_fraction = std::max(negative_fraction(axes[0].data), negative_fraction(axes[1].data));
            const auto limit = std::numeric_limits<double>::max();
            const auto negative = std::max(0.0, -std::min(axes[0].data.min, axes[1].data.min)) / limit;
            const auto positive = std::max(0.0, std::max(axes[0].data.max, axes[1].data.max)) / limit;
            const auto feasible = [&](int intervals) {
                return std::pair{std::max(1, static_cast<int>(std::ceil(intervals * (negative / (1 + negative))))),
                    std::min(intervals - 1, static_cast<int>(std::floor(intervals / (1 + positive))))};
            };
            auto [lower, upper] = feasible(common_count - 1);
            if (lower > upper) {
                // An even number of intervals always permits a symmetric
                // scale, including when both units reach double's limits.
                ++common_count;
                std::tie(lower, upper) = feasible(common_count - 1);
            }
            negative_slots = std::clamp(static_cast<int>(std::round(largest_fraction * (common_count - 1))),
                                        lower, upper);
        }
    }
    for (std::size_t i = 0; i < axes.size(); ++i) {
        auto& axis = axes[i];
        if (!axis.active) continue;
        const auto& cfg = config[i];
        axis.label = axis_field_configured(cfg.label) ? cfg.label.get() : i == 0 ? options.y_label : "";
        if (!cfg.color.empty()) axis.color = cfg.color;
        if (axis.color.empty()) axis.color = default_series_color(i);
        if (!std::isfinite(axis.data.min)) axis.data = {0, 1};
        if (cfg.format == TickFormat::Date || cfg.format == TickFormat::IsoDate) {
            throw std::invalid_argument("Value axes require numeric tick formatting");
        }
        auto bounds = bars ? Bounds{std::min(0.0, axis.data.min), std::max(0.0, axis.data.max)}
                           : cartesian_padding(axis.data);
        if (bars && bounds.min == 0 && bounds.max == 0) bounds.max = 1;
        const auto mode = i == 0 && !cfg.tick_mode.specified() ? options.y_tick_mode : cfg.tick_mode.get();
        const auto integer = resolve_tick_mode(mode, axis.integral) == TickMode::Integer;
        const bool signed_side = bars && bounds.min < 0.0 && bounds.max > 0.0 && !cfg.domain;
        const auto count = dual ? common_count : std::max(signed_side ? 3 : 2, cfg.ticks > 0 ? cfg.ticks.get() : options.y_ticks);
        if (cfg.domain) {
            axis.domain = checked_domain(*cfg.domain);
            if (bars && (axis.domain.min > 0 || axis.domain.max < 0)) {
                throw std::invalid_argument("An explicit bar value domain must include zero");
            }
            axis.exact = true;
        } else if (signed_dual || (bars && bounds.min < 0.0)) {
            const auto below = signed_dual ? negative_slots : bounds.max == 0 ? count - 1 :
                std::clamp(static_cast<int>(std::round(negative_fraction(bounds) * (count - 1))), 1, count - 2);
            const auto above = count - 1 - below;
            const auto step_min = std::max(-std::min(0.0, axis.data.min) / below,
                above == 0 ? 0.0 : std::max(0.0, axis.data.max) / above);
            const auto projected = step_min * (count - 1);
            const auto step = !std::isfinite(projected) ? step_min
                : uniform_axis_domain({0.0, projected == 0.0 ? 1.0 : projected}, count, integer).max / (count - 1);
            const Bounds aligned{-step * below, step * above};
            if (std::isfinite(aligned.min) && std::isfinite(aligned.max)) {
                axis.domain = aligned;
            } else {
                const auto limit = std::numeric_limits<double>::max();
                axis.domain = {std::max(-limit, -step_min * below), std::min(limit, step_min * above)};
            }
        } else {
            axis.domain = uniform_axis_domain(bounds, count, integer);
        }
        const LinearScale ticks(axis.domain, {0, 1});
        const auto step = (axis.domain.max - axis.domain.min) / static_cast<double>(count - 1);
        auto values = ticks.ticks(count);
        if (axis.exact) values.back() = axis.domain.max;
        for (const auto value : values) {
            const auto endpoint = axis.exact && (value == axis.domain.min || value == axis.domain.max);
            auto label = cartesian_tick_label(value, step, cfg.format, axis.exact ? axis.domain.min : 0.0, endpoint);
            axis.label_width = std::max(axis.label_width, SVG::detail::TextEstimator(label, 11, "").estimate().width);
            axis.ticks.push_back({value, std::move(label)});
        }
    }
    return axes;
}

inline void draw_horizontal_value_axis(SVG::SVG& plot, const ChartLayout& layout, const AxisPlan& axis,
                                       const LinearScale& scale, const std::string& color_class, bool top, bool grid) {
    const auto y = top ? layout.plot_top : layout.plot_bottom;
    const auto direction = top ? -1.0 : 1.0;
    auto* group = plot.add_child<SVG::Group>();
    group->class_list().add("value-axis").add(top ? "axis-top" : "axis-bottom").add(color_class);
    group->add_child<SVG::Line>(layout.plot_left, layout.plot_right, y, y)->set_attr("class", "value-axis-mark");
    for (const auto& tick : axis.ticks) {
        const auto x = scale.map(tick.value);
        if (grid) {
            group->add_child<SVG::Line>(x, x, layout.plot_top, layout.plot_bottom)->set_attrs({
                {"class", "grid-line"}, {"stroke", core_css_vars(plot).var(CoreCssVar::Grid)}, {"stroke-width", "1"},
            });
        }
        group->add_child<SVG::Line>(x, x, y, y + direction * 5)->set_attr("class", "value-axis-mark");
        auto* label = group->add_child<SVG::Text>(x, y + (top ? -9.0 : 17.0), tick.label);
        style_text(label, 11.0);
        label->set_attr("class", "x-tick");
    }
    if (!axis.label.empty()) {
        auto* title = group->add_child<SVG::Text>((layout.plot_left + layout.plot_right) / 2,
            y + (top ? -29.0 : 37.0), axis.label);
        style_text(title, 13.0);
        title->set_attr("class", "value-axis-title");
    }
}

inline void draw_value_axis(SVG::SVG& plot, const ChartLayout& layout, const AxisPlan& axis,
                            const LinearScale& scale, const std::string& color_class, bool right, bool grid) {
    if (!axis.active) return;
    const auto x = right ? layout.plot_right : layout.plot_left;
    const auto direction = right ? 1.0 : -1.0;
    auto* group = plot.add_child<SVG::Group>();
    group->class_list().add("value-axis").add(right ? "axis-right" : "axis-left").add(color_class);
    auto* spine = group->add_child<SVG::Line>(x, x, layout.plot_top, layout.plot_bottom);
    spine->set_attr("class", "value-axis-mark");
    for (const auto& tick : axis.ticks) {
        const auto y = scale.map(tick.value);
        if (grid) {
            auto* line = group->add_child<SVG::Line>(layout.plot_left, layout.plot_right, y, y);
            line->set_attrs({
                {"class", "grid-line"},
                {"stroke", core_css_vars(plot).var(CoreCssVar::Grid)},
                {"stroke-width", "1"},
            });
        }
        auto* line = group->add_child<SVG::Line>(x, x + direction * 5, y, y);
        line->set_attr("class", "value-axis-mark");
        auto* label = group->add_child<SVG::Text>(x + direction * 9, y + 4, tick.label);
        style_text(label, 11.0, right ? "start" : "end");
        label->set_attr("class", "y-tick");
    }
    if (!axis.label.empty()) {
        const auto title_x = x + direction * (axis.label_width + 23.0);
        const auto title_y = (layout.plot_top + layout.plot_bottom) / 2;
        auto* title = group->add_child<SVG::Text>(title_x, title_y, axis.label);
        style_text(title, 13.0);
        title->set_attr("class", "value-axis-title");
        title->transform().rotate(-90.0, title_x, title_y);
    }
}

inline Bounds shared_x_domain(const ResolvedObservations& data, const CartesianChartOptions& options) {
    if (data.exact_bottom) return *data.exact_bottom;
    if (options.x_domain) {
        if (data.type != BottomAxisType::Numeric || options.x_domain->min > options.x_domain->max) {
            throw std::invalid_argument("x_domain requires an ordered numeric bottom axis");
        }
        return *options.x_domain;
    }
    if (data.type == BottomAxisType::Category) {
        return {-0.5, static_cast<double>(data.categories.size()) - 0.5};
    }
    const auto x = data.x_extent;
    if (data.type != BottomAxisType::Date) return cartesian_padding(x, 0.02);
    if (x.min == x.max) return {x.min - 0.5, x.max + 0.5};
    return padded(x, 0.02);
}

inline std::vector<AxisTick> shared_x_ticks(const ResolvedObservations& data, const CartesianChartOptions& options,
                                             const LinearScale& scale) {
    if (!options.x_tick_labels.empty()) {
        if (!data.exact_bottom) return options.x_tick_labels;
        std::vector<AxisTick> visible;
        for (const auto& tick : options.x_tick_labels) {
            if (tick.value >= data.exact_bottom->min && tick.value <= data.exact_bottom->max) visible.push_back(tick);
        }
        return visible;
    }
    const auto count = options.axes.bottom.ticks > 0 ? options.axes.bottom.ticks.get() : options.x_ticks;
    std::vector<AxisTick> ticks;
    if (data.type == BottomAxisType::Date) {
        const auto visible = data.exact_bottom.value_or(data.x_extent);
        const auto first = static_cast<long long>(visible.min);
        const auto last = static_cast<long long>(visible.max);
        const auto year = [](long long day) {
            return std::chrono::year_month_day{Date{std::chrono::days{day}}}.year();
        };
        const auto include_year = year(first) != year(last);
        const auto label_for = [&](long long day) {
            const auto date = Date{std::chrono::days{day}};
            if (options.axes.bottom.format == TickFormat::IsoDate) return format_date(date);
            auto label = format_date_label(date);
            if (include_year) label += " " + std::to_string(static_cast<int>(year(day)));
            return label;
        };
        const auto width = [&](long long day) {
            return SVG::detail::TextEstimator(label_for(day), 11, "").estimate().width;
        };
        const auto spacing = std::max(width(first), width(last)) + 6.0;
        const auto fitted = 1 + std::floor((scale.map(static_cast<double>(last)) -
                                            scale.map(static_cast<double>(first))) / spacing);
        const auto label_count = static_cast<int>(std::min({static_cast<double>(count),
            static_cast<double>(last - first + 1), std::max(1.0, fitted)}));
        const auto intervals = std::max(1, label_count - 1);
        for (int i = 0; i < label_count; ++i) {
            const auto offset = static_cast<double>(last - first) * i / intervals;
            const auto day = first + static_cast<long long>(std::round(offset));
            ticks.push_back({static_cast<double>(day), label_for(day)});
        }
    } else {
        auto values = scale.ticks(count);
        if (data.exact_bottom && count > 1) values.back() = data.exact_bottom->max;
        for (const auto value : values) {
            const auto bounds = scale.domain();
            const auto step = (bounds.max - bounds.min) / std::max(1, count - 1);
            const auto endpoint = data.exact_bottom && (value == bounds.min || value == bounds.max);
            ticks.push_back({value, cartesian_tick_label(value, step, options.axes.bottom.format,
                data.exact_bottom ? bounds.min : 0.0, endpoint)});
        }
    }
    return ticks;
}

inline SVG::Rect* add_cartesian_bar(SVG::SVG& plot, const LinearScale& scale, BarInterval interval,
                                    double position, double thickness, bool horizontal) {
    const auto geometry = bar_geometry(scale, interval);
    if (horizontal) return plot.add_child<SVG::Rect>(geometry.top, position, geometry.height, thickness);
    return plot.add_child<SVG::Rect>(position, geometry.top, thickness, geometry.height);
}

inline double category_start(const ChartLayout& layout, bool horizontal) {
    return horizontal ? layout.plot_top : layout.plot_left;
}

inline double category_extent(const ChartLayout& layout, bool horizontal) {
    return horizontal ? layout.plot_bottom - layout.plot_top : layout.plot_right - layout.plot_left;
}

inline std::optional<BarInterval> clip_bar_interval(BarInterval interval, Bounds domain) {
    const auto start = std::clamp(interval.start, domain.min, domain.max);
    const auto end = std::clamp(interval.end, domain.min, domain.max);
    if (start == end && (interval.start != interval.end || interval.start != start)) return std::nullopt;
    return BarInterval{start, end};
}

inline void draw_shared_bars(SVG::SVG& plot, const ResolvedObservations& data,
                             const std::array<LinearScale, 2>& scales, const ChartLayout& layout,
                             const std::vector<std::string>& colors, BarLayout mode,
                             const std::array<AxisPlan, 2>& axes, bool horizontal) {
    const auto start = category_start(layout, horizontal);
    const auto slot = category_extent(layout, horizontal) / static_cast<double>(data.categories.size());
    const auto group_width = slot * 0.72;
    const auto series_count = std::max<std::size_t>(1, data.series.size());
    const auto count = mode == BarLayout::Stacked ? 1 : series_count;
    const auto gap = count > 1 ? group_width * 0.08 / static_cast<double>(count - 1) : 0.0;
    const auto bar_width = (group_width - gap * static_cast<double>(count - 1)) / static_cast<double>(count);
    std::vector<BarStack> stack(mode == BarLayout::Stacked ? data.categories.size() : 0);
    const bool grouped = mode == BarLayout::Grouped;
    for (std::size_t i = 0; i < data.series.size(); ++i) {
        const auto& [series, side] = data.series[i];
        const auto& scale = scales[axis_index(side)];
        const auto offset = grouped ? static_cast<double>(i) * (bar_width + gap) : 0.0;
        for (const auto& point : series.points) {
            const auto category = static_cast<std::size_t>(point.x);
            const auto position = start + slot * point.x + (slot - group_width) / 2 + offset;
            auto interval = grouped ? BarInterval{0, point.y} : stack[category].add(point.y);
            if (axes[axis_index(side)].exact) {
                const auto clipped = clip_bar_interval(interval, scale.domain());
                if (!clipped) continue;
                interval = *clipped;
            }
            auto* bar = add_cartesian_bar(plot, scale, interval, position, bar_width, horizontal);
            const auto side_class = horizontal
                ? (side == YAxis::Right ? "bar-top" : "bar-bottom")
                : (side == YAxis::Right ? "bar-right" : "bar-left");
            bar->class_list().add("bar").add(grouped ? "bar-grouped" : "bar-segment")
                .add(side_class).add(colors[i]);
            bar->set_attr("data-series-index", std::to_string(i));
            bar->set_attr("data-category-index", std::to_string(category));
            bar->add_child<SVG::Title>(data.categories[category] + ": " + series.label + " " + observed_number(point.y));
        }
    }
}

inline void draw_bar_category_regions(SVG::SVG& plot, const ResolvedObservations& data,
                                      const ChartLayout& layout, bool horizontal) {
    const auto start = category_start(layout, horizontal);
    const auto slot = category_extent(layout, horizontal) / static_cast<double>(data.categories.size());
    for (std::size_t i = 0; i < data.categories.size(); ++i) {
        const auto position = start + slot * static_cast<double>(i);
        auto* region = horizontal
            ? plot.add_child<SVG::Rect>(layout.plot_left, position, layout.plot_right - layout.plot_left, slot)
            : plot.add_child<SVG::Rect>(position, layout.plot_top, slot, layout.plot_bottom - layout.plot_top);
        region->set_attrs({
            {"class", "bar-category-region"}, {"data-category-index", std::to_string(i)},
            {"data-category-key", data.category_keys[i]},
            {"fill", "none"}, {"pointer-events", "none"}, {"aria-hidden", "true"},
        });
    }
}

inline void draw_area_markers(SVG::SVG& plot, const Series& series, std::size_t index,
                              const LinearScale& x, const LinearScale& y,
                              const std::string& color, const std::string& clip) {
    const auto& [values, scale] = series.marker_areas;
    for (std::size_t j = 0; j < values.size(); ++j) {
        if (values[j] == 0) continue;
        const auto& point = series.points[j];
        auto* marker = plot.add_child<SVG::Circle>(x.map(point.x), y.map(point.y), area_radius(scale, values[j]));
        const auto value = observed_number(values[j]);
        marker->set_attrs({
            {"class", "line-marker " + color}, {"fill-opacity", "0.24"},
            {"stroke", "var(--svgplot-color)"}, {"stroke-width", "1.6"},
            {"data-series-index", std::to_string(index)}, {"data-point-index", std::to_string(j)},
            {"data-marker-value", value},
        });
        if (!clip.empty()) marker->set_attr("clip-path", clip);
        marker->add_child<SVG::Title>(series.label + " (" + observed_number(point.y) + ") " +
                                      value + (scale.unit.empty() ? "" : " " + scale.unit));
    }
}

inline void draw_shared_lines(SVG::SVG& root, SVG::SVG& plot, const ResolvedObservations& data,
                              const LinearScale& x, const std::array<LinearScale, 2>& scales,
                              CssColorRegistry& registry, const std::vector<std::string>& colors,
                              const std::array<std::string, 2>& clip) {
    const auto color = core_css_vars(root).var(CoreCssVar::Color);
    const auto apply_clip = [&](SVG::Element& element, YAxis side) {
        const auto& reference = clip[axis_index(side)];
        if (!reference.empty()) element.set_attr("clip-path", reference);
    };
    const auto radius = line_marker_radius;
    const auto dim = SVG::to_string(radius * 2);
    auto* symbol = root.defs()->symbol("svgplot-line-marker");
    symbol->set_attr("viewBox", "0 0 " + number(radius * 2) + " " + number(radius * 2));
    symbol->add_child<SVG::Circle>(radius, radius, radius);
    for (std::size_t i = 0; i < data.series.size(); ++i) {
        const auto& [series, side] = data.series[i];
        if (series.points.empty()) continue;
        const LineScales scale{x, scales[axis_index(side)], TickMode::Auto};
        for (std::size_t j = 0; j < series.bands.size(); ++j) {
            const auto& band = series.bands[j];
            const auto geometry = line_band_geometry(series.points, band, scale);
            const auto cls = registry.class_for(root, palette::series_color(band.color.empty() ? series.color : band.color, i));
            auto* group = plot.add_child<SVG::Group>();
            group->class_list().add("line-band").add(cls);
            apply_clip(*group, side);
            group->set_attrs({{"pointer-events", "none"}, {"data-series-index", std::to_string(i)}, {"data-band-index", std::to_string(j)}});
            group->add_child<SVG::Path>()->set_attrs({{"d", geometry.fill}, {"fill", color}, {"fill-opacity", "0.18"}});
            if (band.dashed_edges) {
                group->add_child<SVG::Path>()->set_attrs({{"d", geometry.edges}, {"fill", "none"}, {"stroke", color},
                    {"stroke-width", "1.2"}, {"stroke-opacity", "0.7"}, {"stroke-dasharray", "5 4"}});
            }
        }
    }
    for (std::size_t i = 0; i < data.series.size(); ++i) {
        const auto& [series, side] = data.series[i];
        if (series.points.empty()) continue;
        const auto& y = scales[axis_index(side)];
        auto* path = plot.add_child<SVG::Path>();
        path->class_list().add("line-series").add(colors[i]);
        apply_clip(*path, side);
        path->set_attrs({
            {"stroke", color}, {"stroke-width", "2.4"}, {"fill", "none"},
            {"d", line_path_data(series.points, {x, y, TickMode::Auto})}, {"data-series-index", std::to_string(i)},
        });
        if (!series.marker_areas.values.empty()) {
            draw_area_markers(plot, series, i, x, y, colors[i], clip[axis_index(side)]);
            continue;
        }
        for (std::size_t j = 0; j < series.points.size(); ++j) {
            const auto& point = series.points[j];
            auto* marker = plot.add_child<SVG::Use>(SVG::SVGAttrib{
                {"class", "line-marker " + colors[i]}, {"href", symbol->href()}, {"width", dim}, {"height", dim},
                {"x", SVG::to_string(x.map(point.x) - radius)}, {"y", SVG::to_string(y.map(point.y) - radius)},
                {"data-series-index", std::to_string(i)}, {"data-point-index", std::to_string(j)},
            });
            apply_clip(*marker, side);
        }
    }
}

inline std::pair<std::vector<std::string>, CategoryLabelPlan> shared_category_labels(
    std::vector<std::string> labels, const ChartLayout& layout, int count, bool horizontal = false) {
    if (horizontal && !labels.empty()) {
        const auto capacity = std::max(1, static_cast<int>(std::floor(category_extent(layout, true) / 14.0)));
        count = count > 0 ? std::min(capacity, count) : capacity;
    }
    if (count > 0) {
        std::vector<std::size_t> visible;
        for (std::size_t i = 0; i < labels.size(); ++i) {
            if (!labels[i].empty()) visible.push_back(i);
        }
        if (static_cast<std::size_t>(count) < visible.size()) {
            std::vector<std::string> sparse(labels.size());
            if (count == 1) {
                const auto i = visible.front();
                sparse[i] = std::move(labels[i]);
            } else {
                for (int tick = 0; tick < count; ++tick) {
                    const auto position = static_cast<double>(tick) * (visible.size() - 1) / (count - 1);
                    const auto i = visible[static_cast<std::size_t>(std::round(position))];
                    sparse[i] = std::move(labels[i]);
                }
            }
            labels = std::move(sparse);
        }
    }
    if (horizontal) return {std::move(labels), {}};
    auto plan = plan_category_labels(labels, layout);
    if (count > 0 && plan.stride > 1) {
        // Clamp the candidate list to the same spacing rule as automatic
        // labels, reserving room for the ending label whenever it fits.
        const auto last = std::find_if(labels.rbegin(), labels.rend(), [](const auto& label) { return !label.empty(); });
        if (last != labels.rend()) {
            const auto endpoint = labels.size() - 1 - static_cast<std::size_t>(last - labels.rbegin());
            std::optional<std::size_t> previous;
            for (std::size_t i = 0; i < labels.size(); ++i) {
                if (labels[i].empty()) continue;
                if (previous && (i - *previous < plan.stride ||
                                 (i != endpoint && endpoint - i < plan.stride))) {
                    labels[i].clear();
                } else {
                    previous = i;
                }
            }
        }
        plan = plan_category_labels(labels, layout);
        plan.stride = 1; // The remaining labels already meet the spacing rule.
    }
    return {std::move(labels), plan};
}

inline double rounded_svg_coordinate(double value) {
    return std::stod(SVG::to_string(value));
}

inline void size_cartesian_plot(SVG::SVG& plot, SVG::Element::BoundingBox box) {
    const auto width = SVG::to_string(box.x2 - box.x1);
    const auto height = SVG::to_string(box.y2 - box.y1);
    plot.set_attrs({
        {"width", width}, {"height", height},
        {"viewBox", SVG::to_string(box.x1) + " " + SVG::to_string(box.y1) + " " + width + " " + height},
    });
    plot.layout_bbox({0.0, plot.width(), 0.0, plot.height()});
}

class CartesianClipPath : public SVG::Element {
public:
    std::string tag() const override { return "clipPath"; }
protected:
    std::unique_ptr<SVG::Element> clone_element_impl() const override { return clone_as<CartesianClipPath>(); }
};

inline std::string register_cartesian_clip(SVG::SVG& root, Bounds x, Bounds y, std::size_t axis) {
    const auto id = "svgplot-clip-axis-" + std::to_string(axis);
    auto* clip = root.defs()->add_child<CartesianClipPath>();
    clip->set_attrs({{"id", id}, {"clipPathUnits", "userSpaceOnUse"}});
    clip->add_child<SVG::Rect>(x.min, y.min, x.max - x.min, y.max - y.min);
    return "url(#" + id + ")";
}

inline Chart render_resolved_cartesian(const ResolvedObservations& data, CartesianChartOptions options,
                                       bool bars, BarLayout mode, bool horizontal, auto&& draw_bars) {
    const auto axes = plan_value_axes(data, options, bars, mode);
    // Reserve measured label gutters before deciding how many category labels fit.
    const auto gutter = [](const AxisPlan& axis) {
        return axis.active ? axis.label_width + (axis.label.empty() ? 14.0 : 36.0) : 0.0;
    };
    if (horizontal) {
        // Category text can extend the viewport. Keep the configured plot
        // width even when a row has a particularly long label.
        const auto half_tick_width = std::max(axes[0].label_width, axes[1].label_width) / 2;
        options.margins.left = std::max(options.margins.left, half_tick_width);
        options.margins.right = std::max(options.margins.right, half_tick_width);
    } else {
        options.margins.left = std::max(options.margins.left, gutter(axes[0]));
        options.margins.right = std::max(options.margins.right, gutter(axes[1]));
    }
    const auto layout = chart_layout(options);
    if (!(layout.plot_left < layout.plot_right && layout.plot_top < layout.plot_bottom)) {
        throw std::invalid_argument("Chart dimensions must leave room for its axes");
    }
    const Bounds value_range = horizontal ? Bounds{layout.plot_left, layout.plot_right}
                                          : Bounds{layout.plot_bottom, layout.plot_top};
    const std::array scales{LinearScale(axes[0].active ? axes[0].domain : Bounds{0, 1}, value_range),
                             LinearScale(axes[1].active ? axes[1].domain : Bounds{0, 1}, value_range)};
    SVG::SVG root(SVG::SVGAttrib{{"xmlns", "http://www.w3.org/2000/svg"}});
    add_common_styles(root);
    if (bars) add_bar_chart_styles(root);
    else add_line_chart_styles(root);
    add_responsive_chart_root_attrs(root, options, bars ? "Bar chart" : "Line chart");
    std::string description;
    if (!axes[0].label.empty()) description = std::string(horizontal ? "Bottom axis: " : "Left axis: ") + axes[0].label;
    if (!axes[1].label.empty()) {
        if (!description.empty()) description += ". ";
        description += std::string(horizontal ? "Top axis: " : "Right axis: ") + axes[1].label;
    }
    if (!description.empty()) root.set_attr("aria-description", description);
    const auto color = core_css_vars(root).var(CoreCssVar::Color);
    root.style(".value-axis text").set_attr("fill", color);
    root.style(".value-axis-mark").set_attrs({{"stroke", color}, {"stroke-width", "1.2"}});

    auto& frame = *root.add_child<SVG::Group>();
    auto& plot = *frame.add_child<SVG::SVG>(SVG::SVGAttrib{{"x", "0"}, {"y", "0"}});
    CssColorRegistry registry(core_css_vars(root));
    std::vector<LegendItem> legend;
    std::vector<std::string> colors;
    bool has_bands = false;
    for (std::size_t i = 0; i < data.series.size(); ++i) {
        const auto& series = data.series[i].series;
        const auto actual_color = palette::series_color(series.color, i);
        colors.push_back(registry.class_for(root, actual_color));
        if (!series.label.empty()) legend.push_back({series.label, actual_color, "", bars ? LegendMarker::Bar : LegendMarker::Line});
        for (const auto& band : series.bands) {
            if (!band.label.empty()) {
                has_bands = true;
                legend.push_back({band.label, band.color.empty() ? actual_color : band.color, "", LegendMarker::Square});
            }
        }
    }
    if (legend.size() <= 1 && !has_bands) legend.clear();
    if (horizontal) add_axis_line(plot, layout.plot_left, layout.plot_left, layout.plot_top, layout.plot_bottom);
    else add_axis_line(plot, layout.plot_left, layout.plot_right, layout.plot_bottom, layout.plot_bottom);
    for (std::size_t i = 0; i < axes.size(); ++i) {
        if (!axes[i].active) continue;
        const auto axis_color = registry.class_for(root, axes[i].color);
        const auto grid = i == 0 || !axes[0].active;
        if (horizontal) draw_horizontal_value_axis(plot, layout, axes[i], scales[i], axis_color, i == 1, grid);
        else draw_value_axis(plot, layout, axes[i], scales[i], axis_color, i == 1, grid);
    }
    if (bars) {
        std::optional<double> prior_zero;
        for (std::size_t i = 0; i < axes.size(); ++i) {
            if (!axes[i].active || axes[i].domain.min >= 0) continue;
            const auto zero = scales[i].map(0);
            if (prior_zero && std::abs(*prior_zero - zero) < 1e-6) continue;
            if (horizontal) add_axis_line(plot, zero, zero, layout.plot_top, layout.plot_bottom);
            else add_axis_line(plot, layout.plot_left, layout.plot_right, zero, zero);
            prior_zero = zero;
        }
    }
    const auto category_labels = data.type == BottomAxisType::Category || bars;
    const auto [labels, label_plan] = shared_category_labels(data.categories, layout, options.axes.bottom.ticks, horizontal);
    std::optional<LinearScale> x;
    if (!bars) x.emplace(shared_x_domain(data, options), Bounds{layout.plot_left, layout.plot_right});
    if (horizontal) {
        const auto slot = category_extent(layout, true) / std::max<std::size_t>(1, labels.size());
        double width = 0;
        for (std::size_t i = 0; i < labels.size(); ++i) {
            if (labels[i].empty()) continue;
            const auto y = layout.plot_top + slot * (i + 0.5);
            auto* label = plot.add_child<SVG::Text>(layout.plot_left - 9, y + 4, labels[i]);
            style_text(label, 11.0, "end");
            label->set_attr("class", "bar-label");
            width = std::max(width, SVG::detail::TextEstimator(labels[i], 11, "").estimate().width);
        }
        const auto& key_label = axis_field_configured(options.axes.bottom.label) ? options.axes.bottom.label.get() : options.x_label;
        if (!key_label.empty()) {
            const auto x = layout.plot_left - width - 23;
            const auto y = (layout.plot_top + layout.plot_bottom) / 2;
            auto* title = plot.add_child<SVG::Text>(x, y, key_label);
            style_text(title, 13.0);
            title->set_attr("class", "left-axis-title");
            title->transform().rotate(-90, x, y);
        }
    } else if (category_labels) {
        add_category_labels(plot, labels, layout, label_plan);
    } else {
        for (const auto& tick : shared_x_ticks(data, options, *x)) {
            const auto position = x->map(tick.value);
            auto* label = plot.add_child<SVG::Text>(position, layout.plot_bottom + 21.0, tick.label);
            style_text(label, 11.0);
            label->set_attr("class", "x-tick");
        }
    }
    const auto x_label = axis_field_configured(options.axes.bottom.label) ? options.axes.bottom.label.get() : options.x_label;
    if (!horizontal && !x_label.empty()) {
        auto* label = plot.add_child<SVG::Text>((layout.plot_left + layout.plot_right) / 2.0,
            std::max(layout.plot_bottom + 42.0, label_plan.min_axis_title_y), x_label);
        style_text(label, 13.0);
        label->set_attr("class", "bottom-axis-title");
    }
    auto plot_box = plot.get_bbox();
    if (bars && !data.categories.empty()) {
        // All bars lie in these category slots. The last slot's origin and
        // width are serialized independently, so include their rounded sum.
        const auto count = static_cast<double>(data.categories.size());
        const auto slot = (layout.plot_right - layout.plot_left) / count;
        const auto horizontal_slot = (layout.plot_bottom - layout.plot_top) / count;
        const auto region_right = horizontal
            ? rounded_svg_coordinate(layout.plot_left) + rounded_svg_coordinate(layout.plot_right - layout.plot_left)
            : rounded_svg_coordinate(layout.plot_left + (count - 1) * slot) + rounded_svg_coordinate(slot);
        const auto region_bottom = horizontal
            ? rounded_svg_coordinate(layout.plot_top + (count - 1) * horizontal_slot) + rounded_svg_coordinate(horizontal_slot)
            : rounded_svg_coordinate(layout.plot_top) + rounded_svg_coordinate(layout.plot_bottom - layout.plot_top);
        plot_box = plot_box + SVG::Element::BoundingBox{rounded_svg_coordinate(layout.plot_left), region_right,
                                                       rounded_svg_coordinate(layout.plot_top), region_bottom};
        draw_bars(plot, data, scales, layout, colors, mode, axes, horizontal, registry, root);
        draw_bar_category_regions(plot, data, layout, horizontal);
    } else if (!bars) {
        const double radius = std::max(axes[0].marker_radius, axes[1].marker_radius);
        const auto marker_x = data.exact_bottom
            ? Bounds{layout.plot_left, layout.plot_right} : marker_extent(*x, data.x_extent, radius);
        std::array<std::string, 2> clip;
        for (std::size_t i = 0; i < axes.size(); ++i) {
            if (!std::isfinite(axes[i].markers.min)) continue;
            const auto marker_y = axes[i].exact
                ? Bounds{layout.plot_top, layout.plot_bottom} : marker_extent(scales[i], axes[i].markers, radius);
            plot_box = plot_box + SVG::Element::BoundingBox{marker_x.min, marker_x.max, marker_y.min, marker_y.max};
            if (data.exact_bottom || axes[i].exact) {
                const auto clip_x = data.exact_bottom ? marker_x
                    : Bounds{marker_x.min - radius, marker_x.max + radius};
                const auto clip_y = axes[i].exact ? marker_y
                    : Bounds{layout.plot_top - radius * 2, layout.plot_bottom + radius * 2};
                clip[i] = register_cartesian_clip(root, clip_x, clip_y, i);
            }
        }
        draw_shared_lines(root, plot, data, *x, scales, registry, colors, clip);
    }
    size_cartesian_plot(plot, plot_box);
    const auto legend_layout = measure_legend(legend, options.legend);
    const auto legend_place = place_legend(svg_region_layout(plot), legend_layout, options.legend, 0.0);
    add_legend(frame, root, registry, legend, options.legend, legend_place.x, legend_place.y, legend_place.max_width);
    frame.layout_bbox(plot.layout_bbox() + legend_bbox(legend_layout, legend_place));
    add_chart_title(root, options, frame);
    root.responsive_autoscale(SVG::AutoscaleOptions({8, 8, 8, 8}, false));
    return Chart(std::move(root));
}

inline Chart render_cartesian(const std::vector<CartesianSeries>& input, CartesianChartOptions options,
                              bool bars, BarLayout mode = BarLayout::Grouped,
                              BarOrientation orientation = BarOrientation::Vertical) {
    const auto horizontal = bars && orientation == BarOrientation::Horizontal;
    options.axes = resolve_cartesian_axes(std::move(options.axes), horizontal);
    if (options.axes.bottom.ticks < 0 || options.x_ticks < 1) {
        throw std::invalid_argument("Key axis tick counts must be positive");
    }
    const auto data = resolve_observations(input, options.axes.bottom, bars);
    return render_resolved_cartesian(data, std::move(options), bars, mode, horizontal,
        [](auto& plot, const auto& data, const auto& scales, const auto& layout, const auto& colors,
           auto mode, const auto& axes, bool horizontal, auto&, auto&) {
            draw_shared_bars(plot, data, scales, layout, colors, mode, axes, horizontal);
        });
}

} // namespace svgplot::detail
