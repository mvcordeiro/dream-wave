import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UI_DIR = os.path.join(ROOT, "ui")
OUT_PATH = os.path.join(ROOT, "build", "studio_assets.h")

ASSETS = [
    ("/",               "ui/index.html",        "text/html; charset=utf-8"),
    ("/index.html",     "ui/index.html",        "text/html; charset=utf-8"),
    ("/tokens.css",     "ui/tokens.css",        "text/css; charset=utf-8"),
    ("/components.css", "ui/components.css",    "text/css; charset=utf-8"),
    ("/components.js",  "ui/components.js",     "application/javascript; charset=utf-8"),
    ("/preview.js",     "ui/preview.js",        "application/javascript; charset=utf-8"),
    ("/app.js",         "ui/app.js",            "application/javascript; charset=utf-8"),
    ("/favicon.ico",    "assets/dreamwave.ico", "image/x-icon"),
]

os.makedirs(os.path.dirname(OUT_PATH), exist_ok=True)

lines = [
    "#pragma once",
    "#include <cstddef>",
    "",
    "namespace StudioAssets {",
    "",
    "struct Route {",
    "    const char* path;",
    "    const char* contentType;",
    "    const char* data;",
    "    std::size_t size;",
    "};",
    "",
]

file_vars = {}
for idx, (_, filename, _) in enumerate(ASSETS):
    if filename in file_vars:
        continue
    var_name = f"kFile_{idx}"
    file_vars[filename] = var_name
    full_path = os.path.join(ROOT, filename)
    with open(full_path, "rb") as f:
        raw = f.read()
    # Emit as C++ byte array to avoid raw string delimiter or 16KB MSVC literal limits
    hex_bytes = ", ".join(f"0x{b:02x}" for b in raw)
    lines.append(f"static const unsigned char {var_name}[] = {{ {hex_bytes} }};")
    lines.append("")

lines.append("inline const Route kRoutes[] = {")
for route, filename, mime in ASSETS:
    var_name = file_vars[filename]
    lines.append(f'    {{ "{route}", "{mime}", reinterpret_cast<const char*>({var_name}), sizeof({var_name}) }},')
lines.append("};")
lines.append("")
lines.append("} // namespace StudioAssets")
lines.append("")

with open(OUT_PATH, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(lines))

print(f"Bundled {len(file_vars)} UI design-system files -> {OUT_PATH}")
