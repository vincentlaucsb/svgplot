# Pie and donut charts

Use a pie to show how categories contribute to a total. Set the inner radius to a fraction of the outer radius to draw a donut. Slices follow input order clockwise from twelve o’clock.

## Recorded values

These examples use 120 recorded minutes. Zone 2 contributes 55 minutes, so its slice occupies 55/120 of the circle.

```cpp
#include <svgplot/svgplot.hpp>

int main() {
    svgplot::PieOptions options;
    options.title = "Training time by heart-rate zone";
    svgplot::PieChart chart;
    chart.slice("Zone 1", 20)
         .slices({{"Zone 2", 55}, {"Zone 3", 28}, {"Zone 4", 12}, {"Zone 5", 5}})
         .inner_radius(0.66)
         .center_label("Training time")
         .center_total()
         .center_total_unit("min");
    chart.render(options).save("training.svg");
}
```

```ts
import { pieChart } from "svgplot-wasm";

await pieChart(document.querySelector<HTMLElement>("#chart")!, {
    title: "Training time by heart-rate zone",
    slices: [
        { label: "Zone 1", value: 20 },
        { label: "Zone 2", value: 55 },
        { label: "Zone 3", value: 28 },
        { label: "Zone 4", value: 12 },
        { label: "Zone 5", value: 5 },
    ],
    innerRadius: 0.66,
    centerLabel: "Training time",
    centerTotal: { unit: "min" },
});
```

Each slice accepts an optional color. Zero-valued slices keep their legend entry. Empty and all-zero datasets render an empty state.

## Supplied percentages

When the source provides percentages, call `.value_mode(svgplot::PieValueMode::Percent)` in C++ or pass `valueMode: "percent"` in TypeScript. A value of 55 means 55%. A populated chart with a positive total must add up to 100 within floating-point tolerance. Rounded shares such as 33, 33, and 33 can be plotted in the default proportional mode when the intent is to distribute the full circle among them.
