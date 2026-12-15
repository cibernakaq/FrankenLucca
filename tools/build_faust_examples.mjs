#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// Compile procedural Faust .dsp examples -> build/dsp_examples/faust/<name>.wasm + .json
// Embedding ".felucca_meta" custom section so UserDspWasm auto-discovers UI & MIDI params.

import fs from "node:fs";
import path from "node:path";
import { createRequire } from "node:module";
import { pathToFileURL } from "node:url";

const FAUSTWASM_ENTRY =
  "C:/Users/leonh/.gemini/antigravity/brain/2b6c380e-6575-414e-ab32-93df35e34522/scratch/faustwasm/node_modules/@grame/faustwasm/dist/esm/index.js";

function u32Leb(n) {
  const out = [];
  let v = n >>> 0;
  do {
    let b = v & 0x7f;
    v >>>= 7;
    if (v !== 0) b |= 0x80;
    out.push(b);
  } while (v !== 0);
  return Buffer.from(out);
}

function appendFeluccaMetaSection(wasmBytes, jsonText) {
  const secName = Buffer.from(".felucca_meta", "utf8");
  const jsonBuf = Buffer.from(jsonText, "utf8");
  const payload = Buffer.concat([u32Leb(secName.length), secName, jsonBuf]);
  const section = Buffer.concat([Buffer.from([0x00]), u32Leb(payload.length), payload]);
  return Buffer.concat([Buffer.from(wasmBytes), section]);
}

async function main() {
  const root = process.cwd();
  const srcDir = path.join(root, "tests", "dsp_examples", "faust");
  const outDir = path.join(root, "build", "dsp_examples", "faust");
  fs.mkdirSync(outDir, { recursive: true });

  const { instantiateFaustModuleFromFile, LibFaust, FaustCompiler } = await import(
    pathToFileURL(FAUSTWASM_ENTRY).href
  );

  const libfaustDir =
    "C:/Users/leonh/.gemini/antigravity/brain/2b6c380e-6575-414e-ab32-93df35e34522/scratch/faustwasm/node_modules/@grame/faustwasm/libfaust-wasm";
  const faustModule = await instantiateFaustModuleFromFile(
    path.join(libfaustDir, "libfaust-wasm.js"),
    path.join(libfaustDir, "libfaust-wasm.data"),
    path.join(libfaustDir, "libfaust-wasm.wasm")
  );

  const libFaust = new LibFaust(faustModule);
  const compiler = new FaustCompiler(libFaust);
  console.log("Faust compiler version:", compiler.version());

  const dspFiles = fs
    .readdirSync(srcDir)
    .filter((f) => f.endsWith(".dsp"))
    .sort();

  if (dspFiles.length === 0) {
    throw new Error(`No .dsp files found in ${srcDir}`);
  }

  for (const file of dspFiles) {
    const base = path.basename(file, ".dsp");
    const code = fs.readFileSync(path.join(srcDir, file), "utf8");
    const factory = await compiler.createMonoDSPFactory(base, code, "-ftz 2");
    if (!factory || !factory.code) {
      throw new Error(`Compilation failed for ${file}`);
    }
    const metaObj = JSON.parse(factory.json);
    const metaPretty = JSON.stringify(metaObj, null, 2);
    const wasmWithMeta = appendFeluccaMetaSection(factory.code, factory.json);

    const outWasm = path.join(outDir, `${base}.wasm`);
    const outJson = path.join(outDir, `${base}.json`);
    fs.writeFileSync(outWasm, wasmWithMeta);
    fs.writeFileSync(outJson, metaPretty, "utf8");
    console.log(`Compiled ${file} -> ${base}.wasm (${wasmWithMeta.length} bytes, size=${metaObj.size}, inputs=${metaObj.inputs}, outputs=${metaObj.outputs})`);
  }
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
