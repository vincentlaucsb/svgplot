#pragma once

#include "../core/bounds.hpp"
#include "../core/layout.hpp"
#include "../core/svg_backend.hpp"
#include "../scale.hpp"
#include "types.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace svgplot::detail {

inline constexpr double line_marker_radius = 3.2;

struct LineDataBounds {
    Bounds x;
    Bounds y;
    double marker_radius = line_marker_radius;
};

inline double area_radius(const MarkerScale& scale, double value) {
    // Separate square roots keep the intermediate ratio in range.
    return scale.radius * (std::sqrt(value) / std::sqrt(scale.value));
}

inline double marker_padding(const Series& series) {
    const auto& [values, scale] = series.marker_areas;
    if (values.empty()) return line_marker_radius;
    if (values.size() != series.points.size())
        throw std::invalid_argument("Expected one marker area per line point");
    if (!(scale.value > 0 && scale.radius > 0 && std::isfinite(scale.value) && std::isfinite(scale.radius)))
        throw std::invalid_argument("Marker reference value and radius must be positive and finite");
    double maximum = 0;
    for (double value : values) {
        if (value < 0 || !std::isfinite(value))
            throw std::invalid_argument("Marker areas must be finite and nonnegative");
        maximum = std::max(maximum, value);
    }
    const double radius = area_radius(scale, maximum);
    if (!std::isfinite(2 * radius)) throw std::invalid_argument("Marker diameter exceeds the numeric range");
    // Include the outline and round outwards before the viewport is serialized.
    return std::ceil(radius + 1);
}

inline LineDataBounds point_bounds(const std::vector<Series>& series) {
    constexpr Bounds empty{std::numeric_limits<double>::max(), std::numeric_limits<double>::lowest()};
    LineDataBounds bounds{empty, empty};
    for (const auto& s : series) {
        bounds.marker_radius = std::max(bounds.marker_radius, marker_padding(s));
        for (const auto& p : s.points) {
            bounds.x.min = std::min(bounds.x.min, p.x);
            bounds.x.max = std::max(bounds.x.max, p.x);
            bounds.y.min = std::min(bounds.y.min, p.y);
            bounds.y.max = std::max(bounds.y.max, p.y);
        }
        for (const auto& band : s.bands) {
            if (band.ranges.size() != s.points.size()) {
                throw std::invalid_argument("line band requires one range per series point");
            }
            for (const auto& range : band.ranges) {
                if (!std::isfinite(range.low) || !std::isfinite(range.high) || range.low > range.high) {
                    throw std::invalid_argument("line band requires finite, ordered low and high values");
                }
                bounds.y.min = std::min(bounds.y.min, range.low);
                bounds.y.max = std::max(bounds.y.max, range.high);
            }
        }
    }
    if (bounds.x.min == empty.min) {
        throw std::invalid_argument("line chart requires at least one point");
    }
    return bounds;
}

inline Bounds marker_extent(const LinearScale& scale, Bounds data, double radius) {
    // <use> stores its origin at SVG attribute precision. Round only the two
    // extreme origins so even a subpixel plot fits the markers it actually emits.
    const auto origin = [&](double value) {
        return std::stod(SVG::to_string(scale.map(value) - radius));
    };
    const auto a = origin(data.min);
    const auto b = origin(data.max);
    return {std::min(a, b), std::max(a, b) + 2.0 * radius};
}

inline void size_line_plot(SVG::SVG& plot, const LineDataBounds& data,
                           const LinearScale& x_scale, const LinearScale& y_scale,
                           double marker_radius) {
    const auto x = marker_extent(x_scale, data.x, marker_radius);
    const auto y = marker_extent(y_scale, data.y, marker_radius);
    // Only axes and labels are present here, including any rotated axis label.
    const auto box = plot.get_bbox() + SVG::Element::BoundingBox{x.min, x.max, y.min, y.max};
    const auto width = SVG::to_string(box.x2 - box.x1);
    const auto height = SVG::to_string(box.y2 - box.y1);
    plot.set_attrs({
        {"width", width}, {"height", height},
        {"viewBox", SVG::to_string(box.x1) + " " + SVG::to_string(box.y1) + " " + width + " " + height},
    });
    plot.layout_bbox({0.0, plot.width(), 0.0, plot.height()});
}

inline bool integral_y_values(const std::vector<Series>& series) {
    bool found = false;
    for (const auto& s : series) {
        for (const auto& p : s.points) {
            found = true;
            if (!integral_value(p.y)) {
                return false;
            }
        }
        for (const auto& band : s.bands) {
            for (const auto& range : band.ranges) {
                if (!integral_value(range.low) || !integral_value(range.high)) {
                    return false;
                }
            }
        }
    }
    return found;
}

struct LineScales {
    LinearScale x;
    LinearScale y;
    TickMode y_tick_mode;
};

inline LineScales line_scales(const LineDataBounds& data, bool integral_y,
                              const ChartOptions& options, const ChartLayout& layout) {
    const auto mode = resolve_tick_mode(options.y_tick_mode, integral_y);
    const auto y_bounds = padded(data.y);
    const auto y_domain = mode == TickMode::Integer
        ? LinearScale::nice_integer_domain(y_bounds, options.y_ticks) : y_bounds;
    return {LinearScale(options.x_domain.value_or(padded(data.x, 0.02)), {layout.plot_left, layout.plot_right}),
            LinearScale(y_domain, {layout.plot_bottom, layout.plot_top}), mode};
}

inline void append_line_coordinate(std::string& data, double value) {
    // Sign, integer digits, decimal point and six fractional digits fit even for DBL_MAX.
    char buffer[std::numeric_limits<double>::max_exponent10 + 12];
    const auto end = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::fixed, 6).ptr;
    data.append(buffer, end);
}

inline void append_line_point(std::string& data, const char* command, Point point, const LineScales& scales) {
    data += command;
    append_line_coordinate(data, scales.x.map(point.x));
    data += ' ';
    append_line_coordinate(data, scales.y.map(point.y));
}

inline std::string line_path_data(const std::vector<Point>& points, const LineScales& scales) {
    std::string data;
    data.reserve(points.size() * 26); // Typical " L 123.456789 123.456789" command.
    for (const auto& point : points) {
        append_line_point(data, data.empty() ? "M " : " L ", point, scales);
    }
    return data;
}

struct LineBandGeometry {
    std::string fill;
    std::string edges;
};

inline LineBandGeometry line_band_geometry(const std::vector<Point>& points, const LineBand& band,
                                           const LineScales& scales) {
    LineBandGeometry geometry;
    geometry.fill.reserve(points.size() * 52 + 2);
    for (std::size_t i = 0; i < points.size(); ++i) {
        append_line_point(geometry.fill, i == 0 ? "M " : " L ",
                          {points[i].x, band.ranges[i].high}, scales);
    }
    if (band.dashed_edges) {
        geometry.edges = geometry.fill;
    }
    const bool monotonic_x = std::ranges::is_sorted(points, std::ranges::less{}, &Point::x) ||
                             std::ranges::is_sorted(points, std::ranges::greater{}, &Point::x);
    if (monotonic_x) {
        for (std::size_t i = points.size(); i > 0; --i) {
            append_line_point(geometry.fill, " L ", {points[i - 1].x, band.ranges[i - 1].low}, scales);
        }
        geometry.fill += " Z";
    } else {
        // Backtracking would cancel overlapping areas in a single polygon. Give
        // each segment the same winding so one path fills their union uniformly.
        geometry.fill.clear();
        for (std::size_t i = 1; i < points.size(); ++i) {
            const auto left = points[i - 1].x <= points[i].x ? i - 1 : i;
            const auto right = left == i ? i - 1 : i;
            append_line_point(geometry.fill, i == 1 ? "M " : " M ",
                              {points[left].x, band.ranges[left].high}, scales);
            append_line_point(geometry.fill, " L ", {points[right].x, band.ranges[right].high}, scales);
            append_line_point(geometry.fill, " L ", {points[right].x, band.ranges[right].low}, scales);
            append_line_point(geometry.fill, " L ", {points[left].x, band.ranges[left].low}, scales);
            geometry.fill += " Z";
        }
    }
    if (band.dashed_edges) {
        for (std::size_t i = 0; i < points.size(); ++i) {
            append_line_point(geometry.edges, i == 0 ? " M " : " L ",
                              {points[i].x, band.ranges[i].low}, scales);
        }
    }
    return geometry;
}

} // namespace svgplot::detail
