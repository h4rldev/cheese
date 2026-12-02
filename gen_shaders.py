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
print("embedded", len(pairs), "shaders")
