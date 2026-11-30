import { signal } from "./trial.mjs";
import { loadBundle } from "./libraries.mjs";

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
    const ytickLabel = value => String(Number(value.toFixed(1)));
    const barFraction = kind === "grouped" ? 0.1656 : 0.64;
    // Percentage widths in ECharts use a reference band floored at 1 px.
    const echartsBarWidth = (width - 74 - 30) / categories * barFraction;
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
        if (engine === "svgplot") {
            const opts = { width, height, title, xLabel, yLabel, yTickMode: "continuous" };
            if (segmented) {
                const data = Array.from({ length: categories }, (_, i) => ({ label: labels.get(i) ?? "",
                    segments: seriesNames.map((label, s) => ({ label, value: segmentValue(i, s), color: seriesColors[s] })) }));
                await api.barChart(host, { ...opts, mode: kind, data });
            } else if (bar) {
                const data = Array.from({ length: count }, (_, i) => ({ label: labels.get(i) ?? "", value: xy[2*i+1], color }));
                await api.barChart(host, { ...opts, data });
            } else if (multiLine) {
                const series = lines.map((data, s) => ({ label: seriesNames[s], color: seriesColors[s], data }));
                await api.lineChart(host, { ...opts, series });
            } else await api.lineChart(host, { ...opts, data: xy });
        } else if (engine === "d3") {
            drawD3(lines, segmentValue);
        } else if (engine === "echarts") {
            const series = segmented ? seriesNames.map((name, s) => ({
                id: name, name, type: "bar", data: Array.from({ length: categories }, (_, i) => segmentValue(i, s)),
                stack: kind === "stacked" ? "total" : undefined, large: false, progressive: 0, silent: true,
                barWidth: echartsBarWidth,
                barGap: "11.594%", barMinWidth: "0%",
                itemStyle: { color: seriesColors[s] },
            })) : lines.map((coords, s) => ({
                id: multiLine ? seriesNames[s] : "signal", name: multiLine ? seriesNames[s] : undefined,
                type: bar ? "bar" : "line",
                data: Array.from({ length: categories }, (_, i) => bar ? coords[2*i+1] : [coords[2*i], coords[2*i+1]]),
                progressive: 0, silent: true, large: false, itemStyle: { color: seriesColors[s] },
                ...(bar ? { barWidth: echartsBarWidth, barMinWidth: "0%" } :
                    { showAllSymbol: true, symbol: "circle", symbolSize: 6.4, lineStyle: { color: seriesColors[s], width: 2.4 } }),
            }));
            const axis = { nameLocation: "middle", nameGap: 32, axisLabel: { hideOverlap: false } };
            ec.setOption(iteration ? { series: series.map(({id, data}) => ({ id, data })) } : {
                animation: false, title: { text: title, left: "center" },
                legend: { show: namedSeries, bottom: 0 },
                grid: { left: 74, right: 30, top: 52, bottom: namedSeries ? 80 : 57, outerBoundsMode: "none" },
                xAxis: { ...axis, name: xLabel, ...(bar ? { type: "category",
                    data: Array.from({ length: categories }, (_, i) => String(i + 1)),
                    axisLabel: { interval: i => labels.has(i) },
                    axisTick: { alignWithLabel: true, interval: i => labels.has(i) } } :
                    { type: "value", min: xticks[0], max: xticks.at(-1), interval: 26, axisLine: { onZero: false } }) },
                yAxis: { ...axis, name: yLabel, min: yticks[0], max: yticks.at(-1), interval: yticks[1] - yticks[0],
                    axisLine: { onZero: false }, axisLabel: { ...axis.axisLabel, formatter: ytickLabel } },
                series,
            });
        } else {
            const x = Float64Array.from({ length: categories }, (_, i) => bar ? i : xy[2*i]);
            const traces = (namedSeries ? seriesNames : ["signal"]).map((name, s) => {
                const y = Float64Array.from({ length: categories }, (_, i) => multiLine ? lines[s][2*i+1] : segmentValue(i, s));
                return bar ? { type: "bar", name, x, y, width: barFraction,
                    marker: { color: seriesColors[s], line: { width: 0 } } } :
                    { type: "scatter", name, mode: "lines+markers", x, y, marker: { color: seriesColors[s], size: 6.4 },
                        line: { color: seriesColors[s], width: 2.4, simplify: false } };
            });
            const layout = { width, height, title: { text: title }, margin: { l: 74, r: 30, t: 52, b: namedSeries ? 80 : 57 },
                barmode: kind === "stacked" ? "stack" : "group", bargap: kind === "grouped" ? 0.28 : 0.36,
                showlegend: namedSeries, legend: { orientation: "h", y: -0.19 },
                xaxis: { title: { text: xLabel }, range: bar ? [-0.5, categories - 0.5] : [-2, 102], tickvals: xticks,
                    zeroline: false, ...(bar ? { ticktext: [...labels.values()], showgrid: false } : {}) },
                yaxis: { title: { text: yLabel }, range: [yticks[0], yticks.at(-1)], tickvals: yticks,
                    ticktext: yticks.map(ytickLabel), zeroline: false } };
            const draw = iteration ? window.Plotly.react : window.Plotly.newPlot;
            await draw(host, traces, layout, { staticPlot: true, responsive: false, displayModeBar: false });
        }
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
    const texts = [...host.querySelectorAll("svg text")].map(node => node.textContent);
    for (const label of [title, xLabel, yLabel, ...(bar ? labels.values() : []), ...(namedSeries ? seriesNames : [])]) {
        if (!texts.includes(label)) throw new Error(`Missing ${engine} ${kind} label: ${label}`);
    }
    const numericLabels = texts.map(text => text.replaceAll("−", "-").replaceAll(",", ""))
        .filter(text => /^-?\d+(?:\.\d+)?$/.test(text)).map(Number).sort((a, b) => a - b);
    const expectedTicks = [...(bar ? [...labels.values()].map(Number) : xticks), ...yticks.map(tick => Number(ytickLabel(tick)))]
        .sort((a, b) => a - b);
    if (String(numericLabels) !== String(expectedTicks)) {
        throw new Error(`Unexpected ${engine} ${kind} tick labels: ${numericLabels}; expected ${expectedTicks}`);
    }
    const marks = engine === "svgplot" ? host.querySelectorAll(bar ? "rect.bar" : "use.line-marker").length :
        engine === "d3" ? host.querySelectorAll(bar ? ".marks rect" : ".marks circle").length :
        engine === "plotly" ? host.querySelectorAll(bar ? ".barlayer .point path" : ".scatterlayer .points path.point").length :
        countEChartsMarks(ec, segmented);
    if (marks !== count) throw new Error(`${engine} drew ${marks} of ${count} ${kind} marks`);
    if (multiLine) {
        let counts;
        if (engine === "svgplot") {
            counts = Array.from(host.querySelectorAll("path.line-series"), path => {
                let n = 0;
                for (let el = path.nextElementSibling; el?.matches("use.line-marker"); el = el.nextElementSibling) ++n;
                return n;
            });
        } else if (engine === "d3") {
            counts = Array.from(host.querySelectorAll(".marks .series"), trace =>
                trace.querySelector("path.line-series") ? trace.querySelectorAll("circle").length : 0);
        } else if (engine === "plotly") {
            counts = Array.from(host.querySelectorAll(".scatterlayer .trace"), trace =>
                trace.querySelector("path.js-line") ? trace.querySelectorAll(".points path.point").length : 0);
        } else {
            counts = [];
            ec.getModel().eachSeries(model => counts.push(model.getData().count()));
        }
        if (counts.length !== seriesNames.length || counts.some(n => n !== categories)) {
            throw new Error(`Unexpected ${engine} point counts per series: ${counts}`);
        }
    }
    if (segmented && engine !== "echarts") {
        const selector = engine === "svgplot" ? "rect.bar" : engine === "d3" ? ".marks rect" : ".barlayer .point path";
        const shapes = host.querySelectorAll(selector);
        for (const mark of shapes) {
            const box = mark.getBBox();
            if (!(box.width > 0 && box.height > 0)) throw new Error(`Empty ${kind} segment in ${engine}`);
        }
    }
    if (bar && count === 10000) {
        const selector = engine === "svgplot" ? "rect.bar" : engine === "d3" ? ".marks rect" : engine === "plotly" ?
            ".barlayer .point path" : `svg path[fill="${color}"]`;
        const shapes = host.querySelectorAll(selector);
        const mark = shapes[Math.floor(shapes.length / 2)];
        const pixelWidth = mark?.getBoundingClientRect().width;
        if (!(pixelWidth > 0 && pixelWidth < 1)) throw new Error(`Unexpected dense bar width: ${engine} ${pixelWidth}`);
    }
    let svg;
    if (capture) {
        verifyGeometry({ engine, host, ec, kind, bar, categories, namedSeries, barFraction,
            yticks, lines: lastLines, value: lastValue });
        if (engine === "svgplot" || engine === "d3") svg = new XMLSerializer().serializeToString(host.firstElementChild);
        else if (engine === "echarts") svg = ec.renderToSVGString();
        else svg = await (await fetch(await window.Plotly.toImage(host, { format: "svg", width, height }))).text();
    }
    return { samples, marks, svg };
}

function verifyGeometry({ engine, host, ec, kind, bar, categories, namedSeries, barFraction, yticks, lines, value }) {
    const seriesCount = namedSeries ? seriesNames.length : 1;
    const models = [];
    if (ec) ec.getModel().eachSeries(model => models.push(model));
    const d3Groups = host.querySelectorAll(".marks .series");
    const plotlyGroups = host.querySelectorAll(bar ? ".barlayer .trace" : ".scatterlayer .trace");
    const nativeMarks = host.querySelectorAll(bar ? "rect.bar" : "use.line-marker");
    const seriesMarks = engine === "d3" ? Array.from(d3Groups, group => group.querySelectorAll(bar ? "rect" : "circle")) :
        Array.from(plotlyGroups, group => group.querySelectorAll(bar ? ".point path" : ".points path.point"));
    const markAt = (s, i) => {
        if (engine === "svgplot") return nativeMarks[bar ? i * seriesCount + s : s * categories + i];
        if (engine === "echarts") return models[s].getData().getItemGraphicEl(i);
        return seriesMarks[s][i];
    };
    const bounds = mark => {
        if (engine !== "echarts") return mark.getBoundingClientRect();
        const box = mark.getBoundingRect().clone();
        box.applyTransform(mark.getComputedTransform() ?? [1, 0, 0, 1, 0, 0]);
        return box;
    };
    const nativeTicks = host.querySelectorAll(".y-tick");
    const domainMin = yticks[0], domainMax = yticks.at(-1);
    const hostTop = host.getBoundingClientRect().top;
    const sampleIndices = [0.19, 0.53, 0.83].map(fraction => Math.floor(categories * fraction));

    for (let s = 0; s < seriesCount; ++s) {
        for (const i of sampleIndices) {
            const mark = markAt(s, i);
            let lower = 0;
            if (kind === "stacked") {
                for (let previous = 0; previous < s; ++previous) lower += value(i, previous);
            }
            const upper = bar ? lower + value(i, s) : lines[s][2 * i + 1];
            let top, bottom, scale;
            if (engine === "svgplot") {
                const y = Number(mark.getAttribute("y"));
                const h = Number(mark.getAttribute("height"));
                const baseline = Number(nativeTicks[0].getAttribute("y")) - 4;
                const ceiling = Number(nativeTicks[nativeTicks.length - 1].getAttribute("y")) - 4;
                scale = v => baseline + (v - domainMin) / (domainMax - domainMin) * (ceiling - baseline);
                [top, bottom] = bar ? [y, y + h] : [y + h / 2, y + h / 2];
            } else if (engine === "echarts") {
                const model = models[s];
                const axis = model.coordinateSystem.getAxis("y");
                const box = bounds(mark);
                scale = v => axis.toGlobalCoord(axis.dataToCoord(v));
                [top, bottom] = bar ? [box.y, box.y + box.height] : [box.y + box.height / 2, box.y + box.height / 2];
            } else {
                const box = bounds(mark);
                if (engine === "d3") {
                    const baseline = height - (namedSeries ? 80 : 57);
                    scale = v => baseline + (v - domainMin) / (domainMax - domainMin) * (52 - baseline);
                } else {
                    const axis = host._fullLayout.yaxis;
                    scale = v => axis._offset + axis.d2p(v);
                }
                [top, bottom] = bar ? [box.top - hostTop, box.bottom - hostTop] :
                    [box.top + box.height / 2 - hostTop, box.top + box.height / 2 - hostTop];
            }
            const tolerance = 0.35; // SVG coordinate serialization and subpixel browser layout.
            if (!(Math.abs(top - scale(upper)) < tolerance &&
                Math.abs(bottom - scale(bar ? lower : upper)) < tolerance)) {
                throw new Error(`Unexpected ${engine} ${kind} geometry at series ${s}, sample ${i}: ` +
                    `[${top}, ${bottom}] vs [${scale(upper)}, ${scale(bar ? lower : upper)}]`);
            }
        }
    }
    if (!bar) return;
    const pitch = (bounds(markAt(0, categories - 1)).x - bounds(markAt(0, 0)).x) / (categories - 1);
    const expectedWidth = pitch * barFraction;
    // Svgplot serializes these coordinates to tenths of an SVG unit, which can
    // close gaps at subpixel density. Plotly path coordinates use hundredths.
    const tolerance = engine === "svgplot" ? 0.11 : 0.015;
    for (const i of sampleIndices) {
        let previous;
        for (let s = 0; s < seriesCount; ++s) {
            const box = bounds(markAt(s, i));
            if (!(box.width > 0 && Math.abs(box.width - expectedWidth) < tolerance)) {
                throw new Error(`Unexpected ${engine} ${kind} width at series ${s}, sample ${i}: ${box.width} vs ${expectedWidth}`);
            }
            if (previous && kind === "grouped" && (box.x < previous.x + previous.width - tolerance ||
                Math.abs(box.x - previous.x - pitch * 0.1848) >= tolerance)) {
                throw new Error(`Unexpected ${engine} grouped-bar spacing at series ${s}, sample ${i}`);
            }
            previous = box;
        }
    }
}

function countEChartsMarks(ec, verifySize) {
    let count = 0;
    ec.getModel().eachSeries(model => {
        const data = model.getData();
        for (let i = 0; i < data.count(); ++i) {
            const mark = data.getItemGraphicEl(i);
            if (!mark) continue;
            if (verifySize) {
                const box = mark.getBoundingRect();
                if (!(box.width > 0 && box.height > 0)) throw new Error(`Empty ECharts segment ${model.name}[${i}]: ${JSON.stringify(mark.shape)}; bounds ${JSON.stringify(box)}`);
            }
            count++;
        }
    });
    return count;
}
