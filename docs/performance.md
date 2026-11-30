<script setup>
import { ref } from 'vue'
import BenchmarkPhase from './.vitepress/theme/BenchmarkPhase.vue'
import { environment, timings } from './benchmarks/timings'
import samplesUrl from './benchmarks/recorded.json?url&no-inline'

import server from './benchmarks/server.json'
import serverSamplesUrl from './benchmarks/server.json?url&no-inline'

function median(values) {
  const sorted = values.slice().sort((a, b) => a - b)
  const middle = Math.floor(sorted.length / 2)
  return (sorted[middle] + sorted[Math.floor((sorted.length - 1) / 2)]) / 2
}

const serverRows = [100, 1000, 10000].flatMap(size =>
  Object.entries({ svgplot: 'svgplot-wasm', echarts: 'ECharts SSR', d3: 'D3 + Chromium' }).map(([engine, name]) => {
    const samples = server.samples.filter(sample => sample.size === size && sample.engine === engine)
    return {
      size, name,
      cold: median(samples.filter(s => s.request === 0).map(s => s.ms)),
      warm: median(samples.filter(s => s.request > 0).map(s => s.ms)),
      bytes: median(samples.map(s => s.bytes)),
      gzipBytes: median(samples.map(s => s.gzipBytes)),
    }
  })
)

const comparison = ref('10,000 marks')
const denseWarm = timings('10,000 marks', 'warm')
const warmTimes = workload => denseWarm.find(row => row.label === workload).segments
  .map(({ label, value }) => `${label} ${value.toFixed(2)} ms`).join(', ')
</script>

# Performance

## Server-side SVG export

How long does it take to turn point data into a standalone SVG? Each renderer draws the same line with one marker per point, a 620 × 300 plot area, and five labeled ticks on each axis.

<table aria-label="Server-side SVG export medians">
  <thead><tr><th>Points</th><th>Renderer</th><th>One-shot (ms)</th><th>Warm (ms)</th><th>Raw SVG (bytes)</th><th>Gzip (bytes)</th></tr></thead>
  <tbody><tr v-for="row in serverRows" :key="row.size + row.name">
    <td>{{ row.size.toLocaleString('en-US') }}</td><th scope="row">{{ row.name }}</th>
    <td>{{ row.cold.toFixed(2) }}</td><td>{{ row.warm.toFixed(2) }}</td><td>{{ row.bytes.toLocaleString('en-US') }}</td>
    <td>{{ row.gzipBytes.toLocaleString('en-US') }}</td>
  </tr></tbody>
</table>

**One-shot export** starts before Node launches a fresh worker and ends when the calling process receives the SVG. This includes module loading, WASM initialization or Chromium startup, input conversion, serialization and transfer. **Warm request** uses the same worker with new data. D3 reuses the browser and page, svgplot reuses the WASM instance, and ECharts retains its loaded library. Each request builds a complete chart. The cold timings reflect the module entry points used here, including the full ECharts ES module in Node and the D3 distribution loaded into Chromium.

Seven rounds rotate renderer order for each size. Each row reports medians from seven one-shot exports, 28 warm exports and 35 exports for each size column. Raw SVG counts UTF-8 bytes. Gzip counts the same bytes compressed at level 6 after the render timer stops. The runner generates input before timing and verifies marker counts and tick labels after delivery. Measurements used {{ server.environment.cpu }}, {{ server.environment.os }} {{ server.environment.arch }}, Node {{ server.environment.node }}, svgplot {{ server.environment.svgplot }}, ECharts {{ server.environment.echarts }}, D3 {{ server.environment.d3 }} and Chromium {{ server.environment.chromium }}. <a :href="serverSamplesUrl" download="server-svg-samples.json">Download the server samples.</a>

### Render an SVG with ECharts in Node

The benchmark calls this function directly. Supply an array of numeric `[x, y]` pairs to export a line with the benchmark's fixed axis limits.

<<< ../wasm/bench/ssr/echarts.mjs

To reproduce the server comparison, install the dependencies and Chromium, build the WASM module, and run the benchmark. The command writes `docs/benchmarks/server.json`.

```sh
npm ci
npx playwright install chromium
npm run build:wasm
npm run bench:ssr
```

## Browser rendering

How long does a chart take to appear, and how quickly can it redraw when the data changes? These charts compare svgplot, Apache ECharts, Plotly.js Basic, and D3.js rendering the same labeled SVG workloads.

<div class="benchmark-picker">
  <label for="benchmark-comparison">Compare</label>
  <select id="benchmark-comparison" v-model="comparison">
    <option>10,000 marks</option>
    <option>Line by size</option>
    <option>Bar by size</option>
  </select>
</div>

<p v-if="comparison === '10,000 marks'">Each workload has 10,000 visible markers or bar segments. The four-line, grouped-bar, and stacked-bar cases split them evenly across four series. The simple-bar row uses a dedicated run. The size sweep repeats that workload alongside the smaller sizes.</p>
<p v-else-if="comparison === 'Line by size'">One line, with a marker at every point. The three sizes come from the same labeled benchmark suite. Svgplot updated the existing path and markers on warm draws.</p>
<p v-else>One bar per category, with five visible category labels. Svgplot updated the existing rectangles on warm draws.</p>

## First render

Median milliseconds from loading the library in a fresh browser process through the frame checkpoint after the first draw. Shorter bars are faster.

<BenchmarkPhase :comparison="comparison" phase="first" />

## Warm redraw

Median milliseconds to update an existing chart and reach the same frame checkpoint. The signal changes while the axis bounds stay fixed. Each graph scales its own millisecond axis.

<BenchmarkPhase :comparison="comparison" phase="warm" />

## Reading the results

The median warm redraw for four lines of 2,500 points each was **{{ warmTimes('Four lines') }}**. For 10,000 stacked segments, it was **{{ warmTimes('Stacked bars') }}**. The checkpoint includes browser rendering opportunities and frame scheduling.

## How we measured

- **Environment.** Chromium {{ environment.browser }} on Windows x64 with an Intel Core i5-12400. The browser samples were recorded on the svgplot 2.0.0 candidate before the fractional tick-label update. The server samples above use the updated build. ECharts {{ environment.versions.echarts }} used its SVG renderer, Plotly.js Basic {{ environment.versions.plotly }} used SVG traces, and D3.js {{ environment.versions.d3 }} used the full minified distribution and a benchmark-specific SVG adapter.
- **Chart settings.** Each chart occupied 960 × 460 CSS pixels and displayed a title, both axis titles, and five labels on each axis. Lines drew every point with a marker. Four-series charts included a legend. Bars targeted the same fraction of category spacing across renderers. SVG coordinate rounding can narrow or close gaps between subpixel bars. Animations were disabled.
- **Sampling.** Seven rounds rotated renderer order. Each renderer and workload started a fresh Chromium process per round and performed one first render and four warm updates. Each table cell is the median of seven first renders or 28 warm redraws.
- **Timing.** The benchmark prepared the signal before starting the timer. Timings include conversion to the library’s input format and end at the second animation-frame callback after the draw completes. First renders include loading gzip-compressed bundles over loopback, including both D3 and its chart adapter. The runner checks rendered marks, labels, and sampled geometry outside timing and saves screenshots and SVG exports of the final redraw.
- **Updates.** The x positions, axis bounds, labels, and legend stayed fixed. Svgplot updated its existing SVG on redraw. The D3 adapter kept the axes and legend and used data joins to update marks in place. ECharts updated series data with `setOption`, and Plotly used `react`. This comparison measures each approach on fixed-layout redraws.

<a :href="samplesUrl" download="svgplot-benchmark-samples.json">Download the recorded timing samples (JSON)</a>. Each row contains one first render followed by four warm redraws from the same browser process. The download also records SHA-256 hashes and compressed sizes for the benchmark assets.

To repeat the workloads from the repository root, build the browser renderer and run the corresponding suites.

```sh
npm ci
npm run build:wasm
npx playwright install chromium
npm run bench:labeled
npm run bench:multiline-updates
npm run bench:bar-updates
npm run bench:segment-updates
node docs/benchmarks/capture.mjs
```
