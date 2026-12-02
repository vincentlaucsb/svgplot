#pragma once

#include "../types.hpp"

#include <optional>
#include <string>

namespace svgplot {

enum class PieValueMode { Proportional, Percent };

struct PieSlice {
    std::string label;
    double value{};
    std::optional<std::string> color;
};

struct PieTotalFormat {
    // Applied to the center total only. Slice values and angles use the input units.
    double scale = 1.0;
    std::optional<int> precision; // Fixed decimal places when provided.
    std::string unit;
};

struct PieOptions : BaseChartOptions {
    double width = 420.0;
    double height = 320.0;
    LegendOptions legend{};
};

} // namespace svgplot
