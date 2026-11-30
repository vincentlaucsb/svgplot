import { createLineRenderer } from "../../../out/wasm-line/embedded/index.js";

const renderer = await createLineRenderer();

export function renderLine(points) {
    const coordinates = new Float64Array(points.length * 2);
    for (const [i, [x, y]] of points.entries()) {
        coordinates[2 * i] = x;
        coordinates[2 * i + 1] = y;
    }
    return renderer.renderLine(coordinates);
}
