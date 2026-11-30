const renderer = await import(`./${process.argv[2]}.mjs`);

process.on("message", async points => {
    try {
        process.send(await renderer.renderLine(points));
    } catch (error) {
        console.error(error);
        process.exitCode = 1;
        process.disconnect();
    }
});
process.on("disconnect", async () => { await renderer.close?.(); });
