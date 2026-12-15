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
#include "labels.hpp"
#include "styles.hpp"
#include "types.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace svgplot {

class BarChart {
    friend class Grid;

    BarChart& add_cartesian(CartesianSeries value) {
        if (!bars_.empty() || !groups_.empty() || !stacks_.empty()) {
            throw std::invalid_argument("bar chart cannot mix series with legacy rows");
        }
        cartesian_.push_back(std::move(value));
        return *this;
    }

public:
    BarChart& series(std::string label, std::initializer_list<Observation> points, SeriesStyle style = {}) {
        return add_cartesian(CartesianSeries{std::move(label), points, std::move(style)});
    }

    BarChart& series(std::string label, std::vector<Observation> points, SeriesStyle style = {}) {
        return add_cartesian(CartesianSeries{std::move(label), std::move(points), std::move(style)});
    }

    BarChart& series(std::string label, const std::vector<Point>& points, SeriesStyle style = {}) {
        return add_cartesian(detail::point_series(std::move(label), points, std::move(style)));
    }

    template <detail::ObservationPairs Range>
    BarChart& series(std::string label, const Range& data, SeriesStyle style = {}) {
        return add_cartesian(detail::paired_series(std::move(label), data, std::move(style)));
    }

    template <detail::ObservationMapping Mapping>
    BarChart& series(std::string label, const Mapping& data, SeriesStyle style = {}) {
        return add_cartesian(detail::mapped_series(std::move(label), data, std::move(style)));
    }

    template <typename Color> requires std::constructible_from<std::string, Color&&>
    BarChart& series(std::string label, std::initializer_list<Observation> data, Color&& color) {
        return series(std::move(label), data, SeriesStyle{std::string(std::forward<Color>(color))});
    }

    template <typename Data, typename Color>
        requires std::constructible_from<std::string, Color&&> &&
            requires(BarChart& chart, const Data& data) { chart.series(std::string{}, data, SeriesStyle{}); }
    BarChart& series(std::string label, const Data& data, Color&& color) {
        return series(std::move(label), data, SeriesStyle{std::string(std::forward<Color>(color))});
    }

    BarChart& layout(BarLayout value) {
        layout_ = value;
        return *this;
    }

    BarChart& orientation(BarOrientation value) {
        orientation_ = value;
        return *this;
    }

    BarChart& bar(std::string label,
                  double value,
                  std::string color = {}) {
        if (!cartesian_.empty() || !stacks_.empty() || !groups_.empty()) {
            throw std::invalid_argument("bar chart cannot mix simple, stacked, and grouped bars");
        }
        bars_.push_back({std::move(label), value, std::move(color)});
        return *this;
    }

    BarChart& bar(Bar bar) {
        if (!cartesian_.empty() || !stacks_.empty() || !groups_.empty()) {
            throw std::invalid_argument("bar chart cannot mix simple, stacked, and grouped bars");
        }
        bars_.push_back(std::move(bar));
        return *this;
    }

    BarChart& stacked_bar(std::string label, std::vector<BarSegment> segments) {
        if (!cartesian_.empty() || !bars_.empty() || !groups_.empty()) {
            throw std::invalid_argument("bar chart cannot mix simple, stacked, and grouped bars");
        }
        stacks_.push_back({std::move(label), std::move(segments)});
        return *this;
    }

    BarChart& stacked_bar(std::string label, std::initializer_list<BarSegment> segments) {
        return stacked_bar(std::move(label), std::vector<BarSegment>(segments));
    }

    BarChart& grouped_bar(std::string label, std::vector<BarSegment> segments) {
        if (!cartesian_.empty() || !bars_.empty() || !stacks_.empty()) {
            throw std::invalid_argument("bar chart cannot mix simple, stacked, and grouped bars");
        }
        groups_.push_back({std::move(label), std::move(segments)});
        return *this;
    }

    BarChart& grouped_bar(std::string label, std::initializer_list<BarSegment> segments) {
        return grouped_bar(std::move(label), std::vector<BarSegment>(segments));
    }

    [[nodiscard]] Chart render(ChartOptions options = {}) const {
        if (!cartesian_.empty()) return detail::render_cartesian(
            cartesian_, detail::cartesian_chart_options(std::move(options)), true, layout_, orientation_);
        if (bars_.empty() && groups_.empty() && stacks_.empty()) {
            throw std::invalid_argument("bar chart requires at least one bar");
        }
        if (orientation_ == BarOrientation::Horizontal || detail::has_shared_axes(options.axes)) {
            return render_legacy_cartesian(detail::cartesian_chart_options(std::move(options)));
        }
        if (!groups_.empty()) {
            return render_grouped(std::move(options));
        }
        if (!stacks_.empty()) {
            return render_stacked(std::move(options));
        }
        SVG::SVG root(SVG::SVGAttrib{{"xmlns", "http://www.w3.org/2000/svg"}});

        detail::add_common_styles(root);
        detail::add_bar_chart_styles(root);
        detail::add_responsive_chart_root_attrs(root, options, "Bar chart");

        auto& frame = *root.add_child<SVG::Group>();
        auto& plot = *frame.add_child<SVG::SVG>(SVG::SVGAttrib{{"x", "0"}, {"y", "0"}});
        const std::vector<LegendItem> legend_items;
        const auto layout = detail::chart_layout(options);
        const auto labels = category_labels(bars_);
        const auto label_plan = detail::plan_category_labels(labels, layout);
        detail::add_axis_labels(plot, options, label_plan.min_axis_title_y);
        const auto legend_layout = detail::measure_legend(legend_items, options.legend);

        Bounds values{};
        for (const auto& bar : bars_) detail::extend_bar_bounds(values, bar.value);
        const auto y_tick_mode = detail::resolve_tick_mode(options.y_tick_mode,
                                                           detail::integral_bar_values(bars_));
        const auto y_scale = detail::bar_y_scale(values, y_tick_mode, options.y_ticks, layout);
        detail::add_axes(plot, options, layout,
                         LinearScale({0.0, static_cast<double>(bars_.size()) - 1.0},
                                     {layout.plot_left, layout.plot_right}),
                         y_scale, y_tick_mode, false, true);
        if (values.min < 0.0) {
            const auto zero = y_scale.map(0);
            detail::add_axis_line(plot, layout.plot_left, layout.plot_right, zero, zero);
        }

        const auto plot_width = layout.plot_right - layout.plot_left;
        const auto slot = plot_width / static_cast<double>(bars_.size());
        const auto bar_width = slot * 0.64;

        detail::CssColorRegistry colors(detail::core_css_vars(root));
        for (std::size_t i = 0; i < bars_.size(); ++i) {
            const auto left = layout.plot_left + slot * static_cast<double>(i) + (slot - bar_width) / 2.0;
            const auto geometry = detail::bar_geometry(y_scale, {0.0, bars_[i].value});
            const auto color_class = colors.class_for(
                root, detail::palette::series_color(bars_[i].color, i));
            auto* rect = plot.add_child<SVG::Rect>(left, geometry.top, bar_width, geometry.height);
            rect->class_list().add("bar").add(color_class);
        }
        detail::add_category_labels(plot, labels, layout, label_plan);

        detail::autoscale_svg_region(plot);
        const auto legend_place = detail::place_legend(
            detail::svg_region_layout(plot), legend_layout, options.legend, 0.0);
        detail::add_legend(frame, root, colors, legend_items, options.legend,
                           legend_place.x, legend_place.y, legend_place.max_width);
        frame.layout_bbox(plot.layout_bbox() + detail::legend_bbox(legend_layout, legend_place));
        detail::add_chart_title(root, options, frame);
        root.responsive_autoscale(SVG::AutoscaleOptions({8, 8, 8, 8}, false));

        return Chart(std::move(root));
    }

    template <typename Options> requires std::derived_from<Options, CartesianChartOptions>
    [[nodiscard]] Chart render(Options options) const {
        detail::merge_base_axis_declarations(options);
        if (!cartesian_.empty()) return detail::render_cartesian(cartesian_, std::move(options), true, layout_, orientation_);
        if (bars_.empty() && groups_.empty() && stacks_.empty()) {
            throw std::invalid_argument("bar chart requires at least one bar");
        }
        if (orientation_ == BarOrientation::Horizontal || detail::has_shared_axes(options.axes)) {
            return render_legacy_cartesian(std::move(options));
        }
        return render(static_cast<ChartOptions&&>(options));
    }

    // Source indices in SVG rectangle order, counting input segments row by row.
    // Grouped bars may reorder by series label; zero segments have no rectangle.
    [[nodiscard]] std::pair<Chart, std::vector<std::size_t>> render_indexed_segments(ChartOptions options = {}) const {
        std::vector<std::size_t> indices;
        if (groups_.empty() && stacks_.empty()) throw std::invalid_argument("segmented chart requires at least one category");
        auto chart = orientation_ == BarOrientation::Horizontal || detail::has_shared_axes(options.axes)
            ? render_legacy_cartesian(detail::cartesian_chart_options(std::move(options)), &indices)
            : groups_.empty() ? render_stacked(std::move(options), &indices)
                              : render_grouped(std::move(options), &indices);
        return {std::move(chart), std::move(indices)};
    }

    template <typename Options> requires std::derived_from<Options, CartesianChartOptions>
    [[nodiscard]] std::pair<Chart, std::vector<std::size_t>> render_indexed_segments(Options options) const {
        detail::merge_base_axis_declarations(options);
        if (groups_.empty() && stacks_.empty()) throw std::invalid_argument("segmented chart requires at least one category");
        if (orientation_ == BarOrientation::Horizontal || detail::has_shared_axes(options.axes)) {
            std::vector<std::size_t> indices;
            auto chart = render_legacy_cartesian(std::move(options), &indices);
            return {std::move(chart), std::move(indices)};
        }
        return render_indexed_segments(static_cast<ChartOptions&&>(options));
    }

private:
    struct SegmentedBar {
        std::string label;
        std::vector<BarSegment> segments;
    };

    template <typename Item>
    static std::vector<std::string> category_labels(const std::vector<Item>& items) {
        std::vector<std::string> labels;
        labels.reserve(items.size());
        for (const auto& item : items) {
            labels.push_back(item.label);
        }
        return labels;
    }

    static std::vector<LegendItem> segment_legend_items(const std::vector<SegmentedBar>& bars) {
        const auto series_order = segment_series_order(bars);
        const auto series_colors = segment_series_colors(bars, series_order);
        std::vector<LegendItem> legend_items;
        legend_items.reserve(series_order.size());
        for (std::size_t i = 0; i < series_order.size(); ++i) {
            legend_items.push_back({series_order[i], series_colors[i], "", LegendMarker::Bar});
        }
        if (legend_items.size() <= 1) {
            legend_items.clear();
        }
        return legend_items;
    }

    static std::vector<std::string> segment_series_order(const std::vector<SegmentedBar>& bars) {
        std::vector<std::string> labels;
        std::set<std::string> seen;
        for (const auto& bar : bars) {
            for (const auto& segment : bar.segments) {
                if (segment.label.empty()) {
                    continue;
                }
                if (seen.insert(segment.label).second) {
                    labels.push_back(segment.label);
                }
            }
        }
        return labels;
    }

    static std::vector<std::string> segment_series_colors(const std::vector<SegmentedBar>& bars,
                                                          const std::vector<std::string>& series_order) {
        std::vector<std::string> colors;
        colors.reserve(series_order.size());
        for (std::size_t i = 0; i < series_order.size(); ++i) {
            std::string color;
            for (const auto& bar : bars) {
                const auto found = std::find_if(bar.segments.begin(), bar.segments.end(),
                                                [&](const BarSegment& segment) {
                                                    return segment.label == series_order[i] &&
                                                           !segment.color.empty();
                                                });
                if (found != bar.segments.end()) {
                    color = found->color;
                    break;
                }
            }
            colors.push_back(detail::palette::series_color(color, i));
        }
        return colors;
    }

    static std::string segment_color(const BarSegment& segment,
                                     std::size_t segment_index,
                                     const std::vector<std::string>& series_order,
                                     const std::vector<std::string>& series_colors) {
        if (!segment.color.empty()) {
            return segment.color;
        }
        const auto found = std::find(series_order.begin(), series_order.end(), segment.label);
        if (found != series_order.end()) {
            return series_colors[static_cast<std::size_t>(found - series_order.begin())];
        }
        return default_series_color(segment_index);
    }

    static bool all_segments_labeled(const std::vector<SegmentedBar>& bars) {
        for (const auto& bar : bars) {
            for (const auto& segment : bar.segments) {
                if (segment.label.empty()) {
                    return false;
                }
            }
        }
        return true;
    }

    static const BarSegment* grouped_segment_at(const SegmentedBar& bar,
                                                std::size_t index,
                                                const std::vector<std::string>& series_order,
                                                bool align_by_label) {
        if (!align_by_label) {
            return index < bar.segments.size() ? &bar.segments[index] : nullptr;
        }

        for (const auto& segment : bar.segments) {
            if (segment.label == series_order[index]) {
                return &segment;
            }
        }
        return nullptr;
    }

    struct LegacyMark {
        detail::BarInterval interval;
        std::string color;
        std::size_t lane;
        std::size_t source_index;
    };

    [[nodiscard]] Chart render_legacy_cartesian(CartesianChartOptions options, std::vector<std::size_t>* indices = nullptr) const {
        const bool horizontal = orientation_ == BarOrientation::Horizontal;
        options.axes = detail::resolve_cartesian_axes(std::move(options.axes), horizontal);
        if (options.axes.bottom.ticks < 0 || options.x_ticks < 1) {
            throw std::invalid_argument("Key axis tick counts must be positive");
        }
        if (options.axes.bottom.type != BottomAxisType::Auto && options.axes.bottom.type != BottomAxisType::Category) {
            throw std::invalid_argument("Legacy bar rows require a categorical key axis");
        }
        if (options.axes.bottom.domain || options.axes.bottom.format != TickFormat::Auto) {
            throw std::invalid_argument("Categorical keys do not support a domain or tick format");
        }
        const bool grouped = !groups_.empty();
        const bool segmented = grouped || !stacks_.empty();
        const auto& rows = grouped ? groups_ : stacks_;
        const auto labels = segmented ? category_labels(rows) : category_labels(bars_);
        const auto series_order = segment_series_order(rows);
        const auto series_colors = segment_series_colors(rows, series_order);
        const bool align_by_label = grouped && !series_order.empty() && all_segments_labeled(rows);
        std::size_t lanes = align_by_label ? series_order.size() : 1;
        if (grouped && !align_by_label) {
            for (const auto& row : rows) lanes = std::max(lanes, row.segments.size());
        }

        const auto explicit_categories = !options.axes.bottom.categories.empty();
        const auto& categories = explicit_categories ? options.axes.bottom.categories.get() : labels;
        std::map<std::string_view, std::size_t> category_slots;
        if (explicit_categories) {
            for (std::size_t i = 0; i < categories.size(); ++i) {
                if (!category_slots.emplace(categories[i], i).second) {
                    throw std::invalid_argument("Key categories must be unique");
                }
            }
        }
        detail::ResolvedObservations data{BottomAxisType::Category, categories, categories};
        std::vector<std::vector<LegacyMark>> marks(categories.size());
        auto& primary = data.series.emplace_back(detail::ResolvedSeries{{}, YAxis::Left}).series;
        std::set<std::string_view> seen_rows;
        std::size_t offset = 0;
        for (std::size_t i = 0; i < labels.size(); ++i) {
            std::size_t category = i;
            if (explicit_categories) {
                const auto position = category_slots.find(labels[i]);
                if (position == category_slots.end()) throw std::invalid_argument("Unknown key category: " + labels[i]);
                if (!seen_rows.insert(labels[i]).second) {
                    throw std::invalid_argument("Duplicate legacy bar row for key category: " + labels[i]);
                }
                category = position->second;
            }
            if (!segmented) {
                const auto& bar = bars_[i];
                if (!std::isfinite(bar.value)) throw std::invalid_argument("Bars require finite values");
                marks[category].push_back({{0.0, bar.value}, detail::palette::series_color(bar.color, i), 0, i});
                primary.points.push_back({static_cast<double>(category), bar.value});
                continue;
            }
            detail::BarStack stack;
            const auto& row = rows[i];
            const auto count = grouped ? lanes : row.segments.size();
            for (std::size_t j = 0; j < count; ++j) {
                const auto* segment = grouped ? grouped_segment_at(row, j, series_order, align_by_label) : &row.segments[j];
                if (!segment || segment->value == 0.0) continue;
                if (!std::isfinite(segment->value)) throw std::invalid_argument("Bars require finite values");
                const auto interval = grouped ? detail::BarInterval{0.0, segment->value} : stack.add(segment->value);
                const auto segment_index = static_cast<std::size_t>(segment - row.segments.data());
                marks[category].push_back({interval, segment_color(*segment, j, series_order, series_colors),
                                           grouped ? j : 0, offset + segment_index});
                primary.points.push_back({static_cast<double>(category), interval.end});
                // A stacked endpoint can look integral even when a segment is fractional.
                if (!grouped) primary.points.push_back({static_cast<double>(category), segment->value});
            }
            offset += row.segments.size();
        }
        // Append labelled series for the existing legend ordering. Bounds
        // are already accumulated on the primary series above.
        for (std::size_t i = 0; i < series_order.size(); ++i) {
            data.series.push_back({Series{series_order[i], {}, series_colors[i]}, YAxis::Left});
        }
        return detail::render_resolved_cartesian(data, std::move(options), true, BarLayout::Grouped, horizontal,
            [&](auto& plot, const auto&, const auto& scales, const auto& layout, const auto&,
                auto, const auto& axes, bool horizontal, auto& colors, auto& root) {
                const auto start = detail::category_start(layout, horizontal);
                const auto slot = detail::category_extent(layout, horizontal) / marks.size();
                const auto group_width = slot * (grouped ? 0.72 : 0.64);
                const auto gap = lanes > 1 ? group_width * 0.08 / (lanes - 1) : 0.0;
                const auto thickness = (group_width - gap * (lanes - 1)) / lanes;
                for (std::size_t i = 0; i < marks.size(); ++i) {
                    const auto row = start + slot * i + (slot - group_width) / 2;
                    for (const auto& mark : marks[i]) {
                        auto interval = axes[0].exact ? detail::clip_bar_interval(mark.interval, scales[0].domain())
                                                      : std::optional{mark.interval};
                        if (!interval) continue;
                        auto* rect = detail::add_cartesian_bar(plot, scales[0], *interval,
                            row + mark.lane * (thickness + gap), thickness, horizontal);
                        rect->class_list().add("bar");
                        if (segmented) rect->class_list().add(grouped ? "bar-grouped" : "bar-segment");
                        else rect->set_attr("data-source-index", std::to_string(mark.source_index));
                        rect->class_list().add(colors.class_for(root, mark.color));
                        if (indices) indices->push_back(mark.source_index);
                    }
                }
            });
    }

    [[nodiscard]] Chart render_stacked(ChartOptions options, std::vector<std::size_t>* indices = nullptr) const {
        SVG::SVG root(SVG::SVGAttrib{{"xmlns", "http://www.w3.org/2000/svg"}});

        detail::add_common_styles(root);
        detail::add_bar_chart_styles(root);
        detail::add_responsive_chart_root_attrs(root, options, "Bar chart");

        auto& frame = *root.add_child<SVG::Group>();
        auto& plot = *frame.add_child<SVG::SVG>(SVG::SVGAttrib{{"x", "0"}, {"y", "0"}});
        const auto legend_items = segment_legend_items(stacks_);
        const auto series_order = segment_series_order(stacks_);
        const auto series_colors = segment_series_colors(stacks_, series_order);
        const auto layout = detail::chart_layout(options);
        const auto labels = category_labels(stacks_);
        const auto label_plan = detail::plan_category_labels(labels, layout);
        detail::add_axis_labels(plot, options, label_plan.min_axis_title_y);
        const auto legend_layout = detail::measure_legend(legend_items, options.legend);

        Bounds values{};
        bool integral_values = true;
        for (const auto& row : stacks_) {
            detail::BarStack stack;
            for (const auto& segment : row.segments) {
                integral_values &= detail::integral_value(segment.value);
                detail::extend_bar_bounds(values, stack.add(segment.value).end);
            }
        }
        const auto y_tick_mode = detail::resolve_tick_mode(options.y_tick_mode, integral_values);
        const auto y_scale = detail::bar_y_scale(values, y_tick_mode, options.y_ticks, layout);
        detail::add_axes(plot, options, layout,
                         LinearScale({0.0, static_cast<double>(stacks_.size()) - 1.0},
                                     {layout.plot_left, layout.plot_right}),
                         y_scale, y_tick_mode, false, true);
        if (values.min < 0.0) {
            const auto zero = y_scale.map(0);
            detail::add_axis_line(plot, layout.plot_left, layout.plot_right, zero, zero);
        }

        const auto plot_width = layout.plot_right - layout.plot_left;
        const auto slot = plot_width / static_cast<double>(stacks_.size());
        const auto bar_width = slot * 0.64;

        detail::CssColorRegistry colors(detail::core_css_vars(root));
        std::size_t offset = 0;
        for (std::size_t i = 0; i < stacks_.size(); ++i) {
            const auto left = layout.plot_left + slot * static_cast<double>(i) + (slot - bar_width) / 2.0;
            detail::BarStack stack;
            for (std::size_t j = 0; j < stacks_[i].segments.size(); ++j) {
                const auto& segment = stacks_[i].segments[j];
                const auto value = segment.value;
                if (value == 0.0) {
                    continue;
                }

                const auto geometry = detail::bar_geometry(y_scale, stack.add(value));
                const auto color_class = colors.class_for(
                    root, segment_color(segment, j, series_order, series_colors));
                auto* rect = plot.add_child<SVG::Rect>(left, geometry.top, bar_width, geometry.height);
                rect->class_list().add("bar").add("bar-segment").add(color_class);
                if (indices) indices->push_back(offset + j);
            }
            offset += stacks_[i].segments.size();
        }
        detail::add_category_labels(plot, labels, layout, label_plan);

        detail::autoscale_svg_region(plot);
        const auto legend_place = detail::place_legend(
            detail::svg_region_layout(plot), legend_layout, options.legend, 0.0);
        detail::add_legend(frame, root, colors, legend_items, options.legend,
                           legend_place.x, legend_place.y, legend_place.max_width);
        frame.layout_bbox(plot.layout_bbox() + detail::legend_bbox(legend_layout, legend_place));
        detail::add_chart_title(root, options, frame);
        root.responsive_autoscale(SVG::AutoscaleOptions({8, 8, 8, 8}, false));

        return Chart(std::move(root));
    }

    [[nodiscard]] Chart render_grouped(ChartOptions options, std::vector<std::size_t>* indices = nullptr) const {
        SVG::SVG root(SVG::SVGAttrib{{"xmlns", "http://www.w3.org/2000/svg"}});

        detail::add_common_styles(root);
        detail::add_bar_chart_styles(root);
        detail::add_responsive_chart_root_attrs(root, options, "Bar chart");

        auto& frame = *root.add_child<SVG::Group>();
        auto& plot = *frame.add_child<SVG::SVG>(SVG::SVGAttrib{{"x", "0"}, {"y", "0"}});
        const auto series_order = segment_series_order(groups_);
        const auto series_colors = segment_series_colors(groups_, series_order);
        const auto legend_items = segment_legend_items(groups_);
        const auto align_by_label = !series_order.empty() && all_segments_labeled(groups_);
        std::size_t bars_per_group = align_by_label ? series_order.size() : 0;
        if (!align_by_label) {
            for (const auto& group : groups_) {
                bars_per_group = std::max(bars_per_group, group.segments.size());
            }
        }
        bars_per_group = std::max<std::size_t>(1, bars_per_group);

        const auto layout = detail::chart_layout(options);
        const auto labels = category_labels(groups_);
        const auto label_plan = detail::plan_category_labels(labels, layout);
        detail::add_axis_labels(plot, options, label_plan.min_axis_title_y);
        const auto legend_layout = detail::measure_legend(legend_items, options.legend);

        Bounds values{};
        bool integral_values = true;
        for (const auto& group : groups_) {
            for (const auto& segment : group.segments) {
                integral_values &= detail::integral_value(segment.value);
                detail::extend_bar_bounds(values, segment.value);
            }
        }
        const auto y_tick_mode = detail::resolve_tick_mode(options.y_tick_mode, integral_values);
        const auto y_scale = detail::bar_y_scale(values, y_tick_mode, options.y_ticks, layout);
        detail::add_axes(plot, options, layout,
                         LinearScale({0.0, static_cast<double>(groups_.size()) - 1.0},
                                     {layout.plot_left, layout.plot_right}),
                         y_scale, y_tick_mode, false, true);
        if (values.min < 0.0) {
            const auto zero = y_scale.map(0);
            detail::add_axis_line(plot, layout.plot_left, layout.plot_right, zero, zero);
        }

        const auto plot_width = layout.plot_right - layout.plot_left;
        const auto slot = plot_width / static_cast<double>(groups_.size());
        const auto group_width = slot * 0.72;
        const auto bar_gap = bars_per_group > 1
            ? group_width * 0.08 / static_cast<double>(bars_per_group - 1)
            : 0.0;
        const auto bar_width = (group_width - bar_gap * static_cast<double>(bars_per_group - 1)) /
                               static_cast<double>(bars_per_group);

        detail::CssColorRegistry colors(detail::core_css_vars(root));
        std::size_t offset = 0;
        for (std::size_t i = 0; i < groups_.size(); ++i) {
            const auto group_left = layout.plot_left + slot * static_cast<double>(i) +
                                    (slot - group_width) / 2.0;
            for (std::size_t j = 0; j < bars_per_group; ++j) {
                const auto* segment = grouped_segment_at(groups_[i], j, series_order, align_by_label);
                if (segment == nullptr) {
                    continue;
                }

                const auto value = segment->value;
                if (value == 0.0) {
                    continue;
                }

                const auto left = group_left + static_cast<double>(j) * (bar_width + bar_gap);
                const auto geometry = detail::bar_geometry(y_scale, {0.0, value});
                const auto color_class = colors.class_for(
                    root, segment_color(*segment, j, series_order, series_colors));
                auto* rect = plot.add_child<SVG::Rect>(left, geometry.top, bar_width, geometry.height);
                rect->class_list().add("bar").add("bar-grouped").add(color_class);
                if (indices) indices->push_back(offset + static_cast<std::size_t>(segment - groups_[i].segments.data()));
            }
            offset += groups_[i].segments.size();
        }
        detail::add_category_labels(plot, labels, layout, label_plan);

        detail::autoscale_svg_region(plot);
        const auto legend_place = detail::place_legend(
            detail::svg_region_layout(plot), legend_layout, options.legend, 0.0);
        detail::add_legend(frame, root, colors, legend_items, options.legend,
                           legend_place.x, legend_place.y, legend_place.max_width);
        frame.layout_bbox(plot.layout_bbox() + detail::legend_bbox(legend_layout, legend_place));
        detail::add_chart_title(root, options, frame);
        root.responsive_autoscale(SVG::AutoscaleOptions({8, 8, 8, 8}, false));

        return Chart(std::move(root));
    }

    BarLayout layout_ = BarLayout::Grouped;
    BarOrientation orientation_ = BarOrientation::Vertical;
    std::vector<CartesianSeries> cartesian_;
    std::vector<Bar> bars_;
    std::vector<SegmentedBar> stacks_;
    std::vector<SegmentedBar> groups_;
};

inline Chart bar_chart(const std::vector<Bar>& bars, ChartOptions options = {}) {
    BarChart chart;
    for (const auto& item : bars) {
        chart.bar(item);
    }
    return chart.render(std::move(options));
}

template <typename Options> requires std::derived_from<Options, CartesianChartOptions>
inline Chart bar_chart(const std::vector<Bar>& bars, Options options) {
    BarChart chart;
    for (const auto& item : bars) chart.bar(item);
    return chart.render(std::move(options));
}

} // namespace svgplot
