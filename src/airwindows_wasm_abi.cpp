/*
 * Airwindows Headless WebAssembly FX ABI Wrapper (WEB_FX_ABI_V1 = 0x46574601)
 *
 * Links ONLY the 100% MIT `airwin-registry` C++ core from AirwinConsolidated
 * (https://github.com/baconpaul/airwin2rack) and Airwindows DSP by Chris Johnson
 * (https://github.com/airwindows/airwindows). Zero JUCE or VCV Rack code is
 * compiled or linked.
 *
 * Released under the MIT License. See LICENSE.md in the repository root.
 */

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "AirwinRegistry.h"
#include "airwin_consolidated_base.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define WASM_EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define WASM_EXPORT
#endif

namespace
{

constexpr int32_t kBlockSize = 32;
constexpr int32_t kMaxChunkFrames = 4096;

struct WasmAirwindowsInstance
{
    float sampleRate{48000.0f};
    int regIndex{-1};
    int32_t nParams{0};
    std::unique_ptr<AirwinConsolidatedBase> fx;
    std::vector<std::string> paramNames;
    std::array<float, kMaxChunkFrames> inL{};
    std::array<float, kMaxChunkFrames> inR{};
    std::array<float, kMaxChunkFrames> outL{};
    std::array<float, kMaxChunkFrames> outR{};
};

std::vector<std::unique_ptr<WasmAirwindowsInstance>> g_instances;

void ensureRegistryCompleted()
{
    if (!AirwinRegistry::registry.empty() && AirwinRegistry::nameToIndex.empty())
    {
        AirwinRegistry::completeRegistry();
    }
}

WasmAirwindowsInstance *getInstance(int32_t handle)
{
    if (handle <= 0 || static_cast<size_t>(handle) > g_instances.size())
    {
        return nullptr;
    }
    return g_instances[static_cast<size_t>(handle - 1)].get();
}

float clamp01(float v)
{
    if (!(v >= 0.0f))
        return 0.0f;
    if (v > 1.0f)
        return 1.0f;
    return v;
}

std::string toLowerAscii(const std::string &s)
{
    std::string out;
    out.reserve(s.size());
    for (char c : s)
    {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

std::string trimAscii(const std::string &s)
{
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start])))
    {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1])))
    {
        --end;
    }
    return s.substr(start, end - start);
}

int findAlgorithmIndex(const std::string &algoName)
{
    ensureRegistryCompleted();
    const std::string trimmed = trimAscii(algoName);
    if (trimmed.empty())
    {
        return -1;
    }
    auto it = AirwinRegistry::nameToIndex.find(trimmed);
    if (it != AirwinRegistry::nameToIndex.end())
    {
        return it->second;
    }
    const std::string needle = toLowerAscii(trimmed);
    for (size_t i = 0; i < AirwinRegistry::registry.size(); ++i)
    {
        if (toLowerAscii(AirwinRegistry::registry[i].name) == needle)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool selectAlgorithm(WasmAirwindowsInstance &inst, int regIndex)
{
    ensureRegistryCompleted();
    if (regIndex < 0 || static_cast<size_t>(regIndex) >= AirwinRegistry::registry.size())
    {
        return false;
    }

    const auto &reg = AirwinRegistry::registry[static_cast<size_t>(regIndex)];
    AirwinConsolidatedBase::defaultSampleRate = inst.sampleRate;
    auto fx = reg.generator();
    if (!fx)
    {
        return false;
    }
    fx->setSampleRate(inst.sampleRate);

    inst.regIndex = regIndex;
    inst.nParams = static_cast<int32_t>(reg.nParams);
    inst.paramNames.clear();
    inst.paramNames.reserve(static_cast<size_t>(std::max<int32_t>(0, inst.nParams)));

    for (int32_t i = 0; i < inst.nParams; ++i)
    {
        char label[64] = {0};
        fx->getParameterName(i, label);
        label[sizeof(label) - 1] = '\0';
        std::string pname = trimAscii(label);
        if (pname.empty())
        {
            pname = std::string("Param ") + static_cast<char>('A' + (i % 26));
        }
        inst.paramNames.push_back(std::move(pname));
    }

    inst.fx = std::move(fx);
    return true;
}

int findParamIndexForInstance(const WasmAirwindowsInstance &inst, const std::string &key)
{
    const std::string trimmed = trimAscii(key);
    if (trimmed.empty())
    {
        return -1;
    }

    // Exact parameter display name match
    for (int32_t i = 0; i < inst.nParams; ++i)
    {
        if (inst.paramNames[static_cast<size_t>(i)] == trimmed)
        {
            return i;
        }
    }

    // Case-insensitive parameter display name match
    const std::string lowerKey = toLowerAscii(trimmed);
    for (int32_t i = 0; i < inst.nParams; ++i)
    {
        if (toLowerAscii(inst.paramNames[static_cast<size_t>(i)]) == lowerKey)
        {
            return i;
        }
    }

    // Single-letter Airwindows parameter slot ("A", "B", "C", ...)
    if (trimmed.size() == 1 && trimmed[0] >= 'A' && trimmed[0] <= 'Z')
    {
        const int idx = trimmed[0] - 'A';
        if (idx >= 0 && idx < inst.nParams)
        {
            return idx;
        }
    }

    // Numeric index ("0", "1", ...)
    bool allDigits = true;
    for (char c : trimmed)
    {
        if (!std::isdigit(static_cast<unsigned char>(c)))
        {
            allDigits = false;
            break;
        }
    }
    if (allDigits)
    {
        const int idx = std::atoi(trimmed.c_str());
        if (idx >= 0 && idx < inst.nParams)
        {
            return idx;
        }
    }

    return -1;
}

// Lightweight JSON preset parser supporting:
//   { "algorithm": "Galactic", "parameters": { "Replace": 0.6, "Dry/Wet": 0.5 } }
//   { "algorithm": "ToTape6", "values": [0.55, 0.5, 0.5, 0.25, 0.5, 1.0] }
//   or plain algorithm name string ("ClipOnly2")
bool parseAndApplyPreset(WasmAirwindowsInstance &inst, const char *data, size_t len)
{
    std::string raw(data, len);
    const std::string trimmed = trimAscii(raw);
    if (trimmed.empty())
    {
        return false;
    }

    // Plain algorithm name (no JSON braces)
    if (trimmed.front() != '{')
    {
        std::string plain = trimmed;
        if (plain.size() >= 2 && plain.front() == '"' && plain.back() == '"')
        {
            plain = plain.substr(1, plain.size() - 2);
        }
        const int algoIdx = findAlgorithmIndex(plain);
        return algoIdx >= 0 && selectAlgorithm(inst, algoIdx);
    }

    std::string algorithmName;
    std::vector<std::pair<std::string, float>> kvParams;
    std::vector<float> arrayParams;

    size_t pos = 0;
    auto skipWs = [&]() {
        while (pos < len && std::isspace(static_cast<unsigned char>(data[pos])))
        {
            ++pos;
        }
    };

    auto readString = [&](std::string &out) -> bool {
        if (pos >= len || data[pos] != '"')
        {
            return false;
        }
        ++pos;
        out.clear();
        while (pos < len && data[pos] != '"')
        {
            if (data[pos] == '\\' && pos + 1 < len)
            {
                ++pos;
            }
            out.push_back(data[pos++]);
        }
        if (pos >= len)
        {
            return false;
        }
        ++pos; // closing quote
        return true;
    };

    auto readNumber = [&](float &out) -> bool {
        skipWs();
        if (pos >= len)
        {
            return false;
        }
        const char c = data[pos];
        if (!(c == '-' || c == '+' || c == '.' || (c >= '0' && c <= '9')))
        {
            return false;
        }
        char *endPtr = nullptr;
        std::string slice(data + pos, std::min<size_t>(64, len - pos));
        const float val = std::strtof(slice.c_str(), &endPtr);
        if (endPtr == slice.c_str())
        {
            return false;
        }
        pos += static_cast<size_t>(endPtr - slice.c_str());
        out = val;
        return true;
    };

    while (pos < len)
    {
        if (data[pos] != '"')
        {
            ++pos;
            continue;
        }
        std::string key;
        if (!readString(key))
        {
            break;
        }
        skipWs();
        if (pos >= len || data[pos] != ':')
        {
            continue;
        }
        ++pos;
        skipWs();
        if (pos >= len)
        {
            break;
        }

        const std::string lowerKey = toLowerAscii(key);
        if (data[pos] == '"')
        {
            std::string strVal;
            if (!readString(strVal))
            {
                break;
            }
            if (lowerKey == "algorithm" || lowerKey == "effect" || lowerKey == "plugin")
            {
                algorithmName = strVal;
            }
        }
        else if (data[pos] == '[' &&
                 (lowerKey == "values" || lowerKey == "params" || lowerKey == "parameters"))
        {
            ++pos; // '['
            while (pos < len && data[pos] != ']')
            {
                float num = 0.0f;
                if (readNumber(num))
                {
                    arrayParams.push_back(num);
                }
                else
                {
                    ++pos;
                }
            }
            if (pos < len && data[pos] == ']')
            {
                ++pos;
            }
        }
        else
        {
            float num = 0.0f;
            if (readNumber(num))
            {
                if (lowerKey != "schemaversion" && lowerKey != "sizebytes")
                {
                    kvParams.emplace_back(key, num);
                }
            }
        }
    }

    if (algorithmName.empty())
    {
        return false;
    }

    const int algoIdx = findAlgorithmIndex(algorithmName);
    if (algoIdx < 0 || !selectAlgorithm(inst, algoIdx))
    {
        return false;
    }

    for (size_t i = 0; i < arrayParams.size() && static_cast<int32_t>(i) < inst.nParams; ++i)
    {
        inst.fx->setParameter(static_cast<VstInt32>(i), clamp01(arrayParams[i]));
    }

    for (const auto &[k, v] : kvParams)
    {
        const int pIdx = findParamIndexForInstance(inst, k);
        if (pIdx >= 0)
        {
            inst.fx->setParameter(static_cast<VstInt32>(pIdx), clamp01(v));
        }
    }

    return true;
}

} // namespace

extern "C"
{

    WASM_EXPORT int32_t wasm_fx_get_block_size() { return kBlockSize; }

    WASM_EXPORT int32_t wasm_fx_create(float sample_rate)
    {
        if (!(sample_rate > 0.0f))
        {
            sample_rate = 48000.0f;
        }

        try
        {
            ensureRegistryCompleted();
            std::srand(0x41495257);

            auto inst = std::make_unique<WasmAirwindowsInstance>();
            inst->sampleRate = sample_rate;

            int defaultIdx = findAlgorithmIndex("Galactic");
            if (defaultIdx < 0 && !AirwinRegistry::registry.empty())
            {
                defaultIdx = 0;
            }
            if (defaultIdx >= 0)
            {
                selectAlgorithm(*inst, defaultIdx);
            }

            for (size_t i = 0; i < g_instances.size(); ++i)
            {
                if (!g_instances[i])
                {
                    g_instances[i] = std::move(inst);
                    return static_cast<int32_t>(i + 1);
                }
            }
            g_instances.push_back(std::move(inst));
            return static_cast<int32_t>(g_instances.size());
        }
        catch (...)
        {
            return 0;
        }
    }

    WASM_EXPORT void wasm_fx_destroy(int32_t handle)
    {
        if (handle <= 0 || static_cast<size_t>(handle) > g_instances.size())
        {
            return;
        }
        g_instances[static_cast<size_t>(handle - 1)].reset();
    }

    WASM_EXPORT int32_t wasm_fx_load_preset(int32_t handle, const uint8_t *bytes, int32_t len)
    {
        WasmAirwindowsInstance *inst = getInstance(handle);
        if (!inst || !bytes || len <= 0)
        {
            return 0;
        }

        try
        {
            return parseAndApplyPreset(*inst, reinterpret_cast<const char *>(bytes),
                                       static_cast<size_t>(len))
                       ? 1
                       : 0;
        }
        catch (...)
        {
            return 0;
        }
    }

    WASM_EXPORT int32_t wasm_fx_param_count(int32_t handle)
    {
        WasmAirwindowsInstance *inst = getInstance(handle);
        if (!inst || !inst->fx)
        {
            return 0;
        }
        return inst->nParams;
    }

    WASM_EXPORT const char *wasm_fx_param_name(int32_t handle, int32_t index)
    {
        WasmAirwindowsInstance *inst = getInstance(handle);
        if (!inst || !inst->fx || index < 0 || index >= inst->nParams)
        {
            return "";
        }
        return inst->paramNames[static_cast<size_t>(index)].c_str();
    }

    WASM_EXPORT void wasm_fx_set_param(int32_t handle, int32_t index, float normalized_0_to_1)
    {
        WasmAirwindowsInstance *inst = getInstance(handle);
        if (!inst || !inst->fx || index < 0 || index >= inst->nParams)
        {
            return;
        }
        inst->fx->setParameter(static_cast<VstInt32>(index), clamp01(normalized_0_to_1));
    }

    WASM_EXPORT float wasm_fx_get_param(int32_t handle, int32_t index)
    {
        WasmAirwindowsInstance *inst = getInstance(handle);
        if (!inst || !inst->fx || index < 0 || index >= inst->nParams)
        {
            return 0.0f;
        }
        return inst->fx->getParameter(static_cast<VstInt32>(index));
    }

    WASM_EXPORT void wasm_fx_process_32(int32_t handle, const float *in_l, const float *in_r,
                                        float *out_l, float *out_r, int32_t frames)
    {
        WasmAirwindowsInstance *inst = getInstance(handle);
        if (!inst || !in_l || !in_r || !out_l || !out_r || frames <= 0)
        {
            return;
        }

        if (!inst->fx)
        {
            std::memcpy(out_l, in_l, static_cast<size_t>(frames) * sizeof(float));
            std::memcpy(out_r, in_r, static_cast<size_t>(frames) * sizeof(float));
            return;
        }

        int32_t offset = 0;
        while (offset < frames)
        {
            const int32_t chunk = std::min<int32_t>(kMaxChunkFrames, frames - offset);
            std::memcpy(inst->inL.data(), in_l + offset, static_cast<size_t>(chunk) * sizeof(float));
            std::memcpy(inst->inR.data(), in_r + offset, static_cast<size_t>(chunk) * sizeof(float));

            float *inputs[2] = {inst->inL.data(), inst->inR.data()};
            float *outputs[2] = {inst->outL.data(), inst->outR.data()};
            inst->fx->processReplacing(inputs, outputs, static_cast<VstInt32>(chunk));

            std::memcpy(out_l + offset, inst->outL.data(),
                        static_cast<size_t>(chunk) * sizeof(float));
            std::memcpy(out_r + offset, inst->outR.data(),
                        static_cast<size_t>(chunk) * sizeof(float));
            offset += chunk;
        }
    }

    WASM_EXPORT int32_t wasm_fx_algorithm_count()
    {
        ensureRegistryCompleted();
        return static_cast<int32_t>(AirwinRegistry::registry.size());
    }

    WASM_EXPORT const char *wasm_fx_algorithm_name(int32_t index)
    {
        ensureRegistryCompleted();
        if (index < 0 || static_cast<size_t>(index) >= AirwinRegistry::registry.size())
        {
            return "";
        }
        return AirwinRegistry::registry[static_cast<size_t>(index)].name.c_str();
    }

    WASM_EXPORT const char *wasm_fx_source_info()
    {
#ifndef AIRWINDOWS_WASM_SOURCE_COMMIT
#define AIRWINDOWS_WASM_SOURCE_COMMIT "unknown"
#endif
#ifndef AIRWINDOWS_WASM_SOURCE_URL
#define AIRWINDOWS_WASM_SOURCE_URL "https://github.com/signalsandsorcery/airwindows-wasm-headless"
#endif
        return "MIT " AIRWINDOWS_WASM_SOURCE_URL " " AIRWINDOWS_WASM_SOURCE_COMMIT;
    }

} // extern "C"
