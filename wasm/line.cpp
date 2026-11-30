#include <emscripten/bind.h>
#include "chart-bindings.hpp"
#include <array>
#include <initializer_list>

namespace {

std::vector<svgplot::Point> read_points(const emscripten::val& coordinates) {
    const auto xy = emscripten::convertJSArrayToNumberVector<double>(coordinates);
    std::vector<svgplot::Point> points;
    points.reserve(xy.size() / 2);
    for (std::size_t i = 0; i + 1 < xy.size(); i += 2) {
        points.push_back({xy[i], xy[i + 1]});
    }
    return points;
}

std::string render_line(const emscripten::val& coordinates) {
    return svgplot::LineChart().series("", read_points(coordinates)).render().str();
}

std::vector<svgplot::LineBand> read_bands(const emscripten::val& items) {
    std::vector<svgplot::LineBand> bands;
    if (items.isUndefined()) return bands;
    const auto count = browser::length(items, "Line bands");
    bands.reserve(count);
    for (unsigned i = 0; i < count; ++i) {
        const auto item = items[i];
        const auto packed = emscripten::convertJSArrayToNumberVector<double>(item["ranges"]);
        if (packed.size() % 2 != 0) {
            throw std::invalid_argument("Expected pairs of line band values");
        }
        const auto dashed = item["dashedEdges"];
        svgplot::LineBand band{browser::text(item, "label"), {}, browser::color(item),
                               !dashed.isUndefined() && dashed.as<bool>()};
        band.ranges.reserve(packed.size() / 2);
        for (std::size_t j = 0; j < packed.size(); j += 2) {
            band.ranges.push_back({packed[j], packed[j + 1]});
        }
        bands.push_back(std::move(band));
    }
    return bands;
}

std::vector<svgplot::Series> read_series(const emscripten::val& items) {
    std::vector<svgplot::Series> series;
    const auto count = browser::length(items, "Line series");
    series.reserve(count);
    for (unsigned i = 0; i < count; ++i) {
        const auto item = items[i];
        series.push_back({browser::text(item, "label"), read_points(item["data"]), browser::color(item),
                          read_bands(item["bands"])});
    }
    return series;
}

std::string render_series(std::vector<svgplot::Series> series, const svgplot::ChartOptions& options) {
    svgplot::LineChart chart;
    for (auto& item : series) chart.series(std::move(item));
    return chart.render(options).str();
}

emscripten::val line_geometry(const std::vector<svgplot::Point>& points, const svgplot::detail::LineScales& scales) {
    using namespace svgplot;
    auto update = emscripten::val::object();
    update.set("path", detail::line_path_data(points, scales));
    // One bulk transfer of canonical SVG attribute strings, without constructing
    // thousands of native Use nodes or invoking JavaScript once per coordinate.
    std::string origins;
    for (const auto& p : points) {
        origins += SVG::to_string(scales.x.map(p.x) - detail::line_marker_radius);
        origins += ' ';
        origins += SVG::to_string(scales.y.map(p.y) - detail::line_marker_radius);
        origins += ' ';
    }
    if (!origins.empty()) origins.pop_back();
    update.set("origins", origins);
    return update;
}

// Every series uses the same axes. Point counts alone do not change the frame.
emscripten::val series_update(std::vector<svgplot::Series> series, const emscripten::val& previous,
                              const svgplot::ChartOptions& options, bool multi) {
    using namespace svgplot;
    using emscripten::val;
    const auto bounds = detail::point_bounds(series);
    const bool integral_y = options.y_tick_mode == TickMode::Auto && detail::integral_y_values(series);
    const std::array<double, 5> frame = {bounds.x.min, bounds.x.max, bounds.y.min, bounds.y.max,
                                         integral_y ? 1.0 : 0.0};
    auto update = val::object();
    if (previous.isUndefined() || frame != previous.as<std::array<double, 5>>()) {
        update.set("frame", val::array(frame.begin(), frame.end()));
        update.set("svg", render_series(std::move(series), options));
        return update;
    }
    const auto scales = detail::line_scales(bounds, integral_y, options, detail::chart_layout(options));
    if (!multi) return line_geometry(series.front().points, scales);
    auto lines = val::array();
    for (const auto& item : series) {
        if (item.points.empty()) continue;
        auto line = line_geometry(item.points, scales);
        if (!item.bands.empty()) {
            auto bands = val::array();
            for (const auto& band : item.bands) {
                const auto geometry = detail::line_band_geometry(item.points, band, scales);
                auto paths = val::array();
                paths.call<void>("push", geometry.fill);
                if (band.dashed_edges) {
                    paths.call<void>("push", geometry.edges);
                }
                bands.call<void>("push", paths);
            }
            line.set("bands", bands);
        }
        lines.call<void>("push", line);
    }
    update.set("lines", lines);
    return update;
}

emscripten::val line_update(const emscripten::val& coordinates, const emscripten::val& previous,
                            const svgplot::ChartOptions& options) {
    std::vector<svgplot::Series> series(1);
    series.front().points = read_points(coordinates);
    return series_update(std::move(series), previous, options, false);
}

emscripten::val multi_line_update(const emscripten::val& spec, const emscripten::val& previous) {
    try {
        return series_update(read_series(spec["series"]), previous, browser::line_axes(spec), true);
    } catch (const std::exception& e) {
        emscripten::val::global("Error").new_(std::string(e.what())).throw_();
    }
}

emscripten::val prepare_line_update(const emscripten::val& coordinates, const emscripten::val& previous) {
    return line_update(coordinates, previous, {});
}

emscripten::val configured_line_update(const emscripten::val& coordinates, const emscripten::val& previous,
                                        const emscripten::val& spec) {
    try {
        return line_update(coordinates, previous, browser::line_axes(spec));
    } catch (const std::exception& e) {
        emscripten::val::global("Error").new_(std::string(e.what())).throw_();
    }
}

svgplot::ChartOptions read_chart_axes(const emscripten::val& spec, bool bars, svgplot::BarOrientation orientation);

std::string render_chart(std::string kind, const emscripten::val& spec) {
    try {
        if (kind == "bar") {
            const auto options = read_chart_axes(spec, true, browser::bar_orientation(spec));
            return browser::read_bars(spec).render(options).str();
        }
        if (kind == "heatmap") return browser::render_heatmap(spec);
        if (kind != "line") throw std::invalid_argument("Unknown chart type");
        return render_series(read_series(spec["series"]), browser::line_axes(spec));
    } catch (const std::exception& e) {
        emscripten::val::global("Error").new_(std::string(e.what())).throw_();
    }
}

svgplot::TickMode read_tick_mode(const emscripten::val& item) {
    const auto mode = browser::text(item, "tickMode", "auto");
    if (mode == "integer") return svgplot::TickMode::Integer;
    if (mode == "continuous") return svgplot::TickMode::Continuous;
    if (mode == "auto") return svgplot::TickMode::Auto;
    throw std::invalid_argument("Unknown value axis tick mode");
}

svgplot::TickFormat read_tick_format(const emscripten::val& item) {
    using svgplot::TickFormat;
    const auto format = browser::text(item, "format", "auto");
    if (format == "auto") return TickFormat::Auto;
    if (format == "number") return TickFormat::Number;
    if (format == "percent") return TickFormat::Percent;
    if (format == "date") return TickFormat::Date;
    if (format == "iso-date") return TickFormat::IsoDate;
    throw std::invalid_argument("Unknown axis tick format");
}

svgplot::Bounds read_numeric_domain(const emscripten::val& domain) {
    if (browser::length(domain, "Axis domain") != 2) throw std::invalid_argument("Axis domain requires two bounds");
    return svgplot::detail::checked_domain({browser::number(domain[0], "Axis bound"),
                                           browser::number(domain[1], "Axis bound")});
}

svgplot::ValueAxisOptions read_value_axis(const emscripten::val& item) {
    svgplot::ValueAxisOptions axis;
    if (!item["label"].isUndefined()) axis.label = browser::label(item, "label");
    if (!item["color"].isUndefined()) axis.color = browser::color(item);
    if (!item["ticks"].isUndefined()) axis.ticks = browser::ticks(item, "ticks", 5);
    if (!item["tickMode"].isUndefined()) axis.tick_mode = read_tick_mode(item);
    if (!item["domain"].isUndefined()) axis.domain = read_numeric_domain(item["domain"]);
    if (!item["format"].isUndefined()) axis.format = read_tick_format(item);
    return axis;
}

bool equal_axis_fields(const emscripten::val& lhs, const emscripten::val& rhs) {
    if (lhs.strictlyEquals(rhs)) return true;
    const auto arrays = emscripten::val::global("Array");
    if (!arrays.call<bool>("isArray", lhs) || !arrays.call<bool>("isArray", rhs)) return false;
    const auto count = lhs["length"].as<unsigned>();
    if (count != rhs["length"].as<unsigned>()) return false;
    for (unsigned i = 0; i < count; ++i) {
        if (!lhs[i].strictlyEquals(rhs[i])) return false;
    }
    return true;
}

void reject_axis_fields(const emscripten::val& axes, const char* axis,
                        std::initializer_list<const char*> fields) {
    const auto options = axes[axis];
    if (options.isUndefined()) return;
    for (const auto field : fields) {
        if (!options[field].isUndefined()) {
            throw std::invalid_argument(std::string("Unsupported option axes.") + axis + "." + field);
        }
    }
}

emscripten::val merge_axis(const emscripten::val& axes, const char* side, const char* role,
                           std::initializer_list<const char*> fields) {
    using emscripten::val;
    const auto physical = axes[side];
    const auto logical = axes[role];
    auto merged = val::object();
    for (const auto field : fields) {
        const auto a = physical.isUndefined() ? val::undefined() : physical[field];
        const auto b = logical.isUndefined() ? val::undefined() : logical[field];
        if (!a.isUndefined() && !b.isUndefined() && !equal_axis_fields(a, b)) {
            throw std::invalid_argument(
                std::string("Conflicting axes.") + side + "." + field + " and axes." + role + "." + field);
        }
        if (!a.isUndefined() || !b.isUndefined()) merged.set(field, b.isUndefined() ? a : b);
    }
    return merged;
}

svgplot::BottomAxisOptions read_key_axis(const emscripten::val& item) {
    using namespace svgplot;
    BottomAxisOptions axis;
    if (!item["type"].isUndefined()) {
        const auto kind = browser::text(item, "type");
        if (kind == "auto") axis.type = BottomAxisType::Auto;
        else if (kind == "numeric") axis.type = BottomAxisType::Numeric;
        else if (kind == "category") axis.type = BottomAxisType::Category;
        else if (kind == "date") axis.type = BottomAxisType::Date;
        else throw std::invalid_argument("Unknown key axis type");
    }
    if (!item["label"].isUndefined()) axis.label = browser::label(item, "label");
    if (!item["ticks"].isUndefined()) axis.ticks = browser::ticks(item, "ticks", 5);
    if (!item["format"].isUndefined()) axis.format = read_tick_format(item);
    const auto domain = item["domain"];
    if (!domain.isUndefined()) {
        if (browser::length(domain, "Key domain") != 2) throw std::invalid_argument("Key domain requires two bounds");
        if (domain[0].typeOf().as<std::string>() == "string" && domain[1].typeOf().as<std::string>() == "string") {
            axis.domain = DateBounds{parse_date(domain[0].as<std::string>()), parse_date(domain[1].as<std::string>())};
        } else {
            axis.domain = read_numeric_domain(domain);
        }
    }
    const auto categories = item["categories"];
    if (!categories.isUndefined()) {
        const auto count = browser::length(categories, "Axis categories");
        std::vector<std::string> labels;
        labels.reserve(count);
        for (unsigned i = 0; i < count; ++i) labels.push_back(categories[i].as<std::string>());
        axis.categories = std::move(labels);
    }
    return axis;
}

svgplot::ChartOptions read_chart_axes(const emscripten::val& spec, bool bars, svgplot::BarOrientation orientation) {
    using namespace svgplot;
    auto options = bars ? browser::axes(spec) : browser::line_axes(spec);
    const auto axes = spec["axes"];
    if (axes.isUndefined()) return options;
    const bool horizontal = orientation == BarOrientation::Horizontal;
    const auto key_side = horizontal ? "left" : "bottom";
    const auto value_side = horizontal ? "bottom" : "left";
    const auto secondary_side = horizontal ? "top" : "right";
    reject_axis_fields(axes, horizontal ? "right" : "top",
        {"type", "label", "color", "ticks", "tickMode", "categories", "domain", "format"});
    for (const auto axis : {key_side, "key"}) reject_axis_fields(axes, axis, {"color", "tickMode"});
    for (const auto axis : {value_side, secondary_side, "value", "secondaryValue"}) {
        reject_axis_fields(axes, axis, {"type", "categories"});
    }
    const auto key = merge_axis(axes, key_side, "key", {"type", "label", "ticks", "categories", "domain", "format"});
    const auto value_fields = {"label", "color", "ticks", "tickMode", "domain", "format"};
    const auto value = merge_axis(axes, value_side, "value", value_fields);
    const auto secondary = merge_axis(axes, secondary_side, "secondaryValue", value_fields);

    const auto key_options = read_key_axis(key);
    const auto value_options = read_value_axis(value);
    const auto secondary_options = read_value_axis(secondary);
    if (horizontal) {
        options.axes.left.type = key_options.type;
        options.axes.left.label = key_options.label;
        options.axes.left.ticks = key_options.ticks;
        options.axes.left.categories = key_options.categories;
        options.axes.left.key_domain = key_options.domain;
        options.axes.left.format = key_options.format;
        options.axes.bottom.label = value_options.label;
        options.axes.bottom.color = value_options.color;
        options.axes.bottom.ticks = value_options.ticks;
        options.axes.bottom.tick_mode = value_options.tick_mode;
        if (value_options.domain) options.axes.bottom.domain = *value_options.domain;
        options.axes.bottom.format = value_options.format;
        options.axes.top = secondary_options;
    } else {
        options.axes.bottom = key_options;
        options.axes.left = value_options;
        options.axes.right = secondary_options;
    }

    return options;
}

svgplot::Observation read_observation(const emscripten::val& key, const emscripten::val& value) {
    const auto y = browser::number(value, "Observation value");
    if (key.typeOf().as<std::string>() == "string") return {key.as<std::string>(), y};
    return {browser::number(key, "Observation key"), y};
}

std::vector<svgplot::CartesianSeries> read_cartesian_series(const emscripten::val& items, bool bars) {
    using namespace svgplot;
    using emscripten::val;
    const auto count = browser::length(items, "Chart series");
    std::vector<CartesianSeries> series;
    series.reserve(count);
    const auto arrays = val::global("Array");
    for (unsigned i = 0; i < count; ++i) {
        const auto item = items[i];
        const auto side = browser::text(item, "yAxis", "left");
        if (side != "left" && side != "right") throw std::invalid_argument("Unknown yAxis");
        const auto role = browser::text(item, "valueAxis", "primary");
        if (role != "primary" && role != "secondary") throw std::invalid_argument("Unknown valueAxis");
        const bool explicit_role = !item["valueAxis"].isUndefined();
        if (explicit_role && !item["yAxis"].isUndefined() && (side == "right") != (role == "secondary")) {
            throw std::invalid_argument("Conflicting yAxis and valueAxis");
        }
        SeriesStyle style{browser::color(item)};
        if (!item["yAxis"].isUndefined()) style.y_axis = side == "right" ? YAxis::Right : YAxis::Left;
        if (explicit_role) style.value_axis = role == "secondary" ? ValueAxis::Secondary : ValueAxis::Primary;
        CartesianSeries current{browser::text(item, "label"), {}, std::move(style)};
        const auto source = item["data"];
        if (source.instanceof(val::global("Float64Array"))) {
            const auto xy = emscripten::convertJSArrayToNumberVector<double>(source);
            if (xy.size() % 2 != 0) throw std::invalid_argument("Packed observations require x, y pairs");
            current.observations.reserve(xy.size() / 2);
            for (std::size_t j = 0; j < xy.size(); j += 2) current.observations.emplace_back(xy[j], xy[j + 1]);
        } else if (arrays.call<bool>("isArray", source)) {
            const auto length = browser::length(source, "Series observations");
            current.observations.reserve(length);
            for (unsigned j = 0; j < length; ++j) {
                const auto point = source[j];
                if (arrays.call<bool>("isArray", point)) {
                    if (browser::length(point, "Observation") != 2) throw std::invalid_argument("Observation must be a pair");
                    current.observations.push_back(read_observation(point[0], point[1]));
                } else {
                    current.observations.push_back(read_observation(point["x"], point["y"]));
                }
            }
        } else {
            if (source.isNull() || source.typeOf().as<std::string>() != "object" ||
                (!val::global("Object").call<val>("getPrototypeOf", source).strictlyEquals(val::global("Object")["prototype"]) &&
                 !val::global("Object").call<val>("getPrototypeOf", source).isNull())) {
                throw std::invalid_argument("Observations require points, packed coordinates, or a plain mapping");
            }
            current.mapping = true;
            const auto entries = val::global("Object").call<val>("entries", source);
            const auto length = browser::length(entries, "Observation map");
            current.observations.reserve(length);
            for (unsigned j = 0; j < length; ++j) {
                const auto point = entries[j];
                current.observations.push_back(read_observation(point[0], point[1]));
            }
        }
        if (!bars) current.bands = read_bands(item["bands"]);
        series.push_back(std::move(current));
    }
    return series;
}

emscripten::val normalize_numeric_series(const emscripten::val& items) {
    using namespace svgplot;
    using emscripten::val;
    try {
        const auto series = read_cartesian_series(items, false);
        const BottomAxisOptions bottom;
        if (detail::bottom_type(series, bottom) != BottomAxisType::Numeric) return val::undefined();
        const auto normalized = detail::resolve_observations(series, bottom, false);
        auto result = val::array();
        for (const auto& item : normalized.series) {
            std::vector<double> coordinates;
            coordinates.reserve(item.series.points.size() * 2);
            for (const auto& point : item.series.points) {
                coordinates.push_back(point.x);
                coordinates.push_back(point.y);
            }
            auto packed = val::global("Float64Array").new_(coordinates.size());
            if (!coordinates.empty()) {
                packed.call<void>("set", val(emscripten::typed_memory_view(coordinates.size(), coordinates.data())));
            }
            result.call<void>("push", packed);
        }
        return result;
    } catch (const std::exception& e) {
        val::global("Error").new_(std::string(e.what())).throw_();
    }
}

std::string render_series_chart(std::string kind, const emscripten::val& spec) {
    using namespace svgplot;
    try {
        const bool bars = kind == "bar";
        const auto orientation = bars ? browser::bar_orientation(spec) : BarOrientation::Vertical;
        auto options = read_chart_axes(spec, bars, orientation);
        const auto mode = bars ? browser::text(spec, "layout", "grouped") : "grouped";
        if (mode != "grouped" && mode != "stacked") throw std::invalid_argument("Unknown bar layout");
        return detail::render_cartesian(read_cartesian_series(spec["series"], bars), std::move(options),
            bars, mode == "stacked" ? BarLayout::Stacked : BarLayout::Grouped, orientation).str();
    } catch (const std::exception& e) {
        emscripten::val::global("Error").new_(std::string(e.what())).throw_();
    }
}

emscripten::val bar_update(const emscripten::val& spec, const emscripten::val& packed_values,
                          const emscripten::val& previous, const emscripten::val& row_ends) {
    using namespace svgplot;
    using emscripten::val;
    try {
        const auto orientation = browser::bar_orientation(spec);
        const auto options = read_chart_axes(spec, true, orientation);
        const auto values = emscripten::convertJSArrayToNumberVector<double>(packed_values);
        const bool segmented = !row_ends.isUndefined();
        const bool stacked = segmented && browser::text(spec, "mode") == "stacked";
        const auto ends = segmented ? emscripten::convertJSArrayToNumberVector<std::size_t>(row_ends)
                                    : std::vector<std::size_t>{values.size()};
        if (ends.empty() || (!segmented && values.empty())) throw std::invalid_argument("bar chart requires at least one category");
        if (ends.back() != values.size() || !std::is_sorted(ends.begin(), ends.end()))
            throw std::invalid_argument("Invalid bar segment offsets");
        Bounds bounds{};
        std::size_t start = 0;
        for (const auto end : ends) {
            detail::BarStack stack;
            for (auto i = start; i < end; ++i) {
                detail::extend_bar_bounds(bounds, stacked ? stack.add(values[i]).end : values[i]);
            }
            start = end;
        }
        const auto mode = detail::resolve_tick_mode(options.y_tick_mode,
            options.y_tick_mode == TickMode::Auto && std::all_of(values.begin(), values.end(), detail::integral_value));
        const bool integer = mode == TickMode::Integer;
        auto result = val::object();
        if (orientation == BarOrientation::Horizontal || !spec["axes"].isUndefined() ||
            previous.isUndefined() || bounds.max != previous["maximum"].as<double>() ||
            bounds.min != previous["minimum"].as<double>() || integer != previous["integer"].as<bool>()) {
            auto frame = val::object();
            frame.set("maximum", bounds.max);
            frame.set("minimum", bounds.min);
            frame.set("integer", integer);
            result.set("frame", frame);
            auto chart = browser::read_bars(spec);
            if (segmented) {
                auto [rendered, indices] = chart.render_indexed_segments(options);
                result.set("svg", rendered.str());
                // Copy the view before its native vector goes out of scope.
                result.set("indices", val(emscripten::typed_memory_view(indices.size(), indices.data())).call<val>("slice"));
            } else {
                result.set("svg", chart.render(options).str());
            }
            return result;
        }
        const auto scale = detail::bar_y_scale(bounds, mode, options.y_ticks, detail::chart_layout(options));
        std::string geometry;
        geometry.reserve(values.size() * 12);
        start = 0;
        for (const auto end : ends) {
            detail::BarStack stack;
            for (auto i = start; i < end; ++i) {
                const auto interval = stacked ? stack.add(values[i]) : detail::BarInterval{0, values[i]};
                const auto rect = detail::bar_geometry(scale, interval);
                geometry += SVG::to_string(rect.top);
                geometry += ' ';
                geometry += SVG::to_string(rect.height);
                geometry += ' ';
            }
            start = end;
        }
        if (!geometry.empty()) geometry.pop_back();
        result.set("geometry", geometry);
        return result;
    } catch (const std::exception& e) {
        val::global("Error").new_(std::string(e.what())).throw_();
    }
}

} // namespace

EMSCRIPTEN_BINDINGS(svgplot_line) {
    emscripten::value_array<std::array<double, 5>>("LineFrame")
        .element(emscripten::index<0>()).element(emscripten::index<1>())
        .element(emscripten::index<2>()).element(emscripten::index<3>()).element(emscripten::index<4>());
    emscripten::function("renderLine", &render_line);
    emscripten::function("prepareLineUpdate", &prepare_line_update);
    emscripten::function("configuredLineUpdate", &configured_line_update);
    emscripten::function("multiLineUpdate", &multi_line_update);
    emscripten::function("renderChart", &render_chart);
    emscripten::function("renderSeriesChart", &render_series_chart);
    emscripten::function("normalizeNumericSeries", &normalize_numeric_series);
    emscripten::function("barUpdate", &bar_update);
}
