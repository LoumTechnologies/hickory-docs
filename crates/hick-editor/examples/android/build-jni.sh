#!/usr/bin/env bash
set -euo pipefail

if [[ $# -lt 2 ]]; then
    echo "Usage: bash build-jni.sh NDK_DIRECTORY SCRATCH_DIRECTORY [arm64-v8a | x86_64]..." >&2
    exit 2
fi

example="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
repo="$(cd -- "$example/../../../.." && pwd)"
ndk="$(cd -- "$1" && pwd)"
mkdir -p -- "$2"
scratch="$(cd -- "$2" && pwd)"
shift 2
if [[ $# -eq 0 ]]; then set -- arm64-v8a; fi
case "$(uname -s)" in
    Darwin) host=darwin-x86_64 ;;
    Linux) host=linux-x86_64 ;;
    *) echo "Use an Android NDK on macOS or Linux for this script." >&2; exit 2 ;;
esac
features=ffi,markdown
defines=()
if [[ "${HICKORY_EDITOR_COLLABORATION:-}" == 1 ]]; then
    features=ffi,markdown,collaboration
    defines=(-DHICKORY_EDITOR_COLLABORATION)
fi
for abi in "$@"; do
    case "$abi" in
        arm64-v8a) target=aarch64-linux-android; linker=CARGO_TARGET_AARCH64_LINUX_ANDROID_LINKER ;;
        x86_64) target=x86_64-linux-android; linker=CARGO_TARGET_X86_64_LINUX_ANDROID_LINKER ;;
        *) echo "Unsupported editor Android ABI: $abi" >&2; exit 2 ;;
    esac
    clang="$ndk/toolchains/llvm/prebuilt/$host/bin/${target}26-clang"
    if [[ ! -x "$clang" ]]; then
        echo "Android NDK compiler missing at $clang. Pass the NDK installation directory." >&2
        exit 1
    fi
    env CARGO_TARGET_DIR="$scratch/rust" "$linker=$clang" \
        cargo rustc --manifest-path "$repo/Cargo.toml" --locked --release -p hick-editor \
          --features "$features" --target "$target" --lib --crate-type staticlib

    out="$scratch/jni/$abi"
    mkdir -p -- "$out"
    "$clang" -std=c17 -Wall -Wextra -Werror -fPIC -shared -Wl,--no-undefined \
        -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384 \
        "${defines[@]+${defines[@]}}" -I "$repo/crates/hick-editor/include" "$example/editor_jni.c" \
        "$scratch/rust/$target/release/libhick_editor.a" -ldl -lm -llog \
        -o "$out/libhick_editor_jni.so"
done
