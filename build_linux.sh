#!/bin/bash
set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
build_directory="$project_root/build_release"
build_arguments=(--parallel)
build_assetc=false

for argument in "$@"; do
    case "$argument" in
        --clean)
            build_arguments+=(--clean-first)
            ;;
        assetc)
            build_assetc=true
            ;;
        --help)
            printf 'Usage: %s [--clean] [assetc]\n' "$0"
            exit 0
            ;;
        *)
            printf 'Unknown argument: %s\nUsage: %s [--clean] [assetc]\n' "$argument" "$0" >&2
            exit 1
            ;;
    esac
done

if [ ! -f "$build_directory/CMakeCache.txt" ]; then
    cmake -S "$project_root" -B "$build_directory" -DCMAKE_BUILD_TYPE=Release
fi

if [ "$build_assetc" = true ]; then
    build_arguments+=(--target assetc)
fi
cmake --build "$build_directory" "${build_arguments[@]}"
