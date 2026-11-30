#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <svgplot/svgplot.hpp>

#include <concepts>
#include <array>
#include <limits>
#include <map>
#include <regex>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

using namespace svgplot;

template <typename ChartType>
concept SeriesChart = requires(ChartType& chart, const ChartOptions& options,
                               const std::vector<Observation>& points,
                               const std::map<Date, double>& dates,
                               const std::unordered_map<std::string, double>& categories) {
    { chart.series("Points", points, {.color = "teal", .y_axis = YAxis::Right}) } -> std::same_as<ChartType&>;
    { chart.series("Dates", dates) } -> std::same_as<ChartType&>;
    { chart.series("Categories", categories) } -> std::same_as<ChartType&>;
    { chart.series("Label", {{"Slot", 1.0}}) } -> std::same_as<ChartType&>;
    { chart.render(options) } -> std::same_as<Chart>;
};

static_assert(SeriesChart<LineChart> && SeriesChart<BarChart>);

template <typename ChartType, typename Input>
concept AcceptsSeriesInput = requires(ChartType& chart, const Input& data) {
    { chart.series("Pairs", data, {.color = "teal"}) } -> std::same_as<ChartType&>;
};

static_assert(AcceptsSeriesInput<LineChart, std::vector<std::tuple<std::string, double>>>);
static_assert(AcceptsSeriesInput<BarChart, std::vector<std::tuple<std::string, double>>>);
static_assert(AcceptsSeriesInput<LineChart, std::vector<std::pair<std::string, double>>>);
static_assert(AcceptsSeriesInput<BarChart, std::vector<std::pair<std::string, double>>>);
static_assert(AcceptsSeriesInput<LineChart, std::vector<std::array<double, 2>>>);
static_assert(AcceptsSeriesInput<BarChart, std::vector<std::array<double, 2>>>);
static_assert(!AcceptsSeriesInput<LineChart, std::vector<std::tuple<std::string>>>);
static_assert(!AcceptsSeriesInput<BarChart, std::vector<std::tuple<std::string, double, double>>>);

namespace {

template <SeriesChart ChartType>
void verify_category_order() {
    ChartOptions options;
    options.axes.bottom.type = BottomAxisType::Category;
    const std::unordered_map<std::string, double> lookup{{"Apr", 1}, {"Feb", 2}, {"Mar", 3}};
    auto chart = ChartType().series("Tuple", {{"Feb", 2.0}, {"Jan", 1.0}}).series("Lookup", lookup);
    auto svg = chart.render(options).str();
    CHECK(svg.find(">Feb</text>") < svg.find(">Jan</text>"));
    CHECK(svg.find(">Jan</text>") < svg.find(">Apr</text>"));
    CHECK(svg.find(">Apr</text>") < svg.find(">Mar</text>"));
    options.axes.bottom.categories = {"Jan", "Feb", "Mar", "Apr", "Missing"};
    svg = chart.render(options).str();
    CHECK(svg.find(">Jan</text>") < svg.find(">Feb</text>"));
    CHECK(svg.find(">Apr</text>") < svg.find(">Missing</text>"));
    options.axes.bottom.categories.pop_back();
    options.axes.bottom.categories.pop_back();
    CHECK_THROWS_AS(chart.render(options), std::invalid_argument);
}

template <SeriesChart ChartType>
std::string colored_chart(double right) {
    ChartOptions options;
    options.axes.bottom = date_axis({.label = "Week starting"});
    options.axes.left = {.label = "Reps", .ticks = 4, .tick_mode = TickMode::Integer};
    options.axes.right = {.label = "Weight", .ticks = 4};
    const auto week = date(2026, 11, 23);
    return ChartType().series("Reps", {{week, 25.0}}, {.color = "#245f9e"})
        .series("Weight", {{week, right}}, {.color = "#962f4a", .y_axis = YAxis::Right}).render(options).str();
}

std::string left_axis(std::string_view chart) {
    const auto start = chart.find("class=\"value-axis axis-left");
    const std::string axis(chart.substr(start, chart.find("</g>", start) - start));
    // Right labels can change the horizontal plot gutter and grid width.
    return std::regex_replace(axis, std::regex(R"(<line class="grid-line"[^>]*>)"), "");
}

} // namespace

TEST_CASE("Both chart builders share category ordering and explicit gaps") {
    verify_category_order<LineChart>();
    verify_category_order<BarChart>();
}

TEST_CASE("Both chart builders keep left scaling independent of right values") {
    const auto line = colored_chart<LineChart>(1000);
    const auto bar = colored_chart<BarChart>(1000);
    CHECK(left_axis(line) == left_axis(colored_chart<LineChart>(100000)));
    CHECK(left_axis(bar) == left_axis(colored_chart<BarChart>(100000)));
    CHECK(line.find("Right axis: Weight") != std::string::npos);
    CHECK(bar.find("Right axis: Weight") != std::string::npos);
    CHECK(bar.find("data-category-key=\"2026-11-23\"") != std::string::npos);
    CHECK(bar.find("bar-grouped bar-right") != std::string::npos);
    CHECK(format_date_label(date(2026, 11, 23)) == "Nov 23");
    CHECK(format_date(parse_date("0099-02-27")) == "0099-02-27");
}

TEST_CASE("Series bars preserve zero slots and reject stacked mixed axes") {
    ChartOptions options;
    options.axes.bottom.categories = {"Early", "Zero", "Missing"};
    BarChart chart;
    chart.series("Left", {{"Early", 3.0}, {"Zero", 0.0}}, "teal")
        .series("Right", {{"Early", 5.0}, {"Zero", 0.0}}, {.y_axis = YAxis::Right});
    const auto grouped = chart.render(options).str();
    CHECK(grouped.find("data-category-key=\"Missing\"") != std::string::npos);
    CHECK(grouped.find("data-category-key=\"Zero\"") != std::string::npos);
    CHECK_THROWS_AS(chart.layout(BarLayout::Stacked).render(options), std::invalid_argument);
    CHECK(BarChart().series("Bars", {{"Early", -1.0}}).render(options).str().find("Early: Bars -1") != std::string::npos);
}

TEST_CASE("Numeric line lookup rejects aliases while ordered pairs can reverse") {
    ChartOptions options;
    options.axes.bottom.type = BottomAxisType::Numeric;
    const std::map<std::string, double> aliases{{"1", 5}, {"1.0", 2}};
    CHECK_THROWS_AS(LineChart().series("Aliases", aliases).render(options), std::invalid_argument);
    const std::unordered_map<std::string, double> unordered{{"10", 1}, {"2", 2}};
    const auto actual = LineChart().series("Data", unordered).render(options).str();
    CHECK(LineChart().series("Data", {{2.0, 2.0}, {10.0, 1.0}}).render(options).str() == actual);
    CHECK(LineChart().series("Data", {{10.0, 1.0}, {2.0, 2.0}}).render(options).str() != actual);
    CHECK(LineChart().series("Data", std::vector<Point>{{2.0, 2.0}, {10.0, 1.0}}, {}).render().str() ==
          LineChart().series("Data", unordered).render().str());
    CHECK(LineChart().series("Data", {{2.0, 2.0}, {10.0, 1.0}}, {}).render().str() ==
          LineChart().series("Data", unordered).render().str());
}

TEST_CASE("Native shared line bands follow their right value axis") {
    const auto day = date(2026, 11, 23);
    ChartOptions options;
    options.axes.bottom = date_axis();
    options.axes.right.label = "Mass";
    const auto svg = LineChart().series("Mass", {{day, 1e16}}, {.y_axis = YAxis::Right},
        {{"Range", {{9e15, 1.1e16}}, "", true}}).render(options).str();
    CHECK(svg.find("axis-right") != std::string::npos);
    CHECK(svg.find("line-band") != std::string::npos);
    const auto singleton = LineChart().series("Mass", {{day, 1e16}}, {.y_axis = YAxis::Right})
        .render(options).str();
    CHECK(singleton.find("line-marker") != std::string::npos);
}

TEST_CASE("Numeric bars group large numeric mapping and tuple keys") {
    const auto svg = BarChart().series("Tuple", {{1000000.0, 1}})
        .series("Map", std::map<std::string, double>{{"1000000", 2}}).render().str();
    const auto first = svg.find(R"(class="bar-category-region")");
    REQUIRE(first != std::string::npos);
    CHECK(svg.find(R"(class="bar-category-region")", first + 1) == std::string::npos);
}


TEST_CASE("Both chart builders give tuples and pairs the same first-seen category order") {
    const std::vector<std::tuple<std::string, double>> tuples{{"Zeta", 2}, {"Alpha", 1}};
    const std::vector<std::pair<std::string, double>> pairs{{"Zeta", 2}, {"Alpha", 1}};
    const auto line = LineChart().series("Data", tuples).render().str();
    const auto bar = BarChart().series("Data", tuples).render().str();
    CHECK(line == LineChart().series("Data", pairs).render().str());
    CHECK(bar == BarChart().series("Data", pairs).render().str());
    CHECK(line.find(">Zeta</text>") < line.find(">Alpha</text>"));
    CHECK(bar.find(">Zeta</text>") < bar.find(">Alpha</text>"));
}

TEST_CASE("Singleton date lines label only the observed date at calendar boundaries") {
    ChartOptions options;
    options.axes.bottom = date_axis();
    for (const auto day : {date(0, 1, 1), date(9999, 12, 31)}) {
        const auto svg = LineChart().series("Date", {{day, 1}}).render(options).str();
        const auto tick = svg.find(R"(class="x-tick")");
        REQUIRE(tick != std::string::npos);
        CHECK(svg.find(R"(class="x-tick")", tick + 1) == std::string::npos);
        CHECK(svg.find(">" + format_date_label(day) + "</text>", tick) != std::string::npos);
    }
}

TEST_CASE("Stacked series reject overflowing totals before scaling") {
    const auto amount = std::numeric_limits<double>::max() * 0.75;
    const auto chart = BarChart().layout(BarLayout::Stacked)
        .series("First", {{"One", amount}}).series("Second", {{"One", amount}});
    CHECK_THROWS_AS(chart.render(), std::invalid_argument);
}


TEST_CASE("Explicit bottom tick counts thin labels without removing category slots") {
    ChartOptions options;
    options.width = 356;
    options.axes.bottom.ticks = 4;
    std::vector<Observation> weeks;
    for (int week = 0; week < 12; ++week) {
        weeks.emplace_back("Week " + std::to_string(week + 1), static_cast<double>(week));
    }
    const auto check_labels = [](const std::string& svg) {
        const std::regex label(R"(<text class="bar-label[^"]*"[^>]*>([^<]+)</text>)");
        std::vector<std::string> drawn;
        for (auto it = std::sregex_iterator(svg.begin(), svg.end(), label); it != std::sregex_iterator(); ++it) {
            drawn.push_back((*it)[1].str());
        }
        CHECK(drawn == std::vector<std::string>{"Week 1", "Week 5", "Week 8", "Week 12"});
    };
    const auto bar = BarChart().series("Weeks", weeks).render(options).str();
    check_labels(bar);
    check_labels(LineChart().series("Weeks", weeks).render(options).str());
    const std::regex region(R"(class="bar-category-region")");
    CHECK(std::distance(std::sregex_iterator(bar.begin(), bar.end(), region), std::sregex_iterator()) == 12);
}


TEST_CASE("A date line can explicitly request one bottom tick") {
    ChartOptions options;
    options.axes.bottom = date_axis({.ticks = 1});
    const auto svg = LineChart().series("Date", {{date(2026, 1, 5), 1}, {date(2026, 4, 6), 2}})
        .render(options).str();
    const auto first = svg.find(R"(class="x-tick")");
    REQUIRE(first != std::string::npos);
    CHECK(svg.find(R"(class="x-tick")", first + 1) == std::string::npos);
    CHECK(svg.find(">Jan 5</text>", first) != std::string::npos);
}


TEST_CASE("Both Cartesian charts honor explicit 0-100 percent axes") {
    ChartOptions opts;
    opts.axes.bottom = {.domain = Bounds{0, 4}, .format = TickFormat::Number};
    opts.axes.left = {.ticks = 6, .domain = Bounds{0, 100}, .format = TickFormat::Percent};
    opts.x_domain = Bounds{-50, 50}; // The owned bottom domain takes precedence.
    const auto line = LineChart().series("Completion", {{0, 95}, {2, 105}, {4, 95}}).render(opts).str();
    const auto bar = BarChart().series("Completion", {{0, 95}, {2, 105}, {4, 95}, {6, 200}}).render(opts).str();
    for (const auto* svg : {&line, &bar}) {
        CHECK(svg->find(">0%</text>") != std::string::npos);
        CHECK(svg->find(">100%</text>") != std::string::npos);
        CHECK(svg->find(">120%</text>") == std::string::npos);
    }
    CHECK(line.find("<clipPath") != std::string::npos);
    CHECK(line.find(">-50</text>") == std::string::npos);
    CHECK(bar.find("2: Completion 105") != std::string::npos);
    CHECK(bar.find("6: Completion 200") == std::string::npos);
    opts.axes.left.domain = Bounds{10, 50};
    CHECK_THROWS_AS(BarChart().series("Completion", {{1, 42}}).render(opts), std::invalid_argument);
}

TEST_CASE("Date bottom axis owns its date bounds and ISO labels") {
    ChartOptions opts;
    auto start = date(2026, 11, 9);
    auto end = date(2026, 11, 23);
    opts.axes.bottom = date_axis({.ticks = 3, .domain = DateBounds{start, end}, .format = TickFormat::IsoDate});
    const std::vector<Observation> dates{{date(2026, 11, 2), 6}, {start, 12}, {end, 20}};
    const auto line = LineChart().series("Completion", dates).render(opts).str();
    const auto bar = BarChart().series("Completion", dates).render(opts).str();
    CHECK(line.find(">2026-11-16</text>") != std::string::npos);
    CHECK(line.find(">2026-11-02</text>") == std::string::npos);
    CHECK(bar.find(">2026-11-23</text>") != std::string::npos);
    CHECK(bar.find(R"(data-category-key="2026-11-02")") == std::string::npos);
}

TEST_CASE("Simple, grouped and stacked legacy bars retain negative marks") {
    const auto simple = BarChart().bar("Loss", -20).bar("None", 0).render().str();
    CHECK(simple.find(">-20</text>") != std::string::npos);
    const auto grouped = BarChart().grouped_bar("Change", {{"Loss", -12}, {"Gain", 7}}).render().str();
    const auto [stacked, indices] = BarChart().stacked_bar("Change", {
        {"Loss A", -8}, {"Gain A", 7}, {"Loss B", -4}, {"Gain B", 5},
    }).render_indexed_segments();
    CHECK(grouped.find("bar-grouped") != std::string::npos);
    CHECK(indices == std::vector<std::size_t>{0, 1, 2, 3});
    CHECK(stacked.str().find(">-") != std::string::npos);
    CHECK_THROWS_AS(BarChart().stacked_bar("Overflow", {
        {"A", -std::numeric_limits<double>::max()}, {"B", -std::numeric_limits<double>::max()},
    }).render(), std::invalid_argument);
}

TEST_CASE("Clipped stacked bars keep original source order and hide segments outside the axis") {
    ChartOptions opts;
    opts.axes.left.domain = Bounds{-10, 10};
    const auto svg = BarChart().layout(BarLayout::Stacked)
        .series("Loss", {{"A", -20}}).series("Clipped Loss", {{"A", -10}})
        .series("Gain", {{"A", 18}}).series("Clipped Gain", {{"A", 10}})
        .render(opts).str();
    CHECK(svg.find("A: Loss -20") != std::string::npos);
    CHECK(svg.find("A: Gain 18") != std::string::npos);
    CHECK(svg.find("A: Clipped Loss") == std::string::npos);
    CHECK(svg.find("A: Clipped Gain") == std::string::npos);
}


TEST_CASE("Finite bars use a valid scale at extreme signed magnitudes") {
    const auto legacy = BarChart().bar("Huge loss", -1e308).bar("Huge gain", 1e308).render().str();
    const auto shared = BarChart().series("Change", {{"Huge loss", -1e308}, {"Huge gain", 1e308}})
        .render().str();
    for (const auto* svg : {&legacy, &shared}) {
        CHECK(svg->find(">-1e+308</text>") != std::string::npos);
        CHECK(svg->find(">1e+308</text>") != std::string::npos);
        CHECK(svg->find(R"(height="nan")") == std::string::npos);
    }
}


TEST_CASE("Mixed automatic bars align with a two-tick authored opposite scale") {
    ChartOptions options;
    options.axes.left = {.ticks = 2, .domain = Bounds{-100, 100}};
    const auto svg = BarChart().series("Left", {{"A", 5}, {"B", 10}})
        .series("Right", {{"A", -5}, {"B", 5}}, {.y_axis = YAxis::Right}).render(options).str();
    CHECK(svg.find(">100</text>") != std::string::npos);
    CHECK(svg.find(">-100</text>") != std::string::npos);
    CHECK(svg.find(">-5</text>") != std::string::npos);
    CHECK(svg.find(">5</text>") != std::string::npos);
}


TEST_CASE("Exact fractionally offset domains retain the precision of their authored endpoints") {
    ChartOptions options;
    options.axes.bottom = {.ticks = 5, .domain = Bounds{0.5, 100.5}, .format = TickFormat::Percent};
    options.axes.left = {.ticks = 5, .domain = Bounds{0.5, 100.5}, .format = TickFormat::Percent};
    const auto svg = LineChart().series("Completion", {{1, 10}, {100, 94}}).render(options).str();
    for (const auto tick : {">0.5%</text>", ">25.5%</text>", ">100.5%</text>"}) {
        const auto first = svg.find(tick);
        REQUIRE(first != std::string::npos);
        CHECK(svg.find(tick, first + 1) != std::string::npos);
    }
}

namespace {

std::vector<std::string> geometry_tags(const std::string& svg, const std::string& cls) {
    const std::regex pattern("<rect[^>]*class=\"" + cls + "[^>]*>");
    std::vector<std::string> tags;
    for (auto it = std::sregex_iterator(svg.begin(), svg.end(), pattern); it != std::sregex_iterator(); ++it) {
        tags.push_back(it->str());
    }
    return tags;
}

double geometry_attr(const std::string& tag, std::string_view name) {
    const auto attribute = " " + std::string(name) + "=\"";
    const auto first = tag.find(attribute);
    REQUIRE(first != std::string::npos);
    return std::stod(tag.substr(first + attribute.size()));
}

} // namespace

TEST_CASE("Horizontal shared bars extend left and right of zero with top-to-bottom hit regions") {
    CartesianChartOptions options;
    options.width = 420;
    options.height = 245;
    options.axes.left = {.label = "Implementation"};
    options.axes.key.categories = {"svgplot-wasm", "ECharts SSR", "D3 + Chromium", "Pygal (CPython)"};
    options.axes.bottom.domain = Bounds{-10, 10};
    options.axes.value = {.label = "Time", .format = TickFormat::Percent};
    const auto chart = BarChart().orientation(BarOrientation::Horizontal)
        .series("Change", {{"svgplot-wasm", -8}, {"ECharts SSR", 25}});
    const auto svg = chart.render(options).str();
    const auto bars = geometry_tags(svg, "bar bar-grouped");
    const auto regions = geometry_tags(svg, "bar-category-region");
    REQUIRE(bars.size() == 2);
    REQUIRE(regions.size() == 4);
    const auto layout = detail::chart_layout(options);
    const auto zero = (layout.plot_left + layout.plot_right) / 2;
    CHECK(geometry_attr(bars[0], "x") + geometry_attr(bars[0], "width") == zero);
    CHECK(geometry_attr(bars[1], "x") == zero);
    CHECK(geometry_attr(bars[1], "x") + geometry_attr(bars[1], "width") == layout.plot_right);
    CHECK(geometry_attr(bars[0], "y") < geometry_attr(bars[1], "y"));
    for (std::size_t i = 0; i < regions.size(); ++i) {
        CHECK(geometry_attr(regions[i], "x") == layout.plot_left);
        CHECK(geometry_attr(regions[i], "width") == layout.plot_right - layout.plot_left);
        CHECK(regions[i].find(options.axes.key.categories[i]) != std::string::npos);
        if (i) CHECK(geometry_attr(regions[i - 1], "y") < geometry_attr(regions[i], "y"));
    }
    CHECK(svg.find(">Pygal (CPython)</text>") != std::string::npos);
    CHECK(svg.find("Bottom axis: Time") != std::string::npos);
    CHECK(svg.find(">10%</text>") != std::string::npos);
}

TEST_CASE("Horizontal legacy modes keep geometry and source ordering") {
    CartesianChartOptions options;
    options.axes.value.domain = Bounds{-10, 10};
    const auto simple = BarChart().orientation(BarOrientation::Horizontal)
        .bar("Loss", -4).bar("Gain", 2).render(options).str();
    const auto bars = geometry_tags(simple, "bar svgplot-color");
    REQUIRE(bars.size() == 2);
    CHECK(geometry_attr(bars[0], "x") < geometry_attr(bars[1], "x"));
    CHECK(geometry_attr(bars[0], "y") < geometry_attr(bars[1], "y"));
    CHECK(bars[0].find("data-source-index=\"0\"") != std::string::npos);

    const auto [grouped, group_indices] = BarChart().orientation(BarOrientation::Horizontal)
        .grouped_bar("First", {{"A", -7}, {"B", 3}})
        .grouped_bar("Second", {{"B", 3}, {"A", 1}}).render_indexed_segments(options);
    CHECK(group_indices == std::vector<std::size_t>{0, 1, 3, 2});
    const auto groups = geometry_tags(grouped.str(), "bar bar-grouped");
    REQUIRE(groups.size() == 4);
    CHECK(geometry_attr(groups[0], "y") < geometry_attr(groups[1], "y"));

    const auto [stacked, stack_indices] = BarChart().orientation(BarOrientation::Horizontal)
        .stacked_bar("First", {{"Loss A", -8}, {"Loss B", -5}, {"Clipped", -4}, {"Gain", 5}})
        .render_indexed_segments(options);
    CHECK(stack_indices == std::vector<std::size_t>{0, 1, 3});
    const auto stacks = geometry_tags(stacked.str(), "bar bar-segment");
    REQUIRE(stacks.size() == 3);
    CHECK(geometry_attr(stacks[0], "y") == geometry_attr(stacks[1], "y"));
    CHECK(geometry_attr(stacks[1], "x") == options.margins.left);
}

TEST_CASE("Horizontal secondary bindings use the top scale and share compatible options") {
    CartesianChartOptions options;
    options.axes.top = {.label = "Percent"};
    options.axes.top.domain.emplace(0, 100);
    options.axes.secondary_value = {.label = "Percent", .format = TickFormat::Percent};
    auto chart = BarChart().orientation(BarOrientation::Horizontal)
        .series("Count", {{"Today", 2}})
        .series("Percent", {{"Today", 90}}, CartesianSeriesStyle{.value_axis = ValueAxis::Secondary});
    const auto svg = chart.render(options).str();
    CHECK(svg.find("axis-top") != std::string::npos);
    CHECK(svg.find("Top axis: Percent") != std::string::npos);
    CHECK(svg.find("bar-grouped bar-top") != std::string::npos);
    CHECK(svg.find(">100%</text>") != std::string::npos);
    CHECK_THROWS_AS(chart.layout(BarLayout::Stacked).render(options), std::invalid_argument);
    options.axes.secondary_value.label = "Share";
    CHECK_THROWS_WITH(chart.layout(BarLayout::Grouped).render(options),
                      "Conflicting axis options top.label and secondary_value.label");
}

TEST_CASE("Axis aliases count explicitly assigned defaults and merge compatible properties") {
    const auto chart = LineChart().series("Work", {{"Week 1", 2}, {"Week 2", 5}});
    ChartOptions physical;
    physical.axes.bottom = {.type = BottomAxisType::Category, .label = "Week", .ticks = 2};
    physical.axes.bottom.categories.push_back("Week 1");
    physical.axes.bottom.categories.push_back("Week 2");
    physical.axes.left = {.label = "Hours", .ticks = 3};
    CartesianChartOptions roles;
    roles.axes.key = {.type = BottomAxisType::Category, .label = "Week", .categories = {"Week 1", "Week 2"}, .ticks = 2};
    roles.axes.bottom.label = "Week";
    ++roles.axes.value.ticks;
    roles.axes.value.ticks += 2;
    roles.axes.left.label = "Hours";
    CHECK(chart.render(physical).str() == chart.render(roles).str());

    roles.axes.bottom.ticks = 0;
    CHECK_THROWS_WITH(chart.render(roles), "Conflicting axis options bottom.ticks and key.ticks");
    roles.axes.bottom.ticks = 2;
    roles.axes.bottom.label = "";
    CHECK_THROWS_WITH(chart.render(roles), "Conflicting axis options bottom.label and key.label");
    roles.axes.bottom.label = "Week";
    roles.axes.bottom.type = BottomAxisType::Auto;
    CHECK_THROWS_WITH(chart.render(roles), "Conflicting axis options bottom.type and key.type");
    roles.axes.bottom.type = BottomAxisType::Category;
    roles.axes.bottom.categories = {};
    roles.axes.key.categories = {"Week 1", "Week 2"};
    CHECK_THROWS_WITH(chart.render(roles), "Conflicting axis options bottom.categories and key.categories");

    CHECK_THROWS_WITH(BarChart().series("Work", {{"Today", 1}},
        CartesianSeriesStyle{.y_axis = YAxis::Left, .value_axis = ValueAxis::Secondary}).render(),
        "Conflicting series options y_axis and value_axis");
}

TEST_CASE("C++ 2.0 Cartesian fields retain their original types and rendering entry points") {
    static_assert(std::same_as<decltype(BottomAxisOptions::type), BottomAxisType>);
    static_assert(std::same_as<decltype(BottomAxisOptions::label), std::string>);
    static_assert(std::same_as<decltype(BottomAxisOptions::ticks), int>);
    static_assert(std::same_as<decltype(BottomAxisOptions::categories), std::vector<std::string>>);
    static_assert(std::same_as<decltype(BottomAxisOptions::domain), std::optional<std::variant<Bounds, DateBounds>>>);
    static_assert(std::same_as<decltype(ValueAxisOptions::domain), std::optional<Bounds>>);
    static_assert(std::same_as<decltype(ValueAxisOptions::ticks), int>);
    static_assert(std::same_as<decltype(ValueAxisOptions::tick_mode), TickMode>);
    static_assert(std::same_as<decltype(SeriesStyle::y_axis), YAxis>);

    ChartOptions options;
    options.axes.left = {.label = "Count", .ticks = 4};
    int& ticks = options.axes.left.ticks;
    ticks = std::max(ticks, 5);
    SeriesStyle style{.color = "teal", .y_axis = YAxis::Left};
    YAxis& y_axis = style.y_axis;
    y_axis = YAxis::Right;
    Chart (BarChart::*render_bar)(ChartOptions) const = &BarChart::render;
    Chart (LineChart::*render_line_with_options)(ChartOptions) const = &LineChart::render;
    const auto bar = BarChart().series("Data", {{"A", 4}}, style);
    const auto line = LineChart().series("Data", {{"A", 4}});
    CHECK((bar.*render_bar)(options).str().find("axis-right") != std::string::npos);
    CHECK((line.*render_line_with_options)(options).str().find(">Count</text>") != std::string::npos);
    CHECK(bar.render({}).str() == bar.render().str());
    CHECK(line.render({}).str() == line.render().str());
}

TEST_CASE("Plain C++ ChartOptions keeps its physical side names with horizontal bars") {
    ChartOptions options;
    options.axes.left.label = "Rows";
    options.axes.bottom = {.label = "Time", .domain = Bounds{0, 10}, .format = TickFormat::Percent};
    const auto chart = BarChart().orientation(BarOrientation::Horizontal)
        .series("Data", {{"A", 4}});
    const auto svg = chart.render(options).str();
    CHECK(svg.find(">Rows</text>") != std::string::npos);
    CHECK(svg.find("Bottom axis: Time") != std::string::npos);
    CHECK(svg.find(">10%</text>") != std::string::npos);
    options.axes.right.label = "Invalid physical side";
    CHECK_THROWS_WITH(chart.render(options), "Use top for the secondary axis of horizontal bars");
}

TEST_CASE("Explicit default-valued declarations still obey their axis role") {
    CartesianChartOptions options;
    auto chart = BarChart().orientation(BarOrientation::Horizontal).bar("A", 1);
    SECTION("key color") { options.axes.key.color = ""; }
    SECTION("physical key tick mode") { options.axes.left.tick_mode = TickMode::Auto; }
    CHECK_THROWS_WITH(chart.render(options), "Key axes do not support color or tick_mode");
}

TEST_CASE("An empty category list is unsupported on the horizontal value axis") {
    CartesianChartOptions options;
    options.axes.bottom.categories = {};
    auto chart = BarChart().orientation(BarOrientation::Horizontal).bar("A", 1);
    CHECK_THROWS_WITH(chart.render(options), "Value axes do not support key axis properties");
}

TEST_CASE("Explicit legacy category order rejects duplicate input rows without collapsing them") {
    CartesianChartOptions options;
    options.axes.key.categories = {"A"};
    const auto simple = BarChart().orientation(BarOrientation::Horizontal).bar("A", 1).bar("A", 2);
    const auto stacked = BarChart().orientation(BarOrientation::Horizontal)
        .stacked_bar("A", {{"X", 1}}).stacked_bar("A", {{"X", 2}});
    for (const auto* bar : {&simple, &stacked}) {
        CHECK(geometry_tags(bar->render().str(), "bar-category-region").size() == 2);
        CHECK_THROWS_WITH(bar->render(options), "Duplicate legacy bar row for key category: A");
    }
    CHECK_THROWS_WITH(stacked.render_indexed_segments(options), "Duplicate legacy bar row for key category: A");
}

TEST_CASE("Legacy option helpers also configure typed Cartesian charts") {
    const auto configure = [](ChartOptions& options) {
        options.axes.bottom = date_axis({.label = "Week starting"});
        options.axes.left = {.label = "Count", .ticks = 5};
    };
    CartesianChartOptions options;
    configure(options);
    options.axes.key.type = BottomAxisType::Date;
    options.axes.value.format = TickFormat::Percent;
    const auto day = date(2026, 11, 23);
    const auto line = LineChart().series("Data", {{day, 4}});
    const auto bar = BarChart().series("Data", {{day, 4}});
    for (const auto& svg : {line.render(options).str(), bar.render(options).str()}) {
        CHECK(svg.find(">Nov 23</text>") != std::string::npos);
        CHECK(svg.find(">Week starting</text>") != std::string::npos);
        CHECK(svg.find(">Count</text>") != std::string::npos);
    }
    options.axes.left.ticks = 0;
    CHECK_THROWS_WITH(line.render(options), "Conflicting axis options left.ticks and ChartOptions::axes.left.ticks");
}

TEST_CASE("C++ free chart functions preserve typed and derived axis declarations") {
    struct AppChartOptions : CartesianChartOptions {};
    AppChartOptions options;
    options.axes.key.label = "Group";
    options.axes.value.label = "Count";

    const auto bar = bar_chart({{"A", 4}}, options).str();
    const auto line = line_chart({{"Data", {{1, 4}, {2, 6}}}}, options).str();
    for (const auto* svg : {&bar, &line}) {
        CHECK(svg->find(">Group</text>") != std::string::npos);
        CHECK(svg->find(">Count</text>") != std::string::npos);
    }
    CHECK(bar_chart({{"A", 4}}, {}).str() == bar_chart({{"A", 4}}).str());
    CHECK(line_chart({{"Data", {{1, 4}, {2, 6}}}}, {}).str() == line_chart({{"Data", {{1, 4}, {2, 6}}}}).str());
}

TEST_CASE("Series role declarations detect explicit Left conflicts without changing the original style") {
    SeriesStyle original{"teal", YAxis::Right};
    const auto& [color, side] = original;
    CHECK(color == "teal");
    CHECK(side == YAxis::Right);

    const CartesianSeriesStyle matching{.y_axis = YAxis::Right, .value_axis = ValueAxis::Secondary};
    const auto svg = LineChart().series("Count", {{1, 2}, {2, 4}}, matching).render().str();
    CHECK(svg.find("axis-right") != std::string::npos);
    const CartesianSeriesStyle conflict{.y_axis = YAxis::Left, .value_axis = ValueAxis::Secondary};
    CHECK_THROWS_WITH(LineChart().series("Count", {{1, 2}, {2, 4}}, conflict),
                      "Conflicting series options y_axis and value_axis");
}
