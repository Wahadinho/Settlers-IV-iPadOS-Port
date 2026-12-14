#!/bin/bash
# Builds the hot module by hand: gcc -O1 over GEN/hot into GEN/hot/hot.dll or hot.so, which
# the TinyCC program loads when GEN/hot/built.txt matches GEN/source.txt (runtime/module_tcc.c).
#   tools/hot-module.sh GEN TCC_DIR PROGRAM_FILE_NAME
# for example tools/hot-module.sh gen build/tcc resettlered4-tcc.exe in an MSYS2 UCRT64 shell
# The flags and libraries are module_build_hot's, so a module built here matches the program's.
set -e
GEN=$1; TCC=$2; EXE=$3
SRC=$(dirname "$0")/../runtime/module_tcc.c
H=$GEN/hot
rm -rf "$H/obj" && mkdir -p "$H/obj"
FLAGS="-nostdinc -isystem $TCC/include -O1 -std=gnu11 -fno-strict-aliasing -fwrapv -w -DS4R_HOT_MODULE"
FLAGS="$FLAGS -I$GEN -I$H -I$TCC/runtime"
case "$(uname -s)" in
MINGW*|MSYS*) OUT=hot.dll ;;
*) OUT=hot.so; FLAGS="$FLAGS -fPIC" ;;
esac
start=$SECONDS
# three quarters of the cores, so the machine stays usable
JOBS=$(( $(nproc) * 3 / 4 )); [ "$JOBS" -ge 1 ] || JOBS=1
ls "$H"/code_*.c "$H/link.c" | xargs -P "$JOBS" -I{} sh -c "gcc $FLAGS -c -o $H/obj/\$(basename {} .c).o {}"
if [ "$OUT" = hot.dll ]; then
    # imports from the program: G and V in exports[] (V a variable), and CRT_IMPORTS, the C
    # functions as s4r_crt_*; read from module_tcc.c so the lists cannot drift apart
    { echo EXPORTS
      grep -v '^#define' "$SRC" | grep -o '\b[GV]([a-z_0-9]*)' | sed 's/^G(\(.*\))$/\1/; s/^V(\(.*\))$/\1 DATA/'
    } > "$H/obj/program.def"
    { echo EXPORTS
      sed -n 's/^ *F([^,]*, *\([a-z_0-9]*\),.*/\1 == s4r_crt_\1/p' "$SRC"
    } > "$H/obj/crt.def"
    dlltool -D "$EXE" -d "$H/obj/program.def" -l "$H/obj/libprogram.a"
    dlltool -D "$EXE" -d "$H/obj/crt.def" -l "$H/obj/libcrt.a"
    # link.c brings its own entry point, so no C runtime start files
    gcc -nostdlib -shared -Wl,-e,DllMainCRTStartup -o "$H/$OUT" "$H"/obj/*.o -L"$H/obj" -lprogram -lcrt
else
    gcc -nostdlib -shared -o "$H/$OUT" "$H"/obj/*.o
fi
cp "$GEN/source.txt" "$H/built.txt" 2>/dev/null || : > "$H/built.txt"
echo "$H/$OUT from $(ls "$H"/code_*.c | wc -l) files on $JOBS cores in $((SECONDS - start)) s"
