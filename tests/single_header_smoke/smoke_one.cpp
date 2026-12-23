#include <svgplot/svgplot.hpp>

int smoke_one() {
    svgplot::ChartOptions options;
    options.title = "Smoke";
    const auto chart = svgplot::line_chart({
        {"A", {{1.0, 2.0}, {2.0, 3.0}}, "#123456"},
    }, options);
    svgplot::Grid grid(1, 2);
    grid(0, 0) = chart;
    grid(0, 1) = svgplot::LineChart().series("B", {{1, 2}, {2, 3}})
        .marker_areas({25, 100}, {100, 8, "MiB"}).render();
    const auto boxes = svgplot::box_plot({svgplot::box_plot_row("A", {1, 2, 3})});
    return grid.str().empty() || boxes.str().empty() ? 1 : 0;
}
