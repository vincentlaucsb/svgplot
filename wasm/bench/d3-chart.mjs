import "/d3.js";

export function createChart(host, config) {
    const { d3 } = window;
    const { width, height, kind, bar, categories, title, xLabel, yLabel,
        xticks, yticks, labels, names, colors } = config;
    const legend = names.length > 1;
    const left = 74, right = width - 30, top = 52, bottom = height - (legend ? 80 : 57);
    const categoryIds = d3.range(categories);
    const x = bar ? d3.scaleBand(categoryIds, [left, right]) :
        d3.scaleLinear([xticks[0], xticks.at(-1)], [left, right]);
    const y = d3.scaleLinear([yticks[0], yticks.at(-1)], [bottom, top]);
    const svg = d3.select(host).append("svg")
        .attr("width", width).attr("height", height).attr("viewBox", `0 0 ${width} ${height}`)
        .attr("font-family", "sans-serif").attr("fill", "#222");
    svg.append("g").attr("class", "y-axis").attr("transform", `translate(${left},0)`)
        .call(d3.axisLeft(y).tickValues(yticks).tickFormat(value => Number(value.toFixed(1)))
            .tickSizeInner(left - right).tickSizeOuter(0))
        .call(axis => axis.selectAll(".tick line").attr("stroke-opacity", 0.15))
        .call(axis => axis.selectAll(".tick text").attr("x", -9));
    const xAxis = svg.append("g").attr("class", "x-axis").attr("transform", `translate(0,${bottom})`)
        .call(d3.axisBottom(x).tickValues(xticks).tickSizeOuter(0)
            .tickFormat(bar ? i => labels.get(i) : d3.format("~g")));
    if (!bar) xAxis.selectAll(".tick").append("line").attr("y2", top - bottom).attr("stroke", "#ddd");
    const label = (value, x, y, size) => svg.append("text").attr("x", x).attr("y", y)
        .attr("text-anchor", "middle").attr("font-size", size).text(value);
    label(title, width / 2, 28, 18).attr("font-weight", "bold");
    label(xLabel, (left + right) / 2, bottom + 42, 13);
    label(yLabel, -(top + bottom) / 2, 22, 13).attr("transform", "rotate(-90)");
    if (legend) {
        const items = svg.append("g").attr("class", "legend").selectAll("g")
            .data(names).join("g")
            .attr("transform", (_, s) => `translate(${width / 2 + (s - names.length / 2) * 82},${height - 12})`);
        items.append("rect").attr("y", -10).attr("width", 10).attr("height", 10)
            .attr("fill", (_, s) => colors[s]);
        items.append("text").attr("x", 15).attr("font-size", 12).text(name => name);
    }
    const groups = svg.append("g").attr("class", "marks").selectAll("g").data(names).join("g")
        .attr("class", "series").attr("fill", (_, s) => colors[s]);
    if (!bar) {
        const path = d3.line().x(point => x(point[0])).y(point => y(point[1]));
        const paths = groups.append("path").attr("class", "line-series").attr("fill", "none")
            .attr("stroke", (_, s) => colors[s]).attr("stroke-width", 2.4);
        return lines => {
            const series = lines.map(xy => categoryIds.map(i => [xy[2 * i], xy[2 * i + 1]]));
            paths.data(series).attr("d", path);
            groups.data(series).selectAll("circle").data(points => points)
                .join(enter => enter.append("circle").attr("r", 3.2).attr("cx", point => x(point[0])))
                .attr("cy", point => y(point[1]));
        };
    }
    const keys = d3.range(names.length);
    const stack = d3.stack().keys(keys);
    const grouped = kind === "grouped";
    const barWidth = x.bandwidth() * (grouped ? 0.1656 : 0.64);
    const offset = (series, i) => {
        const center = x(i) + (x.bandwidth() - barWidth) / 2;
        return grouped ? center + (series - (names.length - 1) / 2) * x.bandwidth() * 0.1848 : center;
    };
    return (_, value) => {
        const data = categoryIds.map(i => keys.map(s => value(i, s)));
        const series = kind === "stacked" ? stack(data) : keys.map(s => data.map(row => [0, row[s]]));
        groups.data(series).each(function (bars, s) {
            d3.select(this).selectAll("rect").data(bars)
                .join(enter => enter.append("rect").attr("x", (_, i) => offset(s, i)).attr("width", barWidth))
                .attr("y", extent => y(extent[1]))
                .attr("height", extent => y(extent[0]) - y(extent[1]));
        });
    };
}
