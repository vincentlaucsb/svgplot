#pragma once

#include "../types.hpp"

#include <string>
#include <vector>

namespace svgplot {

struct BandRange {
    double low;
    double high;
};

struct LineBand {
    std::string label;
    std::vector<BandRange> ranges;
    std::string color;
    bool dashed_edges = false;
};

/// A marker with this value has the specified radius in SVG units.
/// Reuse the same scale to compare areas across series or panels.
struct MarkerScale {
    double value = 1.0;
    double radius = 3.2;
    std::string unit;
};

struct MarkerAreas {
    std::vector<double> values;
    MarkerScale scale;
};

struct Series {
    std::string label;
    std::vector<Point> points;
    std::string color;
    std::vector<LineBand> bands{};
    YAxis y_axis = YAxis::Left;
    MarkerAreas marker_areas{};
};

} // namespace svgplot
