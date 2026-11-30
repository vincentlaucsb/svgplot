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
