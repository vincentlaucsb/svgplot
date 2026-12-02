import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import { chromium } from "@playwright/test";

const assets = new Map();
for (const name of ["charts.js", "line.js", "line-engine.mjs", "line-engine.wasm"]) {
    assets.set("/" + name, await readFile(new URL("../../out/wasm-line/" + name, import.meta.url)));
}
for (const name of ["trial.mjs", "verify-update.mjs"]) {
    assets.set("/" + name, await readFile(new URL(name, import.meta.url)));
}
const browser = await chromium.launch();
try {
    const page = await browser.newPage({ timezoneId: "America/Phoenix" });
    await page.route("http://svgplot.test/**", route => {
        const { pathname } = new URL(route.request().url());
        if (pathname === "/") return route.fulfill({ contentType: "text/html", body: "<!doctype html><main></main><aside></aside>" });
        if (!assets.has(pathname)) return route.abort();
        return route.fulfill({ contentType: pathname.endsWith(".wasm") ? "application/wasm" : "text/javascript", body: assets.get(pathname) });
    });
    await page.goto("http://svgplot.test/");
    await page.evaluate(async () => (await import("/verify-update.mjs")).verifyUpdates());
    const result = await page.evaluate(async () => {
        const { lineChart, barChart, heatmapChart } = await import("/charts.js");
        const root = document.querySelector("main");
        const data = [[0, 0], [1, 3], [2, 1]];
        const options = { title: "Reading <A&B>", xLabel: "Hour", yLabel: "Value", width: 840, height: 460, xTicks: 3, yTicks: 4 };
        const svg = await lineChart(root, { ...options, data });
        const marker = svg.querySelector(".line-marker");
        const y = el => el.querySelector(".line-series").getAttribute("d");
        const texts = () => [...svg.querySelectorAll("text")].map(el => el.textContent);
        function check(condition, message) { if (!condition) throw new Error(message); }
        check(getComputedStyle(svg).backgroundColor === "rgb(255, 255, 255)", "Mounted chart root did not paint its light background");
        const changed = [[0, -2], [5, 1.2], [20, 2]];
        for (const points of [changed, [[0, -2], [5, 1.6], [20, 2]]]) {
            await lineChart(root, { ...options, data: points });
            const ref = await lineChart(document.createElement("div"), { ...options, data: points });
            check(svg.querySelector(".line-marker") === marker && y(ref) === y(svg) &&
                ref.querySelector(".chart-title").outerHTML === svg.querySelector(".chart-title").outerHTML &&
                ref.getAttribute("viewBox") === svg.getAttribute("viewBox"), "Labeled redraw differs from fresh render");
        }
        check([options.title, "Hour", "Value"].every(label => texts().includes(label)), "Missing chart labels");
        await lineChart(root, { data, title: false, xLabel: false, yLabel: false, width: 540 });
        check(!texts().some(label => [options.title, "Hour", "Value"].includes(label)) && root.firstElementChild === svg, "Old labels remained");
        await lineChart(root, { series: [{ label: "North", data }, { label: "South", data, color: "coral" }], legend: { position: "left", title: "Regions" } });
        check(svg.querySelectorAll(".line-series").length === 2 && texts().includes("South") && texts().includes("Regions"), "Multi-line legend missing");
        await lineChart(root, { series: [{ label: "North", data }, { label: "South", data: [] }] });
        check(svg.querySelectorAll(".line-series").length === 1 && texts().includes("South"), "Empty companion series");
        const segments = [{ label: "One", value: 2, color: "#556677" }, { label: "Two", value: 1 }];
        for (const mode of ["grouped", "stacked"]) {
            await barChart(root, { ...options, mode, data: [{ label: "Week", segments }] });
            check(svg.querySelectorAll(mode === "grouped" ? ".bar-grouped" : ".bar-segment").length === 2 &&
                ["One", "Two", "Week", "Hour", "Value", options.title].every(t => texts().includes(t)), "Bar labels or marks missing");
        }
        await barChart(root, { data: segments, legend: false });
        check(svg.querySelectorAll("rect.bar").length === 2 && !svg.querySelector(".legend-label"), "Simple bars");
        const firstColor = getComputedStyle(svg.querySelector("rect.bar")).fill;
        await barChart("aside", { data: [{ label: "Other", value: 4, color: "red" }] });
        check(firstColor === "rgb(85, 102, 119)" && getComputedStyle(svg.querySelector("rect.bar")).fill === firstColor, "Styles leaked between charts");
        // Compare value-only updates and native layout fallbacks with an independent fresh mount.
        {
            const host = document.createElement("div");
            const render = options => barChart(host, options);
            const normalized = chart => chart.outerHTML.replaceAll(chart.dataset.svgplot, "scope").replace(/>\s+</g, "><");
            const number = (node, attr) => Number(node.getAttribute(attr));
            for (const mode of ["simple", "grouped", "stacked"]) {
                const segments = [{ label: "Gain", value: 5 }, { label: "Loss", value: -3 }];
                const options = { orientation: "horizontal", mode,
                    data: mode === "simple" ? segments : [{ label: "Jan", segments }] };
                const chart = await render(options);
                const [gain, loss] = chart.querySelectorAll("rect.bar");
                check(gain && loss &&
                    Math.abs(number(gain, "x") - number(loss, "x") - number(loss, "width")) < 0.01 &&
                    number(gain, "width") > number(loss, "width"), "Horizontal signed " + mode + " geometry");
                if (mode !== "stacked") check(number(gain, "y") < number(loss, "y"), "Horizontal row order");
                segments[0].value = 9;
                await render(options);
                check(chart.querySelector("rect.bar") === gain &&
                    normalized(chart) === normalized(await barChart(document.createElement("div"), options)),
                    "Horizontal " + mode + " redraw lost its bar or differed from the fresh renderer");
                await render({ ...options, orientation: "vertical" });
                check(chart.querySelector("rect.bar") === gain &&
                    normalized(chart) === normalized(await barChart(document.createElement("div"), { ...options, orientation: "vertical" })),
                    "Bar retained stale geometry after switching orientation");
                host.removeChild(chart);
            }

            const legacy = {
                orientation: "horizontal", xLabel: "Hidden row title",
                axes: { key: { label: false, categories: ["Earlier", "Later"] }, value: { domain: [0, 9] } },
                data: [{ label: "Later", value: 6 }, { label: "Earlier", value: 3 }],
            };
            const legacyChart = await render(legacy);
            const [earlyMark, lateMark] = legacyChart.querySelectorAll("rect.bar");
            const earlyRegion = legacyChart.querySelector('.bar-category-region[data-category-key="Earlier"]');
            check(!legacyChart.textContent.includes("Hidden row title") && number(earlyMark, "width") < number(lateMark, "width"),
                "Legacy horizontal axes lost an explicit hidden label or key order");
            earlyRegion.dataset.selected = "true";
            legacy.axes.key.categories.reverse();
            await render(legacy);
            const [reorderedLate, reorderedEarly] = legacyChart.querySelectorAll("rect.bar");
            check(reorderedEarly === earlyMark && reorderedLate === lateMark &&
                legacyChart.querySelector('.bar-category-region[data-category-key="Earlier"]') === earlyRegion &&
                earlyRegion.dataset.selected === "true", "Legacy key order moved identities to the wrong bar or hit region");
            host.removeChild(legacyChart);

            const axes = {
                left: { categories: ["Second", "First"], appMetadata: true },
                key: { categories: ["Second", "First"], label: "Group" },
                bottom: { domain: [-10, 10] },
                value: { domain: [-10, 10], label: "Count" },
                secondaryValue: { domain: [-100, 100], label: "Weight" },
            };
            const series = [
                { label: "Count", color: "teal", data: { First: 8, Second: 2 } },
                { label: "Weight", color: "purple", data: { First: 0, Second: 30 }, valueAxis: "secondary" },
            ];
            const options = { orientation: "horizontal", series, axes };
            const chart = await render(options);
            const categories = () => [...chart.querySelectorAll(".bar-category-region")];
            const [first, next] = categories();
            check(first.dataset.categoryKey === "Second" && next.dataset.categoryKey === "First" &&
                number(first, "y") < number(next, "y") && number(first, "x") === number(next, "x"),
                "Horizontal category regions do not follow the explicit key order");
            const mark = chart.querySelector('.bar[data-series-index="1"][data-category-index="0"]');
            check(chart.querySelector(".axis-bottom").textContent.includes("Count") &&
                chart.querySelector(".axis-top").textContent.includes("Weight") &&
                number(chart.querySelector('.bar[data-series-index="1"][data-category-index="1"]'), "width") === 0,
                "Horizontal primary or secondary axis and zero marker were not rendered");
            const bottomAxis = chart.querySelector(".axis-bottom");
            const topAxis = chart.querySelector(".axis-top");
            first.dataset.selected = "true";
            const before = number(mark, "width");
            series[1].data.Second = 60;
            series[1].yAxis = "right";
            check(await render(options) === chart && number(mark, "width") > before &&
                chart.querySelector(".axis-bottom") === bottomAxis && chart.querySelector(".axis-top") === topAxis,
                "Horizontal value-only redraw changed an unchanged axis or did not move its mark");
            series.reverse();
            await render(options);
            check(chart.querySelector('.bar[data-series-index="0"][data-category-index="0"]') === mark &&
                categories()[0] === first && first.dataset.selected === "true",
                "Horizontal series reorder lost a mark or category hit target");
            delete first.dataset.selected;
            check(normalized(chart) === normalized(await barChart(document.createElement("div"), options)),
                "Retained horizontal Cartesian marks differ from a fresh renderer");

            const snapshot = chart.outerHTML;
            for (const [conflict, names] of [
                [{ ...options, axes: { ...axes, value: { domain: [-9, 9] } } }, ["axes.bottom.domain", "axes.value.domain"]],
                [{ ...options, axes: { left: { type: "auto" }, key: { type: "category" } } }, ["axes.left.type", "axes.key.type"]],
                [{ ...options, axes: { top: { label: false }, secondaryValue: { label: "Weight" } } }, ["axes.top.label", "axes.secondaryValue.label"]],
                [{ ...options, axes: { left: { tickMode: "integer" } } }, ["axes.left.tickMode"]],
                [{ ...options, axes: { bottom: { type: "category" } } }, ["axes.bottom.type"]],
                [{ ...options, axes: { right: { label: "Weight" } } }, ["axes.right.label"]],
                [{ ...options, series: [{ ...series[0], yAxis: "left" }, series[1]] }, ["yAxis", "valueAxis"]],
                [{ ...options, layout: "stacked" }, []],
            ]) {
                let message;
                try { await render(conflict); } catch (error) { message = error.message; }
                check(message && names.every(name => message.includes(name)) &&
                    chart.outerHTML === snapshot, "Axis conflict or mixed stack mutated the live chart");
            }
        }
        const barHost = document.createElement("div");
        {
            const { dateAxis, formatDate } = await import("/charts.js");
            check(new Date("2026-11-23").getDate() === 22 && formatDate("2026-11-23") === "Nov 23",
                "The compact calendar formatter used the browser's local date");
            let badDate = false;
            try { formatDate("2025-02-29"); } catch { badDate = true; }
            check(badDate, "Invalid calendar date accepted");
            const dualHost = document.body.appendChild(document.createElement("div"));
            const dualLines = document.body.appendChild(document.createElement("div"));
            const weeks = {
                width: 330, height: 300,
                axes: {
                    bottom: dateAxis({ label: "Week starting" }),
                    left: { label: "Reps", ticks: 4, tickMode: "integer" },
                    right: { label: "Weight", ticks: 5 },
                },
                series: [
                    { label: "Reps", data: { "2026-11-02": 40, "2026-11-09": 0, "2026-11-23": 80 } },
                    { label: "Weight", yAxis: "right", color: "#952e49",
                        data: [["2026-11-02", 12000000], ["2026-11-09", 0], ["2026-11-23", 30000000]] },
                ],
            };
            const dual = await barChart(dualHost, weeks);
            const linesDual = await lineChart(dualLines, weeks);
            const positions = axis => [...axis.querySelectorAll(".y-tick")].map(mark => mark.getAttribute("y"));
            const leftAxis = svg => svg.querySelector(".axis-left");
            const rightAxis = svg => svg.querySelector(".axis-right");
            check(JSON.stringify(positions(leftAxis(dual))) === JSON.stringify(positions(rightAxis(dual))),
                "Dual bars have different tick positions");
            check(JSON.stringify(positions(leftAxis(linesDual))) === JSON.stringify(positions(rightAxis(linesDual))),
                "Dual lines have different tick positions");
            const regions = () => Array.from(dual.querySelectorAll(".bar-category-region"));
            const [firstWeek, zeroWeek, lastWeek] = regions();
            const value = (node, key) => Number(node.getAttribute(key));
            check(regions().length === 3 && firstWeek.dataset.categoryKey === "2026-11-02" &&
                zeroWeek.dataset.categoryKey === "2026-11-09" && lastWeek.dataset.categoryKey === "2026-11-23" &&
                Math.abs(value(lastWeek, "x") - 2 * value(zeroWeek, "x") + value(firstWeek, "x")) < 0.01,
                "Bar date slots were not chronological and equally spaced");
            const lineMarks = linesDual.querySelectorAll('.line-marker[data-series-index="0"]');
            check(Math.abs((value(lineMarks[2], "x") - value(lineMarks[1], "x")) /
                (value(lineMarks[1], "x") - value(lineMarks[0], "x")) - 2) < 0.01,
                "Line date axis did not use elapsed days");
            const leftBar = dual.querySelector('.bar-left[data-category-index="0"]');
            const rightBar = dual.querySelector('.bar-right[data-category-index="0"]');
            check(value(leftBar, "x") + value(leftBar, "width") < value(rightBar, "x") &&
                Math.abs(value(leftBar, "y") + value(leftBar, "height") -
                    value(rightBar, "y") - value(rightBar, "height")) < 0.01 &&
                rightAxis(dual).textContent.includes("30M"),
                "Dual grouped bars or compact weight ticks are wrong");
            check(getComputedStyle(rightBar).fill === getComputedStyle(rightAxis(dual).querySelector("text")).fill &&
                getComputedStyle(leftBar).fill === getComputedStyle(leftAxis(dual).querySelector("text")).fill,
                "Value axes did not use series colors");
            check(value(dual.querySelector('.bar-left[data-category-index="1"]'), "height") === 0 &&
                value(dual.querySelector('.bar-right[data-category-index="1"]'), "height") === 0,
                "An explicitly zero week gained visible bars");
            zeroWeek.setAttribute("data-app-selection", "active");
            const leftHeight = leftBar.getAttribute("height");
            const lineLeftPath = linesDual.querySelector('.line-series[data-series-index="0"]');
            const beforeLeft = lineLeftPath.getAttribute("d");
            weeks.series[1].data[2][1] = 49000000000;
            check(await barChart(dualHost, weeks) === dual && await lineChart(dualLines, weeks) === linesDual,
                "Changed value replaced the live chart root");
            check(leftBar === dual.querySelector('.bar-left[data-category-index="0"]') &&
                leftBar.getAttribute("height") === leftHeight &&
                lineLeftPath === linesDual.querySelector('.line-series[data-series-index="0"]') &&
                lineLeftPath.getAttribute("d").split(" ").filter((_, index) => index % 3 === 2).join(",") ===
                    beforeLeft.split(" ").filter((_, index) => index % 3 === 2).join(",") &&
                zeroWeek === regions()[1] && zeroWeek.dataset.appSelection === "active",
                "Right-axis update changed the left scale or replaced a selectable week");
            const normalized = svg => svg.outerHTML.replaceAll(svg.getAttribute("data-svgplot"), "scope").replace(/>\s+</g, "><");
            zeroWeek.removeAttribute("data-app-selection");
            check(normalized(dual) === normalized(await barChart(document.createElement("div"), weeks)),
                "Retained dual bars differ from the fresh renderer");
            check(normalized(linesDual) === normalized(await lineChart(document.createElement("div"), weeks)),
                "Retained dual lines differ from the fresh renderer");
            const snapshot = dual.outerHTML;
            let rejected = false;
            try { await barChart(dualHost, { ...weeks, layout: "stacked" }); } catch { rejected = true; }
            check(rejected && dual.outerHTML === snapshot, "Mixed-axis stack was accepted or changed the live chart");

            const collect = svg => [...svg.querySelectorAll(".bar-label")].map(label => label.textContent);
            const input = { series: [
                { label: "Tuple", data: [["Beta", 1], ["Alpha", 2]] },
                { label: "Map", data: { Delta: 3, Alpha: 4, Charlie: 5 } },
            ] };
            for (const draw of [barChart, lineChart]) {
                const host = document.createElement("div");
                const chart = await draw(host, input);
                check(collect(chart).join() === "Beta,Alpha,Charlie,Delta", "Wrong mixed category order");
                const explicit = { ...input, axes: { bottom: { categories: ["Delta", "Beta", "Blank", "Charlie", "Alpha"] } } };
                check(collect(await draw(host, explicit)).join() === "Delta,Beta,Blank,Charlie,Alpha", "Explicit slots lost");
                let invalid = false;
                try { await draw(host, { ...input, axes: { bottom: { categories: ["Beta", "Alpha"] } } }); }
                catch { invalid = true; }
                check(invalid, "Unknown categorical key accepted");
            }
            const numberAxis = { axes: { bottom: { type: "numeric" } } };
            const orderedLine = await lineChart(document.createElement("div"),
                { ...numberAxis, series: [{ label: "Numbers", data: { "10": 1, "2": 2 } }] });
            const directLine = await lineChart(document.createElement("div"),
                { ...numberAxis, series: [{ label: "Numbers", data: [[2, 2], [10, 1]] }] });
            check(normalized(orderedLine) === normalized(directLine), "Numeric mapping was not ordered by numeric key");
            let ambiguous = false;
            try {
                await lineChart(document.createElement("div"),
                    { ...numberAxis, series: [{ label: "Duplicate", data: { "2": 3, "2.0": 4 } }] });
            } catch { ambiguous = true; }
            check(ambiguous, "Ambiguous numeric mapping keys accepted");
            const offDomain = await lineChart(document.createElement("div"), {
                width: 327.4, height: 269.4, xDomain: [0, 1],
                axes: { left: { label: "Readings" } },
                series: [{ label: "Readings", data: [[0, 1], [1.1, 2]] }],
            });
            const outside = offDomain.querySelectorAll(".line-marker")[1];
            const [viewportLeft, , viewportWidth] = outside.ownerSVGElement.getAttribute("viewBox").split(" ").map(Number);
            check(viewportLeft + viewportWidth + 0.11 >= value(outside, "x") + value(outside, "width"),
                "Measured viewport clips a rounded marker outside the explicit x domain");

            const equivalent = value => ({ series: [{ label: "Numbers", data: value }] });
            const map = await lineChart(document.createElement("div"), equivalent({ "10": 1, "2": 2 }));
            const array = await lineChart(document.createElement("div"), equivalent([[2, 2], [10, 1]]));
            check(normalized(map) === normalized(array), "Equivalent numeric mappings picked different default axes");
            const numericGroup = await barChart(document.createElement("div"), { series: [
                { label: "Array", data: [[1000000, 1]] },
                { label: "Map", data: { 1000000: 2 } },
            ] });
            check(numericGroup.querySelectorAll(".bar-category-region").length === 1,
                "A large numeric key split into differently formatted bar categories");
            const large = await lineChart(document.createElement("div"), {
                axes: { left: { label: "Large", ticks: 3 } }, series: [{ label: "Large", data: [[2, 1e16]] }],
            });
            check(large.querySelectorAll(".line-marker").length === 1, "Large finite singleton disappeared");

            const bandedHost = document.createElement("div");
            const banded = { label: "Readings", data: [[1, 5], [2, 7]], bands: [
                { label: "Wide", ranges: [[1, 10], [1, 10]] },
                { label: "Narrow", ranges: [[3, 7], [4, 8]], dashedEdges: true },
            ] };
            const withBands = await lineChart(bandedHost, { series: [banded] });
            const bandGroups = () => [...withBands.querySelectorAll(".line-band")];
            const [wide, narrowGroup] = bandGroups();
            const edgePath = narrowGroup.lastElementChild;
            const withRight = { ...banded, yAxis: "right" };
            await lineChart(bandedHost, { series: [withRight] });
            check(bandGroups()[0] === wide && bandGroups()[1] === narrowGroup && narrowGroup.lastElementChild === edgePath,
                "Moving a banded series to the right axis replaced its graphics");
            withRight.bands.reverse();
            await lineChart(bandedHost, { series: [withRight] });
            check(bandGroups()[0] === narrowGroup && bandGroups()[1] === wide, "Named bands did not retain identity across reorder");
            await lineChart(bandedHost, { series: [banded] });
            check(bandGroups()[0] === narrowGroup && bandGroups()[1] === wide && narrowGroup.lastElementChild === edgePath,
                "Returning a banded series to the default left axis replaced its graphics");

        }
        const rows = [{ label: "A", value: 4 }, { label: "B", value: 1 }];
        const barOptions = { ...options, height: 459.75, data: rows };
        const bars = await barChart(barHost, barOptions);
        const firstBar = bars.querySelector(".bar");
        const normalizeScope = node => node.outerHTML.replaceAll(node.getAttribute("data-svgplot"), "chart-scope");
        const lineHost = document.createElement("div");
        const north = { label: "North", data: [[0, 0], [3, 3]] };
        const south = { label: "South", data: [[1, 1]], color: "coral" };
        const empty = { label: "Reserve", data: [] };
        const multi = { ...options, series: [north, empty, south] };
        const live = await lineChart(lineHost, multi);
        const paths = () => Array.from(live.querySelectorAll("path.line-series"));
        const [northPath, southPath] = paths();
        const northMarker = northPath.nextElementSibling, southMarker = southPath.nextElementSibling;
        async function redrawLines() {
            check(await lineChart(lineHost, multi) === live, "Replaced multi-series root");
            const ref = await lineChart(document.createElement("div"), multi);
            // Native SVG uses indentation between elements. DOM-inserted markers need none.
            const markup = svg => normalizeScope(svg).replace(/>\s+</g, "><");
            check(markup(live) === markup(ref), "Multi-series SVG differs from fresh native render");
        }
        const axis = live.querySelector(".chart-title");
        south.data[0][1] = 2;
        north.data.splice(1, 0, [1, 2]); // grow a series before another series in paint order
        await redrawLines();
        north.data.splice(1, 1);
        await redrawLines();
        check(live.querySelector(".chart-title") === axis, "Stable line update replaced decorations");
        south.data[0][1] = 1.5; // change auto tick mode without changing global extrema
        await redrawLines();
        south.data.push([6, -2.5]); // change the shared domain
        await redrawLines();
        multi.series = [south, empty, north];
        south.color = "teal";
        multi.legend = { position: "right" };
        await redrawLines();
        check(paths()[0] === southPath && paths()[1] === northPath &&
            southPath.nextElementSibling === southMarker && northPath.nextElementSibling === northMarker,
            "Lost a series path or overlapping marker after layout or series order changed");
        empty.data = [[2, 2]];
        await redrawLines();
        north.data = [];
        await redrawLines();
        check(paths().length === 2 && !live.contains(northPath), "Empty series left stale nodes");
        const beforeInvalid = live.outerHTML;
        empty.data = [[1, NaN]];
        let badLine = false;
        try { await lineChart(lineHost, multi); } catch { badLine = true; }
        check(badLine && live.outerHTML === beforeInvalid, "Invalid line update changed the live chart");
        empty.data = [[2, 1]];
        await barChart(lineHost, { data: rows });
        await redrawLines();
        check(!live.contains(southPath), "Reused a stale series after switching chart types");
        const bandHost = document.createElement("div");
        document.body.append(bandHost);
        const center = [[0, 3], [1, 4], [2, 3]];
        const broad = { label: "Broad", ranges: [[-2, 7], [1, 7], [0, 8]], color: "teal" };
        const narrow = { label: "Narrow", ranges: new Float64Array([2, 4, 4, 4, 2, 5]), dashedEdges: true };
        const bandOptions = { ...options, data: center, bands: [broad, narrow] };
        const bandSvg = await lineChart(bandHost, { ...options, data: center });
        const centerPath = bandSvg.querySelector(".line-series");
        const centerMarker = bandSvg.querySelector(".line-marker");
        const bandMarkup = svg => normalizeScope(svg).replace(/>\s+</g, "><");
        async function redrawBands(spec = bandOptions) {
            check(await lineChart(bandHost, spec) === bandSvg, "Replaced the root on band redraw");
            const fresh = await lineChart(document.createElement("div"), spec);
            check(bandMarkup(bandSvg) === bandMarkup(fresh), "Band redraw differs from a fresh render");
        }
        await redrawBands();
        const groups = () => [...bandSvg.querySelectorAll("g.line-band")];
        const [wideNode, narrowNode] = groups();
        const edge = narrowNode.lastElementChild;
        const fill = wideNode.firstElementChild;
        const firstTick = bandSvg.querySelector(".y-tick");
        const firstPath = fill.getAttribute("d");
        check(bandSvg.querySelector(".line-series") === centerPath &&
            bandSvg.querySelector(".line-marker") === centerMarker &&
            bandSvg.querySelectorAll(".line-marker").length === center.length &&
            narrowNode.nextElementSibling === centerPath &&
            getComputedStyle(fill).fill === "rgb(0, 128, 128)" &&
            getComputedStyle(fill).pointerEvents === "none" &&
            edge.getAttribute("stroke-dasharray") === "5 4",
        "Band paint order, color, marker count or edge style is wrong");
        broad.ranges[1][0] = 2;
        narrow.ranges[2] = 3;
        await redrawBands();
        check(groups()[0] === wideNode && wideNode.firstElementChild === fill && groups()[1] === narrowNode &&
            narrowNode.lastElementChild === edge && bandSvg.querySelector(".y-tick") === firstTick &&
            fill.getAttribute("d") !== firstPath, "Stable band update replaced nodes or skipped geometry");
        broad.ranges[1][0] = 2.25; // Auto tick mode changes even with fixed extrema.
        await redrawBands();
        check(bandSvg.querySelector(".y-tick") !== firstTick && groups()[0] === wideNode,
            "Band-only tick mode change did not rebuild axes and preserve the band");
        broad.ranges[0][0] = -20;
        await redrawBands();
        narrow.dashedEdges = false;
        bandOptions.bands.reverse();
        await redrawBands();
        check(groups()[0] === narrowNode && groups()[1] === wideNode && !bandSvg.contains(edge),
            "Band reordering or edge removal lost identity or kept stale edges");
        const goodBands = bandSvg.outerHTML;
        for (const ranges of [[], [[1, 0], [1, 2], [1, 2]], [[0, Infinity], [1, 2], [1, 2]],
            new Float64Array([1, 2, 3, 4, 5]), [[0, "1"], [1, 2], [1, 2]]]) {
            let rejected = false;
            try { await lineChart(bandHost, { ...bandOptions, bands: [{ label: "Invalid", ranges }] }); }
            catch (error) { rejected = error instanceof Error; }
            check(rejected && bandSvg.outerHTML === goodBands, "Invalid band changed the live chart");
        }
        const withBands = { label: "", data: center, bands: [broad] };
        const multiBands = { ...options, series: [withBands, { label: "Other", data, bands: [{ ...narrow }] }] };
        await redrawBands(multiBands);
        check(groups().length === 2 && bandSvg.querySelectorAll(".line-marker").length === 6,
            "Multiple series with bands changed marker count");
        broad.ranges[1][0] = 1.25;
        await redrawBands(multiBands);
        await redrawBands();
        await redrawBands({ ...options, data: center });
        check(groups().length === 0 && bandSvg.querySelector(".line-series") === centerPath,
            "Removing bands left old layers or replaced the center path");
        const backtracking = {
            data: [[0, 1], [1, 2], [2, 3]],
            bands: [{ label: "Backtracking", ranges: [[0, 4], [0, 4], [0, 4]], dashedEdges: true }],
        };
        await redrawBands(backtracking);
        const backtrackingFill = groups()[0].firstElementChild;
        backtracking.data = [[0, 1], [2, 2], [0, 3]];
        await redrawBands(backtracking);
        check(groups()[0].firstElementChild === backtrackingFill, "Backtracking replaced the band path");
        const box = backtrackingFill.getBBox();
        check(backtrackingFill.isPointInFill(new DOMPoint(box.x + box.width / 2, box.y + box.height / 2)),
            "A range band disappeared where its center points backtrack");
        for (const mode of ["grouped", "stacked"]) {
            const segmentHost = document.createElement("div");
            const seg = (label, value) => ({ label, value });
            const data = [
                { label: "Anchor", segments: [seg("A", 10), seg("B", 10)] },
                { label: "Sparse", segments: [seg("B", 2), seg("A", 1), seg("B", 3)] },
                { label: "Missing A", segments: [seg("B", 1)] },
                { label: "Empty", segments: [] },
            ];
            const spec = { ...options, mode, data };
            const root = await barChart(segmentHost, spec);
            async function redraw(stable = false) {
                const old = Array.from(root.querySelectorAll("*"));
                const anchor = root.querySelector("rect.bar");
                await barChart(segmentHost, spec);
                const reference = await barChart(document.createElement("div"), spec);
                check(segmentHost.firstElementChild === root && normalizeScope(root) === normalizeScope(reference),
                    `${mode} differs from a fresh render`);
                if (anchor && data[0].segments[0]?.value > 0) check(anchor === root.querySelector("rect.bar"), "Lost overlapping segment");
                if (stable) {
                    const current = Array.from(root.querySelectorAll("*"));
                    check(current.length === old.length && old.every((n, i) => n === current[i]), "Replaced a stable segment or decoration");
                }
            }
            data[1].segments[0].value = 4;
            await redraw(true);
            data[1].segments[1].value = 0.5; // automatic tick mode changes
            await redraw();
            data[1].segments[0].value = 4.25;
            await redraw(true);
            data[1].segments[1].value = -2; // cross zero and expand the scale
            await redraw();
            data[1].segments[1].value = 2.5;
            data[1].segments.reverse();
            data[2].segments.unshift(seg("", 3)); // native grouped alignment becomes positional
            await redraw();
            data[2].segments[0].value = 2.75;
            await redraw(true);
            data[0].segments[0].value = 40;
            spec.title = "New title";
            data[2].segments[0].color = "orange";
            await redraw();
            const beforeError = root.outerHTML;
            data[2].segments[0].value = NaN;
            let rejected = false;
            try { await barChart(segmentHost, spec); } catch { rejected = true; }
            check(rejected && root.outerHTML === beforeError, "Invalid segment changed the chart");
            data.splice(0, data.length, { label: "Empty", segments: [] });
            await redraw();
            await redraw(true);

            const row = data[0];
            row.segments = [seg("A", 1), seg("B", 2), seg("C", 3)];
            await barChart(segmentHost, spec);
            const [a, b, c] = root.querySelectorAll("rect.bar");
            row.segments = [row.segments[2], row.segments[0]];
            await barChart(segmentHost, spec);
            const reordered = root.querySelectorAll("rect.bar");
            check(reordered.length === 2 && reordered[0] === c && reordered[1] === a && !root.contains(b),
                `${mode} lost named segment identity on reorder or removal`);
        }
        for (const mode of ["simple", "grouped", "stacked"]) {
            const host = document.createElement("div");
            const sign = { label: "Change", value: 3 };
            const anchors = [{ label: "Gain", value: 10 }, { label: "Loss", value: -10 }];
            const data = mode === "simple" ? [...anchors, sign] :
                [{ label: "Range", segments: anchors }, { label: "Change", segments: [sign] }];
            const spec = { mode, data };
            const svg = await barChart(host, spec);
            const [,, mark] = svg.querySelectorAll(".bar");
            const ticks = svg.querySelector(".y-tick");
            const oldY = Number(mark.getAttribute("y"));
            sign.value = -3;
            await barChart(host, spec);
            const fresh = await barChart(document.createElement("div"), spec);
            check(mark === svg.querySelectorAll(".bar")[2] && ticks === svg.querySelector(".y-tick") &&
                Number(mark.getAttribute("y")) > oldY && normalizeScope(svg) === normalizeScope(fresh),
                `${mode} sign-crossing redraw lost a visible mark or used stale geometry`);
        }
        {
            const data = { series: [
                { label: "Count", data: [["A", 8], ["B", 6]] },
                { label: "Load", yAxis: "right", data: [["A", -56], ["B", 32]] },
            ] };
            const svg = await barChart(document.createElement("div"), data);
            const rect = side => svg.querySelector(`.bar-${side}[data-category-index="0"]`);
            const coord = (node, name) => Number(node.getAttribute(name));
            check(Math.abs(coord(rect("left"), "y") + coord(rect("left"), "height") - coord(rect("right"), "y")) < 0.11,
                "Automatic dual scales placed zero at different baselines");
            const mixed = await barChart(document.createElement("div"), {
                ...data, axes: { left: { ticks: 2, domain: [-100, 100] } },
            });
            check(mixed.querySelectorAll(".axis-left .y-tick").length === 3 &&
                mixed.querySelectorAll(".axis-right .y-tick").length === 3,
                "Mixed auto and authored dual scales failed a two-tick request");
            const extreme = await barChart(document.createElement("div"), { series: [
                { label: "Loss", data: [["A", -1e308]] },
                { label: "Gain", yAxis: "right", data: [["A", 1e308]] },
            ] });
            const loss = extreme.querySelector(".bar-left");
            const gain = extreme.querySelector(".bar-right");
            check(Math.abs(coord(loss, "y") - coord(gain, "y") - coord(gain, "height")) < 0.11,
                "Extreme finite dual scales placed zero at different baselines");
        }
        async function checkBars(stable) {
            const before = Array.from(bars.querySelectorAll("*"));
            const retained = Array.from(bars.querySelectorAll(".bar"));
            await barChart(barHost, barOptions);
            const fresh = await barChart(document.createElement("div"), barOptions);
            check(barHost.firstElementChild === bars && normalizeScope(bars) === normalizeScope(fresh), "Retained bars differ from full render");
            const after = Array.from(bars.querySelectorAll("*"));
            if (stable) check(before.length === after.length && before.every((node, i) => node === after[i]), "Stable bar layout replaced nodes");
            check(Array.from(bars.querySelectorAll(".bar")).every((node, i) => i >= retained.length || retained[i] === node), "Overlapping bar replaced");
        }
        rows[1].value = -1;
        await checkBars(false);
        rows[1].value = 2.25; // auto integer to continuous
        await checkBars(false);
        rows[1].value = 3.75;
        await checkBars(true);
        rows[0].value = 12;
        rows[0].color = "orange";
        rows[0].label = "A longer category";
        barOptions.title = "Changed title";
        barOptions.width = 550;
        await checkBars(false);
        rows.push({ label: "C", value: 0 });
        await checkBars(false);
        rows.splice(1);
        rows[0].value = 0;
        await checkBars(false);
        rows[0].value = -3;
        await checkBars(false);
        const good = bars.outerHTML;
        rows[0].value = Infinity;
        let invalid = false;
        try { await barChart(barHost, barOptions); } catch (error) { invalid = error instanceof Error; }
        check(invalid && bars.outerHTML === good && bars.querySelector(".bar") === firstBar, "Invalid bar update changed live SVG");
        rows[0].value = -2;
        await checkBars(false);
        await lineChart(barHost, { data });
        await barChart(barHost, barOptions);
        check(bars.querySelector(".bar") !== firstBar && !bars.querySelector(".line-series"), "Stale bars after chart type change");
        const day = "2024-02-29";
        await heatmapChart(root, { title: "Activity", data: [{ date: day, value: 2, label: "Run" }] });
        check(texts().includes("Activity") && svg.querySelector("rect.heatmap-cell title").textContent.includes("Run"), "Numeric calendar");
        const calendar = { title: "Classes", orientation: "monthsVertical", startDate: day, endDate: "2024-03-12",
            cellSize: 15, cellGap: 4, categories: [{ id: "a", label: "Track" }, { id: "b", label: "Gym" }],
            data: [{ date: day, categories: ["a", "b"] }] };
        await heatmapChart(root, calendar);
        const other = await heatmapChart("aside", calendar);
        const gradient = svg.querySelector("linearGradient");
        check(gradient && gradient.id !== other.querySelector("linearGradient").id &&
            svg.querySelector(".heatmap-cell-multi-value").getAttribute("fill") === `url(#${gradient.id})`, "Gradient references overlap");
        check(["Track", "Gym", "Classes"].every(t => texts().includes(t)), "Categorical calendar labels");
        const old = svg.outerHTML;
        for (const draw of [() => barChart(root, { data: [{ label: "Bad", value: NaN }] }),
            () => heatmapChart(root, { data: [{ date: "2025-02-29" }] }),
            () => lineChart(root, { data, xTicks: 2.5 }), () => lineChart(root, { series: [{ label: "Empty", data: [] }] })]) {
            let rejected = false;
            try { await draw(); } catch (error) { rejected = error instanceof Error; }
            check(rejected && svg.outerHTML === old, "Invalid native input changed a mounted chart");
        }
        await heatmapChart(root, { data: [], startDate: day, endDate: day });
        return svg.querySelectorAll(".heatmap-cell").length;
    });
    assert.equal(result, 1);
    await page.evaluate(async () => {
        const { pieChart } = await import("/charts.js");
        const main = document.querySelector("main");
        const check = (condition, message) => { if (!condition) throw new Error(message); };
        const options = {
            title: "Workout <A&B>", innerRadius: 0.55, width: 320, height: 240,
            centerLabel: "Training", centerTotal: { scale: 1 / 60, precision: 1, unit: "min" },
            legend: { position: "right", title: "Activities" },
            slices: [
                { label: "Run <morning>", color: "blue", value: 120 },
                { label: "Rest", value: 0 },
                { label: "Lift", color: "orange", value: 30 },
            ],
        };
        const svg = await pieChart(main, options);
        check(svg.querySelectorAll(".pie-slice").length === 2, "Only positive slices should have geometry");
        check(svg.querySelector(".pie-center-total").textContent === "2.5 min" &&
              svg.querySelector(".pie-center-label").textContent === "Training", "Missing native center content");
        check(svg.querySelector(".chart-title").textContent === options.title &&
              svg.querySelector(".legend-label").textContent === options.slices[0].label, "Title or legend text lost");
        const first = svg.querySelector(".pie-slice");
        const otherOptions = { ...options, slices: [{ label: "Lift", value: 100, color: "red" }],
            valueMode: "percent", centerTotal: false };
        const other = await pieChart("aside", otherOptions);
        const ring = other.querySelector(".pie-slice");
        check(ring && (ring.getAttribute("d").match(/A/g) ?? []).length === 4, "A single slice should form a complete ring");
        const solid = await pieChart(document.createElement("div"), {
            slices: [{ label: "One", value: 25 }, { label: "Two", value: 75 }],
            valueMode: "percent", legend: false,
        });
        const [quarter, remainder] = solid.querySelectorAll(".pie-slice");
        check(quarter.querySelector("title").textContent === "One: 25%" &&
              remainder.querySelector("title").textContent === "Two: 75%" &&
              (quarter.getAttribute("d").match(/A/g) ?? []).length === 1 &&
              (remainder.getAttribute("d").match(/A/g) ?? []).length === 2 &&
              !solid.querySelector(".legend-label"), "Solid percentage wedges or legend visibility are wrong");
        const probe = document.createElement("div");
        document.body.append(probe);
        for (const innerRadius of [0, 0.45]) {
            for (const values of [[1, 1e-12], [1e-12, 1]]) {
                const dominantChart = await pieChart(probe, {
                    slices: values.map(value => ({ label: String(value), value })),
                    innerRadius, legend: false,
                });
                const path = dominantChart.querySelectorAll(".pie-slice")[values.indexOf(1)];
                check([[-115, 0], [0, 115], [115, 0]].every(([x, y]) => path.isPointInFill(new DOMPoint(x, y))),
                    "An almost full slice should cover all three sides opposite the seam");
                check(path.isPointInFill(new DOMPoint(0, 20)) === (innerRadius === 0),
                    "The almost full slice should preserve the selected opening");
            }
        }
        const fitted = await pieChart(probe, {
            slices: [{ label: "Run", value: 120 }], legend: false,
            innerRadius: 0.45, centerTotal: true, centerLabel: "W".repeat(80),
        });
        for (const line of fitted.querySelectorAll(".pie-center-label, .pie-center-total")) {
            const { x, y, width, height } = line.getBBox();
            const distance = Math.hypot(Math.max(Math.abs(x), Math.abs(x + width)),
                Math.max(Math.abs(y), Math.abs(y + height)));
            check(width > 0 && distance <= 72, "Wide center text overlaps the ring");
        }
        probe.remove();
        check(getComputedStyle(first).fill === "rgb(0, 0, 255)" && getComputedStyle(ring).fill === "rgb(255, 0, 0)" &&
              svg.dataset.svgplot !== other.dataset.svgplot, "Pie charts should have independently scoped styles");
        const oldGeometry = first.getAttribute("d");
        const otherMarkup = other.outerHTML;
        options.slices[0].value = 150;
        const updated = await pieChart(main, options);
        const fresh = await pieChart(document.createElement("div"), options);
        const normalize = node => {
            const attrs = [...node.attributes].map(({ name, value }) => [name, value]).sort();
            return JSON.stringify([attrs, node.innerHTML]).replaceAll(node.dataset.svgplot, "scope");
        };
        check(updated === svg && updated.querySelector(".pie-slice").getAttribute("d") !== oldGeometry,
            "Pie redraw did not update the live SVG geometry");
        check(normalize(updated) === normalize(fresh), "Pie redraw differs from a fresh draw");
        check(other.outerHTML === otherMarkup, "Pie redraw changed the other host");
        const before = svg.outerHTML;
        for (const invalid of [
            { slices: new Float64Array([100]) }, { slices: new Array(1) }, { slices: [{ value: 100 }] },
            ...[-1, NaN, Infinity, "100"].map(value => ({ slices: [{ label: "Run", value }] })),
            { valueMode: "percent", slices: [{ label: "Run", value: 70 }] },
            { valueMode: "percent", slices: [{ label: "Run", value: 110 }] },
            { valueMode: "unknown" }, { innerRadius: 1 }, { width: 0 },
            { centerTotal: { precision: 1.2 } }, { centerTotal: { scale: 0 } },
        ]) {
            let rejected = false;
            try { await pieChart(main, { ...options, ...invalid }); } catch (error) { rejected = error instanceof Error; }
            check(rejected && svg.outerHTML === before, "Invalid pie options replaced the live chart");
        }
        for (const slices of [[], [{ label: "Rest", value: 0 }]]) {
            await pieChart(main, { ...options, slices, valueMode: "percent" });
            check(svg.querySelector(".pie-empty") && !svg.querySelector(".pie-slice"), "Missing native pie empty state");
        }
    });
    console.log("Chart API, options, retained redraws and cross-chart isolation passed in Chromium", browser.version());
} finally {
    await browser.close();
}
