# svgplot

Draw SVG line charts, bars, pies, donuts, and calendar heatmaps in the browser. The package includes TypeScript declarations and a prebuilt WebAssembly renderer.

```sh
npm install svgplot-wasm
```

Each [GitHub release](https://github.com/vincentlaucsb/svgplot/releases)
includes an installable browser tarball and its SHA-256 checksum.

Given a page with `<div id="temperature"></div>`, this module draws two lines on shared axes.

```ts
import { lineChart, type MultiLineOptions } from "svgplot-wasm";

const readings: MultiLineOptions = {
    title: "Temperature by station",
    xLabel: "Hour",
    yLabel: "°C",
    series: [
        { label: "East", data: [[8, 14], [12, 19], [16, 17]] },
        { label: "West", data: [[8, 12], [12, 16], [16, 15]] },
    ],
};

await lineChart("#temperature", readings);
```

Call `lineChart` again with the same container to update its paths and markers. Each call resolves to the live SVG element. Import `barChart` for simple, grouped or stacked bars and `heatmapChart` for calendar heatmaps.

Use `pieChart` with ordered slices. Set `innerRadius` to draw a donut.

```ts
import { pieChart } from "svgplot-wasm";

await pieChart("#zones", {
    slices: [{ label: "Zone 1", value: 20 }, { label: "Zone 2", value: 40 }],
    innerRadius: 0.65,
    centerTotal: { unit: "min" },
});
```

See the [pie and donut guide](https://vincentlaucsb.github.io/svgplot/pie-charts.html) for percentage inputs and the equivalent C++ API.

The default entry point loads its WASM binary on the first chart call. For
an offline host, import the same chart functions from `svgplot-wasm/embedded`.
Bundlers can include that entry point in a CommonJS bundle. It initializes
from inline WASM bytes and requires no network access.

```ts
import { lineChart } from "svgplot-wasm/embedded";

await lineChart("#temperature", {
    data: [[8, 14], [12, 19], [16, 17]],
    bands: [{ label: "Expected range", ranges: [[10, 18], [14, 23], [12, 21]], dashedEdges: true }],
});
```

Use one entry point consistently to share an initialized renderer within your
app. In a Vite app, import from `svgplot-wasm` and set Vite's `base` to your deployment path. The production build emits the binary with the other assets. Your static server should serve `.wasm` files as `application/wasm`.

To configure the default entry point, call `initializeSvgplot({ wasmBinary })` with a `Uint8Array` before drawing, or pass `{ wasmUrl }` to override the browser URL. The `svgplot-wasm/line-engine.wasm` export lets a bundler include the binary locally. The renderer's JavaScript glue does not require `unsafe-eval`. Browser policies can permit WebAssembly with `wasm-unsafe-eval`. Mounted SVG includes embedded styles, which are subject to the host's style policy.

[Chart types, options and examples](https://github.com/vincentlaucsb/svgplot/blob/HEAD/wasm/README.md)
