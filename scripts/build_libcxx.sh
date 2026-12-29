#!/usr/bin/env bash
# Build libc++, libc++abi and libFuzzer with MemorySanitizer, from the sources of the given
# clang, and print the path of the result: a root (<root>/include/c++/v1, <root>/lib) for
# scripts/make.sh --libcxx-root. scripts/make.sh --msan runs this script. Linux only.
#
# libFuzzer (<root>/lib/libFuzzer.a, for -fsanitize=fuzzer-no-link) because the one of
# -fsanitize=fuzzer is linked against the distribution's standard library where it is not
# self-contained: libstdc++ in Ubuntu's and apt.llvm.org's packages.
#
# Usage: scripts/build_libcxx.sh [-c <compiler>] memory
#   -c, --compiler <id>  clang++ (default) | clang++-N | path to one
#
# Environment: ZR_LIBCXX_CACHE is where roots go (default $XDG_CACHE_HOME/zuru-ranges/libcxx,
# with ~/.cache for an unset XDG_CACHE_HOME).
#
# Layout: <cache>/<clang version>/memory is the root; zr_libcxx.txt in it (sanitizer, clang,
# commit) is written last. <cache>/<clang version>/src is the checkout. A root whose
# zr_libcxx.txt matches the compiler is left alone, without network access.
# stdout carries the root's path and nothing else.
#
# Needs git, cmake, ninja and python3; curl when clang names a commit that is not the
# release tag (apt.llvm.org).

set -euo pipefail

info() { echo "build_libcxx.sh: $*" >&2; }
die() { echo "build_libcxx.sh: $*" >&2; exit 1; }

cxx="clang++"
sanitizer=""
while [[ $# -gt 0 ]]; do
    case "$1" in
        -c|--compiler) cxx="$2"; shift 2 ;;
        -h|--help) sed -n '2,/^$/p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        memory) sanitizer="$1"; shift ;;
        *) die "unknown argument: $1" ;;
    esac
done
[[ -n "${sanitizer}" ]] || die "which sanitizer: memory"
[[ "$(uname -s)" == "Linux" ]] || die "Linux only"

# clang++-23 -> clang-23, /opt/llvm/bin/clang++ -> /opt/llvm/bin/clang
[[ "${cxx##*/}" == clang++* ]] || die "'${cxx}' is not a clang++"
cc="${cxx%clang++*}clang${cxx##*clang++}"
for tool in "${cxx}" "${cc}"; do
    command -v "${tool}" >/dev/null || die "'${tool}' not found"
done

# Arch:         clang version 23.1.5
# apt.llvm.org: Ubuntu clang version 23.1.6 (++20261116013811+5b10d2d74929-1~exp1~...)
# from source:  clang version 24.0.0git (https://github.com/llvm/llvm-project.git <40 hex>)
IFS= read -r version_line < <("${cxx}" --version)
[[ "${version_line}" =~ ([0-9]+\.[0-9]+\.[0-9]+) ]] || die "no version in '${version_line}'"
clang_version="${BASH_REMATCH[1]}"
clang_commit=""
if [[ "${version_line}" =~ \+([0-9a-f]{7,40})- || "${version_line}" =~ \ ([0-9a-f]{40})\) ]]; then
    clang_commit="${BASH_REMATCH[1]}"
fi

cache="${ZR_LIBCXX_CACHE:-${XDG_CACHE_HOME:-${HOME}/.cache}/zuru-ranges/libcxx}"
# Absolute: the root is an install prefix and an rpath.
mkdir -p "${cache}" && cache="$(cd "${cache}" && pwd)"
versioned="${cache}/${clang_version}"
src="${versioned}/src"
build="${versioned}/build-${sanitizer}"
root="${versioned}/${sanitizer}"
marker="${root}/zr_libcxx.txt"

marker_value() { sed -n "s/^$1=//p" "${marker}" 2>/dev/null; }

up_to_date() {
    [[ "$(marker_value sanitizer)" == "${sanitizer}" && "$(marker_value clang)" == "${clang_version}" ]] \
        && [[ "$(marker_value commit)" == "${clang_commit}"* ]]
}

# The release tag, or the commit clang names when that is another one (a release branch
# snapshot, trunk).
repo="https://github.com/llvm/llvm-project"

resolve_commit() {
    if [[ ${#clang_commit} -eq 40 ]]; then echo "${clang_commit}"; return 0; fi
    local tagged full
    # The peeled line of an annotated tag comes second.
    tagged="$(git ls-remote "${repo}.git" "refs/tags/llvmorg-${clang_version}" "refs/tags/llvmorg-${clang_version}^{}" \
        | tail -n1 | cut -f1)"
    if [[ -n "${tagged}" && "${tagged}" == "${clang_commit}"* ]]; then
        echo "${tagged}"
    elif [[ -z "${clang_commit}" ]]; then
        die "${repo} has no llvmorg-${clang_version} tag, and '${version_line}' names no commit"
    else
        # git cannot fetch an abbreviated hash; the archive URL redirects to the full one.
        command -v curl >/dev/null || die "'curl' not found"
        full="$(curl -fsSI "${repo}/archive/${clang_commit}.tar.gz" | tr -d '\r' \
            | sed -nE 's|^[Ll]ocation: .*/([0-9a-f]{40})$|\1|p')"
        [[ "${full}" == "${clang_commit}"* ]] || die "could not resolve commit ${clang_commit} at ${repo}"
        echo "${full}"
    fi
}

fetch_sources() {
    local commit="$1"
    [[ "$(git -C "${src}" rev-parse HEAD 2>/dev/null)" != "${commit}" ]] || return 0
    info "fetching the runtimes sources at ${commit}"
    rm -rf "${src}"
    git init -q "${src}"
    git -C "${src}" remote add origin "${repo}.git"
    # init --cone, not set --cone: Ubuntu 22.04 has git 2.34.
    git -C "${src}" sparse-checkout init --cone
    git -C "${src}" sparse-checkout set cmake llvm/cmake runtimes libcxx libcxxabi libc compiler-rt/lib/fuzzer
    git -C "${src}" fetch -q --depth 1 --filter=blob:none origin "${commit}"
    git -C "${src}" checkout -q FETCH_HEAD
}

build_root() {
    local tool commit
    for tool in git cmake ninja python3; do
        command -v "${tool}" >/dev/null || die "'${tool}' not found"
    done
    commit="$(resolve_commit)"
    fetch_sources "${commit}"

    info "building libc++ ${clang_version} with MemorySanitizer, ${cxx}"
    rm -rf "${root}" "${build}"
    cmake -G Ninja -S "${src}/runtimes" -B "${build}" \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo \
        -DCMAKE_C_COMPILER="${cc}" -DCMAKE_CXX_COMPILER="${cxx}" \
        -DLLVM_ENABLE_RUNTIMES="libcxx;libcxxabi" -DLIBCXXABI_USE_LLVM_UNWINDER=OFF \
        -DLLVM_USE_SANITIZER=MemoryWithOrigins \
        -DLLVM_INCLUDE_TESTS=OFF \
        -DCMAKE_INSTALL_PREFIX="${root}" >&2
    cmake --build "${build}" --target install-cxx install-cxxabi >&2

    # As compiler-rt/lib/fuzzer/build.sh, on the root's libc++ and with MSan.
    info "building libFuzzer"
    rm -rf "${build}" && mkdir -p "${build}"
    (cd "${build}" && printf '%s\0' "${src}"/compiler-rt/lib/fuzzer/*.cpp \
        | xargs -0 -n 1 -P "$(nproc)" "${cxx}" -c -g -O2 -fno-omit-frame-pointer -std=c++17 \
            -nostdinc++ -isystem "${root}/include/c++/v1" \
            -fsanitize=memory -fsanitize-memory-track-origins)
    ar rc "${root}/lib/libFuzzer.a" "${build}"/*.o
    rm -rf "${build}"
    printf 'sanitizer=%s\nclang=%s\ncommit=%s\n' "${sanitizer}" "${clang_version}" "${commit}" > "${marker}"
}

if up_to_date; then
    info "${root} is up to date"
else
    mkdir -p "${versioned}"
    # Two runs can meet on one root.
    exec 9> "${versioned}/lock"
    flock 9
    if ! up_to_date; then build_root; fi
    exec 9>&-
    info "${root} built from $(marker_value commit)"
fi

echo "${root}"
