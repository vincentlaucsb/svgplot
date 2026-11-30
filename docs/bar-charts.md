<script setup>
import ChartViews from './.vitepress/theme/ChartViews.vue'
import { drawMonthlySamples } from './examples/monthly-samples'
</script>

# Bar charts

How many water samples did each river station collect? Switch views to compare stations side by side, see their contributions to a stack, or read the monthly total.

<ChartViews label="Bar layout" :views="['Grouped', 'Stacked', 'Total']" :draw="drawMonthlySamples" />

## Choose a layout

In January the upstream team collected **6 samples** and the downstream team collected **4**. **Grouped** gives each station its own bar. **Stacked** puts both segments in a single column that reaches **10**. **Total** shows a simple bar at 10, using the sum you supply.

## Draw the bars in TypeScript

Grouped and stacked charts take a `segments` array for each category. Give a station the same label and color in every month so readers can follow it across the chart. For a simple bar, supply one `value` per category.

<<< @/examples/monthly-samples.ts

To start with stacked columns, pass `"Stacked"`. Call the function again with the same container and another layout to switch views.

```ts
import { drawMonthlySamples } from "./monthly-samples";

const host = document.querySelector<HTMLDivElement>("#chart")!;
await drawMonthlySamples(host, "Stacked");
```

## Render the same charts in C++

Use `grouped_bar` or `stacked_bar` with the station segments, and `bar` with the monthly sum. This example writes one SVG for each layout.

<<< @/examples/monthly-samples.cpp

Explore the individual collection dates in [Calendar heatmaps](./calendar-heatmaps).

## Plot two measures on separate scales

Series-based charts share the same options in svgplot 2.0. Use a left axis for
repetitions and a right axis for weight. Grouped bars follow the declaration
order of the series and start at zero on each scale. Set `layout: "stacked"`
to stack series that use the same value axis.

The following examples draw the same weekly data as bars and as lines.
Use `dateAxis` in TypeScript or `date_axis` in C++ for calendar days. Bars
use equal slots for the reported weeks, while lines show elapsed time.
Each bar slot has a `.bar-category-region` with `data-category-index`
and `data-category-key`, including dates with explicitly zero totals.

<<< @/examples/cartesian-series.ts

<<< @/examples/cartesian-series.cpp


### Plot signed values and fixed percentage ranges

All bar layouts accept negative values. A stack accumulates gains and losses
separately from zero. Automatically scaled dual-axis bars share a zero
baseline while retaining separate units. Authored domains must include zero.
If you set exact left and right ranges that put zero at different positions,
each series follows its own scale.

With named series, set `axes.left.domain` or `axes.right.domain` to give an
exact value range. Values and stack segments that cross a boundary are clipped
there. A segment wholly outside the range is omitted, and labels and tooltips
retain the recorded value. An owned numeric or date bottom domain keeps only
the categories in range, spaced as discrete slots. An explicit category list
can reserve missing slots.


## Horizontal bars and axis aliases

In 2.1, set `orientation: "horizontal"` in TypeScript or call
`.orientation(BarOrientation::Horizontal)` in C++. The first category appears
at the top. Orientation works with single-series, grouped and stacked bars.
A horizontal stack accumulates negative values to the left of zero and
positive values to the right.

| Axis role | Vertical bars and lines | Horizontal bars |
| --- | --- | --- |
| `key` | Bottom | Left |
| `value` | Left | Bottom |
| `secondaryValue` (C++ `secondary_value`) | Right | Top |

C++ callers can keep using `ChartOptions` with physical side names.
Use `CartesianChartOptions` to mix physical sides and axis roles. It records
which settings you supplied, including an explicit default. For a date key,
set `options.axes.key.type = svgplot::BottomAxisType::Date`. If you store
a pointer to an overloaded C++ render function, specify its signature. For
example, `svgplot::Chart (svgplot::BarChart::*draw)(svgplot::ChartOptions) const = &svgplot::BarChart::render;` selects the original overload.

Use a side when a label belongs at a particular edge. Use a role when it
should follow the data as the chart changes orientation. In this example,
`bottom.ticks` and `value.label` configure the same horizontal scale.

```ts
await barChart(host, {
    orientation: "horizontal",
    axes: { bottom: { ticks: 4 }, value: { label: "Seconds" } },
    series: [{ label: "Duration", data: [["Build", 18], ["Test", 27]] }],
});
```

```cpp
svgplot::CartesianChartOptions options;
options.axes.bottom.ticks = 4;
options.axes.value.label = "Seconds";
svgplot::BarChart()
    .orientation(svgplot::BarOrientation::Horizontal)
    .series("Duration", {{"Build", 18}, {"Test", 27}})
    .render(options).save("duration.svg");
```

Settings merge property by property before defaults are applied. If both
selectors explicitly set the same property, their values must agree.
For example, `bottom.ticks = 4` and `value.ticks = 5` produce an error on a
horizontal chart. On a vertical chart those settings belong to different axes.
Assign a series to the secondary scale with `valueAxis: "secondary"`
or `svgplot::CartesianSeriesStyle{.value_axis = svgplot::ValueAxis::Secondary}`.

[Compare server-side SVG renderers](./performance#server-side-svg-export)
