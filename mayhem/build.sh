#!/usr/bin/env bash
#
# mayhem/build.sh — builds the pineapple-pictures fuzz targets and the self-test.
#
# Upstream is a single Qt6 GUI executable (no library, no tests). mayhem/CMakeLists.txt compiles the
# app's own sources that read untrusted image files (metadatamodel, exiv2wrapper, graphicsview,
# graphicsscene, settings) against the distro Qt6 + libexiv2:
#   1) build/mayhem-fuzz : fuzz_metadata, fuzz_view (+ *-standalone), ASan+UBSan, DWARF 3 -> /mayhem/
#   2) build/mayhem-test : pp_selftest with normal flags (the oracle mayhem/test.sh runs)
# Build dirs live under build/, which upstream's .gitignore already ignores. Air-gapped and re-runnable:
# every dependency is an apt package baked into the image.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

# 1) Fuzz build: app sources + harnesses instrumented (sanitizers, SanCov via fuzzer-no-link).
#    mayhem/lsan_off.cc (leak detection off at build time; ASan/UBSan stay on) goes into every binary.
cmake -S mayhem -B build/mayhem-fuzz -G Ninja \
    -DCMAKE_BUILD_TYPE=None \
    -DPP_MODE=fuzz \
    -DPP_FUZZ_LINK="$LIB_FUZZING_ENGINE" \
    -DPP_STANDALONE_MAIN="$STANDALONE_FUZZ_MAIN" \
    -DPP_LSAN_OFF="$SRC/mayhem/lsan_off.cc" \
    -DCMAKE_C_FLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS" \
    -DCMAKE_CXX_FLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS" \
    -DCMAKE_EXE_LINKER_FLAGS="$SANITIZER_FLAGS"
cmake --build build/mayhem-fuzz -j"$MAYHEM_JOBS"
for t in fuzz_metadata fuzz_view; do
    cp -f "build/mayhem-fuzz/$t" "/mayhem/$t"
    cp -f "build/mayhem-fuzz/$t-standalone" "/mayhem/$t-standalone"
done

# 2) Self-test build with the project's normal flags (no sanitizers).
cmake -S mayhem -B build/mayhem-test -G Ninja \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DPP_MODE=test \
    -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" \
    -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" \
    -DCMAKE_EXE_LINKER_FLAGS="$COVERAGE_FLAGS"
cmake --build build/mayhem-test -j"$MAYHEM_JOBS"
