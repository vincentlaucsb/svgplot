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

struct Series {
    std::string label;
    std::vector<Point> points;
    std::string color;
    std::vector<LineBand> bands{};
    YAxis y_axis = YAxis::Left;
};

} // namespace svgplot
