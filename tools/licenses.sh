# Shared by the desktop and Android packages. The caller sets root.
licenses() {
    local d=$1/licenses
    mkdir -p "$d"
    cp "$root/LICENSE" "$d/ReSettlered4-GPL-3.txt"
    cp "$root/third_party/SDL3/LICENSE.txt" "$d/SDL3-zlib.txt"
    cp "$root/third_party/tinycc/COPYING" "$d/TinyCC-LGPL-2.1.txt"
    cp "$root/third_party/tinycc/RELICENSING" "$d/TinyCC-RELICENSING.txt"
    cp "$root/third_party/capstone/LICENSE.TXT" "$d/Capstone-BSD.txt"
    cp "$root/third_party/capstone/LICENSE_LLVM.TXT" "$d/Capstone-LLVM.txt"
    cp "$root/third_party/liberation-fonts/LICENSE" "$d/LiberationFonts-OFL.txt"
    cp "$root/third_party/cinzel/OFL.txt" "$d/Cinzel-OFL.txt"
    sed -n '/^This software is available under 2 licenses/,$p' "$root/third_party/stb/stb_truetype.h" \
        > "$d/stb_truetype.txt"
    cp "$root/third_party/tinf/LICENSE" "$d/tinf-zlib.txt"
    cp "$root/third_party/lzma/README" "$d/LZMA-SDK-public-domain.txt"
    cp "$root/packaging/licenses.txt" "$d/README.txt"
}
