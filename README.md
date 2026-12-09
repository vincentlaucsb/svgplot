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
