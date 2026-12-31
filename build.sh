#!/usr/bin/env bash
set -uo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

if ! command -v g++ >/dev/null 2>&1; then
  for d in /e/toolchain/mingw64/bin /e/toolchain/mingw64/mingw64/bin /c/msys64/mingw64/bin; do
    if [ -x "$d/g++.exe" ]; then export PATH="$d:$PATH"; break; fi
  done
fi
command -v g++ >/dev/null 2>&1 || { echo "找不到 g++（请把 E:\\toolchain\\mingw64\\bin 加进 PATH）"; exit 1; }

CXX="${CXX:-g++}"
MODE="${1:-release}"
OBJ=build/obj
mkdir -p build dist "$OBJ"

COMMON=(-std=c++17 -municode -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -DNOMINMAX
        -finput-charset=UTF-8 -fexec-charset=UTF-8 -fwide-exec-charset=UTF-16LE
        -Isrc -Wall -Wextra -Wno-unused-parameter -Wno-cast-function-type -Wno-unknown-pragmas)
LIBS=(-lcomctl32 -lgdi32 -luser32 -lshell32 -lole32 -loleaut32 -luuid -lshlwapi
      -lwinhttp -lversion -ladvapi32 -ldwmapi -luxtheme -lgdiplus -lmsimg32 -lcomdlg32
      -ld2d1 -ldwrite -lwindowscodecs -ld3d11 -ldxgi -ldcomp)

compile_all() {
  local extra="$1"
  for f in src/*.cpp; do
    local o="$OBJ/$(basename "$f" .cpp).o"
    if [ ! -f "$o" ] || [ "$f" -nt "$o" ] || [ src/core.h -nt "$o" ] || [ src/ui.h -nt "$o" ] || [ src/sys.h -nt "$o" ] || [ src/version.h -nt "$o" ]; then
      echo "  CC $f"
      $CXX "${COMMON[@]}" $extra -c "$f" -o "$o" || return 1
    fi
  done
}

build_res() {
  if [ -f res/app.rc ]; then
    if [ ! -f build/app.res ] || [ res/app.rc -nt build/app.res ] \
       || [ src/version.h -nt build/app.res ] \
       || [ res/app.ico -nt build/app.res ] || [ res/app.manifest -nt build/app.res ]; then
      echo "  RC res/app.rc"
      windres --codepage=65001 -I res -I src res/app.rc -O coff -o build/app.res || return 1
    fi
  fi
}

case "$MODE" in
  clean)
    rm -rf build/obj build/app.res build/DeskBox_dbg.exe
    echo "已清理中间产物（dist/ 里的成品保留）"
    ;;
  debug)
    compile_all "-g -O0" && build_res && \
    "$CXX" -municode -mwindows -o build/DeskBox_dbg.exe "$OBJ"/*.o build/app.res "${LIBS[@]}" && \
    echo "-> build/DeskBox_dbg.exe"
    ;;
  *)
    OUT="${DESKBOX_OUT:-dist/DeskBox.exe}"
    echo "== 构建 DeskBox（-Os 静态链接 + strip）=="
    compile_all "-Os -ffunction-sections -fdata-sections" && build_res && \
    "$CXX" -municode -mwindows -Os -o "$OUT" "$OBJ"/*.o build/app.res \
      -static -static-libgcc -static-libstdc++ -Wl,--gc-sections -s "${LIBS[@]}" && \
    echo "-> $OUT  ($(stat -c%s "$OUT" 2>/dev/null || echo '?') 字节)"
    ;;
esac
