#pragma once

#include "ranked.hpp"
#include "../legend/legend.hpp"

namespace svgplot::detail {

inline void grid_label(SVG::SVG& root, double x, double y, const std::string& text,
                       double size = 15, const char* anchor = "start", bool bold = false) {
    ranked_validate_text(text);
    ranked_text(root, x, y, text, size, anchor, "grid-label", bold);
}

struct SharedBars {
    bool categories = false;
    bool scale = false;
    bool legend = false;
};

struct BarPanel {
    struct Row {
        std::string group, label, color, text;
        double value, center;
    };
    std::string title;
    std::vector<Row> rows;
    Bounds domain{};
    double height = 0;

    void add(const std::string& group, const std::string& label, double value, std::string color) {
        if (label.empty() || !std::isfinite(value))
            throw std::invalid_argument("Shared bars require labels and finite values");
        if (!rows.empty() && group != rows.back().group) height += 14;
        rows.push_back({group, label, std::move(color), observed_number(value), value, height + 14});
        height += 28;
        extend_bar_bounds(domain, value);
    }
};

inline std::pair<double, double> draw_bar_panels(SVG::SVG& root, const std::vector<BarPanel>& panels,
                                                std::size_t columns, SharedBars shared,
                                                double left, double top, double gap) {
    // Reserve the same track width across panels, even when the longest
    // formatted value and the widest heading occur in different columns.
    Bounds domain{};
    double groups = 0, labels = 0, values = 0, heading = 0, height = 0;
    std::vector<LegendItem> legend;
    std::map<std::string, std::string> colors;
    for (std::size_t i = 0; i < panels.size(); ++i) {
        const auto& panel = panels[i];
        if (shared.categories && !std::ranges::equal(panel.rows, panels[i - i % columns].rows,
            [](const auto& a, const auto& b) { return a.group == b.group && a.label == b.label; }))
            throw std::invalid_argument("Shared categories must match in input order");
        domain.min = std::min(domain.min, panel.domain.min);
        domain.max = std::max(domain.max, panel.domain.max);
        heading = std::max(heading, ranked_text_width(panel.title, 16, true));
        height = std::max(height, panel.height);
        for (const auto& row : panel.rows) {
            if (!row.group.empty()) groups = std::max(groups, ranked_text_width(row.group, 15, true) + 18);
            labels = std::max(labels, ranked_text_width(row.label, 15) + 18);
            values = std::max(values, ranked_text_width(row.text, 15, true) + 14);
            if (shared.legend) {
                const auto [it, inserted] = colors.emplace(row.label, row.color);
                if (inserted) legend.push_back({row.label, row.color, "", LegendMarker::Bar});
                else if (it->second != row.color)
                    throw std::invalid_argument("A shared series has conflicting colors");
            }
        }
    }
    const double track = std::max(240.0, heading - values);
    const double captions = groups + labels;
    const double stride = track + values + gap + (shared.categories ? 0 : captions);
    const double width = captions + track + values + (columns - 1) * stride;
    const auto key = measure_legend(legend, {});
    if (shared.legend) add_legend(root, legend, {}, left, top, 0);
    const double header = shared.legend ? key.height + 10 : 0;
    const double caption = heading > 0 ? 30 : 0;
    const double row_stride = caption + height + gap;
    for (std::size_t index = 0; index < panels.size(); ++index) {
        const auto column = index % columns;
        const auto& panel = panels[index];
        const double start = top + header + caption + (index / columns) * row_stride;
        const double x = left + column * stride + captions;
        auto bounds = shared.scale ? domain : panel.domain;
        if (bounds.min == bounds.max) bounds.max = 1;
        const LinearScale scale(bounds, {x, x + track});
        grid_label(root, x, start - 10, panel.title, 16, "start", true);
        for (std::size_t i = 0; i < panel.rows.size(); ++i) {
            const auto& row = panel.rows[i];
            const double y = start + row.center;
            if (column == 0 || !shared.categories) {
                if (!row.group.empty() && (i == 0 || panel.rows[i-1].group != row.group)) {
                    auto last = i;
                    while (last + 1 < panel.rows.size() && panel.rows[last+1].group == row.group) ++last;
                    grid_label(root, x - captions, start + (row.center + panel.rows[last].center) / 2 + 5,
                               row.group, 15, "start", true);
                }
                grid_label(root, x - labels, y + 5, row.label);
            }
            root.add_child<SVG::Rect>(x, y - 8, track, 16)->set_attrs({
                {"fill", "var(--svgplot-grid)"}, {"rx", "3"}});
            auto* bar = add_cartesian_bar(root, scale, {0, row.value}, y - 8, 16, true);
            bar->set_attrs({{"class", "grid-bar"}, {"fill", row.color}, {"rx", "3"}});
            grid_label(root, x + track + values, y + 5, row.text, 15, "end", true);
        }
    }
    return {std::max(width, key.width), header + (panels.size() / columns) * row_stride - gap};
}

} // namespace svgplot::detail
