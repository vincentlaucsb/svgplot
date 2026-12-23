#pragma once

#include "../bar_chart/ranked.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace svgplot {

// Whiskers span the full sample range, including outliers.
struct BoxPlotRow {
    std::string label;
    std::string sublabel;
    double low = 0, q1 = 0, median = 0, q3 = 0, high = 0;
    std::size_t count = 0;
    bool highlight = false;
};

struct BoxPlotOptions {
    std::string title;
    std::string subtitle;
    std::string unit;
    std::string note;
    std::string sample_label = "samples";
    // Consecutive groups of rows, with matching labels in each group.
    std::vector<std::string> panel_titles;
    std::string row_heading;
    bool logarithmic = false;
    Theme theme = Theme::Auto;
};

// Linearly interpolate between adjacent observations at p * (n - 1).
inline BoxPlotRow box_plot_row(std::string label, std::vector<double> samples,
                               std::string sublabel = {}, bool highlight = false) {
    if (samples.empty() || !std::all_of(samples.begin(), samples.end(), [](double x) { return std::isfinite(x); }))
        throw std::invalid_argument("Box plots require nonempty finite samples");
    std::sort(samples.begin(), samples.end());
    const auto quartile = [&](double fraction) {
        const auto position = (samples.size() - 1) * fraction;
        const auto i = static_cast<std::size_t>(position);
        return std::lerp(samples[i], samples[static_cast<std::size_t>(std::ceil(position))], position - i);
    };
    return {std::move(label), std::move(sublabel), samples.front(), quartile(0.25), quartile(0.5),
            quartile(0.75), samples.back(), samples.size(), highlight};
}

namespace detail {
inline std::string box_range(const BoxPlotRow& row) {
    return ranked_value(row.low, {}) + " \xE2\x80\x93 " + ranked_value(row.high, {});
}
} // namespace detail

inline Chart box_plot(const std::vector<BoxPlotRow>& rows, const BoxPlotOptions& options = {}) {
    namespace draw = detail;
    const bool grouped = !options.panel_titles.empty();
    const std::size_t panels = grouped ? options.panel_titles.size() : 1;
    if (rows.empty() || rows.size() % panels) throw std::invalid_argument("Expected complete box plot panels");
    const auto per_panel = rows.size() / panels;
    const auto title = options.title.empty() ? std::string("Box plot") : options.title;
    const auto& subtitle = options.subtitle;
    const auto& unit = options.unit;
    const bool log_axis = options.logarithmic;
    for (const auto* text : {&title, &subtitle, &unit, &options.note, &options.sample_label, &options.row_heading})
        draw::ranked_validate_text(*text);

    const double top = grouped ? 144 : 106, step = grouped ? 62 : 49;
    const double bottom = top + step * per_panel;
    double labels = std::max(200.0, draw::ranked_text_width(options.row_heading, 15, true) + 40);
    double median_width = 96, range_width = grouped ? 128 : 144;
    double minimum = rows.front().low, maximum = rows.front().high;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        draw::ranked_validate_text(row.label);
        draw::ranked_validate_text(row.sublabel);
        if (row.label.empty() || row.label != rows[i % per_panel].label)
            throw std::invalid_argument("Box plot panels require matching nonempty row labels");
        if (!row.count || !std::isfinite(row.low) || !std::isfinite(row.high) ||
            !(row.low <= row.q1 && row.q1 <= row.median && row.median <= row.q3 && row.q3 <= row.high))
            throw std::invalid_argument("Expected an ordered finite five-number summary and positive sample count");
        minimum = std::min(minimum, row.low);
        maximum = std::max(maximum, row.high);
        labels = std::max({labels, draw::ranked_text_width(row.label, 16, row.highlight) + 40,
                          draw::ranked_text_width(row.sublabel, 13) + 40});
        median_width = std::max(median_width, draw::ranked_text_width(draw::ranked_value(row.median, unit), 16, true) + 12);
        range_width = std::max(range_width, draw::ranked_text_width(detail::box_range(row), grouped ? 14 : 15) + 12);
    }
    if (log_axis && minimum <= 0) throw std::invalid_argument("Logarithmic box plots require positive values");
    const Bounds domain = log_axis
        ? Bounds{std::log10(minimum) - 0.06, std::log10(maximum) + 0.06}
        : Bounds{std::min(0.0, minimum * 1.03), std::max(0.0, maximum * 1.03)};
    const double span = domain.max - domain.min;
    // Leave room for the decimal tick generator to probe adjacent powers.
    if (!std::isfinite(span) || span > 1e305 || (span > 0 && span < 1e-305))
        throw std::invalid_argument("Rescale box plot values or use a logarithmic axis");
    std::string metric = unit;
    const auto append = [&](const std::string& text) {
        if (!text.empty()) metric += (metric.empty() ? "" : " \xC2\xB7 ") + text;
    };
    if (log_axis) append("log scale");
    append(options.note);
    const double stats = grouped ? std::max(median_width, range_width) : median_width + range_width;
    double panel_width = stats + (grouped ? 242 : 500);
    for (const auto& heading : options.panel_titles) {
        draw::ranked_validate_text(heading);
        if (heading.empty()) throw std::invalid_argument("Missing panel title");
        panel_width = std::max(panel_width, draw::ranked_text_width(heading, 19, true) + 164);
    }
    const auto [fewest, most] = std::minmax_element(rows.begin(), rows.end(),
        [](const auto& a, const auto& b) { return a.count < b.count; });
    std::string count = std::to_string(fewest->count);
    if (fewest->count != most->count) count += "\xE2\x80\x93" + std::to_string(most->count);
    count += " " + options.sample_label;
    labels = std::max(labels, draw::ranked_text_width(count + " per case", 14, true) + 26);
    const double width = std::max({940.0, labels + panels * panel_width,
        draw::ranked_text_width(subtitle, 14) + 40,
        draw::ranked_text_width(title, 23, true) + draw::ranked_text_width(metric, 15) + 60});
    const double stride = (width - labels) / panels;
    SVG::SVG root;
    draw::size_cartesian_plot(root, {0, width, 0, bottom + 38});
    draw::add_ranked_styles(root, options.theme);
    root.add_child<SVG::Title>(title);
    draw::ranked_text(root, 20, 31, title, 23, "start", "ranked-title", true);
    draw::ranked_text(root, width - 20, 31, metric, 15, "end", "ranked-muted");
    draw::ranked_text(root, 20, 55, subtitle, 14, "start", "ranked-muted");
    draw::ranked_text(root, 20, 89, count + " per case", 14, "start", "ranked-muted", true);
    draw::ranked_text(root, labels, 89, "Box shows middle 50% \xC2\xB7 whiskers show full range",
                      14, "start", "ranked-muted");
    std::string description = title + ". ";
    if (!subtitle.empty()) description += subtitle + ". ";
    description += count + " per case.";
    if (log_axis) description += " Logarithmic axis.";
    if (grouped) {
        draw::ranked_text(root, 20, 127, options.row_heading, 15, "start", "ranked-muted", true);
        for (std::size_t i = 1; i < panels; ++i) {
            const double divider = labels + i * stride - 10;
            root.add_child<SVG::Line>(divider, divider, 106, bottom)->set_attr("class", "ranked-grid");
        }
    } else {
        draw::ranked_text(root, width - 20 - range_width, 89, "Median", 14, "end", "ranked-muted", true);
        draw::ranked_text(root, width - 20, 89, "Min \xE2\x80\x93 max", 14, "end", "ranked-muted", true);
    }
    for (std::size_t panel = 0; panel < panels; ++panel) {
        const double left = labels + panel * stride;
        const double edge = left + stride - 20;
        const double right = edge - stats;
        if (grouped) {
            draw::ranked_text(root, left, 127, options.panel_titles[panel], 19, "start", "ranked-title", true);
            draw::ranked_text(root, edge, 127, "Median / range", 14, "end", "ranked-muted", true);
        }
        const svgplot::LinearScale x(domain, {left, right});
        const auto position = [&](double value) { return x.map(log_axis ? std::log10(value) : value); };
        double last_tick = left - 40;
        const auto grid = [&](double tick) {
            if (!std::isfinite(tick) || (log_axis && tick <= 0)) return;
            const double at = position(tick);
            if (at < left || at > right) return;
            const double half = draw::ranked_text_width(draw::ranked_value(tick, {}), 13) / 2;
            if (at - half < last_tick + 4) return;
            last_tick = at + half;
            root.add_child<SVG::Line>(at, at, top, bottom)->set_attr("class", "ranked-grid");
            draw::ranked_text(root, at, bottom + 23, draw::ranked_value(tick, {}), 13, "middle", "ranked-muted");
        };
        if (log_axis) {
            const double interval = std::max(1.0, std::ceil(span * 48 / (right - left)));
            for (double decade = std::floor(domain.min); decade <= domain.max; decade += interval) {
                grid(std::pow(10.0, decade));
                if (interval == 1) {
                    grid(2 * std::pow(10.0, decade));
                    grid(5 * std::pow(10.0, decade));
                }
            }
            if (last_tick < left) grid(minimum);
        } else {
            for (double tick : x.nice_ticks(6)) grid(tick);
        }
        double y = top + step / 2;
        for (std::size_t i = 0; i < per_panel; ++i) {
            const auto& row = rows[panel * per_panel + i];
            const auto ink = row.highlight ? "var(--ranked-highlight)" : "var(--ranked-muted)";
            const auto mark = [&](double a, double b, double half, const char* stroke) {
                root.add_child<SVG::Line>(position(a), position(b), y - half, y + half)
                    ->set_attrs({{"stroke", ink}, {"stroke-width", stroke}});
            };
            if (panel == 0) {
                root.add_child<SVG::Line>(20, width - 20, y - step / 2, y - step / 2)
                    ->set_attr("class", "ranked-grid");
                draw::ranked_text(root, 20, y + (grouped ? 5 : -1), row.label, 16, "start", "reader", row.highlight);
                if (!grouped)
                    draw::ranked_text(root, 20, y + 15, row.sublabel, 13, "start", "ranked-muted");
            }
            mark(row.low, row.q1, 0, "1.7");
            mark(row.q3, row.high, 0, "1.7");
            mark(row.low, row.low, 5, "1.7");
            mark(row.high, row.high, 5, "1.7");
            root.add_child<SVG::Rect>(position(row.q1), y - 9, position(row.q3) - position(row.q1), 18)
                ->set_attrs({{"stroke", ink}, {"fill", ink}, {"fill-opacity", "0.22"}, {"stroke-width", "1.5"}});
            mark(row.median, row.median, 11, "3");
            const auto middle = draw::ranked_value(row.median, unit);
            const auto range = detail::box_range(row);
            draw::ranked_text(root, grouped ? edge : width - 20 - range_width, y + (grouped ? -2 : 5),
                              middle, 16, "end", "value", true);
            draw::ranked_text(root, edge, y + (grouped ? 17 : 5), range, grouped ? 14 : 15,
                              "end", "ranked-muted");
            description += " " + row.label;
            if (grouped) description += ", " + options.panel_titles[panel];
            if (!row.sublabel.empty()) description += ", " + row.sublabel;
            description += ", median " + middle + ", range " + range + ".";
            y += step;
        }
    }
    root.set_attrs({{"role", "img"}, {"aria-label", description}});
    return Chart(std::move(root));
}

} // namespace svgplot
