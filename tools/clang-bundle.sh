#!/usr/bin/env bash
# Copies the clang and lld the package builds the hot module with into OUT;
# runtime/module_tcc.c runs them from the folder clang/ beside the program.
#
# macOS: Homebrew's llvm and lld (clang, ld64.lld) with the libraries they load, in
# OUT/lib, found through @loader_path (Contents/Resources). LLVM's own release has
# no Intel build, so both architectures take Homebrew's. LLVM_PREFIX and LLD_PREFIX
# name other kegs, such as llvm@18, which holds lld as well.
# Windows: clang, ld.lld and llvm-dlltool of the MSYS2 shell's environment (CLANGARM64
# on arm64, where MSYS2 has no gcc) with the DLLs they load, all in OUT/bin.
#
#   [LLVM_PREFIX=DIR] [LLD_PREFIX=DIR] tools/clang-bundle.sh OUT [LICENSES]
set -euo pipefail

out=${1:?usage: tools/clang-bundle.sh OUT [LICENSES]}
licenses=${2:-}
case "$(uname -s)" in
    Darwin*) ;;
    MINGW*|MSYS*|CYGWIN*)
        bin=${MINGW_PREFIX:?clang-bundle.sh: run it in an MSYS2 shell such as CLANGARM64}/bin
        rm -rf "$out"
        mkdir -p "$out/bin"
        todo=("$bin/clang.exe" "$bin/ld.lld.exe" "$bin/llvm-dlltool.exe")
        cp "${todo[@]}" "$out/bin/"
        shipped=("${todo[@]}")
        # Windows finds a program's DLLs in its own folder; those Windows has itself are
        # not in MSYS2's
        while [ ${#todo[@]} -gt 0 ]; do
            file=${todo[0]}
            todo=("${todo[@]:1}")
            for name in $(objdump -p "$file" | awk '/DLL Name:/ {print $3}' | tr -d '\r'); do
                if [ -e "$bin/$name" ] && [ ! -e "$out/bin/$name" ]; then
                    cp "$bin/$name" "$out/bin/"
                    todo+=("$bin/$name")
                    shipped+=("$bin/$name")
                fi
            done
        done
        if [ -n "$licenses" ]; then
            "$(dirname "$0")/gcc-licenses.sh" windows "$licenses" "${shipped[@]}"
        fi
        echo "clang-bundle.sh: $(du -sh "$out" | cut -f1) in $out"
        exit 0
        ;;
    *) echo "clang-bundle.sh: not for $(uname -s)" >&2; exit 1 ;;
esac
llvm=${LLVM_PREFIX:-$(brew --prefix llvm)}
lld=${LLD_PREFIX:-$(brew --prefix lld)}
rm -rf "$out"
mkdir -p "$out/bin" "$out/lib"

# clang and lld choose what they are from their own file name
cp -L "$llvm/bin/clang" "$out/bin/clang"
cp -L "$lld/bin/ld64.lld" "$out/bin/ld64.lld"
chmod u+w "$out/bin/"*
shipped=("$(realpath "$llvm/bin/clang")" "$(realpath "$lld/bin/ld64.lld")")

# where a library a Homebrew file names lies: @rpath and @loader_path lead to a keg's lib/
find_lib() {
    local name=${1##*/} dir
    for dir in "$llvm/lib" "$lld/lib" "$(brew --prefix)/lib"; do
        [ -e "$dir/$name" ] && { realpath "$dir/$name"; return; }
    done
    [ -e "$1" ] && { realpath "$1"; return; }
    echo "clang-bundle.sh: $1 not found" >&2
    exit 1
}

todo=("$out/bin/clang" "$out/bin/ld64.lld")
while [ ${#todo[@]} -gt 0 ]; do
    file=${todo[0]}
    todo=("${todo[@]:1}")
    case $file in
        "$out/bin/"*) here=@loader_path/../lib ;;
        *) here=@loader_path ;;
    esac
    for dep in $(otool -L "$file" | tail -n +2 | awk '{print $1}'); do
        case $dep in /usr/lib/*|/System/*) continue ;; esac
        name=${dep##*/}
        [ "$name" = "${file##*/}" ] && continue     # a library's own id
        if [ ! -e "$out/lib/$name" ]; then
            src=$(find_lib "$dep")
            cp -L "$src" "$out/lib/$name"
            chmod u+w "$out/lib/$name"
            install_name_tool -id "@loader_path/$name" "$out/lib/$name"
            shipped+=("$src")
            todo+=("$out/lib/$name")
        fi
        install_name_tool -change "$dep" "$here/$name" "$file"
    done
done
# install_name_tool breaks the signatures, and Apple Silicon runs only signed code
for f in "$out/lib/"* "$out/bin/"*; do
    codesign --force --sign - "$f" 2>/dev/null
done

if [ -n "$licenses" ]; then
    mkdir -p "$licenses"
    : > "$licenses/sources.txt"
    for f in "${shipped[@]}"; do
        # .../Cellar/<formula>/<version>/... : the keg holds the formula's licence files
        [[ $f =~ /Cellar/([^/]+)/([^/]+)/ ]] || continue
        formula=${BASH_REMATCH[1]} version=${BASH_REMATCH[2]}
        grep -q "^$formula " "$licenses/sources.txt" && continue
        keg=${f%%/Cellar/*}/Cellar/$formula/$version
        for l in "$keg"/LICENSE* "$keg"/LICENCE* "$keg"/COPYING* "$keg"/NOTICE*; do
            [ -f "$l" ] && cp "$l" "$licenses/$formula-${l##*/}"
        done
        # copyleft: every alternative of the SPDX licence is a GPL (zstd's "BSD-3-Clause OR GPL-2.0-only" is not)
        info=$(brew info --json=v2 "$formula" | python3 -c '
import json, sys
f = json.load(sys.stdin)["formulae"][0]
v = f["versions"]["stable"] + ("_%d" % f["revision"] if f["revision"] else "")
copyleft = bool(f["license"]) and all("GPL" in a for a in f["license"].split(" OR "))
print(v, int(copyleft), f["homepage"], f["urls"]["stable"]["url"])')
        read -r stable copyleft homepage url <<< "$info"
        # brew info knows only the formula's current release, which can be newer than the keg
        if [ "$stable" != "$version" ]; then
            if [ "$copyleft" = 1 ]; then
                echo "clang-bundle.sh: $formula $version is installed, but its formula is at $stable now" >&2
                exit 1
            fi
            echo "$formula $version: $homepage" >> "$licenses/sources.txt"
            continue
        fi
        echo "$formula $version: $homepage $url" >> "$licenses/sources.txt"
        if [ "$copyleft" = 1 ]; then
            "$(dirname "$0")/gcc-licenses.sh" mirror "$url" >> "$licenses/sources.txt"
        fi
    done
fi
echo "clang-bundle.sh: $(du -sh "$out" | cut -f1) in $out"
