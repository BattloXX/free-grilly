// Minifies the stylesheet and scripts of the web page with esbuild, for tools/build_web.py.
// Reads a JSON list of {code, loader} from stdin and writes the list of minified texts to stdout.
const fs = require("fs");
const { transformSync } = require("esbuild");

// Oldest browsers the output is written for, so minifying never brings in newer syntax by itself
const TARGET = ["es2020", "chrome87", "firefox78", "safari14.1"];

const files = JSON.parse(fs.readFileSync(0, "utf8"));
// Without a bundle or output format esbuild leaves top level names alone; the scripts share those
const minified = files.map(({ code, loader }) =>
  transformSync(code, { loader, minify: true, charset: "utf8", target: TARGET }).code.trim());
// Not writeFileSync: on Linux that fails with EAGAIN when the pipe to build_web.py is full
process.stdout.write(JSON.stringify(minified));
