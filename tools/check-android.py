"""Check the installed layout, including executables packaged as libraries."""
import sys
import zipfile

apk, abi = sys.argv[1:]
with zipfile.ZipFile(apk) as archive:
    names = set(archive.namelist())
    abis = {name.split("/")[1] for name in names if name.startswith("lib/")}
    if abis != {abi}:
        sys.exit(f"{apk}: wrong ABI set {abis}")
    for tool in ("main", "SDL3", "recomp", "clang", "lld", "LLVM", "clang-cpp"):
        path = f"lib/{abi}/lib{tool}.so"
        with archive.open(path) as file:
            header = file.read(20)
        machine = {"arm64-v8a": 183, "x86_64": 62}[abi]
        if header[:6] != b"\x7fELF\x02\x01" or int.from_bytes(header[18:20], "little") != machine:
            sys.exit(f"{apk}: wrong ELF target for {path}")
    for path in archive.read("assets/files.txt").decode().splitlines()[1:] + ["tcc/config/modules.json"]:
        if "assets/" + path not in names:
            sys.exit(f"{apk}: missing asset {path}")
    for path in names:
        if path.startswith(("assets/game/", "assets/gen/")) or path.lower().endswith((".exe", ".dll", ".gfx", ".bik")):
            sys.exit(f"{apk}: unexpected file {path}")
