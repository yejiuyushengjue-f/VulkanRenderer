#!/bin/bash

set -euo pipefail

script_dir="${BASH_SOURCE[0]%/*}"
if [[ "${script_dir}" == "${BASH_SOURCE[0]}" ]]; then
    script_dir="."
fi
project_dir="$(cd -- "${script_dir}" && pwd)"
build_dir="${BUILD_DIR:-${project_dir}/build}"
build_type="${BUILD_TYPE:-Debug}"
generator="${CMAKE_GENERATOR:-Ninja}"
cmake_command="${CMAKE_COMMAND:-cmake}"
# Vulkan-Hpp makes each C++ compilation memory intensive. Avoid Ninja's
# CPU-count-based default exhausting memory during a clean build.
build_parallel="${CMAKE_BUILD_PARALLEL_LEVEL:-2}"

if [[ ! "${build_parallel}" =~ ^[1-9][0-9]*$ ]]; then
    echo "CMAKE_BUILD_PARALLEL_LEVEL must be a positive integer." >&2
    exit 1
fi

if ! command -v "${cmake_command}" >/dev/null 2>&1; then
    echo "CMake was not found. Add it to PATH or set CMAKE_COMMAND." >&2
    exit 1
fi

configure_args=(
    -S "${project_dir}"
    -B "${build_dir}"
    -G "${generator}"
    -DCMAKE_BUILD_TYPE="${build_type}"
)

if [[ -n "${CMAKE_MAKE_PROGRAM:-}" ]]; then
    configure_args+=("-DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}")
fi

"${cmake_command}" "${configure_args[@]}"
"${cmake_command}" --build "${build_dir}" --config "${build_type}" --parallel "${build_parallel}"

executable="${build_dir}/VulkanRenderer"
if [[ -f "${executable}.exe" ]]; then
    executable="${executable}.exe"
fi

if [[ ! -f "${executable}" ]]; then
    echo "Built executable was not found: ${executable}" >&2
    exit 1
fi

"${executable}" "$@"
