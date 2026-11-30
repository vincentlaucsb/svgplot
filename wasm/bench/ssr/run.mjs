import assert from "node:assert/strict";
import { execFileSync, spawn } from "node:child_process";
import { createHash } from "node:crypto";
import { readFile, writeFile } from "node:fs/promises";
import { cpus } from "node:os";
import { fileURLToPath } from "node:url";
import { gzipSync } from "node:zlib";
import { chromium } from "@playwright/test";

const engines = ["svgplot", "echarts", "d3", "pygal"];
const sizes = [100, 1000, 10000];
const rounds = 7;
const samples = [];
const nodeWorker = fileURLToPath(new URL("./worker.mjs", import.meta.url));
const pythonWorker = fileURLToPath(new URL("./pygal_worker.py", import.meta.url));
const python = process.env.SVGPLOT_BENCH_PYTHON || "python";

function pointsFor(size, phase) {
    const points = Array.from({ length: size }, (_, i) => [
        i * 100 / (size - 1),
        44 * Math.sin(i * 6 * Math.PI / (size - 1) + phase),
    ]);
    points[0][1] = -50;
    points[size - 1][1] = 50;
    return points;
}

async function verify(page, bytes, engine, points) {
    const result = await page.evaluate(({ svg, engine, count }) => {
        const doc = new DOMParser().parseFromString(svg, "image/svg+xml");
        const root = doc.documentElement;
        const svgNamespace = "http://www.w3.org/2000/svg";
        if (root.localName !== "svg" || root.namespaceURI !== svgNamespace ||
            doc.getElementsByTagNameNS("*", "parsererror").length) {
            throw new Error(`${engine} returned invalid SVG`);
        }
        const markers = {
            svgplot: "use.line-marker",
            echarts: "[ecmeta_data_index]",
            d3: "circle",
            pygal: "circle.dot",
        };
        const dots = root.querySelectorAll(markers[engine]);
        const output = {
            labels: [...root.getElementsByTagNameNS(svgNamespace, "text")]
                .map(node => Number(node.textContent.trim().replace("−", "-"))).sort((a, b) => a - b),
            marks: dots.length,
        };
        if (engine === "pygal") {
            const background = root.querySelector("g.plot > rect");
            output.viewBox = root.getAttribute("viewBox");
            output.plot = ["width", "height"].map(name => Number(background.getAttribute(name)));
            output.origin = background.parentElement.getAttribute("transform");
            output.externalScripts = root.querySelectorAll("script[href], script[xlink\\:href]").length;
            // Check the endpoints and the point at the middle index on the projected path.
            output.dots = [0, Math.floor(count / 2), count - 1].map(index =>
                ["cx", "cy", "r"].map(name => Number(dots[index].getAttribute(name))));
        }
        return output;
    }, { svg: bytes.toString("utf8"), engine, count: points.length });

    assert.deepEqual(result.labels, [-58, -29, -2, 0, 24, 29, 50, 58, 76, 102], `${engine} ticks`);
    assert.equal(result.marks, points.length, `${engine} marker count`);
    if (engine === "pygal") {
        assert.equal(result.viewBox, "0 0 720 400");
        assert.deepEqual(result.plot, [620, 300]);
        assert.match(result.origin, /^translate\(72,\s*54\)$/);
        assert.equal(result.externalScripts, 0);
        [0, Math.floor(points.length / 2), points.length - 1].forEach((index, check) => {
            const [x, y] = points[index];
            const [cx, cy, radius] = result.dots[check];
            assert.ok(Math.abs(cx - (x + 2) * 620 / 104) < 1e-8);
            assert.ok(Math.abs(cy - (58 - y) * 300 / 116) < 1e-8);
            assert.equal(radius, 3.2);
        });
    }
}

// Each worker returns a little-endian uint32 byte count followed by the complete UTF-8 SVG.
async function* responses(stdout) {
    const header = Buffer.alloc(4);
    let headerBytes = 0;
    let body;
    let bodyBytes = 0;

    for await (const chunk of stdout) {
        let offset = 0;
        while (offset < chunk.length) {
            if (headerBytes < header.length) {
                const copied = chunk.copy(header, headerBytes, offset);
                headerBytes += copied;
                offset += copied;
                if (headerBytes < header.length) break;
                body = Buffer.allocUnsafe(header.readUInt32LE());
            }
            const copied = chunk.copy(body, bodyBytes, offset);
            bodyBytes += copied;
            offset += copied;
            if (bodyBytes === body.length) {
                yield body;
                headerBytes = 0;
                bodyBytes = 0;
            }
        }
    }
    assert.equal(headerBytes, 0, "Worker returned a truncated response");
}

async function render(worker, output, points) {
    let timedOut = false;
    const timer = setTimeout(() => {
        timedOut = true;
        worker.kill();
    }, 60000);
    try {
        worker.stdin.write(JSON.stringify(points) + "\n");
        const response = await output.next();
        assert.ok(!timedOut, "Render timed out");
        assert.ok(!response.done, "Worker exited before returning SVG");
        return response.value;
    } finally {
        clearTimeout(timer);
    }
}

async function measure(engine, size, round, page) {
    const coldInput = pointsFor(size, round);
    const [command, args] = engine === "pygal"
        ? [python, [pythonWorker]]
        : [process.execPath, [nodeWorker, engine]];
    const start = performance.now();
    const worker = spawn(command, args, { stdio: ["pipe", "pipe", "inherit"] });
    // Report child startup and write errors via the response stream.
    worker.on("error", error => worker.stdout.destroy(error));
    worker.stdin.on("error", error => worker.stdout.destroy(error));
    const exited = new Promise(resolve => worker.once("close", resolve));
    const output = responses(worker.stdout);
    try {
        for (let request = 0; request <= 4; request++) {
            const points = request ? pointsFor(size, round + request / 5) : coldInput;
            const begin = request ? performance.now() : start;
            const bytes = await render(worker, output, points);
            const ms = performance.now() - begin;
            await verify(page, bytes, engine, points);
            const gzipBytes = gzipSync(bytes, { level: 6 }).length;
            samples.push({ engine, size, round, request, ms, bytes: bytes.length, gzipBytes });
        }
    } finally {
        worker.stdin.end();
        await exited;
    }
    assert.equal(await exited, 0, engine + " worker exit code");
}

const root = new URL("../../../", import.meta.url);
const lock = JSON.parse(await readFile(new URL("package-lock.json", root)));
const pythonVersions = JSON.parse(execFileSync(python, [pythonWorker, "--versions"], { encoding: "utf8" }));
const wasm = await readFile(new URL("out/wasm-line/line-engine.wasm", root));
const browser = await chromium.launch();
const environment = {
    cpu: cpus()[0].model, os: process.platform, arch: process.arch, node: process.version,
    chromium: browser.version(), svgplot: lock.version,
    echarts: lock.packages["node_modules/echarts"].version, d3: lock.packages["node_modules/d3"].version,
    ...pythonVersions,
    wasmSha256: createHash("sha256").update(wasm).digest("hex"),
};
try {
    const page = await browser.newPage();
    for (let round = 0; round < rounds; round++) {
        for (const size of sizes) {
            for (let offset = 0; offset < engines.length; offset++) {
                await measure(engines[(round + offset) % engines.length], size, round, page);
            }
        }
        console.log(`Completed round ${round + 1} of ${rounds}`);
    }
} finally {
    await browser.close();
}
await writeFile(new URL("docs/benchmarks/server.json", root), JSON.stringify({ environment, samples }, null, 2) + "\n");
