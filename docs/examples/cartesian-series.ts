import { barChart, dateAxis, lineChart, type CartesianAxes, type CartesianSeries } from "svgplot-wasm";

const axes: CartesianAxes = {
    bottom: dateAxis({ label: "Week starting" }),
    left: { label: "Reps", ticks: 4, tickMode: "integer" },
    right: { label: "Total weight (lb)", ticks: 4 },
};

const series: readonly CartesianSeries[] = [
    { label: "Reps", color: "#245f9e", data: {
        "2026-11-02": 110, "2026-11-09": 90, "2026-11-16": 0, "2026-11-23": 150,
    } },
    { label: "Weight", color: "#962f4a", yAxis: "right", data: [
        ["2026-11-02", 28900], ["2026-11-09", 24000], ["2026-11-16", 0], ["2026-11-23", 31500],
    ] },
];

export async function mountWeeklyCharts(bars: HTMLElement, lines: HTMLElement) {
    const options = { title: "Weekly training", width: 375, height: 360, axes, series };
    await barChart(bars, options);
    await lineChart(lines, options);
}


export async function mountCompletionCharts(bars: HTMLElement, lines: HTMLElement) {
    const axes: CartesianAxes = {
        bottom: { label: "Week", domain: [1, 5] },
        left: { label: "Completed", domain: [0, 100], format: "percent" },
    };
    const series: readonly CartesianSeries[] = [
        { label: "Completed", data: [[1, 20], [2, 42], [3, 105], [4, 78], [5, 90]] },
    ];
    await barChart(bars, { title: "Completion", axes, series });
    await lineChart(lines, { title: "Completion", axes, series });
}
