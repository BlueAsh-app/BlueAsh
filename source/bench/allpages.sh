#!/bin/sh
# Captures every page of the test copy: sh allpages.sh <out folder> [lang] [release]   (contact sheets 1.jpg, 2.jpg beside the pictures)
O="$1"; L="${2:-ko}"; R=""; [ -n "$3" ] && R="-Release"; mkdir -p "$O/s1" "$O/s2"
powershell -NoProfile -ExecutionPolicy Bypass -File pages.ps1 -Exe "$(cygpath -w $PWD/BlueAsh-tt.exe)" -Out "$(cygpath -w $O)" -Lang $L $R -Pages "a-dash=40,b-tools=41;42,c-pubg=41;43,d-profile=32,e-hotkey=34,f-update=38,g-dlss=86;w4000,h-opt=88,i-stab=89;w2500,j-aim=79;w500,k-mods=45;w2500,l-sound=93,m-price=137,n-raid=133,o-pmap=148,p-donate=81;w1500,q-settings=50,r-feedback=74"
cp $O/[a-i]-*.png $O/s1; cp $O/[j-r]-*.png $O/s2
for s in 1 2; do powershell -NoProfile -ExecutionPolicy Bypass -File sheet.ps1 -Dir "$(cygpath -w $O/s$s)" -Out "$(cygpath -w $O/$s.jpg)" -Cols 3 -W 640 & done; wait
