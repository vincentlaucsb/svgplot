#pragma once

#include "svg_backend.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace svgplot::detail {

// One track unit is the smallest size that fits every child at its
// intrinsic size, including any gaps crossed by a spanning cell.
class GridTracks {
public:
    GridTracks(const std::vector<double>& weights, double gap) : gap_(gap), offsets_{0.0} {
        for (double weight : weights) offsets_.push_back(offsets_.back() + weight);
    }

    void measure(std::size_t start, std::size_t span, double extent) {
        const double weight = offsets_[start + span] - offsets_[start];
        if (!(weight > 0)) throw std::invalid_argument("Grid weights exceed layout precision");
        unit_ = std::max(unit_, (extent - gap_ * (span - 1)) / weight);
    }

    double at(std::size_t index) const { return offsets_[index] * unit_ + index * gap_; }
    double size(std::size_t start, std::size_t span) const {
        return at(start + span) - at(start) - gap_;
    }
    double total() const { return size(0, offsets_.size() - 1); }

private:
    double gap_;
    double unit_ = 0;
    std::vector<double> offsets_;
};

inline std::pair<double, double> intrinsic_size(const SVG::SVG& root) {
    std::istringstream box(root.get_attr("viewBox"));
    box.imbue(std::locale::classic());
    double x, y, w, h;
    if (!(box >> x >> y >> w >> h) || !(w > 0 && h > 0)) {
        throw std::invalid_argument("Grid cells require a chart with a positive viewBox");
    }
    return {w, h};
}

// Nested SVG viewports share the document's style rules and ID namespace.
// Scope generated selectors (including media queries) and local references
// on the copy, so the same chart can appear in several cells or nested grids.
inline void scope_grid_child(SVG::SVG& child, const std::string& id) {
    auto scope = [&](SVG::SelectorProperties& rules) {
        SVG::SelectorProperties scoped;
        for (auto& [selector, properties] : rules) {
            const auto suffix = selector == ":root" ? " > svg" :
                selector.starts_with('#') ? "-" + selector.substr(1) : " " + selector;
            scoped.emplace("#" + id + suffix, std::move(properties));
        }
        rules.swap(scoped);
    };
    for (auto* element : child) {
        if (element->kind() == SVG::ElementKind::Style) {
            auto& style = static_cast<SVG::SVG::Style&>(*element);
            scope(style.css);
            for (auto& [query, rules] : style.media_queries) scope(rules);
        }
        for (const auto& [key, value] : element->attrs()) {
            if (key == "id") element->set_attr(key, id + "-" + value);
            else if (key == "href" && value.starts_with('#'))
                element->set_attr(key, "#" + id + "-" + value.substr(1));
            else if ((key == "fill" || key == "stroke" || key == "clip-path") && value.starts_with("url(#"))
                element->set_attr(key, "url(#" + id + "-" + value.substr(5));
        }
    }
}

} // namespace svgplot::detail
