export function drawECharts(ec, config, { lines, segmentValue, iteration }) {
    const { segmented, seriesNames, categories, kind, echartsBarWidth, seriesColors, multiLine, bar,
        title, namedSeries, xLabel, labels, xticks, yLabel, yticks, ytickLabel } = config;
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
}
