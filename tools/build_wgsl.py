#!/usr/bin/env python3
"""Writes a .wgsl next to every GLSL shader, for the WebGPU (web) build.

WebGPU has no combined image samplers, and SDL_GPU expects the texture of
sampler slot N at binding 2N and its sampler at 2N+1. Each `sampler2D` is split
that way before glslang turns the shader into SPIR-V and naga into WGSL.

Needs glslangValidator and naga (cargo install naga-cli).
"""
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
NAGA = shutil.which("naga") or str(pathlib.Path.home() / ".cargo/bin/naga")
SAMPLER = re.compile(
    r"layout\s*\(\s*set\s*=\s*(\d+)\s*,\s*binding\s*=\s*(\d+)\s*\)\s*uniform\s+"
    r"(sampler2DArray|sampler2D|samplerCube)\s+(\w+)\s*;")


def split(match):
    group, slot, kind, name = match.groups()
    texture = kind.replace("sampler", "texture")
    return (f"layout(set = {group}, binding = {2 * int(slot)}) uniform {texture} {name}_texture;\n"
            f"layout(set = {group}, binding = {2 * int(slot) + 1}) uniform sampler {name}_sampler;\n"
            f"#define {name} {kind}({name}_texture, {name}_sampler)")


def convert(source, scratch):
    text = SAMPLER.sub(split, source.read_text())
    glsl = scratch / source.name
    glsl.write_text(text)
    spv = scratch / (source.name + ".spv")
    out = source.with_name(source.name + ".wgsl")
    for command in (["glslangValidator", "-V", str(glsl), "-o", str(spv)],
                    [NAGA, "--keep-coordinate-space", str(spv), str(out)]):
        result = subprocess.run(command, capture_output=True, text=True)
        if result.returncode != 0:
            print(f"FAILED {source.relative_to(ROOT)}\n{result.stdout}{result.stderr}")
            return False
    # Native backends allow implicit-derivative sampling in any branch; WGSL
    # rejects it unless told otherwise.
    out.write_text("diagnostic(off, derivative_uniformity);\n" + out.read_text())
    return True


def main():
    folders = [pathlib.Path(a).resolve() for a in sys.argv[1:]] or [ROOT / "engine/assets/shaders",
                                                                    ROOT / "linkotahti/assets/shaders"]
    ok = True
    with tempfile.TemporaryDirectory() as temp:
        for folder in folders:
            for source in sorted(folder.rglob("*")):
                if source.suffix in (".vert", ".frag"):
                    ok = convert(source, pathlib.Path(temp)) and ok
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
