import json
from pathlib import Path

from PIL import Image


def _load_rgba(path_str: str) -> Image.Image:
    return Image.open(path_str).convert("RGBA")


def _load_luma(path_str: str) -> Image.Image:
    return Image.open(path_str).convert("L")


def _resize_if_needed(image: Image.Image, size):
    if image.size == size:
        return image
    return image.resize(size, Image.Resampling.BILINEAR)


def run_from_manifest(manifest_path: str) -> None:
    manifest = json.loads(Path(manifest_path).read_text(encoding="utf-8"))

    basecolor_path = manifest.get("basecolor_path") or ""
    emissive_path = manifest.get("emissive_path") or ""
    normal_path = manifest.get("normal_path") or ""
    packed_path = manifest.get("packed_path") or ""
    packed_layout = (manifest.get("packed_layout") or "orm").lower()
    roughness_path = manifest.get("roughness_path") or ""
    metallic_path = manifest.get("metallic_path") or ""
    t1_output_path = manifest.get("t1_output_path") or ""
    t2_output_path = manifest.get("t2_output_path") or ""

    if not normal_path:
        raise RuntimeError("normal_path is required")
    if not t2_output_path:
        raise RuntimeError("t2_output_path is required")
    if not packed_path and not roughness_path:
        raise RuntimeError("Either packed_path or roughness_path is required")
    if t1_output_path and not basecolor_path:
        raise RuntimeError("basecolor_path is required when t1_output_path is provided")

    normal_rgba = _load_rgba(normal_path)
    target_size = normal_rgba.size

    normal_red = normal_rgba.getchannel("R")
    normal_green = normal_rgba.getchannel("G")

    if t1_output_path:
        basecolor_rgba = _resize_if_needed(_load_rgba(basecolor_path), target_size)
        t1_red = basecolor_rgba.getchannel("R")
        t1_green = basecolor_rgba.getchannel("G")
        t1_blue = basecolor_rgba.getchannel("B")
        t1_alpha = basecolor_rgba.getchannel("A")

        if emissive_path:
            emissive_rgba = _resize_if_needed(_load_rgba(emissive_path), target_size)
            t1_alpha = emissive_rgba.getchannel("R")

        t1_output = Image.merge("RGBA", (t1_red, t1_green, t1_blue, t1_alpha))
        t1_output_file = Path(t1_output_path)
        t1_output_file.parent.mkdir(parents=True, exist_ok=True)
        t1_output.save(t1_output_file, format="PNG")
        print(f"T1 texture written to {t1_output_file}")

    if packed_path:
        packed_rgba = _resize_if_needed(_load_rgba(packed_path), target_size)
        # Channel layouts for the packed source texture:
        #   orm: R=AO,         G=Roughness, B=Metallic
        #   rma: R=Roughness,  G=Metallic,  B=AO
        #   mra: R=Metallic,   G=Roughness, B=AO
        if packed_layout == "rma":
            roughness = packed_rgba.getchannel("R")
            metallic = packed_rgba.getchannel("G")
        elif packed_layout == "mra":
            metallic = packed_rgba.getchannel("R")
            roughness = packed_rgba.getchannel("G")
        else:  # orm (default)
            roughness = packed_rgba.getchannel("G")
            metallic = packed_rgba.getchannel("B")
    else:
        roughness = _resize_if_needed(_load_luma(roughness_path), target_size)
        if metallic_path:
            metallic = _resize_if_needed(_load_luma(metallic_path), target_size)
        else:
            metallic = Image.new("L", target_size, color=0)

    if not packed_path and metallic_path:
        metallic = _resize_if_needed(_load_luma(metallic_path), target_size)

    output = Image.merge("RGBA", (roughness, metallic, normal_red, normal_green))

    output_file = Path(t2_output_path)
    output_file.parent.mkdir(parents=True, exist_ok=True)
    output.save(output_file, format="PNG")
    print(f"Packed texture written to {output_file}")
