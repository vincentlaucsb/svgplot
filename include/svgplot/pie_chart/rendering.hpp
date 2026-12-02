#pragma once

#include "../core/rendering.hpp"
#include "../legend/legend.hpp"
#include "types.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <numbers>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace svgplot::detail {

class PieSum {
public:
    void add(long double value) {
        const auto corrected = value - error_;
        const auto next = total_ + corrected;
        error_ = (next - total_) - corrected;
        total_ = next;
    }

    [[nodiscard]] long double value() const { return total_; }

private:
    long double total_{};
    long double error_{};
};

inline std::string pie_number(long double value, std::optional<int> precision = {},
                              int significant_digits = 12) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    if (precision) {
        out << std::fixed << std::setprecision(*precision);
    } else {
        out << std::setprecision(significant_digits);
    }
    out << (value == 0.0L ? 0.0L : value);
    return out.str();
}

inline std::string pie_value_with_unit(std::string value, std::string_view unit) {
    if (!unit.empty()) {
        if (unit != "%") value += " ";
        value += unit;
    }
    return value;
}

inline std::string format_pie_total(double divisor, long double normalized,
                                    PieValueMode mode, const PieTotalFormat& format) {
    int divisor_exponent = 0;
    int scale_exponent = 0;
    const auto significand = std::frexp(static_cast<long double>(divisor), &divisor_exponent) *
        std::frexp(static_cast<long double>(format.scale), &scale_exponent) * normalized;
    const auto exponent = divisor_exponent + scale_exponent;
    const auto total = std::ldexp(significand, exponent);
    auto unit = std::string_view(format.unit);
    if (unit.empty() && mode == PieValueMode::Percent) unit = "%";

    if (std::isfinite(total)) {
        return pie_value_with_unit(pie_number(total, format.precision), unit);
    }

    // Even platforms with double-width long double can describe totals above DBL_MAX.
    const auto decimal = std::log10(significand) +
        static_cast<long double>(exponent) * std::log10(2.0L);
    const auto power = static_cast<int>(std::floor(decimal));
    return pie_value_with_unit(
        pie_number(std::pow(10.0L, decimal - power), format.precision) +
        "e+" + std::to_string(power), unit);
}

inline void add_pie_point(std::ostream& path, double radius, long double turn) {
    if (turn == 0.0L || turn == 1.0L) {
        path << "0 " << -radius;
        return;
    }
    if (turn == 0.5L) {
        path << "0 " << radius;
        return;
    }
    const auto angle = turn * 2.0L * std::numbers::pi_v<long double>;
    path << radius * std::sin(angle) << ' ' << -radius * std::cos(angle);
}

inline void add_pie_arc(std::ostream& path, double radius, long double end, bool clockwise) {
    path << " A " << radius << ' ' << radius << " 0 0 " << (clockwise ? 1 : 0) << ' ';
    add_pie_point(path, radius, end);
}

inline void add_pie_sweep(std::ostream& path, double radius, long double start,
                          long double end, bool clockwise) {
    // SVG renderers can treat the endpoints of an almost full arc as coincident.
    if (std::abs(end - start) > 0.5L) {
        add_pie_arc(path, radius, (start + end) / 2.0L, clockwise);
    }
    add_pie_arc(path, radius, end, clockwise);
}

inline std::string pie_path(double outer, double inner, long double start,
                            long double end, bool whole) {
    std::ostringstream path;
    path.imbue(std::locale::classic());
    path << std::setprecision(15);
    path << "M ";
    add_pie_point(path, outer, start);

    // An SVG arc with coincident endpoints draws nothing, so a full ring needs two.
    if (whole) {
        add_pie_arc(path, outer, 0.5L, true);
        add_pie_arc(path, outer, 0.0L, true);
        if (inner > 0.0) {
            path << " Z M ";
            add_pie_point(path, inner, 0.0L);
            add_pie_arc(path, inner, 0.5L, false);
            add_pie_arc(path, inner, 0.0L, false);
        }
    } else {
        add_pie_sweep(path, outer, start, end, true);
        if (inner > 0.0) {
            path << " L ";
            add_pie_point(path, inner, end);
            add_pie_sweep(path, inner, end, start, false);
        } else {
            path << " L 0 0";
        }
    }
    path << " Z";
    return path.str();
}

inline void add_pie_center(SVG::Element& plot, double radius, const std::string& total,
                           const std::string& label, const char* label_class = "pie-center-label") {
    if (total.empty() && label.empty()) return;

    // Fit both lines in the square inscribed in the center opening.
    const auto width = radius * std::numbers::sqrt2;
    const auto gap = std::min(4.0, width * 0.1);
    const auto line_height = total.empty() || label.empty() ? width : (width - gap) / 2.0;
    const auto font_size = [&](const std::string& text, double preferred, bool bold) {
        SVG::Text sample(0.0, 0.0, text);
        sample.set_attr("font-size", "1");
        if (bold) sample.set_attr("font-weight", "700");
        const auto bounds = sample.get_bbox();
        // Leave room for fallback fonts and differences between glyph estimates and shaping.
        const auto width_per_em = (bounds.x2 - bounds.x1) * 1.2;
        return std::min({preferred, line_height / 1.4, width / width_per_em});
    };
    const auto total_size = total.empty() ? 0.0 : font_size(total, 22.0, true);
    const auto label_size = label.empty() ? 0.0 : font_size(label, 14.0, false);
    const auto add_line = [&](const std::string& text, double size, double y, const char* css_class) {
        if (size <= 0.0) return;
        auto* line = plot.add_child<SVG::Text>(0.0, y, text);
        line->set_attrs({
            {"class", css_class},
            {"font-size", pie_number(size)},
            {"text-anchor", "middle"},
            {"dominant-baseline", "middle"},
        });
    };
    add_line(total, total_size, label_size > 0.0 ? -(label_size + gap) / 2.0 : 0.0,
             "pie-center-total");
    add_line(label, label_size, total_size > 0.0 ? (total_size + gap) / 2.0 : 0.0,
             label_class);
}

inline SVG::Element::BoundingBox add_pie_legend(SVG::Element& frame, SVG::SVG& root,
                                               CssColorRegistry& colors,
                                               const std::vector<LegendItem>& items,
                                               const PieOptions& options, double radius) {
    const SVG::Element::BoundingBox disk{-radius, radius, -radius, radius};
    if (!options.legend.visible || items.empty()) return disk;

    auto& legend = *frame.add_child<SVG::Group>();
    add_legend(legend, root, colors, items, options.legend, 0.0, 0.0, options.width);
    SVG::Element::BoundingBox bounds{NAN, NAN, NAN, NAN};
    for (const auto* item : legend.descendants()) bounds = bounds + item->layout_bbox();
    auto x = -(bounds.x1 + bounds.x2) / 2.0;
    auto y = -(bounds.y1 + bounds.y2) / 2.0;
    const auto spacing = radius + options.legend.gap;
    switch (options.legend.position) {
        case LegendPosition::Top: y = -spacing - bounds.y2; break;
        case LegendPosition::Right: x = spacing - bounds.x1; break;
        case LegendPosition::Bottom: y = spacing - bounds.y1; break;
        case LegendPosition::Left: x = -spacing - bounds.x2; break;
    }
    legend.transform().translate(x, y);
    return disk + SVG::Element::BoundingBox{
        bounds.x1 + x, bounds.x2 + x, bounds.y1 + y, bounds.y2 + y,
    };
}

} // namespace svgplot::detail
