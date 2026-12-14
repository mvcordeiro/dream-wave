"""Embed only the shipped packs, leaving local drop-ins out of portable builds."""
from configparser import ConfigParser
from pathlib import Path

root = Path(__file__).resolve().parents[1]
wallpapers = root / "wallpapers"
packs = [
    "ps3_xmb_wave", "frutiger_aero", "frutiger_metro", "windows_7", "windows_vista",
    "contour_drift", "aurora_silk", "cosmic_nebula", "neon_horizon",
]
with (root / "build/default_wallpapers.h").open("w", encoding="utf8") as header:
    print("#pragma once\nnamespace BuiltinWallpapers {", file=header)
    common = (wallpapers / "study.hlsli").read_text()
    print(f'inline constexpr char kStudy[] = R"({common})";', file=header)
    print("struct Pack { const wchar_t* id; int version; const char* ini; const char* hlsl; };", file=header)
    print("inline constexpr Pack kAllPacks[] = {", file=header)
    for name in packs:
        ini = (wallpapers / name / "wallpaper.ini").read_text()
        config = ConfigParser()
        config.read_string(ini)
        version = config.getint("Wallpaper", "schema_version")
        shader = (wallpapers / name / "shader.hlsl").read_text()
        print(f'{{L"{name}", {version}, R"({ini})", R"({shader})"}},', file=header)
    print("};\n}", file=header)
