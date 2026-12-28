import { readFile } from "node:fs/promises";
import { createServer } from "node:http";
import { join } from "node:path";

const root = process.argv[2] ?? "build/web";
const routes = new Map([
    ["/", ["index.html", "text/html"]],
    ["/olivia.wasm", ["olivia.wasm", "application/wasm"]]
]);

createServer(async (request, response) => {
    const route = routes.get(request.url);
    if (!route) return response.writeHead(404).end();
    try {
        const data = await readFile(join(root, route[0]));
        response.writeHead(200, { "Content-Type": route[1], "Cache-Control": "no-store" }).end(data);
    } catch {
        response.writeHead(404).end("Build the Web target first.");
    }
}).listen(8153, "127.0.0.1", () => console.log("Olivia running at http://127.0.0.1:8153/"));
