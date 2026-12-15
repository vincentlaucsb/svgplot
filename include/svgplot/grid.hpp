#pragma once

#include "bar_chart/bar_chart.hpp"
#include "bar_chart/grid.hpp"
#include "core/grid_layout.hpp"

#include <iterator>
#include <map>
#include <variant>

namespace svgplot {

/// A responsive grid of charts. Cells own snapshots of their inputs.
/// Indices start at zero. Empty cells reserve space.
class Grid {
public:
    class Cell {
        friend class Grid;
    public:
        Cell& operator=(Chart chart) {
            content_.emplace<Chart>(std::move(chart));
            return *this;
        }
        Cell& operator=(BarChart bars) {
            content_.emplace<BarChart>(std::move(bars));
            return *this;
        }
        Cell& operator=(const Grid& grid) { return *this = grid.render(); }
        Cell& row_span(std::size_t n) { rows_ = n; return *this; }
        Cell& column_span(std::size_t n) { cols_ = n; return *this; }
        Cell& title(std::string value) { title_ = std::move(value); return *this; }

    private:
        std::variant<std::monostate, Chart, BarChart> content_;
        std::size_t rows_ = 1, cols_ = 1;
        std::string title_;
    };

    Grid(std::size_t rows, std::size_t columns) : rows_(rows, 1.0), cols_(columns, 1.0) {
        if (!rows || !columns) throw std::invalid_argument("Grid dimensions must be positive");
    }

    Cell& operator()(std::size_t row, std::size_t column) {
        if (row >= rows_.size() || column >= cols_.size()) throw std::out_of_range("Grid cell out of range");
        return cells_[{row, column}];
    }

    template<class T>
    Cell& place(std::size_t row, std::size_t column, T&& chart) {
        return (*this)(row, column) = std::forward<T>(chart);
    }

    Grid& title(std::string value) { title_ = std::move(value); return *this; }
    Grid& subtitle(std::string value) { subtitle_ = std::move(value); return *this; }
    Grid& gap(double value) { gap_ = spacing(value); return *this; }
    Grid& padding(double value) { padding_ = spacing(value); return *this; }
    Grid& row_weights(std::vector<double> values) { weights(rows_, std::move(values)); return *this; }
    Grid& column_weights(std::vector<double> values) { weights(cols_, std::move(values)); return *this; }

    /// Align horizontal BarChart builders before rendering.
    /// Finished Chart objects already have fixed axes and legends.
    Grid& share_y_axis(bool enabled = true) { shared_.categories = enabled; return *this; }
    Grid& share_x_scale(bool enabled = true) { shared_.scale = enabled; return *this; }
    Grid& share_legend(bool enabled = true) { shared_.legend = enabled; return *this; }

    [[nodiscard]] Chart render() const {
        validate();
        SVG::SVG root;
        const auto vars = detail::set_core_css_vars(root);
        detail::set_dark_core_css_vars(root);
        root.style(".grid-label").set_attrs({{"fill", vars.var(detail::CoreCssVar::Text)},
                                             {"font-family", "Arial, sans-serif"}});
        const auto label = title_.empty() ? std::string("Chart grid") : title_;
        root.set_attrs({{"role", "img"}, {"aria-label", label}});
        root.add_child<SVG::Title>(label);
        auto* background = root.add_child<SVG::Rect>();
        background->set_attrs({{"width", "100%"}, {"height", "100%"},
                               {"fill", vars.var(detail::CoreCssVar::Background)}});
        double top = padding_;
        double heading_width = 0;
        auto heading = [&](const std::string& text, double size, bool bold) {
            if (text.empty()) return;
            detail::grid_label(root, padding_, top + size, text, size, "start", bold);
            heading_width = std::max(heading_width, detail::ranked_text_width(text, size, bold));
            top += size + 10;
        };
        heading(title_, 22, true);
        heading(subtitle_, 14, false);

        const auto [width, height] = shared_.categories || shared_.scale || shared_.legend
            ? render_bars(root, top) : render_cells(root, top);
        const double w = std::max(width, heading_width) + 2 * padding_;
        const double h = height + top + padding_;
        if (!std::isfinite(w) || !std::isfinite(h)) throw std::invalid_argument("Grid exceeds layout limits");
        root.set_attr("viewBox", "0 0 " + SVG::to_string(w) + " " + SVG::to_string(h));
        return Chart(std::move(root));
    }

    [[nodiscard]] std::string str() const { return render().str(); }
    void save(const std::filesystem::path& path) const { render().save(path); }

private:
    using Position = std::pair<std::size_t, std::size_t>;
    std::vector<double> rows_, cols_;
    std::map<Position, Cell> cells_;
    std::string title_, subtitle_;
    double padding_ = 16, gap_ = 20;
    detail::SharedBars shared_;

    static double spacing(double value) {
        if (!(value >= 0 && std::isfinite(value))) throw std::invalid_argument("Invalid grid spacing");
        return value;
    }

    static void weights(std::vector<double>& dest, std::vector<double> values) {
        if (values.size() != dest.size() || !std::ranges::all_of(values, [](double v) {
            return v > 0 && std::isfinite(v);
        })) throw std::invalid_argument("Expected one positive finite weight per track");
        dest = std::move(values);
    }

    void validate() const {
        if (cells_.empty()) throw std::invalid_argument("Grid requires at least one chart");
        for (auto it = cells_.begin(); it != cells_.end(); ++it) {
            const auto& [pos, cell] = *it;
            const auto [r, c] = pos;
            if (!cell.content_.index() || !cell.rows_ || !cell.cols_ ||
                cell.rows_ > rows_.size() - r || cell.cols_ > cols_.size() - c)
                throw std::invalid_argument("Empty grid cell or invalid span");
            if (cell.rows_ == 1 && cell.cols_ == 1) continue;
            for (auto other = std::next(it); other != cells_.end(); ++other) {
                const auto [y, x] = other->first;
                if (y >= r + cell.rows_) break;
                if (x < c + cell.cols_ && (x >= c || other->second.cols_ > c - x))
                    throw std::invalid_argument("Overlapping grid cells");
            }
        }
    }

    std::pair<double, double> render_cells(SVG::SVG& root, double top) const {
        detail::GridTracks x(cols_, gap_), y(rows_, gap_);
        std::vector<Chart> children;
        children.reserve(cells_.size());
        for (const auto& [pos, cell] : cells_) {
            if (const auto* bars = std::get_if<BarChart>(&cell.content_))
                children.push_back(bars->render());
            else children.push_back(std::get<Chart>(cell.content_));
            const auto [w, h] = detail::intrinsic_size(children.back().svg_);
            x.measure(pos.second, cell.cols_, std::max(w, detail::ranked_text_width(cell.title_, 16, true)));
            y.measure(pos.first, cell.rows_, h + (cell.title_.empty() ? 0 : 26));
        }

        std::size_t index = 0;
        for (const auto& [pos, cell] : cells_) {
            auto& child = children[index].svg_;
            const auto id = "grid-" + std::to_string(index++);
            detail::scope_grid_child(child, id);
            const double left = padding_ + x.at(pos.second), start = top + y.at(pos.first);
            const double width = x.size(pos.second, cell.cols_);
            const double caption = cell.title_.empty() ? 0 : 26;
            const double height = y.size(pos.first, cell.rows_) - caption;
            if (!(width > 0 && height > 0)) throw std::invalid_argument("Grid cell too small");
            detail::grid_label(root, left, start + 16, cell.title_, 16, "start", true);
            child.set_attrs({{"x", SVG::to_string(left)}, {"y", SVG::to_string(start + caption)},
                             {"width", SVG::to_string(width)}, {"height", SVG::to_string(height)}});
            auto* group = root.add_child<SVG::Group>();
            group->set_attr("id", id);
            group->add_child<SVG::SVG>(std::move(child));
        }
        return {x.total(), y.total()};
    }

    std::pair<double, double> render_bars(SVG::SVG& root, double top) const {
        const auto uniform = [](const auto& weights) {
            return std::ranges::all_of(weights, [&](double v) { return v == weights.front(); });
        };
        if (cells_.size() / cols_.size() != rows_.size() || !uniform(cols_) || !uniform(rows_))
            throw std::invalid_argument("Shared bars require a full grid of equally sized cells");
        std::vector<detail::BarPanel> panels;
        for (const auto& [pos, cell] : cells_) {
            const auto* bars = std::get_if<BarChart>(&cell.content_);
            if (!bars || bars->orientation_ != BarOrientation::Horizontal ||
                (bars->bars_.empty() && bars->groups_.empty()))
                throw std::invalid_argument("Sharing requires horizontal simple or grouped BarChart inputs");
            auto& panel = panels.emplace_back();
            panel.title = cell.title_;
            for (const auto& bar : bars->bars_)
                panel.add("", bar.label, bar.value, detail::palette::series_color(bar.color, 0));
            const auto order = BarChart::segment_series_order(bars->groups_);
            const auto colors = BarChart::segment_series_colors(bars->groups_, order);
            for (const auto& group : bars->groups_) {
                if (group.segments.empty()) throw std::invalid_argument("Empty bar group");
                for (const auto& segment : group.segments)
                    panel.add(group.label, segment.label, segment.value,
                              BarChart::segment_color(segment, 0, order, colors));
            }
        }
        return detail::draw_bar_panels(root, panels, cols_.size(), shared_, padding_, top, gap_);
    }
};

} // namespace svgplot
