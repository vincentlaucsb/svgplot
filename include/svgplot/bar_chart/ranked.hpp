#pragma once

#include "../chart.hpp"
#include "../core/cartesian.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace svgplot {

enum class Theme { Auto, Light, Dark };

struct RankedBarRow {
    std::string label;
    std::string sublabel;
    double value = 0.0;
    bool highlight = false;
    std::string extra;
};

struct RankedBarOptions {
    std::string title;
    std::string subtitle;
    std::string unit;
    std::string extra_heading;
    Theme theme = Theme::Auto;
};

namespace detail {

inline void ranked_validate_text(const std::string& text) {
    constexpr auto invalid = "Ranked bar text must be valid UTF-8 XML text";
    for (std::size_t i = 0; i < text.size();) {
        const auto lead = static_cast<unsigned char>(text[i++]);
        char32_t codepoint = lead;
        char32_t minimum = 0;
        unsigned remaining = 0;
        if (lead >= 0xf0 && lead <= 0xf4) {
            codepoint = lead & 0x07;
            minimum = 0x10000;
            remaining = 3;
        } else if (lead >= 0xe0 && lead <= 0xef) {
            codepoint = lead & 0x0f;
            minimum = 0x800;
            remaining = 2;
        } else if (lead >= 0xc2 && lead <= 0xdf) {
            codepoint = lead & 0x1f;
            minimum = 0x80;
            remaining = 1;
        } else if (lead >= 0x80) {
            throw std::invalid_argument(invalid);
        }
        if (remaining > text.size() - i) throw std::invalid_argument(invalid);
        for (; remaining > 0; --remaining) {
            const auto next = static_cast<unsigned char>(text[i++]);
            if ((next & 0xc0) != 0x80) throw std::invalid_argument(invalid);
            codepoint = (codepoint << 6) | (next & 0x3f);
        }
        if (codepoint == '\t' || codepoint == '\r' || codepoint == '\n') {
            throw std::invalid_argument("Ranked bar text fields must fit on one line");
        }
        if (codepoint < minimum || codepoint > 0x10ffff || (codepoint >= 0xd800 && codepoint <= 0xdfff) ||
            codepoint == 0xfffe || codepoint == 0xffff || codepoint < 0x20) {
            throw std::invalid_argument(invalid);
        }
    }
}

class RankedDescription : public SVG::Element {
public:
    explicit RankedDescription(std::string content) : content_(std::move(content)) {}
    std::string tag() const override { return "desc"; }

protected:
    std::string svg_to_string(std::size_t level) const override {
        return SVG::detail::text_content_element_to_string(*this, "desc", content_, level);
    }
    std::unique_ptr<SVG::Element> clone_element_impl() const override { return clone_as<RankedDescription>(); }

private:
    std::string content_;
};

inline void describe_ranked_chart(SVG::SVG& root, const std::vector<RankedBarRow>& rows,
                                 const std::vector<std::string>& values, const RankedBarOptions& options) {
    const auto title = options.title.empty() ? "Ranked bar chart" : options.title;
    root.set_attrs({{"role", "img"}, {"aria-label", title}});
    root.add_child<SVG::Title>(title);
    std::string description = options.subtitle;
    if (!description.empty()) description += '\n';
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        description += row.label;
        if (!row.sublabel.empty()) description += " (" + row.sublabel + ")";
        description += ": " + values[i];
        if (!row.extra.empty()) {
            description += ", ";
            if (!options.extra_heading.empty()) description += options.extra_heading + ": ";
            description += row.extra;
        }
        description += '\n';
    }
    root.add_child<RankedDescription>(std::move(description));
}

inline void ranked_text(SVG::SVG& root, double x, double baseline, const std::string& text,
                        double size, const char* anchor, const char* css_class, bool bold = false) {
    if (text.empty()) return;
    auto* label = root.add_child<SVG::Text>(x, baseline, text);
    style_text(label, size, anchor);
    label->set_attr("class", css_class);
    if (bold) label->set_attr("font-weight", "700");
}

inline void add_ranked_styles(SVG::SVG& root, Theme theme) {
    const auto set_colors = [](auto&& style, bool dark) {
        style.set_attrs({
            {"--ranked-background", SVG::to_string(dark ? palette::background_dark() : palette::background_light())},
            {"--ranked-text", SVG::to_string(dark ? palette::text_dark() : palette::text_light())},
            {"--ranked-muted", dark ? "#aebacd" : "#475569"},
            {"--ranked-bar", dark ? "#8b949e" : "#7d8590"},
            {"--ranked-highlight", dark ? "#58a6ff" : "#0969da"},
            {"--ranked-grid", SVG::to_string(dark ? palette::grid_dark() : palette::grid_light())},
        });
    };
    const std::string theme_class = theme == Theme::Dark ? "ranked-theme-dark"
        : theme == Theme::Light ? "ranked-theme-light" : "ranked-theme-auto";
    root.set_attr("class", "ranked-chart " + theme_class);
    const auto selector = ".ranked-chart." + theme_class;
    set_colors(root.style(selector), theme == Theme::Dark);
    if (theme == Theme::Auto) set_colors(root.media_style("(prefers-color-scheme: dark)", selector), true);
    root.style(".ranked-chart").set_attr("background", "var(--ranked-background)");
    root.style(".ranked-chart text").set_attrs({
        {"fill", "var(--ranked-text)"}, {"font-family", "Arial, sans-serif"},
    });
    root.style(".ranked-chart .ranked-muted").set_attr("fill", "var(--ranked-muted)");
    root.style(".ranked-chart .ranked-bar").set_attr("fill", "var(--ranked-bar)");
    root.style(".ranked-chart .ranked-highlight").set_attr("fill", "var(--ranked-highlight)");
    root.style(".ranked-chart .ranked-grid").set_attr("stroke", "var(--ranked-grid)");
}

inline std::string ranked_value(double value, const std::string& unit) {
    std::ostringstream text;
    text.imbue(std::locale::classic());
    if (value == 0.0) {
        text << '0';
    } else {
        text << std::setprecision(4) << value;
    }
    if (!unit.empty()) text << ' ' << unit;
    return text.str();
}

inline double ranked_text_width(const std::string& text, double size, bool bold = false) {
    return std::ceil(1.1 * SVG::detail::TextEstimator(text, size, bold ? "700" : "").estimate().width);
}

struct RankedLayout {
    static constexpr double padding = 20.0;
    static constexpr double gap = 10.0;
    static constexpr double title_size = 22.0;
    static constexpr double secondary_size = 11.0;
    static constexpr double label_size = 14.0;
    static constexpr double value_size = 13.0;
    static constexpr double row_height = 42.0;
    static constexpr double bar_height = 20.0;
    static constexpr double ticks_height = 22.0;

    double bar_origin = 0.0;
    double bar_end = 0.0;
    double rows_top = 0.0;
    double rows_bottom = 0.0;
    double extra_end = 0.0;
    double width = 0.0;
};

inline RankedLayout ranked_layout(const std::vector<RankedBarRow>& rows, const RankedBarOptions& options,
                                  const std::vector<std::string>& values) {
    RankedLayout layout;
    double category_width = 0.0;
    double value_width = 0.0;
    double extra_width = ranked_text_width(options.extra_heading, layout.secondary_size, true);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        category_width = std::max({category_width, ranked_text_width(row.label, layout.label_size, row.highlight),
                                   ranked_text_width(row.sublabel, layout.secondary_size)});
        value_width = std::max(value_width, ranked_text_width(values[i], layout.value_size, row.highlight));
        extra_width = std::max(extra_width, ranked_text_width(row.extra, layout.value_size));
    }
    const auto header_width = std::max(ranked_text_width(options.title, layout.title_size, true),
                                       ranked_text_width(options.subtitle, layout.value_size));
    layout.bar_origin = layout.padding + category_width + layout.gap;
    constexpr auto minimum_bar_width = 370.0;
    const auto extra_column_width = extra_width > 0.0 ? 2.0 * layout.gap + extra_width : 0.0;
    const auto space_after_bars = layout.gap + value_width + extra_column_width;
    layout.width = std::max(layout.bar_origin + minimum_bar_width + space_after_bars + layout.padding,
                            header_width + 2.0 * layout.padding);
    layout.extra_end = layout.width - layout.padding;
    layout.bar_end = layout.extra_end - space_after_bars;
    layout.rows_top = layout.padding + (options.title.empty() ? 0.0 : 34.0)
        + (options.subtitle.empty() ? 0.0 : 22.0) + (options.extra_heading.empty() ? 0.0 : 22.0);
    layout.rows_bottom = layout.rows_top + layout.row_height * static_cast<double>(rows.size());
    return layout;
}

inline void draw_ranked_grid(SVG::SVG& root, const LinearScale& scale, const std::vector<double>& ticks,
                             const RankedLayout& layout) {
    for (const auto tick : ticks) {
        const auto x = scale.map(tick);
        auto* line = root.add_child<SVG::Line>(x, x, layout.rows_top, layout.rows_bottom);
        line->set_attr("class", "ranked-grid");
        ranked_text(root, x, layout.rows_bottom + 17.0, ranked_value(tick, {}), layout.secondary_size,
                    "middle", "ranked-tick ranked-muted");
    }
}

inline void draw_ranked_rows(SVG::SVG& root, const std::vector<RankedBarRow>& rows,
                             const std::vector<std::string>& values, const RankedLayout& layout) {
    constexpr auto tick_count = 5;
    const Bounds domain{0.0, rows.front().value > 0.0 ? rows.front().value : 1.0};
    // Leave room for nice-step arithmetic at the floating-point endpoints.
    const auto nice = domain.max > std::numeric_limits<double>::min() * 100.0
        && domain.max < std::numeric_limits<double>::max() / 100.0;
    const LinearScale scale(nice ? LinearScale::nice_domain(domain, tick_count) : domain,
                            {layout.bar_origin, layout.bar_end});
    draw_ranked_grid(root, scale, nice ? scale.nice_ticks(tick_count) : std::vector{0.0, domain.max}, layout);
    const auto label_x = layout.bar_origin - layout.gap;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        const auto center = layout.rows_top + (static_cast<double>(i) + 0.5) * layout.row_height;
        auto* bar = add_cartesian_bar(root, scale, {0.0, row.value},
                                       center - layout.bar_height / 2.0, layout.bar_height, true);
        bar->set_attr("class", row.highlight ? "ranked-bar ranked-highlight" : "ranked-bar");
        const auto label_y = center + (row.sublabel.empty() ? 5.0 : -2.0);
        ranked_text(root, label_x, label_y, row.label, layout.label_size, "end",
                    row.highlight ? "ranked-label" : "ranked-label ranked-muted", row.highlight);
        ranked_text(root, label_x, center + 12.0, row.sublabel, layout.secondary_size, "end",
                    "ranked-sublabel ranked-muted");
        ranked_text(root, scale.map(row.value) + layout.gap, center + 4.0, values[i], layout.value_size,
                    "start", row.highlight ? "ranked-value" : "ranked-value ranked-muted", row.highlight);
        ranked_text(root, layout.extra_end, center + 4.0, row.extra, layout.value_size, "end",
                    "ranked-extra ranked-muted");
    }
}

} // namespace detail

/// Render horizontal bars in descending value order, preserving input order for ties.
/// Sublabels appear below the main label and extra text appears in a separate column.
/// Requires at least one row with a nonempty label and a finite, nonnegative value in each row.
/// Text fields accept one line of UTF-8 text. Use a sublabel for the second line of a category.
[[nodiscard]] inline Chart ranked_bar_chart(std::vector<RankedBarRow> rows,
                                            const RankedBarOptions& options = {}) {
    if (rows.empty()) throw std::invalid_argument("Ranked bar chart requires at least one row");
    for (const auto& row : rows) {
        if (row.label.empty()) throw std::invalid_argument("Ranked bar labels must be nonempty");
        if (!std::isfinite(row.value) || row.value < 0.0) {
            throw std::invalid_argument("Ranked bar values must be finite and nonnegative");
        }
        for (const auto* text : {&row.label, &row.sublabel, &row.extra}) detail::ranked_validate_text(*text);
    }
    for (const auto* text : {&options.title, &options.subtitle, &options.unit, &options.extra_heading}) {
        detail::ranked_validate_text(*text);
    }
    std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.value > b.value; });
    std::vector<std::string> values;
    values.reserve(rows.size());
    for (const auto& row : rows) values.push_back(detail::ranked_value(row.value, options.unit));

    const auto layout = detail::ranked_layout(rows, options, values);
    SVG::SVG root;
    detail::size_cartesian_plot(root, {0.0, layout.width, 0.0,
                                     layout.rows_bottom + layout.ticks_height + layout.padding});
    detail::describe_ranked_chart(root, rows, values, options);
    detail::add_ranked_styles(root, options.theme);
    detail::ranked_text(root, layout.padding, layout.padding + 18.0, options.title,
                        layout.title_size, "start", "ranked-title", true);
    const auto subtitle_y = layout.padding + (options.title.empty() ? 12.0 : 40.0);
    detail::ranked_text(root, layout.padding, subtitle_y, options.subtitle,
                        layout.value_size, "start", "ranked-subtitle ranked-muted");
    detail::ranked_text(root, layout.extra_end, layout.rows_top - 6.0, options.extra_heading,
                        layout.secondary_size, "end", "ranked-extra-heading ranked-muted", true);
    detail::draw_ranked_rows(root, rows, values, layout);
    return Chart(std::move(root));
}

} // namespace svgplot
