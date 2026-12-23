import { expect, test } from "@playwright/test";
import path from "node:path";
import { pathToFileURL } from "node:url";

const charts = [
  {
    name: "delivery-box-plots",
    file: "tests/fixtures/delivery.svg",
    width: 940,
    height: 306,
    viewBox: "0.0 0.0 940.0 306.0",
  },
  {
    name: "proportional-marker-areas",
    file: "tests/fixtures/marker-areas.svg",
    width: 689,
    height: 449,
    responsive: true,
    viewBox: "-9.2 -57.6 688.6 448.8",
  },
  {
    name: "nested-grid",
    file: "tests/fixtures/grid.svg",
    width: 742,
    height: 408,
    responsive: true,
    viewBox: "0 0 742.0 408.0",
  },
  {
    name: "multi-series-line-legend-top",
    file: "tests/fixtures/multi_series_line_top.svg",
    width: 754,
    height: 466,
    responsive: true,
    viewBox: "-9.2 -85.6 753.6 466.0",
  },
  {
    name: "multi-series-line-legend-right",
    file: "tests/fixtures/multi_series_line_right.svg",
    width: 840,
    height: 438,
    responsive: true,
    viewBox: "-8.0 -57.6 840.3 438.0",
  },
  {
    name: "multi-series-line-legend-bottom",
    file: "tests/fixtures/multi_series_line_bottom.svg",
    width: 754,
    height: 467,
    responsive: true,
    viewBox: "-9.2 -57.6 753.6 466.8",
  },
  {
    name: "multi-series-line-legend-left",
    file: "tests/fixtures/multi_series_line_left.svg",
    width: 841,
    height: 438,
    responsive: true,
    viewBox: "-96.9 -57.6 841.3 438.0",
  },
  {
    name: "two-band-line-with-dashed-edges",
    file: "tests/fixtures/line_bands.svg",
    width: 634,
    height: 397,
    responsive: true,
    viewBox: "-9.2 -57.6 633.6 396.8",
  },
  {
    name: "volume-chart",
    file: "tests/fixtures/exercise_log_volume.svg",
    width: 744,
    height: 438,
    responsive: true,
    viewBox: "-8.0 -57.6 743.9 438.0",
  },
  {
    name: "dual-axis-weekly-bars",
    file: "tests/fixtures/dual_axis_weekly_bars.svg",
    width: 369,
    height: 389,
    responsive: true,
    viewBox: "-8.0 -57.6 369.1 388.8",
  },
  {
    name: "stacked-bar",
    file: "tests/fixtures/stacked_bar.svg",
    width: 832,
    height: 438,
    responsive: true,
    viewBox: "-8.0 -57.6 831.8 438.0",
  },
  {
    name: "crowded-monthly-bar",
    file: "tests/fixtures/monthly_bar.svg",
    width: 704,
    height: 453,
    responsive: true,
    viewBox: "-8.0 -57.6 703.9 453.3",
  },
  {
    name: "nice-y-axis-bar",
    file: "tests/fixtures/nice_axis_bar.svg",
    width: 704,
    height: 428,
    responsive: true,
    viewBox: "-8.0 -57.6 703.9 428.0",
  },
  {
    name: "attendance-heatmap",
    file: "tests/fixtures/exercise_log_heatmap.svg",
    width: 328,
    height: 193,
    responsive: true,
    viewBox: "-43.9 -57.6 328.4 193.2",
  },
  {
    name: "multi-value-heatmap",
    file: "tests/fixtures/training_multi_heatmap.svg",
    width: 293,
    height: 222,
    responsive: true,
    viewBox: "-56.3 -57.6 293.2 222.0",
  },
  {
    name: "multi-value-heatmap-vertical",
    file: "tests/fixtures/training_multi_heatmap_vertical.svg",
    width: 293,
    height: 293,
    responsive: true,
    viewBox: "-71.5 -57.6 293.2 292.9",
  },
];

for (const chart of charts) {
  test(`${chart.name} visual snapshot`, async ({ page }) => {
    await page.setViewportSize({
      width: chart.width + 40,
      height: chart.height + 40,
    });

    await page.goto(pathToFileURL(path.join(process.cwd(), chart.file)).href);

    const svg = page.locator("svg").first();
    if (chart.responsive) {
      await svg.evaluate((node, width) => {
        node.style.width = `${width}px`;
        node.style.height = "auto";
      }, chart.width);
    }
    await expect(svg).toHaveAttribute("viewBox", chart.viewBox ?? `0 0 ${chart.width} ${chart.height}`);
    await expect(svg).toHaveScreenshot(`${chart.name}.png`);
  });
}

test("horizontal grouped export sizes at phone width", async ({ page }) => {
  await page.setViewportSize({ width: 375, height: 650 });
  const chart = path.join(process.cwd(), "docs/public/server-benchmarks/10000-size.svg");
  await page.goto(pathToFileURL(chart).href);
  const svg = page.locator("svg").first();
  await svg.evaluate(node => { node.style.width = "100%"; node.style.height = "auto"; });
  await expect(svg.locator(".bar-label")).toHaveText(["svgplot-wasm", "ECharts SSR", "D3 + Chromium", "Pygal (CPython)"]);
  await expect(svg.locator("rect.bar")).toHaveCount(8);
  await expect(svg).toHaveScreenshot("horizontal-grouped-mobile.png");
});

test("one-shot export paints its own background in both color schemes", async ({ page }) => {
  await page.setViewportSize({ width: 420, height: 250 });
  const file = path.join(process.cwd(), "docs/public/server-benchmarks/10000-cold.svg");
  await page.goto(pathToFileURL(file).href);
  const svg = page.locator("svg").first();
  const label = svg.locator(".bar-label").first();
  for (const [scheme, background, foreground] of [
    ["light", "rgb(255, 255, 255)", "rgb(17, 24, 39)"],
    ["dark", "rgb(17, 24, 39)", "rgb(249, 250, 251)"],
  ]) {
    await page.emulateMedia({ colorScheme: scheme });
    await expect(svg).toHaveCSS("background-color", background);
    await expect(label).toHaveCSS("fill", foreground);
  }
  await expect(svg).toHaveScreenshot("one-shot-export-dark.png");
});
