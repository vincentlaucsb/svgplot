import { createInterface } from "node:readline";
import { once } from "node:events";

const renderer = await import(`./${process.argv[2]}.mjs`);
try {
    for await (const line of createInterface({ input: process.stdin, crlfDelay: Infinity })) {
        const bytes = Buffer.from(await renderer.renderLine(JSON.parse(line)), "utf8");
        const header = Buffer.alloc(4);
        header.writeUInt32LE(bytes.length);
        process.stdout.write(header);
        if (!process.stdout.write(bytes)) await once(process.stdout, "drain");
    }
} finally {
    await renderer.close?.();
}
