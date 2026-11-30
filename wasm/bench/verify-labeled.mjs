export function verifyLabeled({ engine, host, ec, capture, lines, value }, config) {
    const { title, xLabel, yLabel, bar, labels, namedSeries, seriesNames, xticks, yticks, ytickLabel,
        segmented, count, multiLine, categories, kind, color, barFraction, height } = config;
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
    if (capture) verifyGeometry({ engine, host, ec, kind, bar, categories, namedSeries, barFraction,
        yticks, lines, value, height, seriesNames });
    return marks;
}

function verifyGeometry({ engine, host, ec, kind, bar, categories, namedSeries, barFraction, yticks, lines, value, height, seriesNames }) {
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
