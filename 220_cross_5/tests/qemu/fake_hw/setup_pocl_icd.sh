#!/usr/bin/env bash
# Подготовить PoCL (CPU OpenCL ICD, arm64) для запуска РЕАЛЬНОГО
# lib_trac_tmml_8_CL.so под qemu-user на x86-64 хосте.
#
# НИЧЕГО НЕ УСТАНАВЛИВАЕТ в систему и НЕ ИЗМЕНЯЕТ исходный sysroot:
#   * .deb скачиваются в $POCL_PREFIX/debs и распаковываются dpkg-deb -x
#     в $POCL_PREFIX/root (обычный каталог, без root-прав);
#   * $POCL_PREFIX/sysroot — это «оверлей»: дерево символических ссылок на
#     исходный SYSROOT, в котором /usr/share/pocl и /usr/lib/llvm-16
#     заменены ссылками на распакованный PoCL. Он нужен потому, что у PoCL
#     путь к kernel-библиотеке и clang вшит как абсолютный (/usr/share/pocl,
#     /usr/lib/llvm-16/bin/clang-16), а qemu-user ищет такой путь сначала
#     на хосте, потом под -L-префиксом.
#   * $POCL_PREFIX/env.sh задаёт OCL_ICD_VENDORS / LD_LIBRARY_PATH /
#     SYSROOT=оверлей для run_user.sh.
#
# Использование:
#   ./fake_hw/setup_pocl_icd.sh
#   source /tmp/opencode/pocl_icd_arm64/env.sh
#   USE_FAKE_HW=1 ./run_user.sh          # БЕЗ TRACKER_STUB_DIR
#
# Переменные: POCL_PREFIX, SYSROOT, POCL_VER, LLVM_VER, CURL.
set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PREFIX="${POCL_PREFIX:-/tmp/opencode/pocl_icd_arm64}"
SYSROOT="${SYSROOT:-/home/projects/goen-220/sysroot}"
POCL_VER="${POCL_VER:-5.0-2.1build3}"          # noble/universe, arm64
LLVM_VER="${LLVM_VER:-16.0.6-23ubuntu4}"       # clang/llvm 16, arm64
CURL="${CURL:-curl}"

POOL_POCL="https://ports.ubuntu.com/ubuntu-ports/pool/universe/p/pocl"
POOL_LLVM="https://ports.ubuntu.com/ubuntu-ports/pool/universe/l/llvm-toolchain-16"

[[ -d "$SYSROOT" ]] || { echo "нет sysroot: $SYSROOT" >&2; exit 2; }
command -v dpkg-deb >/dev/null || { echo "нужен dpkg-deb" >&2; exit 2; }
command -v "$CURL" >/dev/null || { echo "нужен curl (или CURL=wget-совместимый)" >&2; exit 2; }

DEBS_POCL=(
  "pocl-opencl-icd_${POCL_VER}_arm64.deb"
  "libpocl2t64_${POCL_VER}_arm64.deb"
  "libpocl2-common_${POCL_VER}_all.deb"
)
DEBS_LLVM=(
  "libclang-cpp16t64_${LLVM_VER}_arm64.deb"
  "libllvm16t64_${LLVM_VER}_arm64.deb"
  "clang-16_${LLVM_VER}_arm64.deb"
  "clang-tools-16_${LLVM_VER}_arm64.deb"
  "libclang-common-16-dev_${LLVM_VER}_arm64.deb"
)

mkdir -p "$PREFIX/debs" "$PREFIX/root" "$PREFIX/cache"

fetch() {
  local url="$1"
  local fname="$2"
  local dst="$PREFIX/debs/$fname"
  if [[ -s "$dst" ]]; then
    echo "уже есть: $dst"
  else
    echo "скачиваю: $url"
    "$CURL" -fsSL --retry 2 -o "$dst" "$url"
  fi
}
for f in "${DEBS_POCL[@]}"; do fetch "$POOL_POCL/$f" "$f"; done
for f in "${DEBS_LLVM[@]}"; do fetch "$POOL_LLVM/$f" "$f"; done

echo "распаковываю .deb в $PREFIX/root ..."
for f in "${DEBS_POCL[@]}" "${DEBS_LLVM[@]}"; do
  dpkg-deb -x "$PREFIX/debs/$f" "$PREFIX/root"
done

ICD="$PREFIX/root/etc/OpenCL/vendors/pocl.icd"
[[ -f "$ICD" ]] || { echo "не нашёлся $ICD" >&2; exit 2; }
POCL_LIBDIR="$PREFIX/root/usr/lib/aarch64-linux-gnu"
[[ -f "$POCL_LIBDIR/libpocl.so.2" ]] || { echo "не нашёлся libpocl.so.2" >&2; exit 2; }

# ── оверлей sysroot (только симлинки, исходный sysroot не трогаем) ─────────
OVER="$PREFIX/sysroot"
rm -rf -- "$OVER"
mkdir -p "$OVER"

shopt -s nullglob dotglob

# верхний уровень: всё, кроме usr, — прямые ссылки
for x in "$SYSROOT"/*; do
  name="$(basename -- "$x")"
  [[ "$name" == "usr" ]] || ln -s -- "$x" "$OVER/$name"
done

# usr/: копия ссылок, но share и lib разворачиваем дальше
mkdir -p "$OVER/usr"
for x in "$SYSROOT"/usr/*; do
  name="$(basename -- "$x")"
  case "$name" in
    share|lib) mkdir -p "$OVER/usr/$name" ;;
    *)         ln -s -- "$x" "$OVER/usr/$name" ;;
  esac
done

# usr/share/: всё, кроме pocl — ссылки; pocl — из распакованного PoCL
for x in "$SYSROOT"/usr/share/*; do
  name="$(basename -- "$x")"
  [[ "$name" == "pocl" ]] || ln -s -- "$x" "$OVER/usr/share/$name"
done
ln -sfn -- "$PREFIX/root/usr/share/pocl" "$OVER/usr/share/pocl"

# usr/lib/: всё, кроме llvm-16 — ссылки; llvm-16 — из распакованного clang
for x in "$SYSROOT"/usr/lib/*; do
  name="$(basename -- "$x")"
  [[ "$name" == "llvm-16" ]] || ln -s -- "$x" "$OVER/usr/lib/$name"
done
ln -sfn -- "$PREFIX/root/usr/lib/llvm-16" "$OVER/usr/lib/llvm-16"
shopt -u nullglob dotglob

cat > "$PREFIX/env.sh" <<EOF
# Сгенерировано $(basename -- "${BASH_SOURCE[0]}").
#   source $PREFIX/env.sh
#   USE_FAKE_HW=1 ./run_user.sh        # без TRACKER_STUB_DIR
# Проверка: qemu-aarch64-static -L "\$SYSROOT" "\$SYSROOT/usr/bin/clinfo" -l
export POCL_PREFIX="$PREFIX"
export POCL_ICD="$ICD"
export SYSROOT="$OVER"
export OCL_ICD_VENDORS="$ICD"
export LD_LIBRARY_PATH="$POCL_LIBDIR:$PREFIX/root/usr/lib/llvm-16/lib\${LD_LIBRARY_PATH:+:\$LD_LIBRARY_PATH}"
export POCL_CACHE_DIR="$PREFIX/cache"
#export POCL_DEBUG=error       # опционально: error,warning,all
#export POCL_MAX_COMPUTE_UNITS=2
EOF

echo
echo "Готово."
echo "  ICD:     $ICD ($(cat "$ICD"))"
echo "  overlay: $OVER"
echo "  env:     $PREFIX/env.sh"
echo
echo "Дальше (из каталога Software/tests/qemu):"
echo "  source $PREFIX/env.sh"
echo "  qemu-aarch64-static -L \"\$SYSROOT\" \"\$SYSROOT/usr/bin/clinfo\" -l"
echo "  USE_FAKE_HW=1 RUN_TIMEOUT=60 ./run_user.sh    # НЕ задавайте TRACKER_STUB_DIR"
