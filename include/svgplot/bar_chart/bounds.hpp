#pragma once

#include "../core/bounds.hpp"
#include "../core/layout.hpp"
#include "../scale.hpp"
#include "../types.hpp"
#include "types.hpp"

#include <limits>
#include <stdexcept>
#include <vector>

namespace svgplot::detail {

struct BarInterval {
    double start;
    double end;
};

struct BarStack {
    double negative = 0;
    double positive = 0;

    BarInterval add(double value) {
        auto& total = value < 0 ? negative : positive;
        const auto start = total;
        const auto limit = std::numeric_limits<double>::max();
        if (!std::isfinite(value) || std::abs(value) > limit - std::abs(total)) {
            throw std::invalid_argument("Stacked bar total must be finite");
        }
        total += value;
        return {start, total};
    }
};

inline void extend_bar_bounds(Bounds& bounds, double value) {
    if (!std::isfinite(value)) throw std::invalid_argument("Bar value must be finite");
    bounds.min = std::min(bounds.min, value);
    bounds.max = std::max(bounds.max, value);
}

struct BarGeometry {
    double top;
    double height;
};

inline BarGeometry bar_geometry(const LinearScale& scale, BarInterval interval) {
    const auto start = scale.map(interval.start);
    const auto end = scale.map(interval.end);
    return {std::min(start, end), std::abs(end - start)};
}

inline bool integral_bar_values(const std::vector<Bar>& bars) {
    for (const auto& bar : bars) {
        if (!integral_value(bar.value)) {
            return false;
        }
    }
    return !bars.empty();
}

// Include zero and keep the legacy nonnegative tick behavior.
inline Bounds bar_value_domain(Bounds data, TickMode tick_mode, int tick_count) {
    const Bounds bounds{std::min(0.0, data.min), std::max(0.0, data.max)};
    const bool empty = bounds.min == 0.0 && bounds.max == 0.0;
    if (std::max(-bounds.min, bounds.max) >= 1e15) return bounds;
    if (tick_mode == TickMode::Integer) {
        const auto padded_min = bounds.min * 1.1;
        const auto padded_max = bounds.max * 1.1;
        return LinearScale::nice_integer_domain({
            std::isfinite(padded_min) ? padded_min : bounds.min,
            empty ? 1.0 : std::isfinite(padded_max) ? padded_max : bounds.max,
        }, tick_count);
    }
    return LinearScale::nice_domain({bounds.min, empty ? 1.0 : bounds.max}, tick_count);
}

inline Bounds bar_value_domain(double maximum, TickMode mode, int ticks) {
    return bar_value_domain(Bounds{0, maximum}, mode, ticks);
}

inline LinearScale bar_y_scale(Bounds data, TickMode mode, int ticks, const ChartLayout& layout) {
    const auto domain = bar_value_domain(data, mode, ticks);
    return LinearScale(domain, {layout.plot_bottom, layout.plot_top});
}

inline LinearScale bar_y_scale(double maximum, TickMode mode, int ticks, const ChartLayout& layout) {
    return bar_y_scale(Bounds{0, maximum}, mode, ticks, layout);
}

} // namespace svgplot::detail
