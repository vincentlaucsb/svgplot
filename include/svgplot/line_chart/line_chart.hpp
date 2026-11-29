#pragma once

#include "../chart.hpp"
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

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace svgplot {

class LineChart {
public:
    LineChart& series(std::string label,
                      std::vector<Point> points,
                      std::string color = {}) {
        series_.push_back({std::move(label), std::move(points), std::move(color)});
        return *this;
    }

    LineChart& series(Series series) {
        series_.push_back(std::move(series));
        return *this;
    }

    [[nodiscard]] Chart render(ChartOptions options = {}) const {
        SVG::SVG root(SVG::SVGAttrib{{"xmlns", "http://www.w3.org/2000/svg"}});

        detail::add_common_styles(root);
        detail::add_line_chart_styles(root);
        detail::add_responsive_chart_root_attrs(root, options, "Line chart");

        auto& frame = *root.add_child<SVG::Group>();
        auto& plot = *frame.add_child<SVG::SVG>(SVG::SVGAttrib{{"x", "0"}, {"y", "0"}});
        detail::add_axis_labels(plot, options);

        std::vector<LegendItem> legend_items;
        bool has_band_label = false;
        for (std::size_t i = 0; i < series_.size(); ++i) {
            const auto& s = series_[i];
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

        const auto data_bounds = detail::point_bounds(series_);
        const auto scales = detail::line_scales(data_bounds, detail::integral_y_values(series_), options, layout);
        detail::add_axes(plot, options, layout, scales.x, scales.y, scales.y_tick_mode);

        constexpr auto marker_radius = detail::line_marker_radius;
        constexpr auto marker_size = marker_radius * 2.0;
        detail::size_line_plot(plot, data_bounds, scales.x, scales.y, marker_radius);
        const auto marker_symbol_id = "svgplot-line-marker";
        auto* marker_symbol = root.defs()->symbol(marker_symbol_id);
        const auto marker_href = marker_symbol->href();
        const auto marker_dimension = SVG::to_string(marker_size);
        marker_symbol->set_attr("viewBox", "0 0 " + detail::number(marker_size) + " " +
                                               detail::number(marker_size));
        marker_symbol->add_child<SVG::Circle>(marker_radius, marker_radius, marker_radius);

        detail::CssColorRegistry colors(detail::core_css_vars(root));
        const auto color_var = detail::core_css_vars(root).var(detail::CoreCssVar::Color);
        for (std::size_t i = 0; i < series_.size(); ++i) {
            const auto& s = series_[i];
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
        for (std::size_t i = 0; i < series_.size(); ++i) {
            const auto& s = series_[i];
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

private:
    std::vector<Series> series_;
};

inline Chart line_chart(const std::vector<Series>& series, ChartOptions options = {}) {
    LineChart chart;
    for (const auto& item : series) {
        chart.series(item);
    }
    return chart.render(std::move(options));
}

} // namespace svgplot
