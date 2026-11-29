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
