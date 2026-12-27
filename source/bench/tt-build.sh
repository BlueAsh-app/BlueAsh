#!/bin/sh
# Test build: same app, other window class + mutex, BLUEASH_TT (never sends stats, separate test data).
# Usage (from source/): sh bench/tt-build.sh bench/BlueAsh-tt.exe   (output path relative to source/, ASCII)
export PATH="$(ls -d "$LOCALAPPDATA"/Microsoft/WinGet/Packages/BrechtSanders.WinLibs*/mingw64/bin | head -1):$PATH"
{ echo '#define BLUEASH_TT 1'; [ -n "$FILM" ] && printf '#ifndef UNICODE\n#define UNICODE\n#endif\n#define _UNICODE\n#define NOMINMAX\n#define BLUEASH_FILM 1\n#include "bench/film.h"\n#undef _UNICODE\n#undef NOMINMAX\n'; sed -e 's/FindWindowW(L"ModeSwitch"/FindWindowW(L"ModeSwitchTT"/g' -e 's/lpszClassName=L"ModeSwitch"/lpszClassName=L"ModeSwitchTT"/' -e 's/ModeSwitch-DisplayAudio-v1/ModeSwitchTT-v1/' ModeSwitch.cpp; } > ModeSwitch-tt.cpp
sed -e 's/ ModeSwitch.cpp / ModeSwitch-tt.cpp /' -e "s#\${BLUEASH_OUT:-../BlueAsh.exe}#$1#" -e "s/ -O2 / ${TT_OPT:--O0} /" build.sh > build-tt.sh  # -O0: a UI check needs no optimising
sh build-tt.sh; rc=$?; rm -f build-tt.sh; exit $rc
