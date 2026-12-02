#pragma once

#include "../chart.hpp"
#include "../core/palette.hpp"
#include "rendering.hpp"
#include "types.hpp"

#include <algorithm>
#include <cmath>
#include <concepts>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace svgplot {

class PieChart {
public:
    PieChart& slice(std::string label, double value, std::optional<std::string> color = {}) {
        return slice(PieSlice{std::move(label), value, std::move(color)});
    }

    PieChart& slice(PieSlice item) {
        validate_slice(item);
        slices_.push_back(std::move(item));
        return *this;
    }

    template<std::ranges::input_range Range>
        requires std::constructible_from<PieSlice, std::ranges::range_reference_t<Range>>
    PieChart& slices(Range&& items) {
        std::vector<PieSlice> batch;
        for (auto&& item : items) {
            batch.emplace_back(std::forward<decltype(item)>(item));
            validate_slice(batch.back());
        }
        slices_.insert(slices_.end(), std::make_move_iterator(batch.begin()),
                       std::make_move_iterator(batch.end()));
        return *this;
    }

    PieChart& slices(std::initializer_list<PieSlice> items) {
        return slices<std::initializer_list<PieSlice>&>(items);
    }

    PieChart& value_mode(PieValueMode mode) {
        value_mode_ = mode;
        return *this;
    }

    PieChart& inner_radius(double ratio) {
        if (!std::isfinite(ratio) || ratio < 0.0 || ratio >= 1.0) {
            throw std::invalid_argument("Pie inner radius must be in [0, 1)");
        }
        inner_radius_ = ratio;
        return *this;
    }

    PieChart& center_label(std::string label) {
        center_label_ = std::move(label);
        return *this;
    }

    PieChart& center_total(bool visible = true) {
        center_total_ = visible;
        return *this;
    }

    PieChart& center_total_unit(std::string unit) {
        total_format_.unit = std::move(unit);
        return *this;
    }

    PieChart& center_total_format(PieTotalFormat format) {
        if (!std::isfinite(format.scale) || format.scale <= 0.0) {
            throw std::invalid_argument("Pie total scale must be finite and positive");
        }
        if (format.precision && (*format.precision < 0 || *format.precision > 15)) {
            throw std::invalid_argument("Pie total precision must be between 0 and 15");
        }
        total_format_ = std::move(format);
        return *this;
    }

    [[nodiscard]] Chart render(PieOptions options = {}) const {
        if (!std::isfinite(options.width) || !std::isfinite(options.height) ||
            options.width <= 0.0 || options.height <= 0.0) {
            throw std::invalid_argument("Pie dimensions must be finite and positive");
        }
        const auto data = prepare_data();

        SVG::SVG root(SVG::SVGAttrib{{"xmlns", "http://www.w3.org/2000/svg"}});
        detail::add_common_styles(root);
        detail::add_responsive_chart_root_attrs(root, options, inner_radius_ > 0.0 ? "Donut chart" : "Pie chart");
        const auto vars = detail::core_css_vars(root);
        root.style(".pie-slice").set_attr("fill", vars.var(detail::CoreCssVar::Color));
        root.style(".pie-empty-shape").set_attr("fill", vars.var(detail::CoreCssVar::Grid));
        root.style(".pie-center-total").set_attr("font-weight", "700");

        const auto outer = std::min(options.width, options.height) / 2.0;
        const auto inner = outer * inner_radius_;
        const SVG::Element::BoundingBox disk_bbox{-outer, outer, -outer, outer};
        auto& frame = *root.add_child<SVG::Group>();
        auto& plot = *frame.add_child<SVG::Group>();
        plot.layout_bbox(disk_bbox);
        detail::CssColorRegistry colors(vars);
        std::vector<LegendItem> legend_items;
        legend_items.reserve(slices_.size());

        std::string description;
        detail::PieSum cumulative;
        auto start = 0.0L;
        for (std::size_t i = 0; i < slices_.size(); ++i) {
            const auto& item = slices_[i];
            const auto label = item.label.empty() ? "Slice " + std::to_string(i + 1) : item.label;
            const auto color = detail::palette::series_color(item.color.value_or(""), i);
            legend_items.push_back({label, color, "", LegendMarker::Circle});

            const auto fraction = normalized_value(item, data.divisor);
            const auto tooltip = describe_slice(label, item.value, fraction, data);
            if (!description.empty()) description += "; ";
            description += tooltip;
            if (item.value == 0.0) continue;

            cumulative.add(fraction);
            const auto end = i == data.last_positive
                ? 1.0L : std::min(1.0L, cumulative.value() / data.angle_total);
            auto* path = plot.add_child<SVG::Path>();
            path->class_list().add("pie-slice").add(colors.class_for(root, color));
            path->set_attrs({
                {"d", detail::pie_path(outer, inner, start, end, start == 0.0L && end == 1.0L)},
                {"fill-rule", "evenodd"},
            });
            path->add_child<SVG::Title>(tooltip);
            start = end;
        }

        if (data.positive_count == 0) {
            auto* shape = plot.add_child<SVG::Path>();
            shape->set_attrs({
                {"class", "pie-empty-shape"},
                {"d", detail::pie_path(outer, inner, 0.0L, 1.0L, true)},
                {"fill-rule", "evenodd"},
            });
            const auto opening = inner > 0.0 ? inner : outer;
            detail::add_pie_center(plot, opening, "", "No data", "pie-empty");
            description = description.empty() ? "No data" : "No data. " + description;
        } else if (inner > 0.0) {
            const auto total = center_total_
                ? detail::format_pie_total(data.divisor, data.normalized_total, value_mode_, total_format_)
                : std::string{};
            detail::add_pie_center(plot, inner, total, center_label_);
            if (!total.empty()) description += ". Total: " + total;
            if (!center_label_.empty()) description += ". " + center_label_;
        }
        root.set_attr("aria-description", description);

        frame.layout_bbox(detail::add_pie_legend(frame, root, colors, legend_items, options, outer));
        detail::add_chart_title(root, options, frame);
        root.responsive_autoscale(SVG::AutoscaleOptions({8, 8, 8, 8}, false));
        return Chart(std::move(root));
    }

private:
    struct RenderData {
        double divisor;
        long double normalized_total;
        long double angle_total;
        std::size_t positive_count;
        std::size_t last_positive;
    };

    static void validate_slice(const PieSlice& item) {
        if (!std::isfinite(item.value) || item.value < 0.0) {
            throw std::invalid_argument("Pie slice values must be finite and nonnegative");
        }
    }

    static long double normalized_value(const PieSlice& item, double divisor) {
        return divisor > 0.0 ? static_cast<long double>(item.value) / divisor : 0.0L;
    }

    [[nodiscard]] RenderData prepare_data() const {
        double maximum = 0.0;
        std::size_t positive_count = 0;
        std::size_t last_positive = 0;
        for (std::size_t i = 0; i < slices_.size(); ++i) {
            if (slices_[i].value > 0.0) {
                maximum = std::max(maximum, slices_[i].value);
                ++positive_count;
                last_positive = i;
            }
        }
        const auto is_percent = value_mode_ == PieValueMode::Percent;
        const auto divisor = is_percent ? 100.0 : maximum;
        constexpr auto tolerance = 16.0L * std::numeric_limits<double>::epsilon();
        if (is_percent && maximum / divisor > 1.0L + tolerance) {
            throw std::invalid_argument("Pie percentages must sum to 100");
        }
        // Dividing by the largest value lets finite proportional inputs exceed DBL_MAX in aggregate.
        detail::PieSum sum;
        for (const auto& item : slices_) sum.add(normalized_value(item, divisor));
        const auto total = sum.value();
        if (is_percent && positive_count > 0 && std::abs(total - 1.0L) > tolerance) {
            throw std::invalid_argument("Pie percentages must sum to 100");
        }
        // Exact percentages use 100 as the denominator even after floating-point validation.
        return {divisor, total, is_percent ? 1.0L : total, positive_count, last_positive};
    }

    [[nodiscard]] std::string describe_slice(const std::string& label, double value,
                                             long double fraction, const RenderData& data) const {
        const auto amount = detail::pie_number(value);
        if (value_mode_ == PieValueMode::Percent) return label + ": " + amount + "%";
        const auto percent = data.normalized_total > 0.0L ? fraction / data.normalized_total * 100.0L : 0.0L;
        return label + ": " + amount + " (" + detail::pie_number(percent, {}, 4) + "%)";
    }

    std::vector<PieSlice> slices_;
    PieValueMode value_mode_ = PieValueMode::Proportional;
    double inner_radius_ = 0.0;
    std::string center_label_;
    bool center_total_ = false;
    PieTotalFormat total_format_;
};

inline Chart pie_chart(const std::vector<PieSlice>& slices, PieOptions options = {}) {
    return PieChart{}.slices(slices).render(std::move(options));
}

} // namespace svgplot
