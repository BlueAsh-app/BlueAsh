#!/bin/sh
# Promo shorts: put a music track under a rendered video, cut to the video's length, fades, -14 LUFS.
# sh mux.sh <video.mp4> <music.wav> <out.mp4>
FB=$(ls -d "$LOCALAPPDATA"/Microsoft/WinGet/Packages/Gyan.FFmpeg*/ffmpeg-*/bin | head -1)
d=$("$FB/ffprobe.exe" -v error -show_entries format=duration -of csv=p=0 "$1")
fo=$(node -e "console.log((+process.argv[1]-1.8).toFixed(2))" "$d")
"$FB/ffmpeg.exe" -y -v error -i "$1" -i "$2" -filter_complex "[1:a]atrim=0:$d,asetpts=PTS-STARTPTS,highpass=f=28,afade=t=in:d=0.3,afade=t=out:st=$fo:d=1.8,loudnorm=I=-14:TP=-1.5:LRA=11,aresample=48000[a]" -map 0:v -map "[a]" -c:v copy -c:a aac -b:a 192k -movflags +faststart -shortest "$3"
echo "$3 $d s"
