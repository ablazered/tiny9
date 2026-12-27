// mkfuel.js IN.wasm OUT.wasm - the module with its time budget built in (web/wasmfuel.js: every loop counts down the exported global __fuel); node.
const fs = require("fs"), vm = require("vm"), path = require("path");
const ctx = { TextEncoder, TextDecoder };
vm.createContext(ctx);
vm.runInContext(fs.readFileSync(path.join(__dirname, "../../web/wasmfuel.js"), "utf8") + "\nthis.TCFuel = TCFuel;", ctx);
const r = ctx.TCFuel.prepare(new Uint8Array(fs.readFileSync(process.argv[2])), 1024);
if (!r) { console.error("mkfuel.js: the module cannot be instrumented (start function, imported memory, exceptions, SIMD ...)"); process.exit(2); }
fs.writeFileSync(process.argv[3], r.bytes);
