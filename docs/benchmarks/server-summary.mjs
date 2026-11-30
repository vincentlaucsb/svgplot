export const pointCounts = [100, 1000, 10000];

const renderers = [
    ["svgplot", "svgplot-wasm"],
    ["echarts", "ECharts SSR"],
    ["d3", "D3 + Chromium"],
    ["pygal", "Pygal (CPython)"],
];

function median(values) {
    values.sort((a, b) => a - b);
    const middle = Math.floor(values.length / 2);
    return (values[middle] + values[Math.floor((values.length - 1) / 2)]) / 2;
}

export function serverRows(samples, size) {
    return renderers.map(([engine, name]) => {
        const exports = samples.filter(sample => sample.size === size && sample.engine === engine);
        const cold = exports.filter(sample => sample.request === 0);
        const warm = exports.filter(sample => sample.request > 0);
        if (!cold.length || !warm.length) throw new Error(`Missing ${engine} timings at ${size} points`);
        return {
            name, cold: median(cold.map(s => s.ms)), warm: median(warm.map(s => s.ms)),
            bytes: median(exports.map(s => s.bytes)), gzipBytes: median(exports.map(s => s.gzipBytes)),
        };
    });
}
