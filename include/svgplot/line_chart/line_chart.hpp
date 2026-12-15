#pragma once

#include "../chart.hpp"
#include "../core/cartesian.hpp"
#include "../core/colors.hpp"
#include "../core/format.hpp"
#include "../core/layout.hpp"
#include "../core/palette.hpp"
#include "../core/rendering.hpp"
#include "../core/styles.hpp"
#include "../core/svg_backend.hpp"
#include "../legend/legend.hpp"
#include "../scale.hpp"
#include "../types.hpp"
#include "bounds.hpp"
#include "styles.hpp"
#include "types.hpp"

#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace svgplot {

class LineChart {
public:
    /// Size markers on the last ordered series by area. Supply one
    /// nonnegative value per point. Zero hides a marker, and an empty
    /// vector restores fixed-size markers.
    LineChart& marker_areas(std::vector<double> values, MarkerScale scale = {}) {
        if (series_.empty() && cartesian_.empty())
            throw std::invalid_argument("Add a line series before setting marker areas");
        auto& areas = cartesian_.empty() ? series_.back().marker_areas : cartesian_.back().marker_areas;
        areas = {std::move(values), std::move(scale)};
        return *this;
    }

    LineChart& series(std::string label, std::vector<Point> points, SeriesStyle style = {}) {
        return series(Series{std::move(label), std::move(points), std::move(style.color), {}, style.y_axis});
    }

    LineChart& series(Series series) {
        if (series.y_axis == YAxis::Right) return add_cartesian(as_cartesian(std::move(series)));
        if (cartesian_.empty()) {
            series_.push_back(std::move(series));
        } else {
            cartesian_.push_back(as_cartesian(std::move(series)));
        }
        return *this;
    }

private:
    LineChart& add_cartesian(CartesianSeries value) {
        if (cartesian_.empty()) {
            for (auto& previous : series_) cartesian_.push_back(as_cartesian(std::move(previous)));
            series_.clear();
        }
        cartesian_.push_back(std::move(value));
        return *this;
    }

public:
    LineChart& series(std::string label, std::initializer_list<Observation> points, SeriesStyle style = {}) {
        return add_cartesian(CartesianSeries{std::move(label), points, std::move(style)});
    }

    LineChart& series(std::string label, std::vector<Observation> points, SeriesStyle style = {},
                      std::vector<LineBand> bands = {}) {
        return add_cartesian(CartesianSeries{std::move(label), std::move(points), std::move(style), false,
                                             std::move(bands)});
    }

    template <detail::ObservationPairs Range>
    LineChart& series(std::string label, const Range& data, SeriesStyle style = {}) {
        return add_cartesian(detail::paired_series(std::move(label), data, std::move(style)));
    }

    template <detail::ObservationMapping Mapping>
    LineChart& series(std::string label, const Mapping& data, SeriesStyle style = {}) {
        return add_cartesian(detail::mapped_series(std::move(label), data, std::move(style)));
    }

    template <typename Color> requires std::constructible_from<std::string, Color&&>
    LineChart& series(std::string label, std::initializer_list<Observation> data, Color&& color) {
        return series(std::move(label), data, SeriesStyle{std::string(std::forward<Color>(color))});
    }

    template <typename Data, typename Color>
        requires std::constructible_from<std::string, Color&&> &&
            requires(LineChart& chart, const Data& data) { chart.series(std::string{}, data, SeriesStyle{}); }
    LineChart& series(std::string label, const Data& data, Color&& color) {
        return series(std::move(label), data, SeriesStyle{std::string(std::forward<Color>(color))});
    }

    [[nodiscard]] Chart render(ChartOptions options = {}) const {
        if (!cartesian_.empty()) {
            const bool legacy_numeric = !detail::has_shared_axes(options.axes) &&
                std::ranges::all_of(cartesian_, [](const auto& item) { return item.style.y_axis == YAxis::Left; }) &&
                detail::bottom_type(cartesian_, options.axes.bottom) == BottomAxisType::Numeric;
            if (!legacy_numeric) return detail::render_cartesian(cartesian_, detail::cartesian_chart_options(std::move(options)), false);
            auto resolved = detail::resolve_observations(cartesian_, options.axes.bottom, false);
            std::vector<Series> numeric;
            numeric.reserve(resolved.series.size());
            for (auto& item : resolved.series) numeric.push_back(std::move(item.series));
            return render_legacy(numeric, std::move(options));
        }
        if (detail::has_shared_axes(options.axes)) {
            return render_shared(detail::cartesian_chart_options(std::move(options)));
        }
        return render_legacy(series_, std::move(options));
    }

    template <typename Options> requires std::derived_from<Options, CartesianChartOptions>
    [[nodiscard]] Chart render(Options options) const {
        detail::merge_base_axis_declarations(options);
        if (!detail::has_shared_axes(options.axes)) return render(static_cast<ChartOptions&&>(options));
        return render_shared(std::move(options));
    }

private:
    [[nodiscard]] Chart render_shared(CartesianChartOptions options) const {
        if (!cartesian_.empty()) return detail::render_cartesian(cartesian_, std::move(options), false);
        std::vector<CartesianSeries> input;
        input.reserve(series_.size());
        for (const auto& series : series_) input.push_back(as_cartesian(series));
        return detail::render_cartesian(input, std::move(options), false);
    }

    [[nodiscard]] static Chart render_legacy(const std::vector<Series>& input, ChartOptions options) {
        SVG::SVG root(SVG::SVGAttrib{{"xmlns", "http://www.w3.org/2000/svg"}});

        detail::add_common_styles(root);
        detail::add_line_chart_styles(root);
        detail::add_responsive_chart_root_attrs(root, options, "Line chart");

        auto& frame = *root.add_child<SVG::Group>();
        auto& plot = *frame.add_child<SVG::SVG>(SVG::SVGAttrib{{"x", "0"}, {"y", "0"}});
        detail::add_axis_labels(plot, options);

        std::vector<LegendItem> legend_items;
        bool has_band_label = false;
        for (std::size_t i = 0; i < input.size(); ++i) {
            const auto& s = input[i];
            if (!s.label.empty()) {
                legend_items.push_back({
                    s.label,
                    detail::palette::series_color(s.color, i),
                    "",
                    LegendMarker::Line,
                });
            }
            for (const auto& band : s.bands) {
                if (!band.label.empty()) {
                    has_band_label = true;
                    legend_items.push_back({
                        band.label,
                        detail::palette::series_color(band.color.empty() ? s.color : band.color, i),
                        "",
                        LegendMarker::Square,
                    });
                }
            }
        }
        if (legend_items.size() <= 1 && !has_band_label) {
            legend_items.clear();
        }
        const auto layout = detail::chart_layout(options);
        const auto legend_layout = detail::measure_legend(legend_items, options.legend);

        const auto data_bounds = detail::point_bounds(input);
        const auto scales = detail::line_scales(data_bounds, detail::integral_y_values(input), options, layout);
        detail::add_axes(plot, options, layout, scales.x, scales.y, scales.y_tick_mode);

        constexpr auto marker_radius = detail::line_marker_radius;
        constexpr auto marker_size = marker_radius * 2.0;
        detail::size_line_plot(plot, data_bounds, scales.x, scales.y, data_bounds.marker_radius);
        const auto marker_symbol_id = "svgplot-line-marker";
        auto* marker_symbol = root.defs()->symbol(marker_symbol_id);
        const auto marker_href = marker_symbol->href();
        const auto marker_dimension = SVG::to_string(marker_size);
        marker_symbol->set_attr("viewBox", "0 0 " + detail::number(marker_size) + " " +
                                               detail::number(marker_size));
        marker_symbol->add_child<SVG::Circle>(marker_radius, marker_radius, marker_radius);

        detail::CssColorRegistry colors(detail::core_css_vars(root));
        const auto color_var = detail::core_css_vars(root).var(detail::CoreCssVar::Color);
        for (std::size_t i = 0; i < input.size(); ++i) {
            const auto& s = input[i];
            if (s.points.empty()) {
                continue;
            }
            for (const auto& band : s.bands) {
                const auto geometry = detail::line_band_geometry(s.points, band, scales);
                const auto color = detail::palette::series_color(band.color.empty() ? s.color : band.color, i);
                const auto color_class = colors.class_for(root, color);
                auto* group = plot.add_child<SVG::Group>();
                group->class_list().add("line-band").add(color_class);
                group->set_attr("pointer-events", "none");
                group->add_child<SVG::Path>()->set_attrs({
                    {"d", geometry.fill},
                    {"fill", color_var},
                    {"fill-opacity", "0.18"},
                });
                if (band.dashed_edges) {
                    group->add_child<SVG::Path>()->set_attrs({
                        {"d", geometry.edges},
                        {"fill", "none"},
                        {"stroke", color_var},
                        {"stroke-width", "1.2"},
                        {"stroke-opacity", "0.7"},
                        {"stroke-dasharray", "5 4"},
                    });
                }
            }
        }
        for (std::size_t i = 0; i < input.size(); ++i) {
            const auto& s = input[i];
            if (s.points.empty()) {
                continue;
            }

            const auto color_class = colors.class_for(root, detail::palette::series_color(s.color, i));
            auto* path = plot.add_child<SVG::Path>();
            path->set_attrs({
                {"fill", "none"},
                {"stroke", detail::core_css_vars(root).var(detail::CoreCssVar::Color)},
                {"stroke-width", "2.4"},
            });
            path->class_list().add("line-series").add(color_class);
            path->set_attr("d", detail::line_path_data(s.points, scales));

            if (!s.marker_areas.values.empty()) {
                detail::draw_area_markers(plot, s, i, scales.x, scales.y, color_class, {});
                continue;
            }
            const SVG::SVGAttrib marker_attributes{
                {"class", "line-marker " + color_class}, {"href", marker_href},
                {"width", marker_dimension}, {"height", marker_dimension},
            };
            for (const auto& p : s.points) {
                auto* marker = plot.add_child<SVG::Use>(marker_attributes);
                marker->set_attr("x", scales.x.map(p.x) - marker_radius);
                marker->set_attr("y", scales.y.map(p.y) - marker_radius);
            }
        }

        const auto legend_place = detail::place_legend(
            detail::svg_region_layout(plot), legend_layout, options.legend, 0.0);
        detail::add_legend(frame, root, colors, legend_items, options.legend,
                           legend_place.x, legend_place.y, legend_place.max_width);
        frame.layout_bbox(plot.layout_bbox() + detail::legend_bbox(legend_layout, legend_place));
        detail::add_chart_title(root, options, frame);
        root.responsive_autoscale(SVG::AutoscaleOptions({8, 8, 8, 8}, false));

        return Chart(std::move(root));
    }

    static CartesianSeries as_cartesian(Series series) {
        auto result = detail::point_series(std::move(series.label), series.points, {std::move(series.color), series.y_axis});
        result.bands = std::move(series.bands);
        result.marker_areas = std::move(series.marker_areas);
        return result;
    }

    std::vector<Series> series_;
    std::vector<CartesianSeries> cartesian_;
};

inline Chart line_chart(const std::vector<Series>& series, ChartOptions options = {}) {
    LineChart chart;
    for (const auto& item : series) {
        chart.series(item);
    }
    return chart.render(std::move(options));
}

template <typename Options> requires std::derived_from<Options, CartesianChartOptions>
inline Chart line_chart(const std::vector<Series>& series, Options options) {
    LineChart chart;
    for (const auto& item : series) chart.series(item);
    return chart.render(std::move(options));
}

} // namespace svgplot
