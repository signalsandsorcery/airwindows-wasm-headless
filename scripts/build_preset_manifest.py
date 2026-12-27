#!/usr/bin/env python3
"""
Airwindows Headless Wasm Preset Manifest Generator (Schema v1)

Emits 30 curated studio FX presets across Tape & Console, Reverbs,
Clippers & Mastering, Lo-Fi, Dynamics, and Modulation & Delay, validating
each algorithm against src/ModuleAdd.h and writing Schema-v1 preset-manifest.json.

License: MIT
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
from pathlib import Path
from typing import Any

CURATED_PRESETS: list[dict[str, Any]] = [
    # --- Tape & Console (8 presets) ---
    {
        "name": "Warm Master Tape",
        "category": "Tape & Console",
        "role": "tape",
        "algorithm": "ToTape6",
        "parameters": {
            "Input": 0.54,
            "Soften": 0.52,
            "Head B": 0.46,
            "Flutter": 0.16,
            "Output": 0.50,
            "Dry/Wet": 1.0,
        },
    },
    {
        "name": "Driven 15ips Tape",
        "category": "Tape & Console",
        "role": "tape",
        "algorithm": "ToTape6",
        "parameters": {
            "Input": 0.68,
            "Soften": 0.42,
            "Head B": 0.62,
            "Flutter": 0.22,
            "Output": 0.44,
            "Dry/Wet": 1.0,
        },
    },
    {
        "name": "Vintage Flutter Reel",
        "category": "Tape & Console",
        "role": "tape",
        "algorithm": "ToTape6",
        "parameters": {
            "Input": 0.58,
            "Soften": 0.68,
            "Head B": 0.55,
            "Flutter": 0.58,
            "Output": 0.49,
            "Dry/Wet": 0.90,
        },
    },
    {
        "name": "Clean Analog Mixer",
        "category": "Tape & Console",
        "role": "console",
        "algorithm": "Mackity",
        "parameters": {
            "In Trim": 0.22,
            "Out Pad": 0.92,
        },
    },
    {
        "name": "Overdriven Mackie Gain",
        "category": "Tape & Console",
        "role": "console",
        "algorithm": "Mackity",
        "parameters": {
            "In Trim": 0.62,
            "Out Pad": 0.52,
        },
    },
    {
        "name": "Classic 7.5ips Oxide",
        "category": "Tape & Console",
        "role": "tape",
        "algorithm": "IronOxide5",
        "parameters": {
            "Input Trim": 0.56,
            "Tape High": 0.48,
            "Tape Low": 0.58,
            "Flutter": 0.28,
            "Noise": 0.12,
            "Output Trim": 0.50,
            "Inv/Dry/Wet": 1.0,
        },
    },
    {
        "name": "Neve Console Bus",
        "category": "Tape & Console",
        "role": "console",
        "algorithm": "Channel9",
        "parameters": {
            "Console Type": 0.05,
            "Drive": 0.36,
            "Output": 0.92,
        },
    },
    {
        "name": "SSL Punch Channel",
        "category": "Tape & Console",
        "role": "console",
        "algorithm": "Channel9",
        "parameters": {
            "Console Type": 0.55,
            "Drive": 0.44,
            "Output": 0.90,
        },
    },
    # --- Reverbs (8 presets) ---
    {
        "name": "Galactic Deep Space",
        "category": "Reverbs",
        "role": "reverb",
        "algorithm": "Galactic",
        "parameters": {
            "Replace": 0.62,
            "Brightness": 0.56,
            "Detune": 0.48,
            "Bigness": 0.94,
            "Dry/Wet": 0.45,
        },
    },
    {
        "name": "Galactic Ambient Wash",
        "category": "Reverbs",
        "role": "reverb",
        "algorithm": "Galactic",
        "parameters": {
            "Replace": 0.82,
            "Brightness": 0.70,
            "Detune": 0.65,
            "Bigness": 1.0,
            "Dry/Wet": 0.72,
        },
    },
    {
        "name": "Warm Studio Chamber",
        "category": "Reverbs",
        "role": "reverb",
        "algorithm": "Verbity2",
        "parameters": {
            "RmSize": 0.42,
            "Sustain": 0.46,
            "Mulch": 0.35,
            "Wetness": 0.32,
        },
    },
    {
        "name": "Verbity Concert Hall",
        "category": "Reverbs",
        "role": "reverb",
        "algorithm": "Verbity2",
        "parameters": {
            "RmSize": 0.78,
            "Sustain": 0.70,
            "Mulch": 0.48,
            "Wetness": 0.42,
        },
    },
    {
        "name": "Abbey Vocal Plate A",
        "category": "Reverbs",
        "role": "reverb",
        "algorithm": "kPlateA",
        "parameters": {
            "InputPad": 0.85,
            "Damping": 0.44,
            "Low Cut": 0.68,
            "Predelay": 0.16,
            "Wetness": 0.34,
        },
    },
    {
        "name": "Tight Snare Plate A",
        "category": "Reverbs",
        "role": "reverb",
        "algorithm": "kPlateA",
        "parameters": {
            "InputPad": 0.80,
            "Damping": 0.72,
            "Low Cut": 0.55,
            "Predelay": 0.06,
            "Wetness": 0.28,
        },
    },
    {
        "name": "Gold Foil Plate 140",
        "category": "Reverbs",
        "role": "reverb",
        "algorithm": "kPlate140",
        "parameters": {
            "Input": 0.85,
            "Regen": 0.58,
            "DeRez": 0.82,
            "Predlay": 0.12,
            "Wetness": 0.35,
        },
    },
    {
        "name": "Modulated Matrix Hall",
        "category": "Reverbs",
        "role": "reverb",
        "algorithm": "MatrixVerb",
        "parameters": {
            "Filter": 0.74,
            "Damping": 0.32,
            "Speed": 0.38,
            "Vibrato": 0.24,
            "RmSize": 0.66,
            "Flavor": 0.52,
            "Dry/Wet": 0.38,
        },
    },
    # --- Clippers & Mastering (4 presets) ---
    {
        "name": "Transparent Safety Clipper",
        "category": "Clippers & Mastering",
        "role": "mastering",
        "algorithm": "ClipOnly2",
        "parameters": {},
    },
    {
        "name": "Mastering Loudness Boost",
        "category": "Clippers & Mastering",
        "role": "mastering",
        "algorithm": "ADClip7",
        "parameters": {
            "Boost": 0.28,
            "Soften": 0.48,
            "Enhance": 0.44,
            "Mode": 0.0,
        },
    },
    {
        "name": "Soft Peak Maximizer",
        "category": "Clippers & Mastering",
        "role": "mastering",
        "algorithm": "ADClip7",
        "parameters": {
            "Boost": 0.16,
            "Soften": 0.72,
            "Enhance": 0.32,
            "Mode": 0.0,
        },
    },
    {
        "name": "Modern Ceiling Clipper",
        "category": "Clippers & Mastering",
        "role": "mastering",
        "algorithm": "ADClip8",
        "parameters": {
            "Boost": 0.22,
            "Ceiling": 0.883,
            "Mode": 0.0,
        },
    },
    # --- Lo-Fi (3 presets) ---
    {
        "name": "12-Bit Sampler Crunch",
        "category": "Lo-Fi",
        "role": "lofi",
        "algorithm": "DeRez2",
        "parameters": {
            "Rate": 0.62,
            "Rez": 0.58,
            "Hard": 0.65,
            "Dry/Wet": 0.85,
        },
    },
    {
        "name": "8-Bit Console Crush",
        "category": "Lo-Fi",
        "role": "lofi",
        "algorithm": "DeRez2",
        "parameters": {
            "Rate": 0.34,
            "Rez": 0.38,
            "Hard": 0.84,
            "Dry/Wet": 1.0,
        },
    },
    {
        "name": "Digital Glitter Lo-Fi",
        "category": "Lo-Fi",
        "role": "lofi",
        "algorithm": "BitGlitter",
        "parameters": {
            "Input": 0.55,
            "Glitter": 0.42,
            "Output": 0.50,
            "Dry/Wet": 0.75,
        },
    },
    # --- Dynamics (4 presets) ---
    {
        "name": "Glue Bus Compressor",
        "category": "Dynamics",
        "role": "dynamics",
        "algorithm": "Pressure4",
        "parameters": {
            "Pressure": 0.32,
            "Speed": 0.30,
            "Mewiness": 0.75,
            "Output Gain": 0.92,
        },
    },
    {
        "name": "Punchy Drum Smash",
        "category": "Dynamics",
        "role": "dynamics",
        "algorithm": "Pressure4",
        "parameters": {
            "Pressure": 0.64,
            "Speed": 0.48,
            "Mewiness": 0.55,
            "Output Gain": 0.86,
        },
    },
    {
        "name": "Smooth Vocal Butter",
        "category": "Dynamics",
        "role": "dynamics",
        "algorithm": "ButterComp2",
        "parameters": {
            "Compress": 0.38,
            "Output": 0.56,
            "Dry/Wet": 1.0,
        },
    },
    {
        "name": "Parallel Butter Glue",
        "category": "Dynamics",
        "role": "dynamics",
        "algorithm": "ButterComp2",
        "parameters": {
            "Compress": 0.72,
            "Output": 0.62,
            "Dry/Wet": 0.55,
        },
    },
    # --- Modulation & Delay (5 presets) ---
    {
        "name": "Lush Stereo Ensemble",
        "category": "Modulation & Delay",
        "role": "modulation",
        "algorithm": "ChorusEnsemble",
        "parameters": {
            "Speed": 0.44,
            "Range": 0.58,
            "Dry/Wet": 0.52,
        },
    },
    {
        "name": "Subtle Dimension Chorus",
        "category": "Modulation & Delay",
        "role": "modulation",
        "algorithm": "ChorusEnsemble",
        "parameters": {
            "Speed": 0.28,
            "Range": 0.34,
            "Dry/Wet": 0.32,
        },
    },
    {
        "name": "Warm Slapback Echo",
        "category": "Modulation & Delay",
        "role": "delay",
        "algorithm": "TapeDelay2",
        "parameters": {
            "Time": 0.98,
            "Regen": 0.22,
            "Freq": 0.58,
            "Reso": 0.14,
            "Flutter": 0.18,
            "Dry/Wet": 0.42,
        },
    },
    {
        "name": "Dubbed Tape Echo",
        "category": "Modulation & Delay",
        "role": "delay",
        "algorithm": "TapeDelay2",
        "parameters": {
            "Time": 0.78,
            "Regen": 0.64,
            "Freq": 0.46,
            "Reso": 0.32,
            "Flutter": 0.36,
            "Dry/Wet": 0.52,
        },
    },
    {
        "name": "Tape Pitch Vibrato",
        "category": "Modulation & Delay",
        "role": "modulation",
        "algorithm": "Vibrato",
        "parameters": {
            "Speed": 0.32,
            "Depth": 0.22,
            "FMSpeed": 0.38,
            "FMDepth": 0.10,
            "Inv/Wet": 1.0,
        },
    },
]


def slugify(text: str) -> str:
    slug = re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")
    return slug or "unnamed"


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def load_registered_algorithms(root: Path) -> set[str]:
    module_add = (root / "src" / "ModuleAdd.h").read_text(encoding="utf-8")
    return set(re.findall(r'registerAirwindow\(\{"([^"]+)"', module_add))


def main() -> int:
    root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(
        description="Build Schema-v1 preset-manifest.json for Airwindows headless WebAssembly."
    )
    parser.add_argument(
        "--presets-dir",
        type=Path,
        default=root / "presets",
        help="Directory where preset JSON files are written",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=root / "presets" / "preset-manifest.json",
        help="Output path for preset-manifest.json",
    )
    args = parser.parse_args()

    registered = load_registered_algorithms(root)
    presets_dir = args.presets_dir.resolve()
    presets_dir.mkdir(parents=True, exist_ok=True)

    presets: list[dict[str, Any]] = []
    role_counts: dict[str, int] = {}
    category_counts: dict[str, int] = {}

    for spec in CURATED_PRESETS:
        algo = spec["algorithm"]
        if algo not in registered:
            raise ValueError(f"Algorithm {algo!r} not found in src/ModuleAdd.h")

        cat_slug = slugify(spec["category"])
        preset_slug = slugify(spec["name"])
        rel_path = f"{cat_slug}/{preset_slug}.json"
        out_file = presets_dir / rel_path
        out_file.parent.mkdir(parents=True, exist_ok=True)

        payload = {
            "name": spec["name"],
            "category": spec["category"],
            "algorithm": algo,
            "parameters": spec["parameters"],
        }
        raw = (json.dumps(payload, indent=2) + "\n").encode("utf-8")
        out_file.write_bytes(raw)

        role = spec["role"]
        cat = spec["category"]
        role_counts[role] = role_counts.get(role, 0) + 1
        category_counts[cat] = category_counts.get(cat, 0) + 1

        presets.append(
            {
                "id": f"studio/{cat_slug}/{preset_slug}",
                "name": spec["name"],
                "source": "studio",
                "category": cat,
                "role": role,
                "algorithm": algo,
                "fxpPath": rel_path,
                "presetPath": rel_path,
                "sizeBytes": len(raw),
                "sha256": sha256_bytes(raw),
                "paramCount": len(spec["parameters"]),
                "requiredAssets": [],
                "shuffleEligible": True,
            }
        )

    manifest = {
        "schemaVersion": 1,
        "engine": "airwindows-wasm-headless",
        "abi": "WEB_FX_ABI_V1",
        "abiCode": "0x46574601",
        "effectId": "airwindows-wasm",
        "license": "MIT",
        "stats": {
            "totalAlgorithmsInRegistry": len(registered),
            "totalPresets": len(presets),
            "shuffleEligible": len(presets),
            "externalAssetCount": 0,
            "categories": dict(sorted(category_counts.items())),
            "roles": dict(sorted(role_counts.items())),
        },
        "assets": {},
        "presets": presets,
    }

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(
        f"Wrote {args.output} ({args.output.stat().st_size / 1024:.1f} KB): "
        f"{len(presets)} studio presets across {len(category_counts)} categories "
        f"({len(registered)} total MIT Airwindows algorithms available)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
