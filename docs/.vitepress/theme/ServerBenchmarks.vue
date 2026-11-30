<script setup>
import { computed, ref } from "vue";
import { withBase } from "vitepress";
import server from "../../benchmarks/server.json";
import { pointCounts, serverRows } from "../../benchmarks/server-summary.mjs";

const points = ref(10000);
const rows = computed(() => serverRows(server.samples, points.value));
const charts = [
    ["cold", "One-shot export time in milliseconds"],
    ["warm", "Warm request time in milliseconds"],
    ["size", "Raw and gzipped SVG size in kilobytes"],
];
</script>

<template>
    <label class="benchmark-picker">
        Points per line
        <select v-model.number="points">
            <option v-for="count in pointCounts" :key="count" :value="count">{{ count.toLocaleString("en-US") }}</option>
        </select>
    </label>
    <div class="server-graphs">
        <img v-for="[id, label] in charts" :key="id"
             :src="withBase(`/server-benchmarks/${points}-${id}.svg`)"
             :alt="`${label} for ${points.toLocaleString('en-US')} points. Exact values in the following table.`">
    </div>
    <table aria-label="Server-side SVG export medians" class="benchmark-table">
        <thead><tr>
            <th>Renderer</th><th>One-shot (ms)</th><th>Warm (ms)</th><th>Raw SVG (bytes)</th><th>Gzip (bytes)</th>
        </tr></thead>
        <tbody><tr v-for="row in rows" :key="row.name">
            <th scope="row">{{ row.name }}</th><td>{{ row.cold.toFixed(2) }}</td><td>{{ row.warm.toFixed(2) }}</td>
            <td>{{ row.bytes.toLocaleString("en-US") }}</td><td>{{ row.gzipBytes.toLocaleString("en-US") }}</td>
        </tr></tbody>
    </table>
</template>

<style scoped>
.server-graphs {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(min(100%, 300px), 1fr));
    gap: 16px;
    margin-block: 16px;
}
.server-graphs img { width: 100%; height: auto; align-self: start; }
</style>
