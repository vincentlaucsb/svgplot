#include <svgplot/svgplot.hpp>

#include <filesystem>
#include <iostream>

int main() try {
    using namespace svgplot;
    const auto minutes = [](int run, int cycle, int swim) {
        BarChart bars;
        bars.orientation(BarOrientation::Horizontal)
            .bar("Running", run, "#2563eb")
            .bar("Cycling", cycle, "#008577")
            .bar("Swimming", swim, "#d97706");
        return bars;
    };
    Grid weeks(1, 2);
    weeks.place(0, 0, minutes(90, 120, 45)).title("Last week");
    weeks.place(0, 1, minutes(140, 90, 50)).title("This week");
    weeks.share_y_axis().share_x_scale().padding(0);

    ChartOptions daily;
    daily.width = 380;
    daily.height = 210;
    daily.axes.bottom = {.label = "Day", .ticks = 7, .domain = Bounds{1, 7}};
    daily.axes.left = {.ticks = 4, .domain = Bounds{0, 60}};
    daily.legend.visible = false;
    Grid dashboard(2, 2);
    dashboard.title("Training time").subtitle("Minutes by activity and day");
    dashboard.row_weights({3, 5}).gap(16);
    dashboard.place(0, 0, weeks).column_span(2);
    dashboard(1, 0) = line_chart({
        {"Last week", {{1, 30}, {2, 0}, {3, 60}, {4, 45}, {5, 60}, {6, 60}, {7, 0}}, "#2563eb"}
    }, daily);
    dashboard(1, 1) = line_chart({
        {"This week", {{1, 40}, {2, 45}, {3, 50}, {4, 0}, {5, 50}, {6, 45}, {7, 50}}, "#008577"}
    }, daily);
    std::filesystem::create_directories("generated");
    dashboard.save("generated/grid.svg");
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
