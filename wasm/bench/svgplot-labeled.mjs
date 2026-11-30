export async function drawSvgplot(api, host, config, { xy, lines, segmentValue }) {
    const { width, height, title, xLabel, yLabel, segmented, categories, labels,
        seriesNames, seriesColors, kind, bar, count, color, multiLine } = config;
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
}
