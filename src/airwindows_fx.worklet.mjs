// Airwindows Headless WebAssembly FX engine: AudioWorklet registration (MIT)
//
// Compiles ONLY the MIT airwin-registry C++ core (zero JUCE or VCV Rack code).
// Registers globalThis.webEffects["airwindows-wasm"] under WEB_FX_ABI_V1 (0x46574601).
import createAirwindowsFx from "./airwindows_fx.mjs";

if (typeof globalThis.performance === "undefined" || typeof globalThis.performance?.now !== "function") {
  const start = Date.now();
  Object.defineProperty(globalThis, "performance", {
    value: { now: () => Date.now() - start, timeOrigin: start },
    configurable: true,
    writable: true,
  });
}
if (typeof globalThis.crypto?.getRandomValues !== "function") {
  Object.defineProperty(globalThis, "crypto", {
    value: {
      getRandomValues(view) {
        const bytes = new Uint8Array(view.buffer, view.byteOffset, view.byteLength);
        for (let i = 0; i < bytes.length; i++) bytes[i] = (Math.random() * 256) | 0;
        return view;
      },
    },
    configurable: true,
    writable: true,
  });
}

const registry = (globalThis.webEffects ??= {});
registry["airwindows-wasm"] = {
  abi: 0x46574601, // WEB_FX_ABI_V1
  kind: "emscripten",
  license: "MIT",
  create: createAirwindowsFx,
};
