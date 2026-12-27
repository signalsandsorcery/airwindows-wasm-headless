# Source & License Information

- **Repository:** `https://github.com/signalsandsorcery/airwindows-wasm-headless`
- **Upstream:** [baconpaul/airwin2rack](https://github.com/baconpaul/airwin2rack) (`airwin-registry` C++ core) & [airwindows/airwindows](https://github.com/airwindows/airwindows) by Chris Johnson
- **License:** MIT (`LICENSE.md`)

## Strict MIT-Only Licensing Boundary

This WebAssembly build compiles and links **ONLY** the 100% MIT `airwin-registry` target (`src/`, `src/autogen_airwin/`, and `res/awpdoc/`). `BUILD_JUCE_PLUGIN` and `BUILD_RACK_PLUGIN` are strictly `OFF`; zero JUCE, VST3 SDK, or VCV Rack GPLv3 files are compiled or linked.

## Rebuilding the WebAssembly FX Module

```bash
source /path/to/emsdk/emsdk_env.sh
./scripts/build-wasm.sh
node scripts/smoke-test-wasm.mjs
```

Outputs in `build-wasm/`:
- `airwindows_fx.wasm` (SIMD128 `-O3` WebAssembly binary containing all 516 MIT Airwindows DSP algorithms)
- `airwindows_fx.mjs` (ES6 module factory `createAirwindowsFx`)
- `airwindows_fx.worklet.mjs` (AudioWorklet registration under `globalThis.webEffects["airwindows-wasm"]`, ABI `0x46574601`)
- `preset-manifest.json` (Schema-v1 curated studio FX preset manifest across Tape & Console, Reverbs, Clippers & Mastering, Lo-Fi, Dynamics, and Modulation & Delay)

## Headless Stereo FX ABI (`WEB_FX_ABI_V1` = `0x46574601`)

| Export | Signature | Description |
|---|---|---|
| `wasm_fx_get_block_size` | `() -> int32_t` | Preferred render block size (`32` frames). |
| `wasm_fx_create` | `(float sample_rate) -> int32_t` | Creates a stereo Airwindows FX slot instance. |
| `wasm_fx_destroy` | `(int32_t handle)` | Frees the instance. |
| `wasm_fx_load_preset` | `(int32_t handle, const uint8_t* bytes, int32_t len) -> int32_t` | Selects an Airwindows algorithm by name + parameter JSON (`1` = ok). |
| `wasm_fx_param_count` | `(int32_t handle) -> int32_t` | Parameter count of the active algorithm. |
| `wasm_fx_param_name` | `(int32_t handle, int32_t index) -> const char*` | Parameter display name. |
| `wasm_fx_set_param` | `(int32_t handle, int32_t index, float normalized_0_to_1)` | Sets normalized `[0..1]` parameter value. |
| `wasm_fx_get_param` | `(int32_t handle, int32_t index) -> float` | Reads current normalized parameter value. |
| `wasm_fx_process_32` | `(int32_t handle, const float* in_l, const float* in_r, float* out_l, float* out_r, int32_t frames)` | Processes `frames` of stereo float32 audio. |
| `wasm_fx_source_info` | `() -> const char*` | License, repository URL, and source commit identifier. |
