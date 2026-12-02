import { barChart, createLineRenderer, dateAxis, formatDate, lineChart, pieChart, type LineBand, type PieSlice } from "svgplot-wasm/embedded";

export async function drawOffline() {
    const bands: readonly LineBand[] = [
        { label: "Expected range", ranges: [[0, 3], [1, 4]], dashedEdges: true },
    ];
    const line = await lineChart("#lines", { data: [[0, 1], [1, 2]], bands });
    const bars = await barChart("#bars", {
        orientation: "horizontal",
        axes: { left: dateAxis({ label: "Week" }), value: { label: "Reps" }, secondaryValue: { label: "Weight" } },
        series: [
            { label: "Reps", data: { "2026-11-23": 25 } },
            { label: "Weight", valueAxis: "secondary", data: [["2026-11-23", 25000]] },
        ],
    });
    if (formatDate("2026-11-23") !== "Nov 23") throw new Error("Wrong offline calendar label");
    const renderer = await createLineRenderer();
    const singleton = renderer.renderLine(new Float64Array([0, 123.5]));
    const slices: readonly PieSlice[] = [{ label: "Strength", value: 100 }];
    const pie = await pieChart("#pie", { slices, innerRadius: 0.6, valueMode: "percent" });
    return { line, bars, pie, singleton };
}
