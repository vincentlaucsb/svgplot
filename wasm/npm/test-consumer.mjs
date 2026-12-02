import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { cp, mkdtemp, readFile, readdir, rm } from "node:fs/promises";
import { createServer } from "node:http";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { chromium } from "@playwright/test";
import ts from "typescript";

const manifest = JSON.parse(await readFile(new URL("./manifest.json", import.meta.url), "utf8"));
const tarball = fileURLToPath(new URL(`../../out/npm/${manifest.name}-${manifest.version}.tgz`, import.meta.url));
const app = await mkdtemp(join(tmpdir(), "svgplot-consumer-"));
function npm(...args) {
    execFileSync(process.execPath, [process.env.npm_execpath, ...args], { cwd: app, stdio: "inherit" });
}

let server, browser;
try {
    for (const file of ["package.json", "package-lock.json", "tsconfig.json", "index.html", "main.ts", "offline.ts", "cartesian-contract.ts"]) {
        await cp(new URL("./consumer/" + file, import.meta.url), join(app, file));
    }
    await cp(new URL("../../docs/examples/cartesian-series.ts", import.meta.url), join(app, "cartesian-series.ts"));
    npm("ci", "--no-audit", "--no-fund");
    npm("install", "--no-save", "--no-audit", "--no-fund", tarball);
    npm("run", "build");
    npm("exec", "--", "esbuild", "offline.ts", "--bundle", "--platform=browser", "--format=cjs",
        "--target=es2022", "--outfile=offline.cjs");
    const embedded = await readFile(join(app, "offline.cjs"), "utf8");
    const standalone = await readFile(join(app, "node_modules", manifest.name, "line-engine.wasm"));
    assert.ok(embedded.includes(standalone.toString("base64")), "Embedded bundle did not contain the packaged WASM");
    const networkNames = new Set(["fetch", "XMLHttpRequest", "WebSocket", "EventSource", "WebTransport",
        "sendBeacon", "requestUrl"]);
    const bundle = ts.createSourceFile("offline.cjs", embedded, ts.ScriptTarget.Latest, false, ts.ScriptKind.JS);
    function checkNetworkReferences(node) {
        const name = ts.isIdentifier(node) ? node.text :
            ts.isElementAccessExpression(node) && ts.isStringLiteralLike(node.argumentExpression)
                ? node.argumentExpression.text : undefined;
        const request = (ts.isPropertyAccessExpression(node) && node.name.text === "request") ||
            (ts.isElementAccessExpression(node) && name === "request");
        assert.ok(!networkNames.has(name) && !request, `Network API in embedded bundle: ${name ?? "request"}`);
        ts.forEachChild(node, checkNetworkReferences);
    }
    checkNetworkReferences(bundle);

    // Serve only production output under the deployment prefix. A root-relative
    // WASM request or a request for a source file must get a real 404.
    const dist = join(app, "dist");
    const files = new Map([["/demo/", await readFile(join(dist, "index.html"))]]);
    for (const name of await readdir(join(dist, "assets"))) {
        files.set("/demo/assets/" + name, await readFile(join(dist, "assets", name)));
    }
    server = createServer((req, res) => {
        const file = files.get(req.url);
        if (!file) return res.writeHead(404).end();
        const type = req.url.endsWith(".wasm") ? "application/wasm" : req.url.endsWith(".js") ? "text/javascript" : "text/html";
        res.writeHead(200, { "Content-Type": type }).end(file);
    });
    await new Promise(resolve => server.listen(0, "127.0.0.1", resolve));
    const origin = `http://127.0.0.1:${server.address().port}`;
    browser = await chromium.launch();
    const page = await browser.newPage();
    const errors = [], wasmResponses = [];
    page.on("pageerror", error => {
        errors.push(error.message);
        console.error(error);
    });
    page.on("response", response => {
        if (new URL(response.url()).pathname.endsWith(".wasm")) wasmResponses.push(response);
        if (!response.ok()) errors.push(`${response.status()} ${response.url()}`);
    });
    await page.goto(origin + "/demo/");
    await page.locator("#calendar rect.heatmap-cell title", { hasText: "Run" }).first().waitFor({ state: "attached" });
    await page.locator("#pie .pie-center-total").waitFor({ state: "attached" });
    for (const [id, title] of [["lines", "Station readings"], ["bars", "Orders"], ["calendar", "Activity"], ["pie", "Allocation"]]) {
        const svg = page.locator(`#${id} > svg`);
        assert.equal(await svg.isVisible(), true);
        assert.equal(await svg.locator("text").filter({ hasText: new RegExp("^" + title + "$") }).count(), 1);
    }
    assert.equal(await page.locator("#bars rect.bar").count(), 2);
    assert.equal(await page.locator("#pie .pie-slice").count(), 2);
    assert.equal(await page.locator("#pie .pie-center-total").textContent(), "45 min");
    await page.locator("#weekly-bars .bar-right").first().waitFor({ state: "attached" });
    assert.equal(await page.locator("#weekly-bars .bar-category-region").count(), 4);
    assert.equal(await page.locator("#weekly-lines .axis-right").count(), 1);
    assert.equal(wasmResponses.length, 1, "Expected one shared WASM request");
    const [wasm] = wasmResponses;
    assert.equal(new URL(wasm.url()).origin, origin);
    assert.match(new URL(wasm.url()).pathname, /^\/demo\/assets\/.+\.wasm$/);
    assert.equal(wasm.status(), 200);
    assert.match(wasm.headers()["content-type"], /^application\/wasm\b/);
    assert.deepEqual([...(await wasm.body()).subarray(0, 4)], [0, 97, 115, 109]);

    const lines = page.locator("#lines");
    assert.equal(await lines.locator("path.line-series").count(), 2);
    assert.deepEqual(await lines.locator(".x-tick").allTextContents(), ["Apr 1", "Apr 3", "Apr 5"]);
    assert.equal(await lines.locator("use.line-marker").count(), 6);
    assert.equal(await lines.locator(".line-band path").count(), 2);
    assert.ok((await lines.locator(".legend-label").allTextContents()).includes("North interval"));
    const before = await lines.evaluateHandle(host => ({
        nodes: [...host.querySelectorAll("*")],
        paths: [...host.querySelectorAll("path.line-series")].map(p => p.getAttribute("d")),
        ys: [...host.querySelectorAll("use.line-marker")].map(m => m.getAttribute("y")),
        band: host.querySelector(".line-band path").getAttribute("d"),
    }));
    await page.getByRole("button", { name: "Update readings" }).click();
    await page.waitForFunction(old => [...document.querySelectorAll("#lines path.line-series")]
        .every((p, i) => p.getAttribute("d") !== old.paths[i]), before);
    assert.equal(await lines.evaluate((host, old) => {
        const nodes = [...host.querySelectorAll("*")];
        const markers = host.querySelectorAll("use.line-marker");
        return nodes.length === old.nodes.length && nodes.every((n, i) => n === old.nodes[i]) &&
            [1, 4].every(i => markers[i].getAttribute("y") !== old.ys[i]) &&
            host.querySelector(".line-band path").getAttribute("d") !== old.band;
    }, before), true, "Redraw must reuse both paths and all markers while moving both middle points");
    assert.deepEqual(errors, []);

    const offlineContext = await browser.newContext({ offline: true, timezoneId: "America/Phoenix" });
    const offlinePage = await offlineContext.newPage();
    const requests = [];
    offlinePage.on("request", request => requests.push(request.url()));
    await offlinePage.setContent('<div id="lines"></div><div id="bars"></div><div id="pie"></div>');
    await offlinePage.addScriptTag({ content: `(() => {
        const module = { exports: {} }, exports = module.exports;
        ${embedded}
        globalThis.drawOffline = module.exports.drawOffline;
    })();` });
    assert.deepEqual(await offlinePage.evaluate(async () => {
        const { line, bars, pie, singleton } = await globalThis.drawOffline();
        const singleChart = new DOMParser().parseFromString(singleton, "image/svg+xml");
        return [line.querySelectorAll(".line-marker").length, line.querySelectorAll(".line-band path").length,
            bars.querySelectorAll(".bar").length, bars.querySelectorAll(".axis-top").length,
            pie.querySelectorAll(".pie-slice").length,
            [...singleChart.querySelectorAll(".y-tick")].map(label => label.textContent)];
    }), [2, 2, 2, 1, 1, ["122.5", "123", "123.5", "124", "124.5"]]);
    assert.deepEqual(requests, [], "Embedded chart draws made a network request");
    await offlineContext.close();
    console.log("CommonJS embedded line, bar and pie renders passed with networking disabled.");
    console.log(`Verified ${manifest.name}@${manifest.version} in Chromium ${browser.version()} at /demo/.`);
    console.log(`Four chart types rendered, all line nodes retained, WASM loaded from ${new URL(wasm.url()).pathname}`);
} finally {
    await browser?.close();
    if (server?.listening) await new Promise(resolve => server.close(resolve));
    await rm(app, { recursive: true, force: true });
}
