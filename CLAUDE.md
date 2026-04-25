# CLAUDE.md — UE5Tool2Tex

Guidance for Claude Code sessions resuming work on this plugin. Read this before making changes.

## What this plugin is

A UE 5.5 editor-only plugin that batches PBR texture sets into a paired **T1 / T2** packed-texture layout, plus a duplicated material instance per set. The packing semantics are fixed:

- **T1**: RGB = BaseColor, A = Emissive mask (opaque MI) **or** Opacity (masked / decal MI).
- **T2**: R = Roughness, G = Metallic, B = Normal.X, A = Normal.Y. Normal.Z is derived in-shader.

T2 ships as **BC3**. Users opt into BC7 manually for higher-fidelity normals — do not silently change the default.

## Architecture at a glance

- **C++ editor module** `UE5Tool2TexEditor` (Win64 only). Handles UI, asset I/O, settings, menu/tab registration.
- **Python compositor** `Scripts/ue5_tool_2tex.py`. Does the actual pixel work via Pillow.
- **C++ ↔ Python bridge** `UE5Tool2TexPythonBridge.cpp` writes a JSON manifest, calls `IPythonScriptPlugin`, runs `from ue5_tool_2tex import run_from_manifest`.
- **Bundled Pillow** at `ThirdParty/PythonLibs/site-packages/`. Added to `sys.path` at runtime — no `pip install` step.
- **Bundled master materials** at `Content/` — opaque, masked, decal master + reference MIs. The plugin's `.uplugin` has `CanContainContent: true` and the assets mount under `/UE5Tool2Tex/`.

## File map (the parts you'll touch)

| File | What |
|---|---|
| `UE5Tool2Tex.uplugin` | Manifest. `CanContainContent: true`, depends on `PythonScriptPlugin`. |
| `Source/UE5Tool2TexEditor/UE5Tool2TexEditor.Build.cs` | Module deps. Add new UE modules here, never via header includes alone. |
| `Public/UE5Tool2TexTypes.h` | Enums for log severity, semantic channel role, packed-layout kind. |
| `Public/UE5Tool2TexSettings.h` / `.cpp` | `UUE5Tool2TexSettings` UCLASS — InputFolder, OutputFolder, ReferenceMaterialInstance. Defaults reference `/UE5Tool2Tex/2Tex_Opaque_MasterInst`. |
| `Public/UE5Tool2TexSettingsCustomization.h` / `.cpp` | Details panel customization for the folder fields. **Uses `PropertyCustomizationHelpers::MakeUseSelectedButton` / `MakeBrowseButton`** — do not switch back to manual `SButton` + brush lookups (see Gotchas). |
| `Private/UE5Tool2TexNameUtils.cpp` | Suffix → semantic / packed-layout mapping. **Edit here when adding new naming conventions.** |
| `Private/UE5Tool2TexProcessor.cpp` | Discovers texture sets, classifies channels, builds the manifest, kicks off the Python run, creates the MI. |
| `Private/UE5Tool2TexPythonBridge.cpp` | JSON manifest writer + `IPythonScriptPlugin` invocation. Plugin name lookup uses literal string `"UE5Tool2Tex"`. |
| `Private/UE5Tool2TexEditorModule.cpp` | Tab registration (`UE5Tool2Tex` tab id, label "UE5 Tool 2Tex"), Tools-menu entry "OpenUE5Tool2Tex". |
| `Private/SUE5Tool2TexTab.cpp` | Slate UI for the dockable tab. **Top description text was deliberately removed** — do not re-add. |
| `Scripts/ue5_tool_2tex.py` | Python entry point `run_from_manifest`. All channel-packing logic lives here. |
| `Config/DefaultEditorPerProjectUserSettings.ini` | Default settings values. |

## Gotchas — read before editing

1. **Don't reinstate `PropertyWindow.Button_Use` / `PropertyWindow.Button_Browse` brush names.** They render as transparency-grids in UE 5.5's Starship style. The current code uses `PropertyCustomizationHelpers::MakeUseSelectedButton` and `MakeBrowseButton` factory functions — these are what the engine itself uses for asset rows in the Details panel. If you need a similar button elsewhere, prefer that factory over hand-rolled `SButton + SImage`.

2. **Tab title and tab id are not the same string.**
   - Tab id: `UE5Tool2Tex` (programmatic).
   - Tab label shown in the UI: `UE5 Tool 2Tex` (with spaces).
   - Don't normalize one to the other.

3. **Top description text in the tab was removed by user request.** Do not add explanatory copy at the top of `SUE5Tool2TexTab.cpp`. The expected UX is: settings → process button → log readout.

4. **Adding a UE module dependency requires updating `UE5Tool2TexEditor.Build.cs`.** Including a header is not enough.

5. **MRA layout is non-standard.** Most engines/tools assume ORM or RMA. The user explicitly added `_MRA` (R=Metallic, G=Roughness, B=AO) because their pipeline uses it. Don't drop it. New aliases live in `UE5Tool2TexNameUtils.cpp` — keep parity between the C++ alias map and the Python branch in `ue5_tool_2tex.py`.

6. **AO channel.** AO is read but **not** written into T1 or T2 by default — the bundled master materials don't use it. If the user asks to bake AO into BaseColor, that's a real change to the Python compositor and should be discussed before implementing.

7. **Bundled Content.** The 6 `.uasset` files in `Content/` were moved into the plugin from the user's project via the editor's *Move/Rename* (so internal references were rewritten). **Never copy `.uasset` files outside the editor** — references will break and the MIs will lose their parent material link.

8. **Bundled Pillow.** ~16 MB. It's intentional — the plugin must work without `pip install`. Don't suggest replacing it with a runtime-install step. If Pillow is upgraded, replace the entire `site-packages/PIL` and `pillow-*.dist-info` trees together; do not mix versions.

9. **Win64-only.** `PlatformAllowList` excludes other platforms because the bundled Pillow wheels are Windows. If cross-platform support is requested, that's a non-trivial change (per-platform PythonLibs trees).

10. **Live Coding works for edits to existing classes.** Adding a new class still requires closing the editor and doing a full rebuild.

11. **Reference Material Instance is a `TSoftObjectPtr<UMaterialInstanceConstant>`.** It is set by default to the bundled opaque MI. Don't change the type to a hard pointer or a UMaterialInterface — the customization expects `UMaterialInstanceConstant`.

## Conventions to follow

- IWYU includes only. No umbrella `Engine.h`.
- `TObjectPtr<>` for `UPROPERTY` object refs.
- Blueprint-exposable by default unless the user says otherwise (matches the parent project's `CLAUDE.md`).
- Keep comments minimal — explain *why*, not *what*.
- Don't add planning / decision / changelog markdown files unless the user asks.

## Verifying changes

- Compile via Live Coding (F11) for incremental edits to existing classes. New classes → close editor, full rebuild.
- After Python edits, restart the editor (or at least the Python interpreter) — the cached module won't reload mid-session.
- For UI changes: open the tab and visually confirm. Type-checking is not enough — the Details customization in particular is easy to break silently (handlers wired to the wrong delegate type compile fine but do nothing).

## Out of scope (don't implement without asking)

- Auto-upgrading T2 to BC7. The user explicitly wants this opt-in.
- Pre-pip-installing Pillow. The bundle is the design.
- Cross-platform support.
- Marketplace submission tweaks (versioning, EULA bumps, etc.).
