/** Self-contained chart entry point. The renderer initializes lazily from compiled-in bytes. */
export { lineChart, barChart, heatmapChart, createLineRenderer, dateAxis, formatDate } from "./line.js";
export type { LineRenderer, MountedLine } from "./line.js";
export type * from "./chart-types.js";
