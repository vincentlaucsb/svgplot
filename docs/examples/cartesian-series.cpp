#include <svgplot/svgplot.hpp>

#include <filesystem>
#include <map>

int main(int argc, char** argv) {
    using namespace svgplot;
    const auto directory = argc > 1 ? std::filesystem::path(argv[1]) : std::filesystem::current_path();
    const auto first = date(2026, 11, 2);
    const auto second = date(2026, 11, 9);
    const auto third = date(2026, 11, 16);
    const auto fourth = date(2026, 11, 23);

    ChartOptions options;
    options.title = "Weekly training";
    options.width = 375;
    options.height = 360;
    options.axes.bottom = date_axis({.label = "Week starting"});
    options.axes.left = {.label = "Reps", .ticks = 4, .tick_mode = TickMode::Integer};
    options.axes.right = {.label = "Total weight (lb)", .ticks = 4};
    const std::map<Date, double> reps{{first, 110}, {second, 90}, {third, 0}, {fourth, 150}};
    const std::vector<Observation> weight{{first, 28900}, {second, 24000}, {third, 0}, {fourth, 31500}};
    const SeriesStyle reps_style{.color = "#245f9e"};
    const SeriesStyle weight_style{.color = "#962f4a", .y_axis = YAxis::Right};

    BarChart().series("Reps", reps, reps_style).series("Weight", weight, weight_style)
        .render(options).save(directory / "weekly-bars.svg");
    LineChart().series("Reps", reps, reps_style).series("Weight", weight, weight_style)
        .render(options).save(directory / "weekly-lines.svg");

    ChartOptions progress;
    progress.title = "Completion";
    progress.axes.bottom = {.label = "Week", .domain = Bounds{1, 5}};
    progress.axes.left = {.label = "Completed", .domain = Bounds{0, 100}, .format = TickFormat::Percent};
    const std::vector<Observation> completed{{1, 20}, {2, 42}, {3, 105}, {4, 78}, {5, 90}};
    BarChart().series("Completed", completed).render(progress).save(directory / "completion-bars.svg");
    LineChart().series("Completed", completed).render(progress).save(directory / "completion-line.svg");
}
