import {
    barChart, dateAxis, formatDate, lineChart,
    type BarOrientation, type CartesianAxes, type CartesianSeries, type HorizontalCartesianAxes,
    type HorizontalSeriesBarOptions, type SeriesBarOptions, type MultiLineOptions, type ValueAxis,
} from "svgplot-wasm";
import type {
    barChart as embeddedBars,
    lineChart as embeddedLines,
    dateAxis as embeddedDateAxis,
    formatDate as embeddedFormatDate,
} from "svgplot-wasm/embedded";

interface DashboardOptions extends SeriesBarOptions {
    theme: string;
}

export async function verifyCartesianContract(bars: HTMLElement, lines: HTMLElement) {
    const axes: CartesianAxes = { bottom: dateAxis({ label: "Week" }),
        left: { label: "Reps", tickMode: "integer" }, right: { label: "Weight (lb)" } };
    const series = [
        { label: "Reps", data: { "2026-11-23": 24, "2026-11-16": 0 } },
        { label: "Weight", data: [["2026-11-23", 6000], ["2026-11-16", 0]], yAxis: "right" },
    ] as const satisfies readonly CartesianSeries[];
    const options = { title: "Weekly contract", axes, series, theme: "light" } satisfies DashboardOptions & MultiLineOptions;
    const left = await barChart(bars, options);
    const right = await lineChart(lines, options);
    const weeks = Array.from({ length: 12 }, (_, i) => [
        new Date(Date.UTC(2026, 0, 5 + i * 7)).toISOString().slice(0, 10),
        i,
    ] as const);
    const sparse = await barChart(document.createElement("div"), {
        width: 350, axes: { bottom: dateAxis({ ticks: 4 }) },
        series: [{ label: "Weeks", data: weeks }],
    });
    const labels = Array.from(sparse.querySelectorAll(".bar-label")).map(node => node.textContent).join(",");
    if (labels !== "Jan 5,Feb 2,Feb 23,Mar 23" ||
        sparse.querySelectorAll(".bar-category-region").length !== 12) {
        throw new Error("Sparse labels changed the weekly data slots or omitted an endpoint");
    }
    const singleTick = await lineChart(document.createElement("div"), {
        axes: { bottom: dateAxis({ ticks: 1 }) },
        series: [{ label: "Weeks", data: weeks }],
    });
    const dateTicks = singleTick.querySelectorAll(".x-tick");
    if (dateTicks.length !== 1 || dateTicks[0].textContent !== "Jan 5") {
        throw new Error("Date line did not respect an explicit single bottom tick");
    }
    const viewportHost = document.body.appendChild(document.createElement("div"));
    const otherHost = document.body.appendChild(document.createElement("div"));
    viewportHost.style.cssText = "position:fixed;z-index:10000;top:0;left:0;width:360px;background:white";
    try {
        const config: MultiLineOptions = {
            width: 360, height: 300,
            xDomain: [-30, 30],
            axes: { bottom: { domain: [0, 4] }, left: { domain: [0, 100], format: "percent" } },
            series: [{ label: "Percent", data: [[0, 95], [2, 105], [4, 95]],
                bands: [{ label: "Band", ranges: [[92, 98], [102, 108], [92, 98]] }] }],
        };
        const chart = await lineChart(viewportHost, config);
        const other = await lineChart(otherHost, { ...config,
            axes: { ...config.axes, left: { domain: [0, 120], format: "percent" } } });
        const path = chart.querySelector<SVGPathElement>(".line-series")!;
        const clip = chart.querySelector("clipPath")!;
        const selector = `url(#${clip.id})`;
        if (chart.querySelector(".line-band")?.getAttribute("clip-path") !== selector ||
            path.getAttribute("clip-path") !== selector || clip.id === other.querySelector("clipPath")?.id ||
            Array.from(chart.querySelectorAll(".y-tick"), node => node.textContent).join() !== "0%,25%,50%,75%,100%") {
            throw new Error("Exact percent axis or scoped clip-path failed");
        }
        const strokeAt = (fraction: number) => {
            const at = path.getPointAtLength(path.getTotalLength() * fraction).matrixTransform(path.getScreenCTM()!);
            return document.elementsFromPoint(at.x, at.y).includes(path);
        };
        if (!strokeAt(0.125) || strokeAt(0.375) || strokeAt(0.625) || !strokeAt(0.875)) {
            throw new Error("Line did not cross and re-enter the exact domain at interpolated positions");
        }
        await lineChart(viewportHost, { ...config, axes: { bottom: { domain: [0, 4] } } });
        if (path !== chart.querySelector(".line-series")) throw new Error("Domain change lost the live series path");
    } finally {
        viewportHost.remove();
        otherHost.remove();
    }
    const orientation: BarOrientation = "horizontal";
    const valueAxis: ValueAxis = "secondary";
    const horizontalAxes: HorizontalCartesianAxes = {
        key: dateAxis({ label: "Week" }),
        bottom: { label: "Reps" },
        value: { tickMode: "integer" },
        top: { label: "Weight (lb)" },
    };
    const horizontalSeries = [series[0], { label: series[1].label, data: series[1].data, valueAxis }];
    const horizontalOptions = { orientation, axes: horizontalAxes, series: horizontalSeries } satisfies HorizontalSeriesBarOptions;
    const horizontal = await barChart(document.createElement("div"), horizontalOptions);
    const horizontalRegions = horizontal.querySelectorAll(".bar-category-region");
    if (horizontalRegions.length !== 2 ||
        !horizontal.querySelector(".axis-top")?.textContent?.includes("Weight (lb)") ||
        Number(horizontalRegions[0].getAttribute("y")) >= Number(horizontalRegions[1].getAttribute("y"))) {
        throw new Error("Packed horizontal bars lost their top axis or chronological rows");
    }
    const aliasLine = await lineChart(document.createElement("div"), {
        axes: { key: dateAxis(), value: { label: "Reps" }, secondaryValue: { label: "Weight" } },
        series: horizontalSeries,
    });
    if (!aliasLine.querySelector(".axis-right")?.textContent?.includes("Weight")) {
        throw new Error("Shared axis roles did not resolve on a line chart");
    }
    return { left, right, label: formatDate("2026-11-23") };
}

// The same named interface is visible when bundling offline.
type SameApi<T extends [typeof barChart, typeof lineChart, typeof dateAxis, typeof formatDate]> = T;
export type EmbeddedApi = SameApi<[typeof embeddedBars, typeof embeddedLines, typeof embeddedDateAxis, typeof embeddedFormatDate]>;
