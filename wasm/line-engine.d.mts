import type { AxisOptions, LegacyBarChartOptions, HeatmapOptions, HorizontalSeriesBarOptions, MultiLineOptions, PieChartOptions, SeriesBarOptions } from "./chart-types.js";
type LineUpdate = { svg: string; frame: number[] } | { path: string; origins: string };
type BarFrame = { minimum: number; maximum: number; integer: boolean };
export default function createEngine(options?: {
    wasmBinary?: Uint8Array;
    locateFile?: (filename: string) => string;
}): Promise<{
    renderLine(coordinates: Float64Array): string;
    prepareLineUpdate(coordinates: Float64Array, frame: number[] | undefined): LineUpdate;
    configuredLineUpdate(coordinates: Float64Array, frame: number[] | undefined, options: AxisOptions): LineUpdate;
    multiLineUpdate(options: MultiLineOptions, frame: number[] | undefined):
        { svg: string; frame: number[] } | { lines: { path: string; origins: string; bands?: string[][] }[] };
    renderChart(kind: "line", options: MultiLineOptions): string;
    renderChart(kind: "bar", options: LegacyBarChartOptions): string;
    normalizeNumericSeries(series: MultiLineOptions["series"]): Float64Array[] | undefined;
    renderSeriesChart(kind: "line", options: MultiLineOptions): string;
    renderSeriesChart(kind: "bar", options: SeriesBarOptions | HorizontalSeriesBarOptions): string;
    renderChart(kind: "heatmap", options: HeatmapOptions): string;
    renderChart(kind: "pie", options: PieChartOptions): string;
    barUpdate(options: LegacyBarChartOptions, values: Float64Array, previous: BarFrame | undefined, ends: Uint32Array | undefined):
        { svg: string; frame: BarFrame; indices?: Uint32Array } | { geometry: string };
}>;
