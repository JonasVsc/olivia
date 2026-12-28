// Capture a built Olivia page in a local Chromium-based browser.
// Keep the browser profile and the unscaled canvas readbacks in the build tree.
import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { createServer } from "node:http";
import { resolve } from "node:path";

const [tree, browser] = process.argv.slice(2);
assert(tree && browser, "Usage: node tests/capture.mjs <web-build> <browser-executable>");
const wasm = readFileSync(resolve(tree, "olivia.wasm"));
const html = readFileSync(resolve(tree, "index.html"), "utf8");

// Drive the actual page's callback at exact times. Copy each canvas in
// the same task as the submission, before the browser composites it.
function replay() {
    const report = (path, body) => fetch(path, { method: "POST", body });
    const output = document.querySelector("output");
    new MutationObserver(() => report("/error", output.textContent)).observe(output, { childList: true });
    const size = (w, h) => {
        Object.defineProperties(window, {
            innerWidth: { value: w, configurable: true },
            innerHeight: { value: h, configurable: true },
            devicePixelRatio: { value: 1, configurable: true }
        });
        dispatchEvent(new Event("resize"));
    };
    size(960, 540);
    let tick;
    window.requestAnimationFrame = callback => {
        if (!tick) setTimeout(() => run().catch(error => report("/error", String(error))), 0);
        tick = callback;
        return 1;
    };
    async function run() {
        const frame = document.createElement("canvas");
        frame.width = 960;
        frame.height = 540;
        const context = frame.getContext("2d", { willReadFrequently: true });
        function read() {
            context.drawImage(document.querySelector("canvas"), 0, 0);
            return context.getImageData(0, 0, 960, 540).data;
        }
        tick(0);
        const front = read();
        const png = await new Promise(resolve => frame.toBlob(resolve));
        size(540, 960);
        tick(0);
        size(0, 0);
        tick(0);
        size(960, 540);
        tick(0);
        const same = image => image.every((x, i) => x === front[i]);
        if (!same(read())) throw new Error("Resize changed the restored view.");
        const key = (type, code) => dispatchEvent(new KeyboardEvent(type, { code }));
        key("keydown", "ArrowRight");
        for (let i = 1; i <= 8; ++i) tick(i * 62.5);
        key("keyup", "ArrowRight");
        const orbit = read();
        if (same(orbit)) throw new Error("No movement.");
        key("keydown", "KeyA");
        for (let i = 9; i <= 16; ++i) tick(i * 62.5);
        key("keyup", "KeyA");
        if (!same(read())) throw new Error("Return changed the initial view.");
        const { vendor, architecture, device, description } = (await navigator.gpu.requestAdapter()).info;
        await report("/front", front);
        await report("/orbit", orbit);
        await report("/png", png);
        await report("/done", JSON.stringify({ vendor, architecture, device, description }));
    }
}

const sample = '<img hidden src="/wait"><script>(' + replay + ')()</script>';
const page = html.replace('<script type="module">', () => sample + '<script type="module">');
let wait, result, failure;
const server = createServer(async (req, res) => {
    if (req.url === "/") return res.writeHead(200, { "Content-Type": "text/html" }).end(page);
    if (req.url === "/olivia.wasm") {
        return res.writeHead(200, { "Content-Type": "application/wasm" }).end(wasm);
    }
    if (req.url === "/wait") {
        wait = res; // Keep --dump-dom alive until the asynchronous readback finishes.
        return;
    }
    if (req.method !== "POST") return res.writeHead(404).end();
    const chunks = [];
    for await (const chunk of req) chunks.push(chunk);
    const body = Buffer.concat(chunks);
    if (req.url === "/front" || req.url === "/orbit") {
        const rgb = body.filter((_, i) => i % 4 !== 3);
        writeFileSync(resolve(tree, req.url.slice(1) + ".ppm"),
                      Buffer.concat([Buffer.from("P6\n960\n540\n255\n"), rgb]));
    } else if (req.url === "/png") {
        writeFileSync(resolve(tree, "front.png"), body);
    } else if (req.url === "/done" || req.url === "/error") {
        if (req.url === "/error") failure = body.toString();
        else result = body.toString();
        wait?.end();
    }
    res.end();
});
server.listen(0, "127.0.0.1", () => {
    const profile = mkdtempSync(resolve(tree, "capture-"));
    const child = spawn(browser, [
        "--headless", "--no-first-run", "--no-default-browser-check", "--disable-background-networking",
        "--user-data-dir=" + profile, "--dump-dom", "http://127.0.0.1:" + server.address().port + "/"
    ], { windowsHide: true, stdio: ["ignore", "ignore", "inherit"] });
    const timeout = setTimeout(() => { wait?.end(); child.kill(); }, 30000);
    child.on("close", code => {
        clearTimeout(timeout);
        server.close();
        assert(!failure && result && code === 0, failure || "No complete capture, exit " + code);
        console.log(result);
    });
});
