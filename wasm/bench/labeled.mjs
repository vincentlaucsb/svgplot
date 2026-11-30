import { signal } from "./trial.mjs";
import { loadBundle } from "./libraries.mjs";

import { drawSvgplot } from "./svgplot-labeled.mjs";
import { drawECharts } from "./echarts-labeled.mjs";
import { drawPlotly } from "./plotly-labeled.mjs";
import { verifyLabeled } from "./verify-labeled.mjs";

const width = 960, height = 460;
const color = "#2563eb";
const seriesNames = ["North", "East", "South", "West"];
const seriesColors = [color, "#059669", "#d97706", "#7c3aed"];
const frame = () => new Promise(resolve => requestAnimationFrame(resolve));

export async function trial({ engine, kind, count, redraws, capture, chartModule = "/charts.js", checkRetained }) {
    const host = document.querySelector("main");
    host.style.cssText = `width:${width}px;height:${height}px;background:white`;
    if (engine === "svgplot") {
        const style = document.createElement("style");
        style.textContent = "main > svg { width: 100%; height: 100%; }";
        document.head.append(style);
    }
    const segmented = kind === "grouped" || kind === "stacked";
    const multiLine = kind === "multi-line";
    const namedSeries = segmented || multiLine;
    const bar = segmented || kind === "bar";
    const categories = namedSeries ? count / seriesNames.length : count;
    const title = segmented ? `${kind === "grouped" ? "Grouped" : "Stacked"} readings by sample` :
        bar ? "Reading by sample" : multiLine ? "Regional signals over time" : "Signal over time";
    const xLabel = bar ? "Sample" : "Time (s)", yLabel = bar ? "Reading" : "Amplitude";
    const indices = Array.from({ length: 5 }, (_, i) => Math.round(i * (categories - 1) / 4));
    const labels = new Map(indices.map(i => [i, String(i + 1)]));
    const xticks = bar ? indices : [-2, 24, 50, 76, 102];
    const yticks = kind === "stacked" ? [0, 5, 10, 15, 20] : bar ? [0, 1, 2, 3, 4] : [-1.16, -0.58, 0, 0.58, 1.16];
    const ytickLabel = value => String(Number(value.toFixed(2)));
    const barFraction = kind === "grouped" ? 0.1656 : 0.64;
    // Percentage widths in ECharts use a reference band floored at 1 px.
    const echartsBarWidth = (width - 74 - 30) / categories * barFraction;
    const config = { width, height, title, xLabel, yLabel, segmented, categories, labels, seriesNames,
        seriesColors, kind, bar, count, color, multiLine, namedSeries, xticks, yticks, ytickLabel,
        echartsBarWidth, barFraction };
    const samples = [];
    let api, ec, drawD3, lastLines, lastValue;
    let initialNodes;
    for (let iteration = 0; iteration <= redraws; ++iteration) {
        const phase = iteration * 0.35;
        const xy = signal(multiLine ? categories : count, phase);
        const lines = multiLine ? seriesNames.map((_, s) => s === 0 ? xy : signal(categories, phase + s * 1.5)) : [xy];
        if (bar) for (let i = 1; i < xy.length; i += 2) xy[i] += 3;
        // A fixed final category anchors both the segment maximum and the stack total.
        if (segmented) for (let s = 0; s < seriesNames.length; ++s) xy[2 * ((s + 1) * categories - 1) + 1] = 4;
        const segmentValue = (i, s) => xy[2 * (s * categories + i) + 1];
        await frame();
        const start = performance.now();
        if (iteration === 0) {
            if (engine === "svgplot") api = await import(chartModule);
            else if (engine === "d3") {
                const { createChart } = await import("/d3-chart.mjs");
                drawD3 = createChart(host, { width, height, kind, bar, categories, title, xLabel, yLabel,
                    xticks, yticks, labels, names: namedSeries ? seriesNames : ["signal"], colors: seriesColors });
            } else {
                await loadBundle(engine);
                if (engine === "echarts") ec = window.echarts.init(host, null, { renderer: "svg", width, height });
            }
        }
        const ready = performance.now();
        const data = { xy, lines, segmentValue, iteration };
        if (engine === "svgplot") await drawSvgplot(api, host, config, data);
        else if (engine === "echarts") drawECharts(ec, config, data);
        else if (engine === "plotly") await drawPlotly(host, config, data);
        else drawD3(lines, segmentValue);
        const drawn = performance.now();
        await frame();
        await frame();
        const total = performance.now() - start;
        samples.push(iteration ? { phase: "warm", init: 0, draw: drawn - ready, total } : { phase: "first", total });
        lastLines = lines;
        lastValue = segmentValue;
        if (checkRetained) {
            const current = host.querySelectorAll("svg, rect, circle, text, line, path, use");
            if (!initialNodes) initialNodes = current;
            else if (current.length !== initialNodes.length || Array.from(current).some((node, i) => node !== initialNodes[i])) {
                throw new Error("A stable redraw replaced a data mark, label, axis or viewport");
            }
        }
    }
    const marks = verifyLabeled({ engine, host, ec, capture, lines: lastLines, value: lastValue }, config);
    let svg;
    if (capture) {
        if (engine === "svgplot" || engine === "d3") svg = new XMLSerializer().serializeToString(host.firstElementChild);
        else if (engine === "echarts") svg = ec.renderToSVGString();
        else svg = await (await fetch(await window.Plotly.toImage(host, { format: "svg", width, height }))).text();
    }
    return { samples, marks, svg };
}
