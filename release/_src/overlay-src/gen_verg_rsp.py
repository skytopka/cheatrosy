"""Generate verg.rsp — cl.exe response file listing all verg .cpp files.
Called from build.bat before cl invocation. Also prints a summary.
"""
from pathlib import Path
import sys

ROOT = Path(__file__).parent
VERG = ROOT / "src" / "verg"
out  = ROOT / "verg.rsp"

cpps = sorted(VERG.rglob("*.cpp"))
# Skip verg's own duplicate offsets_load.cpp since we already included it in main CPPSRC
cpps = [p for p in cpps if not p.name == "offsets_load.cpp"]
# sng UI port: preview.cpp unskipped — gui/ now compiled.
SKIP_NAMES = set()
# Drop UI/draw/font modules — they use a newer ImGui + FreeType than we have.
# Our menu handles UI. Only his backend engine is ported (aim/esp cache/world
# read/offsets/no-recoil/spread/fly-move + their direct deps).
SKIP_DIRS = {
    # Verg's bundled ImGui: compiled explicitly via build.bat %IMGUI% paths.
    "vendor",
    # Build-time asset packers, not runtime code.
    "embed-pack", "pack-embed",
    # dx9 backends — we stay on dx11.
    "dx9-init", "dx9-reset", "dx9-shutdown",
    # His run-overlay uses dx9 Direct3DCreate9 path; ours keeps dx11 layered.
    "run-overlay", "frame-pace", "wnd-proc", "game-window", "find-game",
    # His esp-draw/world-draw/flag-draw/arrow-draw/radar-draw use his dx9 renderer.
    # We render on our own dx11 ImDrawList for ESP.
    # Font modules + loaders — use his FreeType chain. Our theme.cpp loads ours.
    # Icon atlas + watermark draw use his render pipeline.
    # Font modules + loaders — use our stubs; owner loader needs FreeType.
    "font", "load-flag-font", "load-loot-font",
    # Icon atlas stub.
    "item-icon",
    # sng: watermark unskipped — gui/watermark/watermark.cpp now compiled.
    # Logo falls back to "sng" text (g_dx9=null so lazy_logo_tex returns null).
    "cfg-io",
}
def allowed(p):
    if p.name in SKIP_NAMES:
        return False
    rel = p.relative_to(VERG)
    for part in rel.parts[:-1]:
        if part in SKIP_DIRS:
            return False
    return True
cpps = [p for p in cpps if allowed(p)]

with out.open("w", encoding="utf-8") as f:
    for p in cpps:
        f.write(f'"{p}"\n')

print(f"[verg] {len(cpps)} .cpp -> {out}")
