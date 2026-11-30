import assert from "node:assert/strict";
import { mkdir, readFile, writeFile } from "node:fs/promises";
import { chromium } from "@playwright/test";
import { pointCounts, serverRows } from "./server-summary.mjs";

const { samples } = JSON.parse(await readFile(new URL("./server.json", import.meta.url)));
const modules = new URL("../../out/wasm-line/embedded/", import.meta.url);
const output = new URL("../public/server-benchmarks/", import.meta.url);
await mkdir(output, { recursive: true });

const browser = await chromium.launch();
try {
    const page = await browser.newPage();
    await page.route("http://benchmark.test/**", async route => {
        const path = new URL(route.request().url()).pathname;
        if (path === "/") {
            return route.fulfill({ contentType: "text/html", body: "<main></main>" });
        }
        if (["/index.js", "/line.js", "/line-engine.mjs"].includes(path)) {
            return route.fulfill({ contentType: "text/javascript", body: await readFile(new URL(path.slice(1), modules)) });
        }
        return route.abort();
    });
    await page.goto("http://benchmark.test/");
    for (const size of pointCounts) {
        const rows = serverRows(samples, size);
        const series = (label, metric, divisor = 1) => ({
            label, data: rows.map(row => [row.name, row[metric] / divisor]),
        });
        const charts = [
            { id: "cold", title: "One-shot export", unit: "Milliseconds", series: [series("One-shot", "cold")] },
            { id: "warm", title: "Warm request", unit: "Milliseconds", series: [series("Warm", "warm")] },
            { id: "size", title: "SVG size", unit: "Kilobytes", series: [series("Raw SVG", "bytes", 1000), series("Gzip", "gzipBytes", 1000)] },
        ];
        for (const chart of charts) {
            const svg = await page.evaluate(async options => {
                const { barChart } = await import("/index.js");
                // A fresh host also keeps each static SVG independent of prior charts.
                const host = document.createElement("div");
                document.querySelector("main").replaceChildren(host);
                const result = await barChart(host, options);
                return new XMLSerializer().serializeToString(result);
            }, {
                orientation: "horizontal", width: 420, height: chart.series.length > 1 ? 280 : 230,
                title: chart.title, legend: chart.series.length > 1,
                axes: { key: { categories: rows.map(row => row.name) }, value: { label: chart.unit, ticks: 4 } },
                series: chart.series,
            });
            assert.equal((svg.match(/class="bar-category-region"/g) ?? []).length, rows.length);
            await writeFile(new URL(`${size}-${chart.id}.svg`, output), svg.replace(/^[ \t]+$/gm, "") + "\n");
        }
    }
} finally {
    await browser.close();
}
