import * as echarts from "echarts";

export function renderLine(points) {
    const chart = echarts.init(null, null, {
        renderer: "svg",
        ssr: true,
        width: 720,
        height: 400,
    });

    try {
        const axis = { type: "value", axisLine: { onZero: false }, axisLabel: { hideOverlap: false } };
        chart.setOption({
            animation: false,
            grid: { left: 72, right: 28, top: 54, bottom: 46, outerBoundsMode: "none" },
            xAxis: { ...axis, min: -2, max: 102, interval: 26, splitLine: { show: true } },
            yAxis: { ...axis, min: -58, max: 58, interval: 29 },
            series: [{
                type: "line",
                data: points,
                symbol: "circle",
                symbolSize: 6.4,
                showAllSymbol: true,
                itemStyle: { color: "#2563eb" },
            }],
        });
        return chart.renderToSVGString();
    } finally {
        chart.dispose();
    }
}
