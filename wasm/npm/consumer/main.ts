import { mountWeeklyCharts } from "./cartesian-series";
import { verifyCartesianContract } from "./cartesian-contract";
import { barChart, heatmapChart, initializeSvgplot, lineChart, pieChart, type MultiLineOptions, type PieChartOptions } from "svgplot-wasm";
import wasmUrl from "svgplot-wasm/line-engine.wasm?url";

function readings(updated: boolean): MultiLineOptions {
    return {
        title: "Station readings",
        xDomain: [0, 4],
        xTickLabels: [
            { value: 0, label: "Apr 1" },
            { value: 2, label: "Apr 3" },
            { value: 4, label: "Apr 5" },
        ],
        series: [
            {
                label: "North", data: [[0, 0], [1, updated ? 3 : 1], [2, 4]],
                bands: [{ label: "North interval", ranges: [[-1, 1], [0, updated ? 4 : 2], [3, 5]], dashedEdges: true }],
            },
            { label: "South", data: [[0, 4], [1, updated ? 1 : 2], [2, 0]] },
        ],
    };
}

async function draw() {
    await initializeSvgplot({ wasmUrl });
    await lineChart("#lines", readings(false));
    await barChart("#bars", {
        title: "Orders", data: [{ label: "Mon", value: 4 }, { label: "Tue", value: 7 }],
    });
    await heatmapChart("#calendar", {
        title: "Activity", data: [{ date: "2026-01-05", value: 3, label: "Run" }],
    });
    const allocation: PieChartOptions = {
        title: "Allocation", innerRadius: 0.6,
        slices: [{ label: "Run", value: 15 }, { label: "Lift", value: 30 }],
        centerLabel: "Training", centerTotal: { unit: "min" },
    };
    await pieChart("#pie", allocation);
    await mountWeeklyCharts(document.querySelector("#weekly-bars")!, document.querySelector("#weekly-lines")!);
    const outcome = await verifyCartesianContract(document.createElement("div"), document.createElement("div"));
    if (outcome.label !== "Nov 23" || !outcome.left.querySelector(".bar-right") ||
        !outcome.right.querySelector(".axis-right")) throw new Error("Shared typed chart contract failed");
    document.querySelector("#update")!.addEventListener("click", () => lineChart("#lines", readings(true)));
}

void draw();
