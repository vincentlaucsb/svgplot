<script setup>
import { ref } from 'vue'
import BenchmarkPhase from './.vitepress/theme/BenchmarkPhase.vue'
import { environment, timings } from './benchmarks/timings'
import samplesUrl from './benchmarks/recorded.json?url&no-inline'

const comparison = ref('10,000 marks')
const denseWarm = timings('10,000 marks', 'warm')
const warmTimes = workload => denseWarm.find(row => row.label === workload).segments
  .map(({ label, value }) => `${label} ${value.toFixed(2)} ms`).join(', ')
</script>

# Performance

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

- **Environment.** Chromium {{ environment.browser }} on Windows x64 with an Intel Core i5-12400. All suites used the same svgplot 2.0.0 candidate build. ECharts {{ environment.versions.echarts }} used its SVG renderer, Plotly.js Basic {{ environment.versions.plotly }} used SVG traces, and D3.js {{ environment.versions.d3 }} used the full minified distribution and a benchmark-specific SVG adapter.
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
