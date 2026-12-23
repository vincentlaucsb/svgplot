#include <catch2/catch_test_macros.hpp>

#include <svgplot/svgplot.hpp>

#include <array>

#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::size_t count_occurrences(const std::string& text, const std::string& needle) {
    std::size_t count = 0;
    std::size_t position = 0;
    while ((position = text.find(needle, position)) != std::string::npos) {
        ++count;
        position += needle.size();
    }
    return count;
}

std::vector<std::string> monthly_labels(int count) {
    std::vector<std::string> labels;
    int year = 2024;
    int month = 11;
    for (int i = 0; i < count; ++i) {
        labels.push_back(std::to_string(year) + "-" + (month < 10 ? "0" : "") + std::to_string(month));
        if (++month > 12) {
            month = 1;
            ++year;
        }
    }
    return labels;
}

} // namespace

TEST_CASE("SVG serialization preserves custom children, empty output and XML escaping") {
    class CustomUse : public SVG::Use {
        std::string svg_to_string(std::size_t level) const override {
            return std::string(level, '\t') + "<custom />";
        }
        std::unique_ptr<SVG::Element> clone_element_impl() const override {
            return clone_as<CustomUse>();
        }
    };
    SVG::Group root;
    auto* group = root.add_child<SVG::Group>();
    group->add_child<CustomUse>();
    group->add_child<SVG::SVG::Style>(); // Empty styles produce no line.
    group->add_child<SVG::Title>("&<>'\"")->set_attr("data", "<&");
    const std::string expected =
        "<g>\n\t<g>\n\t\t<custom />\n\t\t<title data=\"&lt;&amp;\">&amp;&lt;&gt;&apos;&quot;</title>\n\t</g>\n</g>";
    CHECK(static_cast<std::string>(root) == expected);
    CHECK(static_cast<std::string>(*root.clone_element()) == expected);
}

TEST_CASE("Default series color palette is stable and wraps") {
    CHECK(svgplot::default_series_color(0) == "#2563eb");
    CHECK(svgplot::default_series_color(1) == "#059669");
    CHECK(svgplot::default_series_color(2) == "#dc2626");
    CHECK(svgplot::default_series_color(3) == "#7c3aed");
    CHECK(svgplot::default_series_color(4) == "#ea580c");
    CHECK(svgplot::default_series_color(5) == "#0891b2");
    CHECK(svgplot::default_series_color(6) == "#be123c");
    CHECK(svgplot::default_series_color(7) == "#4b5563");
    CHECK(svgplot::default_series_color(8) == "#2563eb");
}

TEST_CASE("LinearScale maps numeric domain into SVG coordinate range") {
    const svgplot::LinearScale x_scale({0.0, 10.0}, {50.0, 250.0});
    CHECK(x_scale.map(0.0) == 50.0);
    CHECK(x_scale.map(5.0) == 150.0);
    CHECK(x_scale.map(10.0) == 250.0);

    const svgplot::LinearScale y_scale({0.0, 100.0}, {300.0, 20.0});
    CHECK(y_scale.map(0.0) == 300.0);
    CHECK(y_scale.map(50.0) == 160.0);
    CHECK(y_scale.map(100.0) == 20.0);
}

TEST_CASE("LinearScale integer ticks use nice 1 2 3 5 steps") {
    const svgplot::LinearScale small_counts({0.0, 13.2}, {0.0, 1.0});
    CHECK(small_counts.integer_ticks(5) ==
          std::vector<double>{0.0, 3.0, 6.0, 9.0, 12.0, 15.0});

    const svgplot::LinearScale weekly_sets({0.0, 24.2}, {0.0, 1.0});
    CHECK(weekly_sets.integer_ticks(5) ==
          std::vector<double>{0.0, 5.0, 10.0, 15.0, 20.0, 25.0});

    const auto domain = svgplot::LinearScale::nice_integer_domain({0.0, 24.2}, 5);
    CHECK(domain.min == 0.0);
    CHECK(domain.max == 25.0);
}

TEST_CASE("Line chart SVG contains title, axes, ticks, path, and markers") {
    svgplot::ChartOptions options;
    options.title = "Progress";
    options.x_label = "Session";
    options.y_label = "Weight";
    options.x_ticks = 3;
    options.y_ticks = 3;

    const auto chart = svgplot::line_chart({
        {"Squat", {{1.0, 100.0}, {2.0, 115.0}, {3.0, 125.0}}, "#123456"},
    }, options);

    const auto svg = chart.str();
    const auto root_tag = svg.substr(0, svg.find('>'));
    CHECK(svg.find("<svg") != std::string::npos);
    CHECK(root_tag.find("viewBox=\"") != std::string::npos);
    CHECK(root_tag.find("width=\"") == std::string::npos);
    CHECK(root_tag.find("height=\"") == std::string::npos);
    CHECK(svg.find(">Progress</text>") != std::string::npos);
    CHECK(svg.find(">Session</text>") != std::string::npos);
    CHECK(svg.find(">Weight</text>") != std::string::npos);
    CHECK(svg.find("@media (prefers-color-scheme: dark)") != std::string::npos);
    CHECK(svg.find("--svgplot-background: #111827;") != std::string::npos);
    CHECK(svg.find("class=\"x-tick\"") != std::string::npos);
    CHECK(svg.find("class=\"y-tick\"") != std::string::npos);
    CHECK(svg.find("--svgplot-color: #123456;") != std::string::npos);
    CHECK(svg.find("class=\"line-series svgplot-color-") != std::string::npos);
    CHECK(svg.find("class=\"line-marker svgplot-color-") != std::string::npos);
    CHECK(svg.find("<symbol id=\"svgplot-line-marker\"") != std::string::npos);
    CHECK(svg.find("<use class=\"line-marker svgplot-color-") != std::string::npos);
    CHECK(svg.find("<path") != std::string::npos);
    CHECK(svg.find("<circle") != std::string::npos);
}

TEST_CASE("Line bands affect axes and appear below all center marks") {
    const svgplot::Series modeled{"Forecast", {{0, 6}, {1, 8}, {2, 7}}, "", {
        {"Broad interval", {{-1, 10}, {2, 12}, {3, 12}}, "#208080"},
        {"Narrow <interval>", {{4, 8}, {8, 8}, {5.5, 10}}, "#402080", true},
    }};
    const svgplot::Series observed{"Observed", {{0, 7}, {2, 6}}, ""};
    const std::vector series{observed, modeled};
    const auto bounds = svgplot::detail::point_bounds(series);
    CHECK(bounds.y.min == -1);
    CHECK(bounds.y.max == 12);
    CHECK_FALSE(svgplot::detail::integral_y_values(series));
    const auto svg = svgplot::line_chart(series).str();
    CHECK(count_occurrences(svg, "<g class=\"line-band ") == 2);
    CHECK(count_occurrences(svg, "<use class=\"line-marker ") == 5);
    CHECK(count_occurrences(svg, "stroke-dasharray=\"5 4\"") == 1);
    CHECK(count_occurrences(svg, "fill-opacity=\"0.18\"") == 2);
    CHECK(svg.rfind("<g class=\"line-band ") < svg.find("class=\"line-series "));
    CHECK(svg.find(">Broad interval</text>") < svg.find(">Narrow &lt;interval&gt;</text>"));
    CHECK(svg.find("--svgplot-color: #208080;") < svg.find("--svgplot-color: #402080;"));

    auto collapsed = modeled;
    collapsed.bands = {{"Exact", {{6, 6}, {8, 8}, {7, 7}}, "", true}};
    CHECK(svgplot::detail::integral_y_values({collapsed}));
    const auto exact = svgplot::LineChart().series(collapsed).render().str();
    CHECK(count_occurrences(exact, "<use class=\"line-marker ") == 3);
    CHECK(exact.find(">Exact</text>") != std::string::npos);
}

TEST_CASE("Two-band line chart matches its visual fixture") {
    svgplot::ChartOptions options;
    options.title = "River temperature forecast";
    options.x_label = "Forecast day";
    options.y_label = "Temperature (\xC2\xB0" "C)";
    options.width = 640;
    options.height = 360;
    options.x_ticks = 7;
    const svgplot::Series forecast{
        "Forecast", {{1, 12}, {2, 15}, {3, 17}, {4, 16}, {5, 20}, {6, 18}, {7, 21}}, "#123d70", {
            {"Expected range", {{9, 16}, {10, 19}, {12, 21}, {10, 21}, {13, 26}, {11, 24}, {14, 28}}, "#5aa9e6"},
            {"Typical range", {{11, 14}, {13, 17}, {15, 19}, {14, 18}, {17, 23}, {15, 21}, {18, 24}}, "#2b6cb0", true},
        },
    };
    const auto fixture_path = std::filesystem::path(__FILE__).parent_path() / "fixtures/line_bands.svg";
    std::ifstream fixture(fixture_path);
    REQUIRE(fixture.is_open());
    const std::string expected{std::istreambuf_iterator<char>(fixture), {}};
    CHECK(svgplot::LineChart().series(forecast).render(options).str() == expected);
}

TEST_CASE("Line band ranges must align with points and be finite and ordered") {
    svgplot::Series series{"", {{0, 1}}, "", {{"Band", {}}}};
    CHECK_THROWS_AS(svgplot::line_chart({series}), std::invalid_argument);
    for (const auto invalid : {svgplot::BandRange{3, 1},
                              svgplot::BandRange{1, std::numeric_limits<double>::infinity()},
                              svgplot::BandRange{std::numeric_limits<double>::quiet_NaN(), 1}}) {
        series.bands.front().ranges = {invalid};
        CHECK_THROWS_AS(svgplot::line_chart({series}), std::invalid_argument);
    }
    series.bands.front().ranges = {{1, 1}};
    const auto valid = svgplot::line_chart({series}).str();
    CHECK(count_occurrences(valid, "<use class=\"line-marker ") == 1);
}

TEST_CASE("Line chart renders a series legend") {
    svgplot::ChartOptions options;
    options.legend.position = svgplot::LegendPosition::Right;
    options.legend.title = "Lifts";

    const auto chart = svgplot::line_chart({
        {"Squat", {{1.0, 100.0}, {2.0, 115.0}}, "#123456"},
        {"Bench", {{1.0, 80.0}, {2.0, 85.0}}, "#654321"},
        {"", {{1.0, 60.0}, {2.0, 70.0}}, "#abcdef"},
    }, options);

    const auto svg = chart.str();
    CHECK(svg.find("class=\"legend-title\"") != std::string::npos);
    CHECK(svg.find(">Lifts</text>") != std::string::npos);
    CHECK(svg.find(">Squat</text>") != std::string::npos);
    CHECK(svg.find(">Bench</text>") != std::string::npos);
    CHECK(svg.find(">#abcdef</text>") == std::string::npos);
    CHECK(svg.find("class=\"legend-line svgplot-color-") != std::string::npos);
    CHECK(svg.find("svgplot-legend-color") == std::string::npos);
}

TEST_CASE("LineChart builder renders a single series") {
    const auto chart = svgplot::LineChart()
        .series("Squat", {{1.0, 100.0}, {2.0, 115.0}}, "#123456")
        .render();

    const auto svg = chart.str();
    CHECK(svg.find("class=\"line-series svgplot-color-") != std::string::npos);
    CHECK(svg.find("class=\"line-marker svgplot-color-") != std::string::npos);
    CHECK(svg.find("<use class=\"line-marker svgplot-color-") != std::string::npos);
    CHECK(svg.find(">Squat</text>") == std::string::npos);
    CHECK(svg.find("class=\"legend-line svgplot-color-") == std::string::npos);
}

TEST_CASE("LineChart builder renders multiple series and legend entries") {
    svgplot::Series deadlift;
    deadlift.label = "Deadlift";
    deadlift.points = {{1.0, 225.0}, {2.0, 245.0}};
    deadlift.color = "#059669";

    const auto chart = svgplot::LineChart()
        .series("Squat", {{1.0, 185.0}, {2.0, 205.0}}, "#2563eb")
        .series(deadlift)
        .render();

    const auto svg = chart.str();
    CHECK(svg.find(">Squat</text>") != std::string::npos);
    CHECK(svg.find(">Deadlift</text>") != std::string::npos);
    CHECK(svg.find("class=\"legend-line svgplot-color-") != std::string::npos);
}

TEST_CASE("LineChart builder assigns default colors to omitted series colors") {
    const auto chart = svgplot::LineChart()
        .series("Squat", {{1.0, 185.0}, {2.0, 205.0}})
        .series("Bench", {{1.0, 135.0}, {2.0, 145.0}})
        .series("Deadlift", {{1.0, 225.0}, {2.0, 245.0}})
        .render();

    const auto svg = chart.str();
    CHECK(svg.find("--svgplot-color: #2563eb;") != std::string::npos);
    CHECK(svg.find("--svgplot-color: #059669;") != std::string::npos);
    CHECK(svg.find("--svgplot-color: #dc2626;") != std::string::npos);
}

TEST_CASE("Line chart free function remains a builder compatibility wrapper") {
    const auto chart = svgplot::line_chart({
        {"Squat", {{1.0, 100.0}, {2.0, 115.0}}, "#123456"},
    });

    const auto svg = chart.str();
    CHECK(svg.find("class=\"line-series svgplot-color-") != std::string::npos);
    CHECK(svg.find(">Squat</text>") == std::string::npos);
}

TEST_CASE("LineChart builder preserves empty input validation") {
    CHECK_THROWS_AS(svgplot::LineChart().render(), std::invalid_argument);
}

TEST_CASE("A narrow line plot includes marker edges beyond the axes") {
    svgplot::ChartOptions options;
    options.width = options.height = 15;
    options.margins = {0, 0, 0, 0};
    options.x_ticks = options.y_ticks = 1;
    options.y_tick_mode = svgplot::TickMode::Continuous;

    const auto svg = svgplot::LineChart()
        .series("", {{0, 0}})
        .series("", {{1, 1}})
        .render(options).str();

    // The left tick label sets the left edge. The upper-right marker sets
    // the top and right edges, even though that end of each axis has no tick.
    CHECK(svg.find("viewBox=\"-34.0 -2.2 51.9 42.6\"") != std::string::npos);
}

TEST_CASE("Widely spaced category labels stay visible in a dense bar chart") {
    svgplot::BarChart chart;
    for (int i = 0; i < 1000; ++i) {
        chart.bar(i == 201 ? "Morning" : i == 801 ? "Evening" : "", 1.5);
    }
    const auto svg = chart.render().str();
    CHECK(svg.find(">Morning</text>") != std::string::npos);
    CHECK(svg.find(">Evening</text>") != std::string::npos);
    CHECK(svg.find("class=\"bar-label bar-label-rotated\"") == std::string::npos);
}

TEST_CASE("Bar chart SVG contains bars, labels, and can be saved") {
    svgplot::ChartOptions options;
    options.title = "Volume";
    options.x_label = "Week";
    options.y_label = "Reps";

    const auto chart = svgplot::bar_chart({
        {"W1", 40.0, "#111111"},
        {"W2", 50.0, "#222222"},
    }, options);

    const auto svg = chart.str();
    CHECK(svg.find(">Volume</text>") != std::string::npos);
    CHECK(svg.find("--svgplot-color: #111111;") != std::string::npos);
    CHECK(svg.find("--svgplot-color: #222222;") != std::string::npos);
    CHECK(svg.find("class=\"bar svgplot-color-") != std::string::npos);
    CHECK(svg.find("class=\"bar-label\"") != std::string::npos);
    CHECK(svg.find("class=\"x-tick\"") == std::string::npos);
    CHECK(svg.find("class=\"y-tick\"") != std::string::npos);
    CHECK(svg.find(">W1</text>") != std::string::npos);
    CHECK(svg.find(">W2</text>") != std::string::npos);

    const auto out_path = std::filesystem::temp_directory_path() / "svgplot_save_test.svg";
    chart.save(out_path);

    {
        std::ifstream input(out_path);
        std::string contents((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        CHECK(contents.find("<svg") != std::string::npos);
        CHECK(contents.find("<rect") != std::string::npos);
    }

    std::filesystem::remove(out_path);
}

TEST_CASE("Chart escapes XML-sensitive attribute values when rendering") {
    SVG::SVG root({{"xmlns", "http://www.w3.org/2000/svg"},
                   {"aria-label", "A & \"B\" <C> 'D'"}});
    auto* group = root.add_child<SVG::Group>();
    group->set_attr("data-label", "nested & \"quoted\"");

    const svgplot::Chart chart(std::move(root));

    const auto svg = chart.str();
    CHECK(svg.find("aria-label=\"A &amp; &quot;B&quot; &lt;C&gt; &apos;D&apos;\"") !=
          std::string::npos);
    CHECK(svg.find("data-label=\"nested &amp; &quot;quoted&quot;\"") != std::string::npos);
    CHECK(chart.str() == svg);
}

TEST_CASE("BarChart builder renders simple bars") {
    svgplot::Bar bar;
    bar.label = "W2";
    bar.value = 50.0;
    bar.color = "#222222";

    const auto chart = svgplot::BarChart()
        .bar("W1", 40.0, "#111111")
        .bar(bar)
        .render();

    const auto svg = chart.str();
    CHECK(svg.find("--svgplot-color: #111111;") != std::string::npos);
    CHECK(svg.find("--svgplot-color: #222222;") != std::string::npos);
    CHECK(svg.find("class=\"bar svgplot-color-") != std::string::npos);
    CHECK(svg.find("class=\"bar-label\"") != std::string::npos);
    CHECK(svg.find(">W1</text>") != std::string::npos);
    CHECK(svg.find(">W2</text>") != std::string::npos);
    CHECK(svg.find("class=\"legend-marker svgplot-color-") == std::string::npos);
}

TEST_CASE("BarChart builder assigns default colors to omitted bar colors") {
    const auto chart = svgplot::BarChart()
        .bar("Gym", 4.0)
        .bar("MTB", 2.0)
        .render();

    const auto svg = chart.str();
    CHECK(svg.find("--svgplot-color: #2563eb;") != std::string::npos);
    CHECK(svg.find("--svgplot-color: #059669;") != std::string::npos);
}

TEST_CASE("Bar chart free function remains a builder compatibility wrapper") {
    const auto chart = svgplot::bar_chart({
        {"W1", 40.0, "#111111"},
    });

    const auto svg = chart.str();
    CHECK(svg.find("class=\"bar svgplot-color-") != std::string::npos);
    CHECK(svg.find(">W1</text>") != std::string::npos);
}

TEST_CASE("BarChart builder preserves empty input validation") {
    CHECK_THROWS_AS(svgplot::BarChart().render(), std::invalid_argument);
}

TEST_CASE("BarChart builder renders stacked bars") {
    svgplot::ChartOptions options;
    options.legend.position = svgplot::LegendPosition::Right;

    const auto chart = svgplot::BarChart()
        .stacked_bar("W1", {
            {"Squat", 8.0, "#2563eb"},
            {"Bench", 6.0, "#dc2626"},
        })
        .stacked_bar("W2", {
            {"Squat", 9.0, "#2563eb"},
            {"Bench", 7.0, "#dc2626"},
        })
        .render(options);

    const auto svg = chart.str();
    CHECK(svg.find("class=\"bar bar-segment svgplot-color-") != std::string::npos);
    CHECK(svg.find("class=\"legend-marker svgplot-color-") != std::string::npos);
    CHECK(svg.find(">W1</text>") != std::string::npos);
    CHECK(svg.find(">W2</text>") != std::string::npos);
    CHECK(svg.find(">Squat</text>") != std::string::npos);
    CHECK(svg.find(">Bench</text>") != std::string::npos);
}

TEST_CASE("BarChart builder assigns default colors to omitted segment colors by series") {
    svgplot::ChartOptions options;
    options.legend.position = svgplot::LegendPosition::Right;

    const auto chart = svgplot::BarChart()
        .stacked_bar("W1", {
            {"Squat", 8.0},
            {"Bench", 6.0},
        })
        .stacked_bar("W2", {
            {"Squat", 9.0},
            {"Bench", 7.0},
        })
        .render(options);

    const auto svg = chart.str();
    CHECK(svg.find(">Squat</text>") != std::string::npos);
    CHECK(svg.find(">Bench</text>") != std::string::npos);
    CHECK(svg.find("--svgplot-color: #2563eb;") != std::string::npos);
    CHECK(svg.find("--svgplot-color: #059669;") != std::string::npos);
}

TEST_CASE("BarChart builder renders grouped bars") {
    svgplot::ChartOptions options;
    options.legend.position = svgplot::LegendPosition::Right;

    const auto chart = svgplot::BarChart()
        .grouped_bar("W1", {
            {"Squat", 8.0, "#2563eb"},
            {"Bench", 6.0, "#dc2626"},
        })
        .grouped_bar("W2", {
            {"Squat", 9.0, "#2563eb"},
            {"Bench", 7.0, "#dc2626"},
        })
        .render(options);

    const auto svg = chart.str();
    CHECK(svg.find("class=\"bar bar-grouped svgplot-color-") != std::string::npos);
    CHECK(svg.find("class=\"bar bar-segment svgplot-color-") == std::string::npos);
    CHECK(svg.find("class=\"legend-marker svgplot-color-") != std::string::npos);
    CHECK(svg.find(">W1</text>") != std::string::npos);
    CHECK(svg.find(">W2</text>") != std::string::npos);
    CHECK(svg.find(">Squat</text>") != std::string::npos);
    CHECK(svg.find(">Bench</text>") != std::string::npos);
}

TEST_CASE("Bar chart suppresses legends for simple single-value bars") {
    svgplot::ChartOptions options;
    options.legend.position = svgplot::LegendPosition::Top;

    const auto chart = svgplot::bar_chart({
        {"Gym", 4.0, "#111111"},
        {"MTB", 2.0, "#222222"},
        {"Gym", 3.0, "#111111"},
    }, options);

    const auto svg = chart.str();
    CHECK(svg.find("class=\"legend-marker svgplot-color-") == std::string::npos);
    CHECK(svg.find("class=\"legend-label\"") == std::string::npos);
    CHECK(svg.find(">Gym</text>") != std::string::npos);
}

TEST_CASE("BarChart builder suppresses stacked bar legend for one segment series") {
    const auto chart = svgplot::BarChart()
        .stacked_bar("W1", {
            {"Sets", 8.0, "#2563eb"},
        })
        .stacked_bar("W2", {
            {"Sets", 9.0, "#2563eb"},
        })
        .render();

    const auto svg = chart.str();
    CHECK(svg.find("class=\"bar bar-segment svgplot-color-") != std::string::npos);
    CHECK(svg.find("class=\"legend-marker svgplot-color-") == std::string::npos);
    CHECK(svg.find("class=\"legend-label\"") == std::string::npos);
}

TEST_CASE("BarChart builder suppresses grouped bar legend for one segment series") {
    const auto chart = svgplot::BarChart()
        .grouped_bar("W1", {
            {"Sets", 8.0, "#2563eb"},
        })
        .grouped_bar("W2", {
            {"Sets", 9.0, "#2563eb"},
        })
        .render();

    const auto svg = chart.str();
    CHECK(svg.find("class=\"bar bar-grouped svgplot-color-") != std::string::npos);
    CHECK(svg.find("class=\"legend-marker svgplot-color-") == std::string::npos);
    CHECK(svg.find("class=\"legend-label\"") == std::string::npos);
}

TEST_CASE("Bar chart auto y ticks use integers for integral values") {
    svgplot::ChartOptions options;
    options.y_ticks = 5;

    const auto chart = svgplot::bar_chart({
        {"May", 4.0, "#111111"},
        {"Jun", 7.0, "#222222"},
        {"Jul", 12.0, "#333333"},
    }, options);

    const auto svg = chart.str();
    CHECK(svg.find(">3.3</text>") == std::string::npos);
    CHECK(svg.find(">6.6</text>") == std::string::npos);
    CHECK(svg.find(">9.9</text>") == std::string::npos);
    CHECK(svg.find(">13.2</text>") == std::string::npos);
    CHECK(svg.find(">0</text>") != std::string::npos);
    CHECK(svg.find(">3</text>") != std::string::npos);
    CHECK(svg.find(">6</text>") != std::string::npos);
    CHECK(svg.find(">9</text>") != std::string::npos);
    CHECK(svg.find(">12</text>") != std::string::npos);
    CHECK(svg.find(">15</text>") != std::string::npos);
}

TEST_CASE("Bar chart continuous y tick mode preserves fractional ticks") {
    svgplot::ChartOptions options;
    options.y_ticks = 5;
    options.y_tick_mode = svgplot::TickMode::Continuous;

    const auto chart = svgplot::bar_chart({
        {"May", 4.0, "#111111"},
        {"Jun", 7.0, "#222222"},
        {"Jul", 12.0, "#333333"},
    }, options);

    const auto svg = chart.str();
    CHECK(svg.find(">2.5</text>") != std::string::npos);
    CHECK(svg.find(">7.5</text>") != std::string::npos);
    CHECK(svg.find(">12.5</text>") != std::string::npos);
    CHECK(svg.find(">3.3</text>") == std::string::npos);
}

TEST_CASE("Bar chart continuous y axis uses nice bounds and steps") {
    // Regression for vincentlaucsb/csvzall#21: a max of 91.7 drew ticks at
    // 0, 25, 50, 76, 101 (max * 1.1 split evenly).
    svgplot::ChartOptions options;
    options.y_ticks = 5;
    const auto svg = svgplot::BarChart()
        .bar("2026-01", 42.5)
        .bar("2026-02", 91.7)
        .render(options)
        .str();

    for (const auto* tick : {">0</text>", ">25</text>", ">50</text>", ">75</text>", ">100</text>"}) {
        CHECK(svg.find(tick) != std::string::npos);
    }
    CHECK(svg.find(">76</text>") == std::string::npos);
    CHECK(svg.find(">101</text>") == std::string::npos);
}

TEST_CASE("Nice continuous domains snap to 1, 2, 2.5, or 5 steps") {
    const auto check_domain = [](svgplot::Bounds input, int count, double min, double max) {
        const auto domain = svgplot::LinearScale::nice_domain(input, count);
        CHECK(domain.min == min);
        CHECK(domain.max == max);
    };
    check_domain({0.0, 91.7}, 5, 0.0, 100.0);
    check_domain({0.0, 0.83}, 5, 0.0, 1.0);
    check_domain({0.0, 1234.0}, 5, 0.0, 1250.0);
    check_domain({0.0, 12.0}, 5, 0.0, 12.5);

    CHECK(svgplot::detail::stepped_tick_number(12.5, 2.5) == "12.5");
    CHECK(svgplot::detail::stepped_tick_number(10.0, 2.5) == "10.0");
    CHECK(svgplot::detail::stepped_tick_number(0.75, 0.25) == "0.75");
    CHECK(svgplot::detail::stepped_tick_number(100.0, 25.0) == "100");

    const svgplot::LinearScale scale({0.0, 1.0}, {0.0, 100.0});
    const auto ticks = scale.nice_ticks(5);
    REQUIRE(ticks.size() == 5);
    CHECK(ticks[1] == 0.25);
    CHECK(ticks[4] == 1.0);
}

TEST_CASE("Bar chart keeps horizontal category labels when they fit") {
    const auto svg = svgplot::BarChart()
        .bar("W1", 1.0)
        .bar("W2", 2.0)
        .render()
        .str();

    CHECK(count_occurrences(svg, "class=\"bar-label\"") == 2);
    CHECK(svg.find("bar-label-rotated") == std::string::npos);
    CHECK(svg.find("rotate(-45") == std::string::npos);
}

TEST_CASE("Bar chart rotates crowded monthly category labels instead of overlapping them") {
    // Regression for vincentlaucsb/csvzall#20: 24 monthly buckets in the default
    // 720px chart leave ~26px per label, narrower than a YYYY-MM label.
    const auto labels = monthly_labels(24);
    svgplot::BarChart chart;
    for (std::size_t i = 0; i < labels.size(); ++i) {
        chart.bar(labels[i], static_cast<double>(i % 7 + 1));
    }

    svgplot::ChartOptions options;
    options.x_label = "Month";
    const auto svg = chart.render(options).str();

    CHECK(count_occurrences(svg, "class=\"bar-label bar-label-rotated\"") == 24);
    CHECK(count_occurrences(svg, "rotate(-45") == 24);
    CHECK(svg.find(">2024-11</text>") != std::string::npos);
    CHECK(svg.find(">2026-10</text>") != std::string::npos);

    const auto layout = svgplot::detail::chart_layout(options);
    const auto plan = svgplot::detail::plan_category_labels(labels, layout);
    CHECK(plan.rotated);
    CHECK(plan.stride == 1);
    // The x-axis title must sit below the rotated labels.
    CHECK(plan.min_axis_title_y > options.height - 16.0);
}

TEST_CASE("Bar chart thins rotated category labels when even rotated labels collide") {
    const auto labels = monthly_labels(120);
    svgplot::BarChart chart;
    for (const auto& label : labels) {
        chart.bar(label, 1.0);
    }
    const auto svg = chart.render().str();

    const auto plan = svgplot::detail::plan_category_labels(
        labels, svgplot::detail::chart_layout(svgplot::ChartOptions{}));
    REQUIRE(plan.rotated);
    REQUIRE(plan.stride > 1);
    // Adjacent visible rotated labels are separated by at least the 11px font's em box.
    CHECK(plan.slot * static_cast<double>(plan.stride) * std::sqrt(0.5) >= 11.0);

    const auto drawn = count_occurrences(svg, "bar-label-rotated");
    CHECK(drawn == (labels.size() + plan.stride - 1) / plan.stride);
    CHECK(svg.find(">2024-11</text>") != std::string::npos);
}

TEST_CASE("Stacked and grouped bar charts share crowded category label layout") {
    const auto labels = monthly_labels(24);
    svgplot::BarChart stacked;
    svgplot::BarChart grouped;
    for (const auto& label : labels) {
        stacked.stacked_bar(label, {{"Run", 2.0}, {"Ride", 3.0}});
        grouped.grouped_bar(label, {{"Run", 2.0}, {"Ride", 3.0}});
    }

    CHECK(count_occurrences(stacked.render().str(), "bar-label-rotated") == 24);
    CHECK(count_occurrences(grouped.render().str(), "bar-label-rotated") == 24);
}

TEST_CASE("Line chart auto y ticks stay continuous for fractional values") {
    svgplot::ChartOptions options;
    options.y_ticks = 3;

    const auto chart = svgplot::line_chart({
        {"Bodyweight", {{1.0, 1.5}, {2.0, 2.25}, {3.0, 3.5}}, "#123456"},
    }, options);

    const auto svg = chart.str();
    CHECK(svg.find(">2.5</text>") != std::string::npos);
}

TEST_CASE("Line chart distinguishes fractional y ticks for a single measurement") {
    svgplot::ChartOptions options;
    const auto check_labels = [&](int count, std::initializer_list<std::string_view> labels) {
        options.y_ticks = count;
        const auto svg = svgplot::line_chart({
            {"Bodyweight", {{1.0, 123.5}}, "#123456"},
        }, options).str();
        for (const auto label : labels) {
            const auto tick = ">" + std::string(label) + "</text>";
            CHECK(count_occurrences(svg, tick) == 1);
        }
    };
    check_labels(5, {"122.5", "123", "123.5", "124", "124.5"});
    check_labels(3, {"122.5", "123.5", "124.5"});
}

TEST_CASE("Line chart auto y ticks use integers for integral values") {
    svgplot::ChartOptions options;
    options.y_ticks = 4;

    const auto chart = svgplot::line_chart({
        {"Attendance", {{1.0, 2.0}, {2.0, 5.0}, {3.0, 8.0}}, "#123456"},
    }, options);

    const auto svg = chart.str();
    CHECK(svg.find(">1.4</text>") == std::string::npos);
    CHECK(svg.find(">3.8</text>") == std::string::npos);
    CHECK(svg.find(">6.2</text>") == std::string::npos);
    CHECK(svg.find(">0</text>") != std::string::npos);
    CHECK(svg.find(">3</text>") != std::string::npos);
    CHECK(svg.find(">6</text>") != std::string::npos);
    CHECK(svg.find(">9</text>") != std::string::npos);
}

TEST_CASE("Heatmap chart aggregates dated values and emits cell tooltips") {
    svgplot::HeatmapOptions options;
    options.title = "Gym Attendance";
    options.start_date = svgplot::parse_date("2026-01-01");
    options.end_date = svgplot::parse_date("2026-01-14");

    const auto chart = svgplot::heatmap_chart({
        {svgplot::parse_date("2026-01-01"), 1.0, "Gym"},
        {svgplot::parse_date("2026-01-01"), 2.0, "Lift"},
        {svgplot::parse_date("2026-01-08"), 1.0, "Workout"},
        {svgplot::parse_date("2026-02-01"), 10.0, "Outside range"},
    }, options);

    const auto svg = chart.str();
    CHECK(svg.find("<svg") != std::string::npos);
    CHECK(svg.find(">Gym Attendance</text>") != std::string::npos);
    CHECK(svg.find("--svgplot-heatmap-background: #0d1117;") != std::string::npos);
    CHECK(svg.find("class=\"heatmap-cell svgplot-color-") != std::string::npos);
    CHECK(svg.find("class=\"heatmap-weekday\"") != std::string::npos);
    CHECK(svg.find("class=\"heatmap-month\"") != std::string::npos);
    CHECK(svg.find("<title>2026-01-01: 3 - Gym; Lift</title>") != std::string::npos);
    CHECK(svg.find("Outside range") == std::string::npos);
}

TEST_CASE("Heatmap chart supports both calendar orientations") {
    svgplot::HeatmapOptions options;
    options.start_date = svgplot::parse_date("2026-01-01");
    options.end_date = svgplot::parse_date("2026-01-14");

    const std::vector<svgplot::HeatmapCell> cells{
        {svgplot::parse_date("2026-01-01"), 1.0, "Gym"},
        {svgplot::parse_date("2026-01-08"), 2.0, "Gym"},
    };

    const auto horizontal = svgplot::heatmap_chart(cells, options).str();
    const auto horizontal_root = horizontal.substr(0, horizontal.find('>'));
    CHECK(horizontal_root.find("viewBox=\"") != std::string::npos);
    CHECK(horizontal_root.find("width=\"") == std::string::npos);
    CHECK(horizontal_root.find("height=\"") == std::string::npos);
    CHECK(horizontal.find("text-anchor=\"end\" x=\"43.0\" y=\"124.0\">Thu</text>") !=
          std::string::npos);
    CHECK(horizontal.find("text-anchor=\"start\" x=\"52.0\" y=\"42.0\">Jan</text>") !=
          std::string::npos);
    CHECK(horizontal.find("height=\"12.0\" rx=\"2\" stroke=\"var(--svgplot-heatmap-border)\" stroke-width=\"1\" width=\"12.0\" x=\"52.0\" y=\"114.0\"") !=
          std::string::npos);

    options.orientation = svgplot::CalendarHeatmapOrientation::MonthsVertical;
    const auto vertical = svgplot::heatmap_chart(cells, options).str();
    const auto vertical_root = vertical.substr(0, vertical.find('>'));
    CHECK(vertical_root.find("viewBox=\"") != std::string::npos);
    CHECK(vertical_root.find("width=\"") == std::string::npos);
    CHECK(vertical_root.find("height=\"") == std::string::npos);
    CHECK(horizontal_root != vertical_root);
    CHECK(vertical.find("style=\"transform: rotate(-45deg); transform-box: fill-box; transform-origin: right bottom;\" text-anchor=\"end\" x=\"133.0\" y=\"49.0\">Thu</text>") !=
          std::string::npos);
    CHECK(vertical.find("text-anchor=\"end\" x=\"43.0\" y=\"76.0\">Jan</text>") !=
          std::string::npos);
    CHECK(vertical.find("height=\"12.0\" rx=\"2\" stroke=\"var(--svgplot-heatmap-border)\" stroke-width=\"1\" width=\"12.0\" x=\"112.0\" y=\"66.0\"") !=
          std::string::npos);
}

TEST_CASE("Heatmap chart supports an empty explicit date range") {
    svgplot::HeatmapOptions options;
    options.start_date = svgplot::parse_date("2026-01-01");
    options.end_date = svgplot::parse_date("2026-01-07");

    const auto chart = svgplot::heatmap_chart({}, options);
    const auto svg = chart.str();

    CHECK(svg.find("<svg") != std::string::npos);
    CHECK(svg.find("<title>2026-01-01: 0</title>") != std::string::npos);
    CHECK(svg.find("class=\"heatmap-cell svgplot-color-") != std::string::npos);
}

TEST_CASE("Heatmap chart tooltips escape XML-sensitive text once") {
    svgplot::HeatmapOptions options;
    options.start_date = svgplot::parse_date("2026-01-01");
    options.end_date = svgplot::parse_date("2026-01-01");

    const auto chart = svgplot::heatmap_chart({
        {svgplot::parse_date("2026-01-01"), 1.0, "Gym & Lift <Heavy> \"PR\" 'Day'"},
    }, options);

    const auto svg = chart.str();
    CHECK(svg.find("<title>2026-01-01: 1 - Gym &amp; Lift &lt;Heavy&gt; &quot;PR&quot; &apos;Day&apos;</title>") !=
          std::string::npos);
    CHECK(svg.find("&amp;amp;") == std::string::npos);
}

TEST_CASE("Heatmap chart rejects invalid date ranges") {
    svgplot::HeatmapOptions options;
    options.start_date = svgplot::parse_date("2026-01-08");
    options.end_date = svgplot::parse_date("2026-01-01");

    CHECK_THROWS_AS(svgplot::heatmap_chart({}, options), std::invalid_argument);
}

TEST_CASE("Heatmap builder renders categorical and multi-value days with a legend") {
    svgplot::HeatmapOptions options;
    options.title = "Training";
    options.start_date = svgplot::parse_date("2026-01-01");
    options.end_date = svgplot::parse_date("2026-01-07");

    const auto chart = svgplot::Heatmap()
        .category("gym", "Gym", "#2563eb")
        .category("mtb", "MTB", "#f97316")
        .add(svgplot::parse_date("2026-01-01"), "gym", 1.0, "Squat")
        .add(svgplot::parse_date("2026-01-02"), "mtb", 1.0, "Trail")
        .add(svgplot::parse_date("2026-01-03"), {"gym", "mtb"}, "Brick")
        .render(options);

    const auto svg = chart.str();
    CHECK(svg.find(">Training</text>") != std::string::npos);
    CHECK(svg.find(">Gym</text>") != std::string::npos);
    CHECK(svg.find(">MTB</text>") != std::string::npos);
    CHECK(svg.find(">Gym + MTB</text>") == std::string::npos);
    CHECK(svg.find("class=\"legend-label\"") != std::string::npos);
    CHECK(svg.find("class=\"legend-marker-outline\"") == std::string::npos);
    CHECK(svg.find("--svgplot-color: #2563eb;") != std::string::npos);
    CHECK(svg.find("--svgplot-color: #f97316;") != std::string::npos);
    CHECK(svg.find("class=\"heatmap-cell-multi-value\"") != std::string::npos);
    CHECK(svg.find("<linearGradient") != std::string::npos);
    CHECK(svg.find("<title>2026-01-01: Gym - Squat</title>") != std::string::npos);
    CHECK(svg.find("<title>2026-01-02: MTB - Trail</title>") != std::string::npos);
    CHECK(svg.find("<title>2026-01-03: Gym + MTB - Brick</title>") != std::string::npos);
}

TEST_CASE("Heatmap builder assigns default colors to omitted category colors") {
    svgplot::HeatmapOptions options;
    options.start_date = svgplot::parse_date("2026-01-01");
    options.end_date = svgplot::parse_date("2026-01-03");

    const auto svg = svgplot::Heatmap()
        .category("gym", "Gym")
        .category("mtb", "MTB")
        .add(svgplot::parse_date("2026-01-01"), "gym")
        .add(svgplot::parse_date("2026-01-02"), "mtb")
        .add(svgplot::parse_date("2026-01-03"), {"gym", "mtb"})
        .render(options)
        .str();

    CHECK(svg.find("--svgplot-color: #2563eb;") != std::string::npos);
    CHECK(svg.find("--svgplot-color: #059669;") != std::string::npos);
    CHECK(svg.find("<stop offset=\"50.0%\" stop-color=\"#2563eb\"") != std::string::npos);
    CHECK(svg.find("<stop offset=\"50.0%\" stop-color=\"#059669\"") != std::string::npos);
}

TEST_CASE("Heatmap builder reuses identical multi-value gradients") {
    svgplot::HeatmapOptions options;
    options.start_date = svgplot::parse_date("2026-01-01");
    options.end_date = svgplot::parse_date("2026-01-03");

    const auto svg = svgplot::Heatmap()
        .category("gym", "Gym", "#2563eb")
        .category("mtb", "MTB", "#f97316")
        .add(svgplot::parse_date("2026-01-01"), {"gym", "mtb"}, "Brick")
        .add(svgplot::parse_date("2026-01-02"), {"gym", "mtb"}, "Brick")
        .render(options)
        .str();

    CHECK(count_occurrences(svg, "<linearGradient id=\"svgplot-heatmap-gradient-") == 1);
    CHECK(count_occurrences(svg, "fill=\"url(#svgplot-heatmap-gradient-0)\"") == 2);
    CHECK(svg.find("svgplot-heatmap-gradient-1") == std::string::npos);
}

TEST_CASE("Heatmap builder keeps multi-value cell segments horizontal when axes are vertical") {
    svgplot::HeatmapOptions options;
    options.start_date = svgplot::parse_date("2026-01-01");
    options.end_date = svgplot::parse_date("2026-01-07");
    options.orientation = svgplot::CalendarHeatmapOrientation::MonthsVertical;

    const auto svg = svgplot::Heatmap()
        .category("gym", "Gym", "#2563eb")
        .category("mtb", "MTB", "#f97316")
        .add(svgplot::parse_date("2026-01-03"), {"gym", "mtb"}, "Brick")
        .render(options)
        .str();

    const auto root_tag = svg.substr(0, svg.find('>'));
    CHECK(root_tag.find("viewBox=\"") != std::string::npos);
    CHECK(root_tag.find("width=\"") == std::string::npos);
    CHECK(root_tag.find("height=\"") == std::string::npos);
    CHECK(svg.find("transform-origin: right bottom") != std::string::npos);
    CHECK(svg.find("class=\"heatmap-cell-multi-value\"") != std::string::npos);
    CHECK(svg.find("<linearGradient id=\"svgplot-heatmap-gradient-0\" x1=\"0%\" x2=\"100%\" y1=\"0%\" y2=\"0%\"") !=
          std::string::npos);
    CHECK(svg.find("<stop offset=\"50.0%\" stop-color=\"#2563eb\"") != std::string::npos);
    CHECK(svg.find("<stop offset=\"50.0%\" stop-color=\"#f97316\"") != std::string::npos);
    CHECK(svg.find("class=\"heatmap-cell-multi-value\" fill=\"url(#svgplot-heatmap-gradient-0)\" height=\"12.0\" rx=\"2\" stroke=\"var(--svgplot-heatmap-border)\" stroke-width=\"1\" width=\"12.0\" x=\"142.0\" y=\"66.0\"") !=
          std::string::npos);
    CHECK(svg.find("<title>2026-01-03: Gym + MTB - Brick</title>") != std::string::npos);
}

TEST_CASE("Heatmap builder rejects entries for unknown categories") {
    const auto chart = svgplot::Heatmap()
        .category("gym", "Gym", "#2563eb")
        .add(svgplot::parse_date("2026-01-01"), "mtb");

    CHECK_THROWS_AS(chart.render(), std::invalid_argument);
}

TEST_CASE("Heatmap chart renders categorical cells and legend") {
    svgplot::HeatmapOptions options;
    options.title = "Activities";
    options.start_date = svgplot::parse_date("2026-01-01");
    options.end_date = svgplot::parse_date("2026-01-07");
    options.categories = {
        {"gym", "Gym", "#2563eb"},
        {"mtb", "MTB", "#f97316"},
    };

    const auto chart = svgplot::heatmap_chart({
        {svgplot::parse_date("2026-01-01"), 1.0, "", {"gym"}},
        {svgplot::parse_date("2026-01-02"), 1.0, "Brick", {"gym", "mtb"}},
    }, options);

    const auto svg = chart.str();
    CHECK(svg.find(">Gym</text>") != std::string::npos);
    CHECK(svg.find(">MTB</text>") != std::string::npos);
    CHECK(svg.find(">Gym + MTB</text>") == std::string::npos);
    CHECK(svg.find("class=\"legend-marker-outline\"") == std::string::npos);
    CHECK(svg.find("class=\"heatmap-cell-segment svgplot-color-") == std::string::npos);
    CHECK(svg.find("class=\"heatmap-cell-outline\"") == std::string::npos);
    CHECK(svg.find("class=\"heatmap-cell-multi-value\"") != std::string::npos);
    CHECK(svg.find("<linearGradient id=\"svgplot-heatmap-gradient-0\"") != std::string::npos);
    CHECK(svg.find("<title>2026-01-02: Gym + MTB - Brick</title>") != std::string::npos);
}

TEST_CASE("Heatmap chart assigns default colors to configured categories without colors") {
    svgplot::HeatmapOptions options;
    options.start_date = svgplot::parse_date("2026-01-01");
    options.end_date = svgplot::parse_date("2026-01-02");
    options.categories = {
        {"gym", "Gym"},
        {"mtb", "MTB"},
    };

    const auto chart = svgplot::heatmap_chart({
        {svgplot::parse_date("2026-01-01"), 1.0, "", {"gym"}},
        {svgplot::parse_date("2026-01-02"), 1.0, "", {"mtb"}},
    }, options);

    const auto svg = chart.str();
    CHECK(svg.find("--svgplot-color: #2563eb;") != std::string::npos);
    CHECK(svg.find("--svgplot-color: #059669;") != std::string::npos);
    CHECK(svg.find(">Gym</text>") != std::string::npos);
    CHECK(svg.find(">MTB</text>") != std::string::npos);
}

TEST_CASE("PieChart appends ordered batches and rolls back invalid batches") {
    using svgplot::PieSlice;
    svgplot::PieChart chart;
    chart.slice("Start", 4);
    const std::array batch{PieSlice{"First", 3, "#336699"}, PieSlice{"Second", 2}};
    chart.slices(batch).slices({{"Third", 1}, {"Zero", 0}});

    CHECK_THROWS_AS(chart.slices({{"Discarded", 10}, {"Invalid", -1}}), std::invalid_argument);
    CHECK_THROWS_AS(chart.slice("Infinite", std::numeric_limits<double>::infinity()), std::invalid_argument);
    CHECK_THROWS_AS(chart.slice({"NaN", std::numeric_limits<double>::quiet_NaN()}), std::invalid_argument);

    const auto svg = chart.render().str();
    CHECK(count_occurrences(svg, "class=\"pie-slice ") == 4);
    CHECK(svg.find(">Start</text>") < svg.find(">First</text>"));
    CHECK(svg.find(">First</text>") < svg.find(">Second</text>"));
    CHECK(svg.find(">Second</text>") < svg.find(">Third</text>"));
    CHECK(svg.find(">Third</text>") < svg.find(">Zero</text>"));
    CHECK(svg.find("--svgplot-color: #336699;") != std::string::npos);
    CHECK(svg.find("Discarded") == std::string::npos);
    CHECK(svg.find("<title>Zero") == std::string::npos);
    CHECK(svg.find("Zero: 0 (0%)") != std::string::npos);
}

TEST_CASE("PieChart proportional and exact-percent modes use the intended angles") {
    svgplot::PieChart chart;
    chart.slices({{"Half", 55}, {"Rest", 45}});
    const auto proportional = chart.render().str();
    CHECK(count_occurrences(proportional, " A 160 160 0 0 1 ") == 3);
    CHECK(proportional.find("<title>Half: 55 (55%)</title>") != std::string::npos);
    chart.value_mode(svgplot::PieValueMode::Percent);
    const auto percent = chart.render().str();
    CHECK(count_occurrences(percent, " A 160 160 0 0 1 ") == 3);
    CHECK(percent.find("<title>Half: 55%</title>") != std::string::npos);

    auto tiny_error = svgplot::PieChart{}.value_mode(svgplot::PieValueMode::Percent)
        .slices({{"A", 0.1}, {"B", 0.2}, {"C", 99.7}});
    CHECK_NOTHROW(tiny_error.render());

    auto incomplete = svgplot::PieChart{}.value_mode(svgplot::PieValueMode::Percent)
        .slices({{"A", 0.55}, {"B", 0.45}});
    CHECK_THROWS_AS(incomplete.render(), std::invalid_argument);
    auto excess = svgplot::PieChart{}.value_mode(svgplot::PieValueMode::Percent).slice("A", 100.00001);
    CHECK_THROWS_AS(excess.render(), std::invalid_argument);
}

TEST_CASE("PieChart single-slice donuts use a full ring and show formatted totals") {
    svgplot::PieOptions options;
    options.title = "Zones & time";
    options.width = 200;
    options.height = 180;
    const auto svg = svgplot::PieChart{}.inner_radius(0.62).center_label("Training & recovery")
        .center_total().center_total_format({.scale = 1.0 / 60.0, .precision = 0, .unit = "min"})
        .slices({{"Zone <2>", 7200}, {"Zero", 0}})
        .render(options)
        .str();
    CHECK(svg.find("aria-label=\"Zones &amp; time\"") != std::string::npos);
    CHECK(svg.find("class=\"pie-center-total\"") != std::string::npos);
    CHECK(svg.find(">120 min</text>") != std::string::npos);
    CHECK(svg.find(">Training &amp; recovery</text>") != std::string::npos);
    CHECK(svg.find("<title>Zone &lt;2&gt;: 7200 (100%)</title>") != std::string::npos);
    CHECK(count_occurrences(svg, "class=\"pie-slice ") == 1);
    CHECK(count_occurrences(svg, " A ") == 4);
    CHECK(svg.find("fill-rule=\"evenodd\"") != std::string::npos);
}

TEST_CASE("PieChart handles empty and extreme finite inputs") {
    auto chart = svgplot::PieChart{};
    CHECK(chart.render().str().find(">No data</text>") != std::string::npos);
    chart.value_mode(svgplot::PieValueMode::Percent).slice("Zero", 0);
    const auto empty = chart.render().str();
    CHECK(empty.find("class=\"pie-empty\"") != std::string::npos);
    CHECK(empty.find("class=\"pie-slice ") == std::string::npos);
    CHECK(empty.find(">Zero</text>") != std::string::npos);

    constexpr auto largest = std::numeric_limits<double>::max();
    constexpr auto smallest = std::numeric_limits<double>::denorm_min();
    const auto extreme = svgplot::PieChart{}.inner_radius(0.5).center_total()
        .center_total_format({.scale = 0.5}).slices({{"A", largest}, {"B", largest}}).render().str();
    CHECK(extreme.find("1.79769313486e+308</text>") != std::string::npos);
    CHECK(count_occurrences(extreme, "class=\"pie-slice ") == 2);
    const auto unbalanced = svgplot::PieChart{}.slices({{"A", largest}, {"B", smallest}}).render().str();
    CHECK(unbalanced.find("M 0 -160 A 160 160 0 0 1 0 160 A 160 160 0 0 1 0 -160 Z") !=
          std::string::npos);

    CHECK_THROWS_AS(chart.inner_radius(1.0), std::invalid_argument);
    CHECK_THROWS_AS(chart.inner_radius(std::numeric_limits<double>::quiet_NaN()), std::invalid_argument);
    CHECK_THROWS_AS(chart.center_total_format({.scale = 0}), std::invalid_argument);
    CHECK_THROWS_AS(chart.center_total_format({.precision = 16}), std::invalid_argument);
    CHECK_THROWS_AS(chart.render({.width = 0}), std::invalid_argument);
}

TEST_CASE("PieChart places wrapped top legends above the disk") {
    svgplot::PieOptions options;
    options.width = 100;
    options.height = 100;
    options.legend.position = svgplot::LegendPosition::Top;
    const auto svg = svgplot::PieChart{}.slices({{"First", 1}, {"Second", 1}, {"Third", 1}})
        .render(options).str();
    CHECK(svg.find("translate(-") != std::string::npos);
    CHECK(svg.find("nan") == std::string::npos);
    CHECK(svg.find(">Third</text>") != std::string::npos);
    CHECK(svg.find("cy=\"45.0\"") != std::string::npos);
}

TEST_CASE("Ranked bars preserve ties and align category labels at the bar origin") {
    const std::vector<svgplot::RankedBarRow> rows{
        {"Slow & steady", "Rust", 0.85},
        {"Fast <first>", "C++", 1.24, true, "128 MiB"},
        {"Fast second", "Java", 1.24, false, "96 MiB"},
        {"Zero", "", -0.0},
    };
    const svgplot::RankedBarOptions options{
        .title = "A & B",
        .subtitle = "A chart",
        .unit = "GB/s",
        .extra_heading = "Peak memory",
    };
    const auto svg = svgplot::ranked_bar_chart(rows, options).str();
    const auto first = svg.find(">Fast &lt;first&gt;</text>");
    const auto second = svg.find(">Fast second</text>");
    const auto slow = svg.find(">Slow &amp; steady</text>");
    const auto zero = svg.find(">Zero</text>");
    const auto sublabel = svg.find(">C++</text>");
    REQUIRE(first < sublabel);
    REQUIRE(sublabel < second);
    REQUIRE(second < slow);
    REQUIRE(slow < zero);
    REQUIRE(zero != std::string::npos);

    const auto attr = [&](std::size_t closing, std::string_view name) {
        const auto opening = svg.rfind("<text", closing);
        const auto prefix = " " + std::string(name) + "=\"";
        const auto where = svg.find(prefix, opening) + prefix.size();
        REQUIRE(where < closing);
        return svg.substr(where, svg.find('"', where) - where);
    };
    CHECK(attr(first, "x") == attr(sublabel, "x"));
    CHECK(attr(first, "text-anchor") == "end");
    CHECK(attr(sublabel, "text-anchor") == "end");
    const auto zero_tick = svg.find(">0</text>");
    REQUIRE(zero_tick != std::string::npos);
    const auto bar = svg.find("<rect class=\"ranked-bar ranked-highlight\"");
    REQUIRE(bar != std::string::npos);
    const auto bar_x = svg.find(" x=\"", bar) + 4;
    const auto bar_end = svg.find('>', bar);
    REQUIRE(bar_x < bar_end);
    const auto origin = std::stod(svg.substr(bar_x));
    CHECK(origin == std::stod(attr(zero_tick, "x")));
    CHECK(origin - std::stod(attr(first, "x")) == 10.0);
    CHECK(count_occurrences(svg, "class=\"ranked-grid\"") >= 4);
    CHECK(std::stod(attr(first, "y")) < std::stod(attr(sublabel, "y")));
    CHECK(std::stod(attr(first, "font-size")) > std::stod(attr(sublabel, "font-size")));
    CHECK(count_occurrences(svg, "class=\"ranked-bar ranked-highlight\"") == 1);
    CHECK(svg.find("aria-label=\"A &amp; B\"") != std::string::npos);
    CHECK(svg.find("<title>A &amp; B</title>") != std::string::npos);
    CHECK(svg.find("<desc>A chart") != std::string::npos);
    CHECK(svg.find("Fast &lt;first&gt; (C++): 1.24 GB/s, Peak memory: 128 MiB") != std::string::npos);
    CHECK(svg.find(">Peak memory</text>") != std::string::npos);
    CHECK(svg.find(">128 MiB</text>") != std::string::npos);
    CHECK(svg.find(">0 GB/s</text>") != std::string::npos);
    CHECK(svg.find(">-0 GB/s</text>") == std::string::npos);
    CHECK(svg.find(">-0</text>") == std::string::npos);
    CHECK(svg.find("(prefers-color-scheme: dark)") != std::string::npos);
}

TEST_CASE("Ranked bars use canvas width added by a wide title or subtitle") {
    const auto coordinate = [](const std::string& svg, std::string_view element,
                               std::string_view attribute) {
        const auto opening = svg.find(element);
        REQUIRE(opening != std::string::npos);
        const auto value = svg.find(attribute, opening);
        REQUIRE(value < svg.find('>', opening));
        return std::stod(svg.substr(value + attribute.size()));
    };
    const auto canvas_width = [&](const std::string& svg) {
        return coordinate(svg, "<svg", "viewBox=\"0.0 0.0 ");
    };
    const auto bar_width = [&](const std::string& svg) {
        return coordinate(svg, "<rect class=\"ranked-bar\"", " width=\"");
    };

    svgplot::RankedBarOptions options{.unit = "GB/s"};
    std::vector<svgplot::RankedBarRow> rows{{"Example", "C++", 5.0}};
    SECTION("without an extra column") {}
    SECTION("with an extra column") {
        options.extra_heading = "Peak memory";
        rows.front().extra = "128 MiB";
    }
    const auto baseline = svgplot::ranked_bar_chart(rows, options).str();
    const std::string heading(120, 'W');
    for (auto member : {&svgplot::RankedBarOptions::title, &svgplot::RankedBarOptions::subtitle}) {
        auto wide_options = options;
        wide_options.*member = heading;
        const auto wide = svgplot::ranked_bar_chart(rows, wide_options).str();

        REQUIRE(canvas_width(wide) > canvas_width(baseline));
        CHECK(bar_width(wide) - bar_width(baseline) == canvas_width(wide) - canvas_width(baseline));
        CHECK(coordinate(wide, "<rect class=\"ranked-bar\"", " x=\"") ==
              coordinate(baseline, "<rect class=\"ranked-bar\"", " x=\""));
        if (!options.extra_heading.empty()) {
            const auto extra_x = coordinate(wide, "<text class=\"ranked-extra ranked-muted\"", " x=\"");
            CHECK(extra_x == coordinate(wide, "<text class=\"ranked-extra-heading ranked-muted\"", " x=\""));
            CHECK(canvas_width(wide) - extra_x == 20.0);
        }
    }
}

TEST_CASE("Ranked bars support fixed palettes, adaptive widths, and input validation") {
    const auto short_svg = svgplot::ranked_bar_chart({{"A", "", 0}}, {.theme = svgplot::Theme::Light}).str();
    const auto long_svg = svgplot::ranked_bar_chart({
        {"A", std::string(120, 'W'), 0},
    }, {.theme = svgplot::Theme::Dark}).str();
    CHECK(short_svg.find("prefers-color-scheme") == std::string::npos);
    CHECK(long_svg.find("prefers-color-scheme") == std::string::npos);
    CHECK(short_svg.find("--ranked-background: #ffffff") != std::string::npos);
    CHECK(long_svg.find("--ranked-background: #111827") != std::string::npos);
    CHECK(short_svg.find(".ranked-chart.ranked-theme-light") != std::string::npos);
    CHECK(long_svg.find(".ranked-chart.ranked-theme-dark") != std::string::npos);
    const auto view_width = [](const std::string& svg) {
        const std::string prefix = "viewBox=\"0.0 0.0 ";
        const auto where = svg.find(prefix);
        REQUIRE(where != std::string::npos);
        return std::stod(svg.substr(where + prefix.size()));
    };
    CHECK(view_width(long_svg) > view_width(short_svg));
    CHECK_THROWS_AS(svgplot::ranked_bar_chart({}), std::invalid_argument);
    CHECK_THROWS_AS(svgplot::ranked_bar_chart({{"", "", 0}}), std::invalid_argument);
    CHECK_THROWS_AS(svgplot::ranked_bar_chart({{"A", "", -1}}), std::invalid_argument);
    CHECK_THROWS_AS(svgplot::ranked_bar_chart({{"A", "", std::numeric_limits<double>::infinity()}}),
                    std::invalid_argument);
    CHECK_THROWS_AS(svgplot::ranked_bar_chart({{"A", "", 0, false, "\x01"}}), std::invalid_argument);
    CHECK_THROWS_AS(svgplot::ranked_bar_chart({{"A\nB", "", 0}}), std::invalid_argument);
    CHECK_THROWS_AS(svgplot::ranked_bar_chart({{"\xc0\xaf", "", 0}}), std::invalid_argument);
    CHECK_THROWS_AS(svgplot::ranked_bar_chart({{"\xed\xa0\x80", "", 0}}), std::invalid_argument);
    CHECK_THROWS_AS(svgplot::ranked_bar_chart({{"\xf0\x9f", "", 0}}), std::invalid_argument);
    CHECK(svgplot::ranked_bar_chart({{"\xc3\xa9 \xf0\x9f\x9a\x80", "", 0}}).str()
              .find(">\xc3\xa9 \xf0\x9f\x9a\x80</text>") != std::string::npos);
}

TEST_CASE("Grid owns repeated charts and scopes each nested document") {
    const auto line = svgplot::line_chart({{"A", {{1, 2}, {3, 4}}, "#135790"}});
    const auto original = line.str();
    svgplot::Grid pair(1, 2);
    pair(0, 0) = line;
    pair(0, 1) = line;
    svgplot::Grid grid(2, 1);
    grid.title("A & B").subtitle("one < two");
    grid(0, 0) = pair;
    grid(1, 0) = pair;
    pair(0, 0) = svgplot::bar_chart({{"new", 10}});
    const auto svg = grid.str();
    CHECK(svg == grid.str());
    CHECK(line.str() == original);
    CHECK(svg.contains(">A &amp; B</text>"));
    CHECK(svg.contains(">one &lt; two</text>"));
    CHECK_FALSE(svg.contains(">new</text>"));
    for (const std::string id : {"grid-0-grid-0", "grid-0-grid-1", "grid-1-grid-0", "grid-1-grid-1"}) {
        CHECK(count_occurrences(svg, "id=\"" + id + "-svgplot-line-marker\"") == 1);
        CHECK(count_occurrences(svg, "href=\"#" + id + "-svgplot-line-marker\"") == 2);
        CHECK(svg.contains("#" + id + " .svgplot-color-0"));
        CHECK(svg.contains("#" + id + " > svg"));
    }
}

TEST_CASE("Grid tracks account for weights, spans, padding and gaps") {
    SVG::SVG source;
    source.set_attr("viewBox", "-10 -20 100 60");
    const svgplot::Chart chart(std::move(source));
    svgplot::Grid grid(2, 3);
    grid.column_weights({2, 1, 1}).row_weights({1, 2}).padding(5).gap(10);
    grid.place(0, 0, chart).row_span(2);
    grid(0, 1) = chart;
    grid(0, 2) = chart;
    grid.place(1, 1, chart).column_span(2);
    const auto svg = grid.str();
    CHECK(svg.contains("viewBox=\"0 0 430.0 200.0\""));
    const auto viewport = [&](const std::string& id) {
        const auto start = svg.find("<svg ", svg.find("id=\"" + id + "\""));
        return svg.substr(start, svg.find('>', start) - start);
    };
    const auto tall = viewport("grid-0"), wide = viewport("grid-3");
    CHECK(tall.contains("height=\"190.0\""));
    CHECK(tall.contains("width=\"200.0\""));
    CHECK(tall.contains("x=\"5.0\""));
    CHECK(tall.contains("y=\"5.0\""));
    CHECK(wide.contains("height=\"120.0\""));
    CHECK(wide.contains("width=\"210.0\""));
    CHECK(wide.contains("x=\"215.0\""));
    CHECK(wide.contains("y=\"75.0\""));
    CHECK_THROWS_AS(grid(2, 0), std::out_of_range);
    CHECK_THROWS_AS(grid.gap(-1), std::invalid_argument);
    CHECK_THROWS_AS(grid.padding(std::numeric_limits<double>::infinity()), std::invalid_argument);
    CHECK_THROWS_AS(grid.column_weights({1}), std::invalid_argument);
    CHECK_THROWS_AS(grid.row_weights({0, 2}), std::invalid_argument);
    grid(1, 2) = chart;
    CHECK_THROWS_AS(grid.render(), std::invalid_argument);
    grid(1, 1).column_span(1);
    grid(1, 2).row_span(2);
    CHECK_THROWS_AS(grid.render(), std::invalid_argument);
    CHECK_THROWS_AS(svgplot::Grid(0, 1), std::invalid_argument);
    CHECK_THROWS_AS(svgplot::Grid(1, 1).render(), std::invalid_argument);
}

TEST_CASE("Grid shares horizontal bar categories and values before layout") {
    auto panel = [](double a, double b) {
        svgplot::BarChart bars;
        bars.orientation(svgplot::BarOrientation::Horizontal)
            .grouped_bar("Serial", {{"Read", a}, {"Write", b}})
            .grouped_bar("Parallel", {{"Read", b}, {"Write", a}});
        return bars;
    };
    svgplot::Grid grid(1, 2);
    grid.place(0, 0, panel(1, 2)).title("First");
    grid.place(0, 1, panel(4, 2)).title("Second");
    grid.share_y_axis().share_x_scale().share_legend();
    const auto svg = grid.str();
    CHECK(count_occurrences(svg, ">Serial</text>") == 1);
    CHECK(count_occurrences(svg, "class=\"legend-label\"") == 2);
    CHECK(count_occurrences(svg, "class=\"grid-bar\"") == 8);
    CHECK(count_occurrences(svg, "width=\"60.0\"") == 2);
    CHECK(count_occurrences(svg, "width=\"120.0\"") == 4);
    svgplot::Grid matrix(2, 2);
    matrix.share_x_scale().share_y_axis().share_legend();
    for (int i = 0; i < 2; ++i) {
        matrix(i, 0) = panel(1, 2);
        matrix(i, 1) = panel(4, 2);
    }
    const auto combined = matrix.str();
    CHECK(count_occurrences(combined, ">Serial</text>") == 2);
    CHECK(count_occurrences(combined, "class=\"legend-label\"") == 2);
    CHECK(count_occurrences(combined, "class=\"grid-bar\"") == 16);
    grid.share_x_scale(false).share_legend(false).share_y_axis(true);
    CHECK_FALSE(grid.str().contains("width=\"60.0\""));
    grid(0, 1) = svgplot::BarChart().orientation(svgplot::BarOrientation::Horizontal).bar("Different", 1);
    CHECK_THROWS_AS(grid.render(), std::invalid_argument);
    grid(0, 1) = panel(4, 2).render();
    CHECK_THROWS_AS(grid.render(), std::invalid_argument);
}

TEST_CASE("Grid shares a signed domain and keeps separate chart definitions") {
    svgplot::Grid bars(1, 2);
    bars.share_x_scale().share_y_axis();
    bars(0, 0) = svgplot::BarChart().orientation(svgplot::BarOrientation::Horizontal)
        .bar("Change", -10).bar("Total", 0);
    bars(0, 1) = svgplot::BarChart().orientation(svgplot::BarOrientation::Horizontal)
        .bar("Change", 10).bar("Total", 30);
    const auto svg = bars.str();
    CHECK(count_occurrences(svg, "width=\"60.0\"") == 2);
    CHECK(count_occurrences(svg, "width=\"180.0\"") == 1);
    CHECK(svg.contains(">-10</text>"));
    CHECK(svg.contains(">0</text>"));

    svgplot::ChartOptions options;
    options.axes.left.domain = svgplot::Bounds{0, 10};
    const auto line = svgplot::line_chart({{"X", {{1, 2}, {3, 4}}, "#000000"}}, options);
    svgplot::Grid dashboard(2, 2);
    dashboard.place(0, 0, bars).column_span(2);
    dashboard(1, 0) = line;
    dashboard(1, 1) = line;
    const auto page = dashboard.str();
    for (const std::string prefix : {"grid-1-", "grid-2-"}) {
        CHECK(page.contains("id=\"" + prefix + "svgplot-clip-axis-0\""));
        CHECK(page.contains("url(#" + prefix + "svgplot-clip-axis-0)"));
    }
}

TEST_CASE("Line markers encode area on a common scale and leave ordinary series alone") {
    const svgplot::MarkerScale scale{100, 8, "MiB & cache"};
    svgplot::LineChart chart;
    chart.series("A", {{1, 32}, {4, 50}, {12, 84}}).marker_areas({25, 100, 400}, scale)
         .series("B", {{1, 42}, {4, 55}, {12, 70}});
    const auto svg = chart.render().str();
    CHECK(count_occurrences(svg, "<circle class=\"line-marker ") == 3);
    CHECK(count_occurrences(svg, "<use class=\"line-marker ") == 3);
    CHECK(svg.contains("r=\"4.0\""));
    CHECK(svg.contains("r=\"8.0\""));
    CHECK(svg.contains("r=\"16.0\""));
    CHECK(svg.contains("data-marker-value=\"400\""));
    CHECK(svg.contains("400 MiB &amp; cache</title>"));
    CHECK(svg == chart.render().str());

    svgplot::ChartOptions opts;
    opts.axes.bottom.domain = svgplot::Bounds{0, 13};
    opts.axes.left.domain = svgplot::Bounds{0, 100};
    const auto clipped = chart.render(opts).str();
    CHECK(count_occurrences(clipped, "data-marker-value=") == 3);
    CHECK(clipped.contains("<circle class=\"line-marker svgplot-color-0\" clip-path=\"url(#svgplot-clip-axis-0)\""));
}

TEST_CASE("Marker areas survive numeric to Cartesian conversion and grid nesting") {
    svgplot::Series first{"A", {{1, 10}, {2, 25}}, "#127bbe"};
    first.marker_areas = {{0, 16}, {4, 5, "MB"}};
    const auto legacy = svgplot::line_chart({first}).str();
    CHECK(count_occurrences(legacy, "data-marker-value=") == 1);
    CHECK(legacy.contains("r=\"10.0\""));
    CHECK(legacy.contains("data-point-index=\"1\""));
    svgplot::LineChart chart;
    chart.series(first).series("B", {{1, 8}, {2, 6}}, {"#224466", svgplot::YAxis::Right})
        .marker_areas({1, 4}, {4, 5, "MB"});
    svgplot::Grid pair(1, 2);
    pair(0, 0) = chart.render();
    pair(0, 1) = chart.render();
    const auto svg = pair.str();
    CHECK(count_occurrences(svg, "data-marker-value=") == 6);
    CHECK(count_occurrences(svg, "r=\"2.5\"") == 2);
    CHECK(count_occurrences(svg, "r=\"10.0\"") == 2);
}

TEST_CASE("Marker areas validate the reference scale, inputs and point order") {
    using namespace svgplot;
    CHECK_THROWS_AS(LineChart().marker_areas({1}), std::invalid_argument);
    LineChart chart;
    chart.series("A", {{1, 4}, {2, 9}});
    CHECK_THROWS_AS(chart.marker_areas({5}).render(), std::invalid_argument);
    for (double bad : {-1.0, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        CHECK_THROWS_AS(chart.marker_areas({1, bad}).render(), std::invalid_argument);
        CHECK_THROWS_AS(chart.marker_areas({1, 1}, {bad, 5}).render(), std::invalid_argument);
        CHECK_THROWS_AS(chart.marker_areas({1, 1}, {1, bad}).render(), std::invalid_argument);
    }
    CHECK_THROWS_AS(chart.marker_areas({1, 1}, {0, 1}).render(), std::invalid_argument);
    CHECK_THROWS_AS(chart.marker_areas({1, 1}, {1, 0}).render(), std::invalid_argument);
    const std::map<int, int> unordered_points{{4, 5}, {1, 2}};
    CHECK_THROWS_AS(LineChart().series("Map", unordered_points).marker_areas({1, 2}).render(), std::invalid_argument);
    CHECK(count_occurrences(chart.marker_areas({}).render().str(), "<use class=\"line-marker ") == 2);
}

TEST_CASE("Box plots interpolate sample quartiles and preserve full whiskers") {
    const auto row = svgplot::box_plot_row("A & B", {104, 2, 4, 0}, "input", true);
    CHECK(row.low == 0);
    CHECK(row.q1 == 1.5);
    CHECK(row.median == 3);
    CHECK(row.q3 == 29);
    CHECK(row.high == 104);
    CHECK(row.count == 4);
    const auto chart = svgplot::box_plot({row, svgplot::box_plot_row("C", {-1})},
        {.title = "A < B", .unit = "ms", .theme = svgplot::Theme::Dark});
    const auto svg = chart.str();
    CHECK(svg.find("A &amp; B") != std::string::npos);
    CHECK(svg.find("A &lt; B") != std::string::npos);
    CHECK(svg.find("3 ms") != std::string::npos);
    CHECK(svg.find("ranked-theme-dark") != std::string::npos);
    CHECK(count_occurrences(svg, "<rect ") == 2);
    CHECK(svgplot::box_plot({svgplot::box_plot_row("zero", {0})}).str().find("nan") == std::string::npos);
}

TEST_CASE("Box plot panels align categories on a shared log scale") {
    using namespace svgplot;
    const auto row = box_plot_row("Reader", {10, 20, 40});
    BoxPlotOptions options{.panel_titles = {"Cold", "Warm"}, .logarithmic = true};
    const auto svg = box_plot({row, row}, options).str();
    CHECK(svg.find("Cold") != std::string::npos);
    CHECK(svg.find("Warm") != std::string::npos);
    CHECK(svg.find("log scale") != std::string::npos);
    CHECK(count_occurrences(svg, ">Reader</text>") == 1);
    CHECK_THROWS_AS(box_plot({row}, options), std::invalid_argument);
    CHECK_THROWS_AS(box_plot({row, box_plot_row("Other", {1})}, options), std::invalid_argument);
    CHECK_THROWS_AS(box_plot({row, box_plot_row("Reader", {0})}, options), std::invalid_argument);
}

TEST_CASE("Box plots reject invalid samples, summaries and labels") {
    using namespace svgplot;
    CHECK_THROWS_AS(box_plot({}), std::invalid_argument);
    CHECK_THROWS_AS(box_plot_row("A", {}), std::invalid_argument);
    CHECK_THROWS_AS(box_plot_row("A", {std::numeric_limits<double>::quiet_NaN()}), std::invalid_argument);
    CHECK_THROWS_AS(box_plot_row("A", {std::numeric_limits<double>::infinity()}), std::invalid_argument);
    CHECK_THROWS_AS(box_plot({box_plot_row("Bad\nlabel", {1})}), std::invalid_argument);
    auto row = box_plot_row("A", {1, 2, 3});
    row.q1 = 3;
    CHECK_THROWS_AS(box_plot({row}), std::invalid_argument);
}

TEST_CASE("Delivery box plots match the README fixture") {
    const auto chart = svgplot::box_plot({
        svgplot::box_plot_row("Cedar", {11, 9, 14, 8, 12}),
        svgplot::box_plot_row("Maple", {10, 12, 17, 14, 19}),
        svgplot::box_plot_row("Cedar", {18, 13, 19, 20, 23}),
        svgplot::box_plot_row("Maple", {22, 15, 24, 28, 20})
    }, {.title = "Delivery times", .unit = "min",
        .panel_titles = {"Morning", "Evening"}, .row_heading = "Route"});
    std::ifstream fixture(std::filesystem::path(__FILE__).parent_path() / "fixtures/delivery.svg");
    REQUIRE(fixture.is_open());
    const std::string expected{std::istreambuf_iterator<char>(fixture), {}};
    CHECK(chart.str() == expected);
}
