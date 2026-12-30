#!/usr/bin/env python3
"""Build a private, source-based, separately licensed engine from a pinned checkout.
The vendored payloads are verified by the upstream generator before adaptation.
No game content, credentials, or compatibility modules are build inputs."""
from pathlib import Path
import argparse, shutil, subprocess, os
PIN = "675e2d155ed51bb65a3430c12ca799d0e36e9cfd"
HERE = Path(__file__).resolve().parents[1]
def patch_exact(file, old, new):
    s = file.read_text(encoding="utf-8")
    if s.count(old) != 1:
        raise RuntimeError(f"Unexpected pinned source: {file.name}: {old[:60]}")
    file.write_text(s.replace(old, new), encoding="utf-8", newline="\n")
def main():
    p=argparse.ArgumentParser()
    p.add_argument("upstream",type=Path)
    p.add_argument("--sdk",required=True)
    p.add_argument("--support",required=True)
    p.add_argument("--output",type=Path,required=True)
    a=p.parse_args()
    up=a.upstream.resolve()
    if subprocess.check_output(["git","-C",str(up),"rev-parse","HEAD"],text=True).strip()!=PIN:
        raise RuntimeError("Engine source pin mismatch")
    # Change private data path only *after* original vendored source hash checks.
    # Shared LayeredFS state stays visible so other launchers cannot overlap sessions.
    inject = '''    # AllNROStore path isolation, after verified source generation.
    for private_path in out.rglob("*"):
        if private_path.suffix in (".c", ".cpp", ".h", ".hpp", ".s", ".ini"):
            content = private_path.read_text(encoding="utf-8")
            adapted = content.replace("switch/n-launcher", "switch/orbit-engine")
            if adapted != content:
                private_path.write_text(adapted, encoding="utf-8", newline="\\n")
'''
    for name in ("prepare_flow.py","prepare_sw1_loader.py"):
        f=up/"tools"/name
        patch_exact(f,"    return out",inject+"    return out")
    for f in (up/"src").rglob("*"):
        if f.suffix not in (".cpp",".c",".h",".hpp"):continue
        s=f.read_text(encoding="utf-8")
        new=s.replace("switch/n-launcher","switch/orbit-engine")
        if new!=s:f.write_text(new,encoding="utf-8",newline="\n")
    # Isolate our service stand-in; leave the shared recovery marker alone.
    for name in ("lfs_run.c","standin_nso.h"):
        f=up/"src/lfs"/name
        patch_exact(f, '"sdmc:/nx2-flow/standin.nso"', '"sdmc:/switch/orbit-engine/standin.nso"')
    # Never use the upstream save swap fallback. If stand-in cannot serve SD saves,
    # leave the restore record intact; adapter restores before returning to store.
    f=up/"src/lfs/lfs_run.c"
    patch_exact(f,"    if (slot) back_up_saves(donor);","    /* AllNROStore: no donor save copying or swapping. */")
    patch_exact(f,"    if (slot && saves_on_card) {",'''    if (!slot || !saves_on_card) {
        snprintf(msg, size, "SD save isolation unavailable; no game started and no donor save changed.");
        goto end;
    }
    if (slot && saves_on_card) {''')
    # Further ensure there is no invocation of upstream save_swap from launch.
    patch_exact(f,"        s.saves = swap_in(donor, slot);","        /* disabled: AllNROStore never swaps donor saves */\n        s.saves = 0;")
    # Use original build pipeline and toolchain, replacing only the menu entry point.
    shutil.copyfile(HERE/"tools/orbit_engine.cpp",up/"src/orbit_engine.cpp")
    shutil.copyfile(HERE/"source/engine_request.h",up/"src/engine_request.h")
    shutil.copyfile(HERE/"source/game_metadata.h",up/"src/game_metadata.h")
    f=up/"tools/build_gui.py"
    patch_exact(f,"'src/gui_switch.cpp'","'src/orbit_engine.cpp'")
    # The upstream GUI probe needs an untracked synthetic fixture. Our entry point
    # never calls it; omit only the optional diagnostic, not any runtime.
    patch_exact(f,"'src/loader_probe.cpp',", "")
    patch_exact(f,"'--create','N Launcher','David Kalil Braga'","'--create','AllNROStore - Internal Engine','theeteempire / David Kalil Braga'")
    # All source material and modifications necessary to rebuild the GPL component
    # are supplied alongside the binary; no generated proprietary content.
    import sys
    for script in ("build_runtime.py","build_sw1_runtime.py"):
        subprocess.run([sys.executable,"tools/"+script,"--sdk",a.sdk,"--support",a.support],cwd=up,check=True)
    subprocess.run([sys.executable,"tools/build_gui.py","--sdk",a.sdk,"--support",a.support,
        "--compiler",str(Path(a.sdk)/("devkitA64/bin/aarch64-none-elf-g++" + (".exe" if os.name=="nt" else "")))],cwd=up,check=True)
    a.output.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(up/"dist/n-launcher.nro",a.output/"orbit_engine.bin")
    # Archive exact modified sources, including upstream vendored code and notices.
    import zipfile
    with zipfile.ZipFile(a.output/"orbit-engine-source.zip","w",zipfile.ZIP_DEFLATED) as z:
        for f in up.rglob("*"):
            rel=f.relative_to(up)
            if f.is_file() and rel.parts[0] not in (".git","build","dist") and "__pycache__" not in rel.parts:
                z.write(f,"engine/"+rel.as_posix())
        z.write(HERE/"tools/integrate_game_engine.py","integration/integrate_game_engine.py")
        z.write(HERE/"source/engine_request.h","integration/engine_request.h")
        z.write(HERE/"source/game_metadata.h","integration/game_metadata.h")
        z.write(HERE/"tools/orbit_engine.cpp","integration/orbit_engine.cpp")
        z.write(HERE/"docs/ORBIT-ENGINE.md","integration/ORBIT-ENGINE.md")
    print("Verified engine source:",PIN)
if __name__=="__main__":main()
