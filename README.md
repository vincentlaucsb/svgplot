# svgplot
[![CI](https://github.com/vincentlaucsb/svgplot/actions/workflows/ci.yml/badge.svg)](https://github.com/vincentlaucsb/svgplot/actions/workflows/ci.yml)
[![codecov](https://codecov.io/gh/vincentlaucsb/svgplot/graph/badge.svg?token=FYS99KNV59)](https://codecov.io/gh/vincentlaucsb/svgplot)

Simple SVG plots for C++

Link the CMake target `svgplot`, or add `include/` and `third_party/svg/` to the C++ include path. The single-header release bundles both libraries. The [TypeScript interface](wasm/README.md) exposes line charts, bars, pies, donuts, and calendar heatmaps in the browser.

The [documentation site](https://vincentlaucsb.github.io/svgplot/) includes live line, bar, and calendar heatmap examples for the published `svgplot-wasm` package, equivalent C++ examples, and server-side and browser benchmarks. To run it locally, use `npm ci`, `npm run docs:setup`, and `npm run docs:dev`. To check the production site, run `npm run docs:build`, `npx playwright install chromium`, and `npm run docs:test`. The site deploys to GitHub Pages after documentation changes pass on `main`.

## Windows command-line tool

The Windows x64 executable renders a horizontal ranked bar chart from JSON.
For a pull request or manual build, open the completed **Windows CLI** workflow
run and download the `svgplot-windows-x64` artifact under **Artifacts**. Unzip
it to get `svgplot.exe`. Future releases will attach the executable on the [GitHub releases page](https://github.com/vincentlaucsb/svgplot/releases).

From the repository root, pass the JSON input and SVG output as positional arguments.

```powershell
.\svgplot.exe examples/ranked-chart.json ranked-chart.svg
```

The [example input](examples/ranked-chart.json) includes a highlighted bar,
a second line under each category label, and a right-hand column for peak
memory. Set `title`, `unit`, and `rows` at the top level. Each row has a
`label` and a numeric `value`. Optional chart fields are `subtitle`,
`extra_heading`, and `theme` (`auto` by default, `light`, or `dark`).
Optional row fields are `sublabel`, `highlight`, and `extra`.

You can also build and run the executable with CMake and Visual Studio.

```powershell
cmake -S . -B out/build/cli -A x64 -DBUILD_TESTING=OFF -DSVGPLOT_BUILD_CLI=ON
cmake --build out/build/cli --config Release --target svgplot_cli
.\out\build\cli\Release\svgplot.exe examples/ranked-chart.json ranked-chart.svg
```



## Features
 * Dark mode aware
 * Clean SVG output: graphs use CSS variables that may be easily modified

### Chart grids

Use `svgplot::Grid(rows, columns)` to put charts in one responsive SVG.
The [training example](examples/grid.cpp) nests a comparison of two weeks
above two daily line charts.

[![Training time by activity and day for two weeks](tests/fixtures/grid.svg)](tests/fixtures/grid.svg)

```cpp
#include <svgplot/svgplot.hpp>

int main() {
    svgplot::Grid grid(1, 2);
    grid(0, 0) = svgplot::bar_chart({{"Running", 90}, {"Cycling", 120}});
    grid(0, 1) = svgplot::line_chart({{"Minutes", {{1, 30}, {2, 60}, {3, 45}}}});
    grid.title("Training").gap(20).padding(16).save("training.svg");
}
```

Indices start at zero. Assigning a chart or another grid takes a snapshot.
Unoccupied cells reserve space. Use `grid.place(0, 0, chart).column_span(2)`
or `.row_span(2)` to span adjacent cells. Rendering rejects overlaps and
spans outside the grid. By default the rows have equal height and columns
have equal width. For a wider first column, use `grid.column_weights({2, 1})`.
Use `row_weights` the same way for heights. Charts keep their aspect ratios.

For side-by-side comparisons, pass horizontal `BarChart` builders directly
so the grid can align them before rendering.

```cpp
svgplot::BarChart last, current;
last.orientation(svgplot::BarOrientation::Horizontal)
    .bar("Running", 90).bar("Cycling", 120);
current.orientation(svgplot::BarOrientation::Horizontal)
    .bar("Running", 140).bar("Cycling", 90);
svgplot::Grid weeks(1, 2);
weeks.place(0, 0, last).title("Last week");
weeks.place(0, 1, current).title("This week");
weeks.share_y_axis().share_x_scale().save("weeks.svg");
```

- `share_y_axis()` draws category labels once per grid row. Group and bar
  labels must match in the same order across that row.
- `share_x_scale()` gives every panel the same numeric range, including zero.
- `share_legend()` draws one color key. A given label must use the same
  color throughout the grid.

These options require a full grid of equally sized horizontal panels built
with `bar()` or `grouped_bar()`. For a mixed layout, nest that comparison
in an ordinary grid. Finished charts keep their own axes and legends.

### Box and whisker plots

Use `svgplot::box_plot` to compare distributions on the same scale. Each
box spans the middle half of the observations. The line marks the median
and the whiskers reach the minimum and maximum, including outliers.

![Delivery times for two routes in the morning and evening](tests/fixtures/delivery.svg)

```cpp
#include <svgplot/svgplot.hpp>

int main() {
    svgplot::box_plot({
        svgplot::box_plot_row("Cedar", {11, 9, 14, 8, 12}),
        svgplot::box_plot_row("Maple", {10, 12, 17, 14, 19}),
        svgplot::box_plot_row("Cedar", {18, 13, 19, 20, 23}),
        svgplot::box_plot_row("Maple", {22, 15, 24, 28, 20})
    }, {.title = "Delivery times", .unit = "min",
        .panel_titles = {"Morning", "Evening"}, .row_heading = "Route"})
        .save("delivery.svg");
}
```

Pass rows in panel order, with the same labels in each panel. Omit
`panel_titles` for a single chart. Set `logarithmic = true` for a log
axis with strictly positive data. The default linear axis also supports
negative values and zero.

`box_plot_row` sorts a copy of the samples and interpolates at
`p * (n - 1)`. For precomputed summaries, supply `BoxPlotRow` with
`label`, `low`, `q1`, `median`, `q3`, `high` and a positive `count`.
The C++ API rejects empty samples, nonfinite values and unordered summaries.

### Bar Charts

| Grouped, dual-axis | Stacked |
| --- | --- |
| [![Weekly reps and weight shown as paired bars](tests/fixtures/dual_axis_weekly_bars.svg)](tests/fixtures/dual_axis_weekly_bars.svg) | [![Weekly sets stacked by exercise](tests/fixtures/stacked_bar.svg)](tests/fixtures/stacked_bar.svg) |
| Read reps on the left axis and weight on the right. | The stack height gives total sets. Each color shows one lift’s contribution. |

| Single series | Automatic axis ticks |
| --- | --- |
| [![A single bar for each week of training volume](tests/fixtures/exercise_log_volume.svg)](tests/fixtures/exercise_log_volume.svg) | [![Monthly distances on a scale from zero to 100](tests/fixtures/nice_axis_bar.svg)](tests/fixtures/nice_axis_bar.svg) |
| Compare weekly training volume in one unit. | Monthly distance uses an automatically selected 25-unit tick interval. |

| Horizontal bars | Horizontal grouped bars |
| --- | --- |
| [![Warm render time for four SVG renderers](docs/public/server-benchmarks/10000-warm.svg)](docs/public/server-benchmarks/10000-warm.svg) | [![Raw and gzipped SVG size for four renderers](docs/public/server-benchmarks/10000-size.svg)](docs/public/server-benchmarks/10000-size.svg) |
| Median warm export time for a 10,000-point line. | Raw and gzip-compressed output from the same exports. |

[Compare all three dataset sizes and read the benchmark methodology.](https://vincentlaucsb.github.io/svgplot/performance.html#server-side-svg-export)

### Line Graphs

| Multiple series | Range bands |
| --- | --- |
| [![Working weights for multiple lifts on a shared scale](tests/fixtures/multi_series_line_right.svg)](tests/fixtures/multi_series_line_right.svg) | [![River temperature forecast with two shaded bands and dashed edges](tests/fixtures/line_bands.svg)](tests/fixtures/line_bands.svg) |
| Follow each lift over time using a shared weight axis and legend. | Follow the forecast line and compare the two shaded temperature ranges. |

#### Proportional markers

Use circle area to show a third quantity along a line. In this
[training example](examples/marker_areas.cpp), height shows distance and
circle area shows time spent running.

![Two runners' distances by day with circle areas proportional to duration](tests/fixtures/marker-areas.svg)

```cpp
const svgplot::MarkerScale minutes{60, 9, "min"};
svgplot::LineChart runs;
runs.series("Morning", {{1, 6}, {3, 10}, {5, 7}, {7, 14}})
    .marker_areas({35, 58, 42, 82}, minutes);
```

Here 60 minutes gives a radius of 9 SVG units. Doubling the duration
doubles the area. Reuse the same scale across series to compare them.
Hover over a circle in the standalone SVG to see its value and unit.

Call `marker_areas` after the series it describes. Supply one finite,
nonnegative value per point in input order. Use zero to hide an individual
marker or an empty vector to restore fixed markers. For keyed maps, pass
an ordered sequence of pairs first so each value stays with its point.
When circles overlap, a separate bar chart can make small differences
easier to read.

### Pie and donut charts

![Weekly training minutes distributed across five heart-rate zones](tests/fixtures/pie-training-zones.svg)

The slices show recorded minutes in each zone. The donut center shows the weekly total. [See the pie and donut API in C++ and TypeScript.](docs/pie-charts.md)

### Heat Maps
![A simple GitHub-style heatmap](tests/fixtures/exercise_log_heatmap.svg)

![A multi-value heatmap](tests/fixtures/training_multi_heatmap.svg)

## Visual regression tests

The sample SVG outputs are covered by Playwright snapshot tests:

```sh
npm install
npx playwright install chromium
npm run test:visual
```

Update visual baselines after an intentional rendering change:

```sh
npm run test:visual:update
```

## GitHub releases

Run `node scripts/version.mjs bump X.Y.Z`, then open a same-repository PR to `main` titled `Release X.Y.Z` (optionally followed by `: description`). Write the release notes in the PR body. Merging the PR validates the version markers, builds and smoke-tests the single header and Windows x64 CLI, then tags the merge commit and publishes the PR title, body, and tested assets on GitHub. Maintainers can also publish by pushing a version tag.

The same release workflow publishes the tested `svgplot-wasm` tarball to npm after uploading it to GitHub. In the npm package settings, configure a GitHub Actions trusted publisher for owner `vincentlaucsb`, repository `svgplot`, and workflow `release.yml`. Leave the environment blank and allow direct `npm publish`. If npm publication fails after the GitHub release succeeds, correct the publisher settings and rerun the failed job.
