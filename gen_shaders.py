import pathlib
import re
import subprocess

root = pathlib.Path(".")
shaders = root / "renderers/shaders"
pairs = [
    ("solid_vert", "solid.vert"),
    ("solid_frag", "solid.frag"),
    ("textured_frag", "textured.frag"),
    ("sdf_frag", "sdf.frag"),
    ("blur_vert", "blur.vert"),
    ("blur_frag", "blur.frag"),
    ("composite_frag", "composite.frag"),
    ("shadow_frag", "shadow.frag"),
]

for name, src in pairs:
    subprocess.run(
        ["glslc", str(shaders / src), "-o", str(shaders / (src + ".spv"))],
        check=True,
    )

header = root / "include/renderers/butter.h"
text = header.read_text()
for name, src in pairs:
    data = (shaders / (src + ".spv")).read_bytes()
    lines = ["static const u8 %s_spv[] = {" % name]
    for i in range(0, len(data), 12):
        lines.append("    " + ", ".join("0x%02x" % b for b in data[i:i + 12]) + ",")
    lines.append("};")
    block = "\n".join(lines)
    pattern = r"static const u8 %s_spv\[\] = \{.*?\n\};" % name
    text, n = re.subn(pattern, block, text, count=1, flags=re.S)
    if n != 1:
        raise SystemExit("array not found: %s" % name)

header.write_text(text)

gles3_pairs = [
    ("gles3_vert_src", "gles3.vert"),
    ("gles3_frag_src", "gles3.frag"),
]

gles3_header = root / "include/renderers/gles3_shaders.h"
gles3_lines = [
    "#ifndef CHEESE_GLES3_SHADERS_H",
    "#define CHEESE_GLES3_SHADERS_H",
    "",
    "/***********************************/",
    "",
]
for name, src in gles3_pairs:
    content = (shaders / src).read_text()
    lines = []
    for line in content.splitlines(keepends=True):
        escaped = (line.replace("\\", "\\\\").replace('"', '\\"')
                   .replace("\t", "\\t").replace("\r", "\\r")
                   .replace("\n", "\\n"))
        lines.append('    "%s"' % escaped)
    if lines:
        lines[-1] += ";"
    else:
        lines = ['    "";']
    gles3_lines.append("static const char %s[] =" % name)
    gles3_lines.extend(lines)
    gles3_lines.append("")
gles3_lines.append("#endif // !CHEESE_GLES3_SHADERS_H")
gles3_header.write_text("\n".join(gles3_lines) + "\n")

print("embedded", len(pairs), "butter shaders and", len(gles3_pairs), "gles3 shaders")

sokol_pairs = [
    ("sokol_vert_src", "sokol.vert"),
    ("sokol_frag_src", "sokol.frag"),
]

sokol_header = root / "include/renderers/sokol_shaders.h"
sokol_lines = [
    "#ifndef CHEESE_SOKOL_SHADERS_H",
    "#define CHEESE_SOKOL_SHADERS_H",
    "",
    "/***********************************/",
    "",
]
for name, src in sokol_pairs:
    content = (shaders / src).read_text()
    lines = []
    for line in content.splitlines(keepends=True):
        escaped = (line.replace("\\", "\\\\").replace('"', '\\"')
                   .replace("\t", "\\t").replace("\r", "\\r")
                   .replace("\n", "\\n"))
        lines.append('    "%s"' % escaped)
    if lines:
        lines[-1] += ";"
    else:
        lines = ['    "";']
    sokol_lines.append("static const char %s[] =" % name)
    sokol_lines.extend(lines)
    sokol_lines.append("")
sokol_lines.append("#endif // !CHEESE_SOKOL_SHADERS_H")
sokol_header.write_text("\n".join(sokol_lines) + "\n")

print("embedded sokol shaders")

wgpu_pairs = [
    ("wgpu_shader_src", "wgpu.wgsl"),
]

wgpu_header = root / "include/renderers/wgpu_shaders.h"
wgpu_lines = [
    "#ifndef CHEESE_WGPU_SHADERS_H",
    "#define CHEESE_WGPU_SHADERS_H",
    "",
    "/***********************************/",
    "",
]
for name, src in wgpu_pairs:
    content = (shaders / src).read_text()
    lines = []
    for line in content.splitlines(keepends=True):
        escaped = (line.replace("\\", "\\\\").replace('"', '\\"')
                   .replace("\t", "\\t").replace("\r", "\\r")
                   .replace("\n", "\\n"))
        lines.append('    "%s"' % escaped)
    if lines:
        lines[-1] += ";"
    else:
        lines = ['    "";']
    wgpu_lines.append("static const char %s[] =" % name)
    wgpu_lines.extend(lines)
    wgpu_lines.append("")
wgpu_lines.append("#endif // !CHEESE_WGPU_SHADERS_H")
wgpu_header.write_text("\n".join(wgpu_lines) + "\n")

print("embedded wgpu shaders")
