import { build } from "esbuild";
import { execFileSync } from "node:child_process";
import { mkdirSync, readFileSync, writeFileSync, readdirSync } from "node:fs";
import { resolve } from "node:path";
import { createHash } from "node:crypto";

if (process.platform !== "win32" || process.arch !== "x64") throw Error("Requires Windows x64");
const runtime = resolve("packaging/node_modules/node-win-x64/bin/node.exe");
const dir = resolve("dist/windows");
const output = resolve("../dist/HomeGuard.exe");
mkdirSync(resolve("../dist"), { recursive: true });
mkdirSync(dir, { recursive: true });

const bundle = await build({
  entryPoints: ["dist/cli/main.js"],
  outfile: resolve(dir, "app.cjs"),
  platform: "node",
  target: "node26",
  format: "cjs",
  bundle: true,
  metafile: true,
  define: { "import.meta.url": "undefined" },
  plugins: [
    {
      name: "win32-serialport",
      setup(ctx) {
        // 直接加载打包的 x64 插件，不依赖目标机器上的 node_modules。
        ctx.onLoad({ filter: /[\\/]bindings-cpp[\\/]dist[\\/]serialport-bindings\.js$/ }, () => ({
          resolveDir: process.cwd(),
          contents:
            'const {extract}=require("./dist/cli/platform.js");exports.binding=require("node:module").createRequire(process.execPath)(extract("serialport.node"));',
        }));
      },
    },
  ],
});
const licenseFile = resolve(dir, "node-LICENSE");
const version = execFileSync(runtime, ["-v"], { encoding: "utf8" }).trim();
execFileSync("curl.exe", [
  "-fsSL",
  "--max-time",
  "30",
  "https://raw.githubusercontent.com/nodejs/node/" + version + "/LICENSE",
  "-o",
  licenseFile,
]);
const notices = [readFileSync(licenseFile, "utf8")];
if (!notices[0].startsWith("Node.js is licensed")) throw Error("Invalid license file");
const packages = new Set(
  Object.keys(bundle.metafile.inputs).flatMap((file) => {
    const pkg = file.match(/^node_modules\/(?:@[^/]+\/)?[^/]+/);
    return pkg ? [pkg[0]] : [];
  }),
);
for (const pkg of packages) {
  const license = readdirSync(pkg).find((f) => /^licen[cs]e(\.md|\.txt)?$/i.test(f));
  if (license) notices.push(pkg + "\n" + readFileSync(resolve(pkg, license), "utf8"));
}
writeFileSync(resolve(dir, "NOTICE.txt"), notices.join("\n\n"));
const config = {
  main: resolve(dir, "app.cjs"),
  output,
  disableExperimentalSEAWarning: true,
  assets: {
    "serialport.node": resolve(
      "node_modules/@serialport/bindings-cpp/prebuilds/win32-x64/@serialport+bindings-cpp.node",
    ),
    "start.ps1": resolve("../../tools/rtt/start.ps1"),
    "NOTICE.txt": resolve(dir, "NOTICE.txt"),
  },
};
const json = resolve(dir, "sea.json");
writeFileSync(json, JSON.stringify(config));
execFileSync(runtime, ["--build-sea", json], { stdio: "inherit" });
execFileSync(output, ["devices"], { stdio: "inherit" });
const sha = createHash("sha256").update(readFileSync(output)).digest("hex");
console.log(output, sha);
writeFileSync(output + ".sha256", sha + "  HomeGuard.exe\n");
