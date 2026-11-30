export async function drawPlotly(host, config, { xy, lines, segmentValue, iteration }) {
    const { categories, bar, namedSeries, seriesNames, seriesColors, multiLine, kind, width,
        height, title, xLabel, xticks, labels, yLabel, yticks, ytickLabel, barFraction } = config;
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
