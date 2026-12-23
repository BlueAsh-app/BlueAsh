#!/bin/sh
# The site's app pictures from the test build (bench/BlueAsh-tt.exe), one language per call: site-shots.sh <out dir> <lang>. 1740 px wide at 150 %; site-pics.ps1 shrinks them.
cd "$(dirname "$0")"; o="$(cygpath -w "$1")"; l="$2"; t="$(cygpath -w "$PWD/BlueAsh-tt.exe")"
P="powershell -NoProfile -ExecutionPolicy Bypass -File pages.ps1 -Exe"
$P "$t" -Out "$o" -Lang "$l" -Release -Pages "dashboard-normal=40;w3500,game-tools=41;42;w400,profile=32;w400,mods=45;w2500,pubg-markers=148;w400,pubg-sound=93;w800,aim-home=79;w1500,aim-recoil=p532;w400;c379:449;w500,aim-analysis=p570;w500,aim-habits=40;79;p532;w300;c379:449;p570;p573;w500,aim-combat=p574;w500,aim-pro=40;79;w300;c390:684;w700,dlss=86;w3500,stability=89;w3500,optimize=88;w4000"
BLUEASH_SOUND_VIEW=1 BLUEASH_SHOW_GAME=1 $P "$t" -Out "$o" -Lang "$l" -Release -Pages "dashboard=40;w3500,pubg-sound-test=93;w800"
