import { barChart, lineChart, type LineBand } from "svgplot-wasm/embedded";

export async function drawOffline() {
    const bands: readonly LineBand[] = [
        { label: "Expected range", ranges: [[0, 3], [1, 4]], dashedEdges: true },
    ];
    const line = await lineChart("#lines", { data: [[0, 1], [1, 2]], bands });
    const bars = await barChart("#bars", { data: [{ label: "Sample", value: 3 }] });
    return { line, bars };
}
