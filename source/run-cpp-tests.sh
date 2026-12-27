#!/bin/sh
# Builds and runs every source/*_tests.cpp (or the ones named), printing PASS/FAIL per test. Exit 1 if any failed.
# Usage: sh source/run-cpp-tests.sh [name_tests.cpp ...]   Output exe goes to $TEST_OUT (default: a temp folder).
# Optional real-file cases: BLUEASH_TEST_NR (a signed nvngx_dlssnr.dll), BLUEASH_TEST_OPTI_ZIP (the OptiScaler release).
cd "$(dirname "$0")" || exit 1
if ! command -v g++ >/dev/null 2>&1; then
  PATH="$(ls -d "$LOCALAPPDATA"/Microsoft/WinGet/Packages/BrechtSanders.WinLibs*/mingw64/bin 2>/dev/null | head -1):$PATH"; export PATH
fi
PATH="$(dirname "$(command -v g++)"):$PATH"; export PATH # the compiler's own runtime first: Git Bash has an older libstdc++
out="${TEST_OUT:-${TEMP:-/tmp}/blueash-cpp-tests}"; mkdir -p "$out"
tests="$*"; [ -n "$tests" ] || tests=$(ls *_tests.cpp)
one() {
  t=$1; n=${t%.cpp}; exe="$out/$n.exe"
  if ! g++ -std=c++17 -Wall -Wextra -Werror "$t" -o "$exe" -lole32 -lwindowsapp -lbcrypt -lwintrust -lcrypt32 -lversion -lwinhttp -lgdi32 -lgdiplus -luser32 -lshlwapi -loleaut32 -lwbemuuid -lpowrprof -lpdh -ld3d11 -ldxgi -lwinmm -luuid -lshell32 -lpsapi -lwevtapi >"$out/$n.build.log" 2>&1; then
    echo "FAIL (build) $t"; grep -m5 error "$out/$n.build.log"; return; fi
  if "$exe" >"$out/$n.log" 2>&1; then echo "PASS $t"; else echo "FAIL $t"; tail -5 "$out/$n.log"; fi
}
# Four at a time; the ones that change Windows settings or measure time (perf_*) alone, afterwards.
{
  i=0; alone=
  for t in $tests; do case $t in perf_*) alone="$alone $t"; continue;; esac
    one "$t" & i=$((i+1)); [ $((i%4)) = 0 ] && wait; done
  wait
  for t in $alone; do one "$t"; done
} | tee "$out/results.txt"
! grep -q '^FAIL' "$out/results.txt"
