<script setup>
import ChartExample from './.vitepress/theme/ChartExample.vue'
</script>

# Line charts

Compare water temperatures recorded upstream and downstream. The two series share axes, and their labels become legend entries.

<ChartExample interactive />

## Draw and update in TypeScript

At noon the upstream reading changes from **17 °C to 15 °C**, and the downstream reading from **16 °C to 19 °C**. The other readings stay fixed. The button calls `lineChart` on the original container, so the chart keeps both paths and moves their markers in place.

This is the TypeScript module running the example above.

<<< @/examples/station-readings.ts

To run it in your app, give the module a container and a button.

```html
<div id="readings"></div>
<button id="update" type="button">Update readings</button>
```

```ts
import { mountReadings } from "./station-readings";

await mountReadings(
    document.querySelector<HTMLDivElement>("#readings")!,
    document.querySelector<HTMLButtonElement>("#update")!,
);
```

## Render the same chart in C++

Add each station with `series()`, using the same coordinates, colors, and axis titles as the browser example. This program writes both states. Open `river.svg` for the original survey and `river-revised.svg` for the corrected readings.

<<< @/examples/station-readings.cpp

## Add range bands

With svgplot 1.1 or later, supply a low and high value for each center point, in the same order. Bands
share the center points' x coordinates. The chart includes their endpoints when
setting its y-axis scale and choosing automatic ticks. Each band can include a
label and color. The color defaults to the center series color. List broader
or lighter bands first to draw them below the others. The chart draws the
center lines and markers above every band.

```ts
import { lineChart } from "svgplot-wasm";

await lineChart("#readings", {
    data: [[8, 14], [12, 19], [16, 17]],
    bands: [
        { label: "Expected range", ranges: [[10, 18], [14, 23], [12, 21]], color: "#38bdf8" },
        { label: "Typical range", ranges: [[12, 16], [19, 19], [15, 19]], color: "#2563eb", dashedEdges: true },
    ],
});
```

For multiple lines, put the same `bands` field on each applicable `series` item.
Each endpoint must be finite, and a low can equal its high. Use `dashedEdges`
to show boundaries, including where a range collapses along a segment. Band
labels appear in the legend. Set `legend: false` to hide it.

```cpp
#include <svgplot/svgplot.hpp>
#include <iostream>

int main() {
    const svgplot::Series readings{
        "Readings", {{8, 14}, {12, 19}, {16, 17}}, "", {
            {"Expected range", {{10, 18}, {14, 23}, {12, 21}}, "#38bdf8"},
            {"Typical range", {{12, 16}, {19, 19}, {15, 19}}, "#2563eb", true},
        },
    };
    std::cout << svgplot::LineChart().series(readings).render().str();
}
```

## Share series and axes with bar charts

[The paired examples](./bar-charts.md#plot-two-measures-on-separate-scales)
use the same observations, series styles, and axes in both chart types.

Choose a numeric, categorical, or date bottom axis. Numeric and date line
charts preserve the order of points in an array and sort observations from
a mapping. Categorical charts use explicit `axes.bottom.categories`
when supplied. Otherwise, they start with tuple keys in first-seen order,
then append keys found only in mappings in sorted order. Explicit categories
can include empty slots. Observations must use a known category.

With two value axes, svgplot computes each scale independently and aligns the
tick positions. The left axis tick count takes precedence when both are set.
An axis uses its first series color unless you give the axis an explicit
color. Series default to the left axis.

Use `formatDate("2026-11-23")` in TypeScript or
`format_date_label(date(2026, 11, 23))` in C++ for the compact label
`Nov 23`. Calendar dates are independent of the browser's time zone.


### Set an exact axis domain and format

Set `axes.bottom.domain` or a value axis's `domain` to control its visible
range. C++ uses `Bounds` for numeric values and `DateBounds` for calendar days.
TypeScript uses pairs of numbers or ISO date-only strings. The bounds must be
finite, strictly increasing, and match the axis type. Categorical positions
use `categories`.

An explicit bottom domain takes precedence over the legacy `xDomain`.
Legacy `xTickLabels` still supply custom labels, with positions filtered to
the new visible range when an axis-owned domain is present. Legacy `xDomain`
used alone keeps its previous behavior.

Explicit domains clip lines, bands, and markers to the plot. Points outside
the range still determine where connecting segments cross its boundary.
Use `format: "percent"` or `TickFormat::Percent` to display 42 as **42%**.
Date axes display compact labels by default (`format: "date"` /
`TickFormat::Date`). Use `"iso-date"` / `TickFormat::IsoDate` for ISO labels.
