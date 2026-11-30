import { expect, test, type Page } from "@playwright/test";
import { readFile } from "node:fs/promises";

async function expectExampleSource(page: Page, example: string) {
    for (const ext of ["ts", "cpp"]) {
        const source = await readFile(new URL(`../examples/${example}.${ext}`, import.meta.url), "utf8");
        const displayed = await page.locator(`.language-${ext} pre code`).first().textContent();
        expect(displayed?.trim()).toBe(source.replaceAll("\r\n", "\n").trim());
    }
}

test("the guides show their running source and redraw the mounted chart", async ({ page }) => {
    const errors: string[] = [];
    page.on("pageerror", error => errors.push(error.message));
    const wasm = page.waitForResponse(response => new URL(response.url()).pathname.endsWith(".wasm"));
    await page.goto("./");
    const response = await wasm;
    expect(new URL(response.url()).pathname).toMatch(/^\/svgplot\/assets\//);
    expect(response.ok()).toBe(true);
    await expect(page.locator(".chart-host .line-marker")).toHaveCount(5);
    const archive = await page.getByRole("link", { name: /download the svgplot npm tarball/i }).getAttribute("href");
    const download = await page.request.get(archive!);
    expect(download.ok()).toBe(true);
    expect((await download.body()).equals(await readFile(new URL("../public/svgplot.tgz", import.meta.url)))).toBe(true);

    await page.locator(".VPSidebar").getByRole("link", { name: "Line charts" }).click();
    await expect(page.getByRole("heading", { level: 1 })).toHaveText("Line charts");
    const chart = page.locator(".chart-host");
    await expect(chart.locator(".line-series")).toHaveCount(2);
    await expect(chart.locator(".line-marker")).toHaveCount(10);
    await expectExampleSource(page, "station-readings");
    const original = await chart.evaluateHandle(el => ({
        nodes: [...el.querySelectorAll("*")],
        paths: [...el.querySelectorAll(".line-series")].map(path => path.getAttribute("d")),
    }));
    const button = page.getByRole("button", { name: "Update readings" });
    await button.click();
    await expect(button).toHaveAttribute("aria-pressed", "true");
    expect(await chart.evaluate((el, old) => {
        const nodes = [...el.querySelectorAll("*")];
        return nodes.length === old.nodes.length && nodes.every((node, i) => node === old.nodes[i]) &&
            [...el.querySelectorAll(".line-series")].every((path, i) => path.getAttribute("d") !== old.paths[i]);
    }, original)).toBe(true);
    await button.click();
    await expect(button).toHaveAttribute("aria-pressed", "false");
    expect(await chart.evaluate((el, old) => [...el.querySelectorAll(".line-series")]
        .every((path, i) => path.getAttribute("d") === old.paths[i]), original)).toBe(true);
    expect(errors).toEqual([]);
});

test("the live example fits a phone and works after a direct visit", async ({ page }) => {
    await page.setViewportSize({ width: 375, height: 812 });
    await page.goto("line-charts.html");
    const button = page.getByRole("button", { name: "Update readings" });
    await button.click();
    await expect(button).toHaveAttribute("aria-pressed", "true");
    expect(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth)).toBe(true);
});

test("server export graphs and tables use the same samples at each size", async ({ page, context }) => {
    await page.setViewportSize({ width: 375, height: 812 });
    await page.goto("performance.html");
    const table = page.getByRole("table", { name: "Server-side SVG export medians" });
    const names = ["svgplot-wasm", "ECharts SSR", "D3 + Chromium", "Pygal (CPython)"];
    const engines = ["svgplot", "echarts", "d3", "pygal"];
    const href = await page.getByRole("link", { name: "Download the server samples." }).getAttribute("href");
    const response = await page.request.get(href!);
    expect(response.ok()).toBe(true);
    const recorded = await response.json();
    expect(recorded.samples).toHaveLength(420);

    const image = await context.newPage();
    for (const size of [100, 1000, 10000]) {
        await page.getByLabel("Points per line").selectOption(String(size));
        await expect(table.getByRole("rowheader")).toHaveText(names);
        const values = engines.map(engine => {
            const group = recorded.samples.filter(s => s.engine === engine && s.size === size);
            expect(group).toHaveLength(35);
            expect(group.every(s => s.gzipBytes > 0 && s.gzipBytes < s.bytes)).toBe(true);
            const median = (numbers: number[]) => {
                numbers.sort((a, b) => a - b);
                return (numbers[Math.floor((numbers.length - 1) / 2)] + numbers[Math.floor(numbers.length / 2)]) / 2;
            };
            return [
                median(group.filter(s => !s.request).map(s => s.ms)),
                median(group.filter(s => s.request).map(s => s.ms)),
                median(group.map(s => s.bytes)), median(group.map(s => s.gzipBytes)),
            ];
        });
        for (const [i, row] of values.entries()) {
            await expect(table.getByRole("row").nth(i + 1).getByRole("cell")).toHaveText([
                row[0].toFixed(2), row[1].toFixed(2), row[2].toLocaleString("en-US"), row[3].toLocaleString("en-US"),
            ]);
        }
        const graphs = page.locator(".server-graphs img");
        await expect(graphs).toHaveCount(3);
        for (const [i, id] of ["cold", "warm", "size"].entries()) {
            const src = await graphs.nth(i).getAttribute("src");
            expect(src).toContain(`/${size}-${id}.svg`);
            await image.goto(src!);
            const slots = image.locator(".bar-category-region");
            await expect(slots).toHaveCount(4);
            const ys = await slots.evaluateAll(nodes => nodes.map(el => Number(el.getAttribute("y"))));
            expect(ys.every((y, j) => !j || y > ys[j - 1])).toBe(true);
            for (const [j, name] of names.entries()) {
                expect(await image.locator("text").allTextContents()).toContain(name);
                const titles = await image.locator(`rect.bar[data-category-index="${j}"] title`).allTextContents();
                const expected = id === "size" ? values[j].slice(2).map(v => v / 1000) : [values[j][i]];
                expect(titles).toHaveLength(expected.length);
                for (const [k, title] of titles.entries()) {
                    expect(Number(title.split(" ").at(-1))).toBeCloseTo(expected[k], 2);
                }
            }
        }
    }
    await image.close();
    expect(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth)).toBe(true);
    const source = await readFile(new URL("../../wasm/bench/ssr/echarts.mjs", import.meta.url), "utf8");
    const displayed = await page.locator("pre code").filter({ hasText: "chart.renderToSVGString()" }).textContent();
    expect(displayed?.trim()).toBe(source.replaceAll("\r\n", "\n").trim());
    await expect(page.locator("pre code").filter({ hasText: "def render_line(points):" })).toContainText("chart.render()");
});

test("performance graphs separate first render and warm redraw for every comparison", async ({ page }) => {
    const recorded = JSON.parse(await readFile(new URL("../benchmarks/recorded.json", import.meta.url), "utf8"));
    const engines = ["svgplot", "echarts", "plotly", "d3"];
    await page.goto("performance.html");
    const first = page.getByRole("table", { name: "First render in milliseconds" });
    const warm = page.getByRole("table", { name: "Warm redraw in milliseconds" });
    const figures = page.locator("figure.benchmark-chart");
    await expect(figures).toHaveCount(2);
    for (const [view, rows] of [
        ["10,000 marks", [
            ["One line", "labeled", "line", 10000],
            ["Four lines", "multiline-updates", "multi-line", 10000],
            ["Simple bars", "bar-updates", "bar", 10000],
            ["Grouped bars", "segment-updates", "grouped", 10000],
            ["Stacked bars", "segment-updates", "stacked", 10000],
        ]],
        ...(["Line by size", "Bar by size"] as const).map(view => [
            view, [100, 1000, 10000].map(count => [
                count.toLocaleString("en-US"), "labeled", view === "Line by size" ? "line" : "bar", count,
            ]),
        ] as const),
    ] as const) {
        if (view !== "10,000 marks") await page.setViewportSize({ width: 375, height: 812 });
        await page.getByLabel("Compare", { exact: true }).selectOption(view);
        for (const figure of await figures.all()) {
            await expect(figure.locator("rect.bar-grouped")).toHaveCount(rows.length * engines.length);
            await expect(figure.locator(".bar-label")).toHaveText(rows.map(([label]) => String(label)));
            await expect(figure.locator(".legend-label")).toHaveText(["svgplot", "ECharts", "Plotly", "D3"]);
        }
        for (const [label, suite, kind, count] of rows) {
            const { series } = recorded.workloads.find(workload =>
                workload.suite === suite && workload.kind === kind && workload.count === count);
            for (const [table, isFirst] of [[first, true], [warm, false]] as const) {
                const medians = engines.map(engine => {
                    const rounds = series[engine] as number[][];
                    expect(rounds).toHaveLength(7);
                    expect(rounds.every(round => round.length === 5 && round.every(sample => sample > 0))).toBe(true);
                    const samples = rounds.flatMap(round => isFirst ? round.slice(0, 1) : round.slice(1)).sort((a, b) => a - b);
                    return ((samples[Math.floor(samples.length / 2)] + samples[Math.ceil(samples.length / 2) - 1]) / 2).toFixed(2);
                });
                const row = table.getByRole("row").filter({ has: page.getByRole("rowheader", { name: String(label), exact: true }) });
                await expect(row.getByRole("cell")).toHaveText(medians);
            }
        }
    }
    expect(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth)).toBe(true);
    const url = await page.getByRole("link", { name: /Download the recorded timing samples/ }).getAttribute("href");
    const download = await page.request.get(url!);
    expect(download.ok()).toBe(true);
    expect(await download.json()).toEqual(recorded);
});

for (const width of [1280, 375]) {
    test(`bar layouts and calendar views work at ${width}px`, async ({ page }) => {
        await page.setViewportSize({ width, height: 820 });
        await page.goto("bar-charts.html");
        const chart = page.locator(".chart-host");
        await expect(chart.locator("rect.bar-grouped")).toHaveCount(6);
        await expectExampleSource(page, "monthly-samples");
        await page.getByRole("button", { name: "Stacked", exact: true }).click();
        await expect(chart.locator("rect.bar-segment")).toHaveCount(6);
        await expect(chart.locator(".legend-label")).toHaveText(["Upstream", "Downstream"]);
        await page.getByRole("button", { name: "Total", exact: true }).click();
        await expect(chart.locator("rect.bar")).toHaveCount(3);
        await expect(chart.locator(".bar-label")).toHaveText(["Jan", "Feb", "Mar"]);
        await page.getByRole("button", { name: "Grouped", exact: true }).click();
        await expect(chart.locator("rect.bar-grouped")).toHaveCount(6);
        expect(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth)).toBe(true);

        await page.locator("article, .vp-doc").getByRole("link", { name: "Calendar heatmaps", exact: true }).first().click();
        await expect(page.getByRole("heading", { level: 1 })).toHaveText("Calendar heatmaps");
        const jan20 = chart.locator("rect > title").filter({ hasText: "2026-01-20" });
        await expect(jan20).toHaveText("2026-01-20: 3");
        await expectExampleSource(page, "sampling-calendar");
        await page.getByRole("button", { name: "Station", exact: true }).click();
        await expect(jan20).toHaveText("2026-01-20: Upstream + Downstream");
        await expect(chart.locator("rect.heatmap-cell-multi-value")).toHaveCount(4);
        await expect(chart.locator(".legend-label")).toHaveText(["Upstream", "Downstream"]);
        await page.getByRole("button", { name: "Sample count", exact: true }).click();
        await expect(jan20).toHaveText("2026-01-20: 3");
        expect(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth)).toBe(true);
    });
}
