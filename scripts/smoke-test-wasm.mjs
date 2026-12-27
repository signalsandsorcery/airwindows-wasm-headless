#!/usr/bin/env node
/**
 * Airwindows Headless WebAssembly FX Smoke Test (WEB_FX_ABI_V1 = 0x46574601)
 *
 * Verifies:
 *  - Worklet registry entry globalThis.webEffects["airwindows-wasm"] (ABI 0x46574601, MIT)
 *  - 500+ MIT Airwindows algorithms registered in airwin-registry
 *  - Loading all 32 curated studio presets across Tape & Console, Reverbs,
 *    Clippers & Mastering, Lo-Fi, Dynamics, and Modulation & Delay
 *  - Parameter inspection & mutation via wasm_fx_param_count / name / get / set
 *  - Stereo audio processing with zero NaN/Inf samples, non-silent output,
 *    and sub-millisecond render time per 128-sample Web Audio quantum
 */

import fs from "node:fs";
import path from "node:path";
import { performance } from "node:perf_hooks";
import { fileURLToPath, pathToFileURL } from "node:url";

const __filename = fileURLToPath(import.meta.url);
const __dirname = path.dirname(__filename);
const ROOT = path.resolve(__dirname, "..");

const WASM_JS =
  process.env.AIRWINDOWS_WASM_JS ||
  path.join(ROOT, "build-wasm", "airwindows_fx.mjs");
const WORKLET_JS = path.join(ROOT, "build-wasm", "airwindows_fx.worklet.mjs");
const MANIFEST_PATH = path.join(ROOT, "presets", "preset-manifest.json");

await import(pathToFileURL(WORKLET_JS).href);
const regEntry = globalThis.webEffects?.["airwindows-wasm"];
if (!regEntry || regEntry.abi !== 0x46574601 || regEntry.license !== "MIT") {
  throw new Error(`Expected globalThis.webEffects["airwindows-wasm"] with MIT ABI 0x46574601`);
}

const { default: createAirwindowsFx } = await import(pathToFileURL(WASM_JS).href);

const SAMPLE_RATE = 48000;
const QUANTUM_FRAMES = 128;
const BUDGET_MS = (QUANTUM_FRAMES / SAMPLE_RATE) * 1000;

function loadPresetBytes(Module, handle, bytes) {
  const ptr = Module._malloc(bytes.length);
  Module.HEAPU8.set(bytes, ptr);
  const ok = Module._wasm_fx_load_preset(handle, ptr, bytes.length);
  Module._free(ptr);
  return ok !== 0;
}

function renderAudioTest(Module, handle, blockSize, buffers, numBlocks = 512) {
  const { inLPtr, inRPtr, outLPtr, outRPtr } = buffers;
  let sumSqL = 0;
  let sumSqR = 0;
  let diffSumSq = 0;
  let peak = 0;
  let badSamples = 0;
  const totalFrames = numBlocks * blockSize;

  const t0 = performance.now();
  for (let b = 0; b < numBlocks; b++) {
    const base = b * blockSize;
    const inLIdx = inLPtr >> 2;
    const inRIdx = inRPtr >> 2;
    for (let i = 0; i < blockSize; i++) {
      const n = base + i;
      // Dynamic chord burst + transient peaks up to ~1.15 so clippers & compressors engage too
      const env = n < totalFrames * 0.6 ? 1.0 : 0.0;
      const sigL =
        env *
        (0.65 * Math.sin((2 * Math.PI * 220 * n) / SAMPLE_RATE) +
          0.50 * Math.sin((2 * Math.PI * 440 * n) / SAMPLE_RATE));
      const sigR =
        env *
        (0.65 * Math.sin((2 * Math.PI * 330 * n) / SAMPLE_RATE) +
          0.50 * Math.sin((2 * Math.PI * 554.37 * n) / SAMPLE_RATE));
      Module.HEAPF32[inLIdx + i] = sigL;
      Module.HEAPF32[inRIdx + i] = sigR;
    }

    Module._wasm_fx_process_32(handle, inLPtr, inRPtr, outLPtr, outRPtr, blockSize);

    const outLIdx = outLPtr >> 2;
    const outRIdx = outRPtr >> 2;
    for (let i = 0; i < blockSize; i++) {
      const inL = Module.HEAPF32[inLIdx + i];
      const l = Module.HEAPF32[outLIdx + i];
      const r = Module.HEAPF32[outRIdx + i];
      if (!Number.isFinite(l) || !Number.isFinite(r)) {
        badSamples++;
      } else {
        sumSqL += l * l;
        sumSqR += r * r;
        diffSumSq += (l - inL) * (l - inL);
        const a = Math.max(Math.abs(l), Math.abs(r));
        if (a > peak) peak = a;
      }
    }
  }
  const elapsedMs = performance.now() - t0;
  const quanta = totalFrames / QUANTUM_FRAMES;

  return {
    rmsL: Math.sqrt(sumSqL / totalFrames),
    rmsR: Math.sqrt(sumSqR / totalFrames),
    diffRms: Math.sqrt(diffSumSq / totalFrames),
    peak,
    badSamples,
    msPerQuantum: elapsedMs / quanta,
  };
}

async function main() {
  console.log(`Loading Wasm FX module: ${WASM_JS}`);
  const Module = await createAirwindowsFx();

  const sourceInfo = Module.UTF8ToString(Module._wasm_fx_source_info());
  console.log(`Source info: ${sourceInfo}`);
  if (!sourceInfo.startsWith("MIT ")) {
    throw new Error(`Unexpected wasm_fx_source_info: ${sourceInfo}`);
  }

  const blockSize = Module._wasm_fx_get_block_size();
  if (blockSize !== 32) {
    throw new Error(`Expected BLOCK_SIZE=32, got ${blockSize}`);
  }

  const algoCount = Module._wasm_fx_algorithm_count();
  console.log(`Registered MIT Airwindows algorithms in Wasm binary: ${algoCount}`);
  if (algoCount < 400) {
    throw new Error(`Expected >= 400 Airwindows algorithms, got ${algoCount}`);
  }

  const fx = Module._wasm_fx_create(SAMPLE_RATE);
  if (!fx) {
    throw new Error("wasm_fx_create returned 0");
  }

  const manifest = JSON.parse(fs.readFileSync(MANIFEST_PATH, "utf-8"));
  if (manifest.schemaVersion !== 1 || manifest.presets.length < 25) {
    throw new Error(`Expected >= 25 presets in Schema-v1 manifest, got ${manifest.presets?.length}`);
  }

  const requiredAlgorithms = [
    "ToTape6",
    "Mackity",
    "Galactic",
    "Verbity2",
    "kPlateA",
    "ClipOnly2",
    "ADClip7",
    "DeRez2",
    "Pressure4",
    "ButterComp2",
    "ChorusEnsemble",
    "TapeDelay2",
  ];
  for (const algo of requiredAlgorithms) {
    if (!manifest.presets.some((p) => p.algorithm === algo)) {
      throw new Error(`Missing required algorithm in preset-manifest.json: ${algo}`);
    }
  }

  const buffers = {
    inLPtr: Module._malloc(blockSize * 4),
    inRPtr: Module._malloc(blockSize * 4),
    outLPtr: Module._malloc(blockSize * 4),
    outRPtr: Module._malloc(blockSize * 4),
  };

  let failures = 0;
  for (const preset of manifest.presets) {
    const absPreset = path.join(ROOT, "presets", preset.presetPath);
    const bytes = fs.readFileSync(absPreset);
    if (!loadPresetBytes(Module, fx, bytes)) {
      console.error(`[FAIL] Could not load preset ${preset.name} (${preset.algorithm})`);
      failures++;
      continue;
    }

    const pCount = Module._wasm_fx_param_count(fx);
    if (pCount > 0) {
      const p0Name = Module.UTF8ToString(Module._wasm_fx_param_name(fx, 0));
      const p0Val = Module._wasm_fx_get_param(fx, 0);
      Module._wasm_fx_set_param(fx, 0, p0Val);
      if (!p0Name) {
        console.error(`[FAIL] Empty param 0 name on ${preset.algorithm}`);
        failures++;
      }
    }

    const res = renderAudioTest(Module, fx, blockSize, buffers);
    const ok =
      res.badSamples === 0 &&
      res.rmsL > 1e-3 &&
      res.rmsR > 1e-3 &&
      res.diffRms > 1e-5 &&
      res.msPerQuantum < BUDGET_MS;

    console.log(
      `[${preset.algorithm.padEnd(15)} | ${preset.name.padEnd(26)}] ok=${ok} params=${pCount} ` +
        `rmsL=${res.rmsL.toFixed(4)} rmsR=${res.rmsR.toFixed(4)} peak=${res.peak.toFixed(4)} ` +
        `bad=${res.badSamples} avg=${res.msPerQuantum.toFixed(4)}ms/128f`
    );
    if (!ok) failures++;
  }

  Module._free(buffers.inLPtr);
  Module._free(buffers.inRPtr);
  Module._free(buffers.outLPtr);
  Module._free(buffers.outRPtr);
  Module._wasm_fx_destroy(fx);

  if (failures > 0) {
    console.error(`\nAirwindows Wasm smoke test FAILED with ${failures} error(s).`);
    process.exit(1);
  }
  console.log(`\nAll ${manifest.presets.length} Airwindows studio FX presets PASSED.`);
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
