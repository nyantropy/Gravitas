#!/usr/bin/env bash
set -euo pipefail

shader_directory="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [ "$#" -gt 1 ]; then
    printf 'Usage: %s [output-directory]\n' "$0" >&2
    exit 1
fi

cmake "-DSHADER_OUTPUT_DIR=${1:-$shader_directory}" \
    -P "$shader_directory/../cmake/CompileShaders.cmake"
