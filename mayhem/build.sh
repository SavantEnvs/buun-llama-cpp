#!/usr/bin/env bash
# mayhem/build.sh — build the fuzz harnesses (sanitized, libFuzzer + standalone) and the test suite.
# Runs in the commit image as `mayhem` in /mayhem. Re-runnable and offline: every dependency is vendored
# in the tree (vendor/), nothing is fetched.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export CC CXX

SRC="${SRC:-/mayhem}"
cd "$SRC"

# SanitizerCoverage on the whole project (not only the harness) when building for libFuzzer.
COV=""
case "$LIB_FUZZING_ENGINE" in *fuzzer*) COV="-fsanitize=fuzzer-no-link" ;; esac
# UBSan's `enum` check is relaxed (only it): ggml/src/gguf.cpp reads the on-disk tensor type straight
# into an `enum ggml_type` and validates the range afterwards, so every malformed GGUF trips the check
# before the real validation runs. ASan and every other UBSan check stay on and halting.
RELAX=""
case "$SANITIZER_FLAGS" in *undefined*) RELAX="-fno-sanitize=enum" ;; esac
FUZZ_FLAGS="$SANITIZER_FLAGS $RELAX $COV $DEBUG_FLAGS"

# Options shared by both builds: CPU only, portable code (no -march=native), no network deps.
COMMON_OPTS=(
  -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_SHARED_LIBS=OFF
  -DGGML_NATIVE=OFF -DGGML_OPENMP=OFF -DGGML_CCACHE=OFF
  -DLLAMA_OPENSSL=OFF -DLLAMA_BUILD_SERVER=OFF -DLLAMA_BUILD_EXAMPLES=OFF
  -DLLAMA_BUILD_APP=OFF -DLLAMA_BUILD_UI=OFF -DLLAMA_USE_PREBUILT_UI=OFF
)

# 1) Sanitized + instrumented project and harnesses (wrapper project mayhem/fuzz pulls the tree in).
cmake -S mayhem/fuzz -B mayhem/build-fuzz "${COMMON_OPTS[@]}" \
  -DLLAMA_BUILD_COMMON=ON -DLLAMA_BUILD_TESTS=OFF -DLLAMA_BUILD_TOOLS=OFF \
  -DCMAKE_C_FLAGS="$FUZZ_FLAGS" -DCMAKE_CXX_FLAGS="$FUZZ_FLAGS" \
  -DCMAKE_C_FLAGS_RELWITHDEBINFO="-O1" -DCMAKE_CXX_FLAGS_RELWITHDEBINFO="-O1" \
  -DLIB_FUZZING_ENGINE="$LIB_FUZZING_ENGINE" -DSTANDALONE_FUZZ_MAIN="$STANDALONE_FUZZ_MAIN" \
  -DLSAN_OFF_SRC="$SRC/mayhem/lsan_off.cc"  # LeakSanitizer off via __lsan_is_turned_off(), linked into every binary
cmake --build mayhem/build-fuzz -j"$MAYHEM_JOBS" --target fuzzers
mkdir -p mayhem/out
for f in mayhem/build-fuzz/fuzz_*; do
  [ -x "$f" ] && [ -f "$f" ] && cp -f "$f" mayhem/out/
done

# 2) Test suite with the project's normal flags (independent build), run by mayhem/test.sh.
cmake -S . -B mayhem/build-tests "${COMMON_OPTS[@]}" \
  -DLLAMA_BUILD_TESTS=ON -DLLAMA_BUILD_TOOLS=ON \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build mayhem/build-tests -j"$MAYHEM_JOBS" --target \
  test-gguf test-grammar-parser test-json-schema-to-grammar test-tokenizer-0 test-jinja llama-tokenize
