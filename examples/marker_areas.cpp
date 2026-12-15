#include <svgplot/svgplot.hpp>

#include <filesystem>

int main() {
    // Illustrative training log. Both runners use the same area scale.
    const svgplot::MarkerScale minutes{60, 9, "min"};
    svgplot::LineChart runs;
    runs.series("Morning", {{1, 6}, {3, 10}, {5, 7}, {7, 14}}, "#2563eb")
        .marker_areas({35, 58, 42, 82}, minutes)
        .series("Evening", {{1, 3}, {3, 5}, {5, 9}, {7, 8}}, "#cc651a")
        .marker_areas({20, 30, 55, 50}, minutes);

    svgplot::ChartOptions options;
    options.title = "Training distance and duration";
    options.axes.left = {.label = "Distance (km)", .ticks = 5, .domain = svgplot::Bounds{0, 16}};
    options.axes.bottom = {.label = "Day", .domain = svgplot::Bounds{0, 8}};
    options.x_tick_labels = {{1, "Mon"}, {3, "Wed"}, {5, "Fri"}, {7, "Sun"}};
    std::filesystem::create_directories("generated");
    runs.render(options).save("generated/marker-areas.svg");
}
