// Run from the repository root with Clang and Ninja. Keep the two game
// distributions under build/ for the visual check in the viewer guide.
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { createHash } from "node:crypto";
import { appendFileSync, copyFileSync, cpSync, mkdirSync, mkdtempSync, readFileSync,
         statSync, unlinkSync, writeFileSync } from "node:fs";
import { resolve } from "node:path";

mkdirSync("build", { recursive: true });
const work = mkdtempSync(resolve("build", "mesh-"));
const game = work + "/sample game", engine = work + "/engine";
const tree = work + "/native";
const exe = process.platform === "win32" ? "olivia.exe" : "olivia";
const source = game + "/marker.glb", file = "desktop-marker.omesh";
const other = tree + "/desktop-other.omesh";
console.log(work);
for (const dir of ["cmake", "include", "src", "tools"]) {
    cpSync(dir, engine + "/" + dir, { recursive: true });
}
cpSync("examples/mesh_viewer", game, { recursive: true });
mkdirSync(game + "/second");
copyFileSync(source, game + "/second/marker.glb");
appendFileSync(game + "/CMakeLists.txt", "\nolivia_add_mesh(other second/marker.glb)\n");

function cmake(args, failure = false) {
    const run = spawnSync("cmake", args, { encoding: "utf8" });
    if (run.error) throw run.error;
    const log = run.stdout + run.stderr;
    console.log(log.trim());
    assert.equal(run.status === 0, !failure);
    if (failure) assert.match(log, /truncated GLB/);
    return log;
}

function configure(dir) {
    cmake(["-S", game, "-B", dir, "-G", "Ninja", "-DCMAKE_C_COMPILER=clang",
           "-DCMAKE_BUILD_TYPE=Release", "-DOLIVIA_ROOT=" + engine, "-DBUILD_TESTING=OFF",
           "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE=" + dir + "/override"]);
}

function snapshot(path) {
    return { hash: createHash("sha256").update(readFileSync(path)).digest("hex"),
             time: statSync(path, { bigint: true }).mtimeNs };
}

// Ninja numbers command lines even with --verbose. Count the actual
// commands, including unexpected compilation, shader or link steps.
function build(expected, ...targets) {
    const log = cmake(["--build", tree, "--verbose", "--target", ...targets]);
    const commands = log.split(/\r?\n/).filter(line => /^\[\d+\/\d+\]/.test(line));
    assert.equal(commands.length, expected);
    for (const command of commands) assert.match(command, /mesh\.mjs"? desktop /);
}

configure(tree);
build(2, "olivia_assets");
cmake(["--build", tree, "--target", "olivia"]);
const first = snapshot(tree + "/" + file), second = snapshot(other), program = snapshot(tree + "/" + exe);
assert.equal(first.hash, second.hash);
build(0, "olivia_assets", "olivia");
const glb = readFileSync(source);
writeFileSync(source, glb);
build(1, "olivia_assets", "olivia");
assert.deepEqual(snapshot(tree + "/" + file), first);
build(0, "olivia_assets", "olivia");

const start = 28 + glb.readUInt32LE(12);
for (const vertex of [19, 20, 30, 31]) {
    const offset = start + vertex * 12;
    assert.equal(glb.readFloatLE(offset), Math.fround(0.18));
    glb.writeFloatLE(0.10, offset);
}
writeFileSync(source, glb);
build(1, "olivia_assets", "olivia");
const changed = snapshot(tree + "/" + file);
assert.notEqual(changed.hash, first.hash);
assert.notEqual(changed.time, first.time);
assert.deepEqual(readFileSync(tree + "/" + file).subarray(20), glb.subarray(start));
assert.deepEqual(snapshot(other), second);
unlinkSync(other);
build(1, "olivia_assets");
assert.equal(snapshot(other).hash, second.hash);
appendFileSync(engine + "/tools/mesh.mjs", "\n");
build(2, "olivia_assets", "olivia");
writeFileSync(source, glb.subarray(0, -1));
cmake(["--build", tree, "--target", "olivia"], true);
assert.deepEqual(snapshot(tree + "/" + file), changed);
writeFileSync(source, glb);
build(1, "olivia");
build(0, "olivia_assets", "olivia");
assert.deepEqual(snapshot(tree + "/" + exe), program);
assert.deepEqual(snapshot(tree + "/" + file), changed);
configure(work + "/clean");
cmake(["--build", work + "/clean", "--target", "olivia_assets"]);
assert.equal(snapshot(work + "/clean/" + file).hash, changed.hash);

for (const pose of ["original", "short"]) {
    const dir = work + "/" + pose;
    mkdirSync(dir);
    copyFileSync(tree + "/" + exe, dir + "/" + exe);
    copyFileSync(pose === "short" ? tree + "/" + file : other, dir + "/" + file);
}

// Simulate a save after publication but before the compiler exits. A
// successful check must only cover inputs known at the start of the job.
const wrapper = work + "/save.mjs", saved = work + "/saved.glb", output = work + "/saved.omesh";
copyFileSync(source, saved);
writeFileSync(wrapper, `
    import "./engine/tools/mesh.mjs";
    import { readFileSync, writeFileSync } from "node:fs";
    const input = process.argv[3];
    const next = readFileSync(new URL("./sample game/second/marker.glb", import.meta.url));
    if (!readFileSync(input).equals(next)) writeFileSync(input, next);
`);
function checkSave() {
    return cmake(["-Dnode=" + process.execPath, "-Dcompiler=" + wrapper, "-Dinput=" + saved,
                  "-Doutput=" + output, "-Dmode=desktop", "-Ddeps=" + saved, "-P", "cmake/mesh.cmake"]);
}
checkSave();
assert.equal(snapshot(output).hash, changed.hash);
checkSave();
assert.equal(snapshot(output).hash, first.hash);
assert.doesNotMatch(checkSave(), /38 vertices/);
console.log("original", work + "/original", first.hash);
console.log("short", work + "/short", changed.hash);
