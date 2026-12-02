export type LineData = ReadonlyArray<readonly [x: number, y: number] | { readonly x: number; readonly y: number }> | Float64Array;
export type Label = string | false;
export type TickFormat = "auto" | "number" | "percent" | "date" | "iso-date";
export type TickMode = "auto" | "continuous" | "integer";
export type YAxis = "left" | "right";
export type ValueAxis = "primary" | "secondary";
export type BarOrientation = "vertical" | "horizontal";
export type ObservationKey = number | string;
export type Observation = readonly [key: ObservationKey, value: number] |
    { readonly x: ObservationKey; readonly y: number };
export type Observations = readonly Observation[] | Readonly<Record<string, number>> | Float64Array;
export interface SeriesStyle {
    color?: string;
    yAxis?: YAxis;
    valueAxis?: ValueAxis;
}
export interface CartesianSeries extends SeriesStyle {
    label: string;
    data: Observations;
}
export interface KeyAxisOptions {
    type?: "auto" | "numeric" | "category" | "date";
    label?: Label;
    ticks?: number;
    categories?: readonly string[];
    domain?: readonly [min: number, max: number] | readonly [min: string, max: string];
    format?: TickFormat;
}
/** The bottom axis is the key axis on line charts and vertical bars. */
export interface BottomAxisOptions extends KeyAxisOptions {}
export interface ValueAxisOptions {
    label?: Label;
    color?: string;
    ticks?: number;
    tickMode?: TickMode;
    domain?: readonly [min: number, max: number];
    format?: Exclude<TickFormat, "date" | "iso-date">;
}
interface AxisAliases {
    key?: KeyAxisOptions;
    value?: ValueAxisOptions;
    secondaryValue?: ValueAxisOptions;
}
export interface CartesianAxes extends AxisAliases {
    bottom?: BottomAxisOptions;
    left?: ValueAxisOptions;
    right?: ValueAxisOptions;
}
export interface HorizontalCartesianAxes extends AxisAliases {
    left?: KeyAxisOptions;
    bottom?: ValueAxisOptions;
    top?: ValueAxisOptions;
}
export interface LegendOptions {
    visible?: boolean;
    position?: "top" | "right" | "bottom" | "left";
    title?: string;
}
export interface BaseOptions {
    title?: Label;
    legend?: boolean | LegendOptions;
}
export interface AxisOptions extends BaseOptions {
    xLabel?: Label;
    yLabel?: Label;
    width?: number;
    height?: number;
    xTicks?: number;
    yTicks?: number;
    yTickMode?: TickMode;
}
export interface LineAxisOptions extends AxisOptions {
    axes?: CartesianAxes;
    xDomain?: readonly [min: number, max: number];
    xTickLabels?: ReadonlyArray<{ readonly value: number; readonly label: string }>;
}
/** One [low, high] range per center point, in the same order. */
export interface LineBand {
    label: string;
    ranges: ReadonlyArray<readonly [low: number, high: number]> | Float64Array;
    color?: string;
    dashedEdges?: boolean;
}
export interface LineChartOptions extends LineAxisOptions {
    data: LineData;
    bands?: readonly LineBand[];
}
export interface LineSeries extends CartesianSeries {
    bands?: readonly LineBand[];
}
export interface MultiLineOptions extends LineAxisOptions {
    series: readonly LineSeries[];
}
export interface Bar {
    label: string;
    value: number;
    color?: string;
}
type OrientedBarAxes =
    { orientation?: "vertical"; axes?: CartesianAxes } |
    { orientation: "horizontal"; axes?: HorizontalCartesianAxes };

export type LegacyBarChartOptions = Omit<AxisOptions, "xTicks"> & OrientedBarAxes & (
    { mode?: "simple"; data: readonly Bar[] } |
    { mode: "grouped" | "stacked"; data: ReadonlyArray<{ label: string; segments: readonly Bar[] }> }
);
export interface SeriesBarOptions extends AxisOptions {
    series: readonly CartesianSeries[];
    layout?: "grouped" | "stacked";
    orientation?: "vertical";
    axes?: CartesianAxes;
}
export interface HorizontalSeriesBarOptions extends Omit<SeriesBarOptions, "orientation" | "axes"> {
    orientation: "horizontal";
    axes?: HorizontalCartesianAxes;
}
export type BarChartOptions = LegacyBarChartOptions | SeriesBarOptions | HorizontalSeriesBarOptions;
export interface PieSlice {
    label: string;
    value: number;
    color?: string;
}
export interface PieTotalFormat {
    /** Multiply the sum by this factor for display. */
    scale?: number;
    /** Number of decimal places shown in the total. */
    precision?: number;
    unit?: string;
}
export interface PieChartOptions extends BaseOptions {
    slices: readonly PieSlice[];
    /** Percent slices must total 100 when any slice is positive. */
    valueMode?: "values" | "percent";
    /** Ratio of inner to outer radius. Zero produces a solid pie. */
    innerRadius?: number;
    centerLabel?: string;
    centerTotal?: boolean | PieTotalFormat;
    width?: number;
    height?: number;
}
export interface HeatmapOptions extends BaseOptions {
    data: ReadonlyArray<{ date: string; value?: number; label?: string; categories?: readonly string[] }>;
    categories?: ReadonlyArray<{ id: string; label?: string; color?: string }>;
    startDate?: string;
    endDate?: string;
    orientation?: "monthsHorizontal" | "monthsVertical";
    cellSize?: number;
    cellGap?: number;
}
