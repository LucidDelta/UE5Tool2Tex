# Quick Start

Get from zero to your first packed texture set in about five minutes.

## 1. Drop the plugin in

Clone or copy this repo into your UE 5.5 project's `Plugins/` folder:

```
YourProject/Plugins/UE5Tool2Tex/
```

Right-click your `.uproject` → **Generate Visual Studio Project Files**, then open the project. Accept the compile prompt.

## 2. Enable Python Script Plugin

*Edit → Plugins → Scripting → Python Editor Script Plugin → enable.* Restart the editor.

(Pillow is already bundled — you don't need to `pip install` anything.)

## 3. Open the tool

**Tools → UE5 Tool 2Tex.** A dockable tab opens.

## 4. Point it at a folder

In the tab, set:

- **Input Folder** — the Content Browser path containing your texture sets (e.g. `/Game/Materials/Crate`).
- **Output Folder** — where T1/T2 textures and the new material instance will be written (e.g. `/Game/UE5Tool2TexOutput`).
- **Reference Material Instance** — leave at the default (`2Tex_Opaque_MasterInst`) for solid surfaces. Switch to `2Tex_Masked_MasterInst` for foliage / cutouts, or `2Tex_Decal_MasterInst` for decals.

The buttons next to each folder field:

- **↩ (left arrow)** — fill from the currently selected Content Browser folder.
- **🔍 (magnifier)** — sync the Content Browser back to that folder.

## 5. Make sure your textures are named conventionally

The plugin reads the **suffix** of each texture filename. Examples it understands:

```
T_Crate_D.uasset      → BaseColor
T_Crate_N.uasset      → Normal
T_Crate_R.uasset      → Roughness
T_Crate_M.uasset      → Metallic
T_Crate_AO.uasset     → AO
T_Crate_ORM.uasset    → packed AO/Roughness/Metallic
T_Crate_RMA.uasset    → packed Roughness/Metallic/AO
T_Crate_MRA.uasset    → packed Metallic/Roughness/AO
T_Crate_E.uasset      → Emissive mask
T_Crate_O.uasset      → Opacity / mask
```

If a set is missing a channel, it'll be filled with a sensible default (white roughness, black metallic, flat normal, etc.).

## 6. Click Process

Watch the log readout. For each detected texture set you'll get:

- `T_<name>_T1` — RGB BaseColor + alpha (emissive mask or opacity).
- `T_<name>_T2` — Roughness / Metallic / Normal.X / Normal.Y.
- `MI_<name>` — duplicated material instance, pre-wired.

Drop the MI on a mesh and you're done.

## 7. (Optional) Upgrade T2 to BC7

T2 ships as **BC3**. If you see banding on normal-map gradients, open the T2 texture asset and change *Compression Settings* to **BC7**. Bigger on disk, much cleaner normals.

---

## Troubleshooting

- **Nothing appears in Output Folder.** Check the log readout in the tab. The most common cause is a texture-set with no recognizable suffixes — rename and re-run.
- **"Pillow not found" / Python errors.** Confirm Python Editor Script Plugin is enabled and the editor was restarted. The bundled Pillow is loaded from `ThirdParty/PythonLibs` automatically.
- **Tools menu entry missing.** The plugin module failed to compile — check the *Output Log* for build errors and recompile.
- **Material instance looks wrong.** Make sure your reference MI matches the surface type (Opaque vs. Masked vs. Decal). Switching after generation requires re-running.
