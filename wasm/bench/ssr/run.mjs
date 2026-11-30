import assert from "node:assert/strict";
import { fork } from "node:child_process";
import { createHash } from "node:crypto";
import { once } from "node:events";
import { readFile, writeFile } from "node:fs/promises";
import { cpus } from "node:os";
import { gzipSync } from "node:zlib";
import { chromium } from "@playwright/test";

const engines = ["svgplot", "echarts", "d3"];
const sizes = [100, 1000, 10000];
const rounds = 7;
const samples = [];
const workerFile = new URL("./worker.mjs", import.meta.url);

function pointsFor(size, phase) {
    const points = Array.from({ length: size }, (_, i) => [
        i * 100 / (size - 1),
        44 * Math.sin(i * 6 * Math.PI / (size - 1) + phase),
    ]);
    points[0][1] = -50;
    points[size - 1][1] = 50;
    return points;
}

function verify(svg, engine, count) {
    assert.match(svg, /^\s*<svg\b/);
    assert.match(svg, /<\/svg>\s*$/);
    const labels = [...svg.matchAll(/<text\b[^>]*>([^<]*)<\/text>/g)]
        .map(match => Number(match[1].replace("\u2212", "-"))).sort((a, b) => a - b);
    assert.deepEqual(labels, [-58, -29, -2, 0, 24, 29, 50, 58, 76, 102]);
    const marker = { svgplot: /<use class="line-marker\b/g, echarts: /ecmeta_data_index="/g, d3: /<circle\b/g };
    assert.equal([...svg.matchAll(marker[engine])].length, count, `${engine} marker count`);
}

function render(worker, points) {
    return new Promise((resolve, reject) => {
        const timer = setTimeout(() => fail(new Error("Render timed out")), 60000);
        function cleanup() {
            clearTimeout(timer);
            worker.off("message", success);
            worker.off("exit", exited);
            worker.off("error", fail);
        }
        function success(svg) { cleanup(); resolve(svg); }
        function fail(error) { cleanup(); reject(error); }
        function exited(code) { fail(new Error(`Worker exited before returning SVG (${code})`)); }
        worker.once("message", success);
        worker.once("exit", exited);
        worker.once("error", fail);
        worker.send(points, error => { if (error) fail(error); });
    });
}

async function measure(engine, size, round) {
    const coldInput = pointsFor(size, round);
    const start = performance.now();
    const worker = fork(workerFile, [engine], { serialization: "advanced" });
    const exited = once(worker, "exit");
    try {
        for (let request = 0; request <= 4; request++) {
            const points = request ? pointsFor(size, round + request / 5) : coldInput;
            const begin = request ? performance.now() : start;
            const svg = await render(worker, points);
            const ms = performance.now() - begin;
            verify(svg, engine, size);
            const bytes = Buffer.from(svg, "utf8");
            const gzipBytes = gzipSync(bytes, { level: 6 }).length;
            samples.push({ engine, size, round, request, ms, bytes: bytes.length, gzipBytes });
        }
    } finally {
        if (worker.connected) worker.disconnect();
        await exited;
    }
}

const root = new URL("../../../", import.meta.url);
const lock = JSON.parse(await readFile(new URL("package-lock.json", root)));
const browser = await chromium.launch();
const environment = {
    cpu: cpus()[0].model, os: process.platform, arch: process.arch, node: process.version,
    chromium: browser.version(), svgplot: lock.version,
    echarts: lock.packages["node_modules/echarts"].version, d3: lock.packages["node_modules/d3"].version,
    wasmSha256: createHash("sha256").update(await readFile(new URL("out/wasm-line/line-engine.wasm", root))).digest("hex"),
};
await browser.close();
for (let round = 0; round < rounds; round++) {
    for (const size of sizes) {
        for (let offset = 0; offset < engines.length; offset++) {
            await measure(engines[(round + offset) % engines.length], size, round);
        }
    }
    console.log(`Completed round ${round + 1} of ${rounds}`);
}
await writeFile(new URL("docs/benchmarks/server.json", root), JSON.stringify({ environment, samples }, null, 2) + "\n");
