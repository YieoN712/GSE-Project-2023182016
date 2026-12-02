import { createServer } from "node:http";
import { open, readFile } from "node:fs/promises";
import { join } from "node:path";

const snapshotPath = join(process.env.LOCALAPPDATA, "GrayDawn", "npc_monitor.json");
const host = "127.0.0.1";
const port = 8765;
const assets = new Map([
    ["/", ["index.html", "text/html"]],
    ["/monitor.css", ["monitor.css", "text/css"]],
    ["/monitor.js", ["monitor.js", "text/javascript"]],
]);

function send(res, status, type, body) {
    res.writeHead(status, {
        "Content-Type": `${type}; charset=utf-8`,
        "Cache-Control": "no-store",
        "X-Content-Type-Options": "nosniff",
        "Content-Security-Policy": "default-src 'self'; frame-ancestors 'none'; base-uri 'none'",
    });
    res.end(body);
}

const server = createServer(async (req, res) => {
    if (req.headers.host !== `${host}:${port}`) {
        return send(res, 403, "text/plain", "Use the local address printed by the monitor.");
    }
    if (req.method !== "GET") {
        return send(res, 405, "text/plain", "GET only");
    }

    if (req.url === "/snapshot") {
        try {
            const file = await open(snapshotPath, "r");
            let updatedAt, snapshot;
            try {
                updatedAt = (await file.stat()).mtimeMs;
                snapshot = JSON.parse(await file.readFile("utf8"));
            } finally {
                await file.close();
            }
            if (snapshot?.version !== 1 || !Array.isArray(snapshot.towns)) {
                return send(res, 422, "application/json", '{"error":"unsupported_snapshot"}');
            }
            return send(res, 200, "application/json", JSON.stringify({ updatedAt, snapshot }));
        } catch (error) {
            const missing = error.code === "ENOENT";
            return send(res, missing ? 404 : 503, "application/json",
                JSON.stringify({ error: missing ? "waiting" : "unavailable" }));
        }
    }

    const asset = assets.get(req.url);
    if (!asset) {
        return send(res, 404, "text/plain", "Not found");
    }
    try {
        const content = await readFile(new URL(asset[0], import.meta.url));
        return send(res, 200, asset[1], content);
    } catch {
        return send(res, 500, "text/plain", "Monitor assets unavailable");
    }
});

server.listen(port, host, () => console.log(`Gray Dawn NPC monitor: http://${host}:${port}/`));
