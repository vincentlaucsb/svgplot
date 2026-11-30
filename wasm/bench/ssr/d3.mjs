import { chromium } from "@playwright/test";
import { fileURLToPath } from "node:url";

const browser = await chromium.launch();
const page = await browser.newPage();
const bundle = new URL("../dist/d3.min.js", import.meta.resolve("d3"));
await page.addScriptTag({ path: fileURLToPath(bundle) });

export function renderLine(points) {
    return page.evaluate(data => {
        const svg = d3.create("svg").attr("viewBox", "0 0 720 400");
        const x = d3.scaleLinear([-2, 102], [72, 692]);
        const y = d3.scaleLinear([-58, 58], [354, 54]);
        svg.append("g").attr("transform", "translate(0,354)")
            .call(d3.axisBottom(x).tickValues([-2, 24, 50, 76, 102]).tickSize(-300).tickPadding(9));
        svg.append("g").attr("transform", "translate(72,0)")
            .call(d3.axisLeft(y).tickValues([-58, -29, 0, 29, 58]).tickSize(-620).tickPadding(9));
        svg.selectAll(".tick line").attr("stroke", "#ddd");

        const line = d3.line().x(point => x(point[0])).y(point => y(point[1]));
        svg.append("path").attr("d", line(data)).attr("fill", "none").attr("stroke", "#2563eb");
        svg.selectAll("circle").data(data).join("circle")
            .attr("cx", point => x(point[0])).attr("cy", point => y(point[1]))
            .attr("r", 3.2).attr("fill", "#2563eb");
        return new XMLSerializer().serializeToString(svg.node());
    }, points);
}

export function close() {
    return browser.close();
}
