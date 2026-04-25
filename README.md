# UE5Tool2Tex

[![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.5-313131?logo=unrealengine)](https://www.unrealengine.com/)
[![Platform](https://img.shields.io/badge/platform-Win64-blue)](#)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![Status](https://img.shields.io/badge/status-stable-brightgreen)](#)

A LucidDelta utility plugin for Unreal Engine 5.5 that compresses standard PBR texture sets into a **two-texture** layout — saving VRAM and disk space without sacrificing the channels you actually need.

This is my take on the 2-texture optimization workflow discussed by [Threat Interactive](https://www.youtube.com/@ThreatInteractive). It is built around a very specific opinionated channel mapping, designed for projects (like LucidDelta's *WarehouseGame*) that want to ship leaner builds at scale.

![Plugin preview](Docs/preview.png)

> *Texture memory footprint reduced by 20%.*

---

## Overview

Most PBR materials ship 4–6 separate textures: BaseColor, Normal, Roughness, Metallic, AO, Emissive, Opacity. Each one occupies its own slot in VRAM and disk. UE5Tool2Tex repacks those inputs into **just two textures** per material:

| Output | R | G | B | A |
|---|---|---|---|---|
| **T1** | BaseColor.R | BaseColor.G | BaseColor.B | Emissive mask *(opaque)* / Opacity *(masked / decal)* |
| **T2** | Roughness | Metallic | Normal.X | Normal.Y |

The third normal channel (Normal.Z) is **derived in-shader** from X and Y — so you get a full tangent-space normal at no texture cost. T1's alpha doubles as either an emissive mask (multiplied against a tint parameter on the opaque master material) or an opacity channel (masked / decal master materials).

The plugin generates the two packed textures *and* a duplicated material instance wired to the bundled master material, so the asset is drop-in ready.

---

## Why use it

- **VRAM savings.** Two textures replace four-to-six. At scale this is a meaningful reduction.
- **Disk savings.** Same compression, fewer assets shipped.
- **Channel-efficient packing.** Roughness / Metallic / Normal all live on a single T2 — the derived Z trick gives you a normal map "for free."
- **Batch-friendly.** Point it at a folder, hit Process, walk away.

---

## How channel detection works

The plugin parses the **suffix** of each texture name to figure out what it is. Drop a folder of textures named with conventional endings and it will route them to the right channels automatically.

Recognized suffixes (case-insensitive):

| Suffix examples | Interpreted as |
|---|---|
| `_D`, `_BaseColor`, `_Albedo`, `_Diffuse` | BaseColor |
| `_N`, `_Normal`, `_NRM` | Normal map |
| `_R`, `_Roughness` | Roughness (single channel) |
| `_M`, `_Metallic` | Metallic (single channel) |
| `_AO`, `_AmbientOcclusion`, `_Occlusion` | Ambient occlusion |
| `_E`, `_Emissive` | Emissive mask |
| `_O`, `_Opacity`, `_Alpha`, `_Mask` | Opacity / mask |
| `_ORM`, `_OcclusionRoughnessMetallic` | Packed: R=AO, G=Roughness, B=Metallic |
| `_RMA`, `_RoughnessMetallicAO` | Packed: R=Roughness, G=Metallic, B=AO |
| `_MRA`, `_MetallicRoughnessAO`, `_MetallicRoughnessOcclusion` | Packed: R=Metallic, G=Roughness, B=AO |

In most cases, you can take a large library of textures and — as long as the filename ends with one of those signals — the plugin will figure it out, generate the T1 and T2, and produce the new material instance.

---

## Installation

1. Clone (or download) into your project's `Plugins/` folder:
   ```
   YourProject/Plugins/UE5Tool2Tex/
   ```
2. Right-click your `.uproject` → **Generate Visual Studio Project Files**.
3. Open the project. UE will prompt to compile the plugin module — accept.
4. Enable **Python Editor Script Plugin** in *Edit → Plugins → Scripting* (required dependency).
5. Restart the editor.

The plugin ships its own bundled Pillow under `ThirdParty/PythonLibs/`, so no `pip install` is required.

---

## Usage

1. Open via **Tools → UE5 Tool 2Tex** (the wrench/paper icon next to the other Tools entries).
2. In the panel:
   - **Input Folder** — content browser path containing your texture sets.
   - **Output Folder** — where T1/T2/MI assets will be written.
   - **Reference Material Instance** — the master MI to duplicate per asset (defaults to the bundled `2Tex_Opaque_MasterInst`).
3. Click **Process**. Watch the log readout for results.

The bundled master materials live under `Content/`:

- `2Tex_Opaque` / `2Tex_Opaque_MasterInst` — solid surfaces; T1 alpha drives emissive against a generic color parameter.
- `2Tex_Masked` / `2Tex_Masked_MasterInst` — masked / cutout (foliage, fences); T1 alpha drives opacity mask.
- `2Tex_Decal` / `2Tex_Decal_MasterInst` — deferred decals; T1 alpha drives decal opacity.

---

## Compression note (read this if you care about normals)

The T2 texture is written with **BC3** compression by default. BC3 is fast and small but compresses each channel independently with limited precision — you may see banding on subtle normal-map gradients.

**If you want higher-fidelity normals**, override the T2 textures to **BC7** after generation. BC7 gives noticeably cleaner results at a modest size cost. The plugin does not do this automatically because BC7 compression is significantly slower and most projects won't need it.

You can change this in the texture asset's *Compression Settings* once it has been generated.

---

## What ships in the repo

```
UE5Tool2Tex/
├── Content/              # Bundled master materials (Opaque, Masked, Decal) + MIs
├── Resources/            # Plugin icons
├── Scripts/              # Python compositor (ue5_tool_2tex.py)
├── Source/               # C++ editor module
├── ThirdParty/PythonLibs # Bundled Pillow (no pip install needed)
└── UE5Tool2Tex.uplugin
```

---

## License

MIT. See [LICENSE](LICENSE).

Bundled Pillow is distributed under its own MIT-CMU license — see the dist-info inside `ThirdParty/PythonLibs/`.

---

## Credits

- Built by **LucidDelta** for the *WarehouseGame* project.
- Workflow inspired by [Threat Interactive](https://www.youtube.com/@ThreatInteractive)'s discussions on aggressive texture optimization.
- Texture compositing via [Pillow](https://python-pillow.org/).
