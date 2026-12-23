#!/bin/sh
# Turns the takes in $1 (24 kHz wav) into assets/voices/*.mp3: rumble out, all as loud as each other, ends faded.
set -e
cd "$(dirname "$0")/../.."
mkdir -p assets/voices
export OUT=assets/voices
find "$1" -name '*.wav' -print0 | xargs -0 -P 4 -I{} sh -c '
  n=$(basename "$1" .wav)
  # Short words are too brief for a loudness meter, so level by average and peak instead.
  set -- "$1" $(ffmpeg -hide_banner -i "$1" -af highpass=f=65,silenceremove=stop_periods=-1:stop_duration=0.15:stop_threshold=-45dB,volumedetect -f null - 2>&1 | sed -n "s/.*mean_volume: \(.*\) dB/\1/p")
  gain=$(awk "BEGIN { g = -21 - ($2); if (g > 24) g = 24; print g }")
  ffmpeg -v error -y -i "$1" -af "highpass=f=65,volume=${gain}dB,alimiter=limit=0.71:level=false,afade=t=in:d=0.008,areverse,afade=t=in:d=0.05,areverse" -ac 1 -ar 24000 -b:a 56k -map_metadata -1 "$OUT/$n.mp3"
' _ {}
# In the meetinghouse the voice on the wire says back what he said in the well house, so it is the same take, cut short.
said="$1/walt-all-right-all-right-93342843.wav"
[ ! -f "$said" ] || ffmpeg -v error -y -i "$said" -t 1.55 -af "highpass=f=65,volume=3dB,alimiter=limit=0.71:level=false,afade=t=out:st=1.45:d=0.1" -ac 1 -ar 24000 -b:a 56k -map_metadata -1 "$OUT/walt-all-right-all-right-7da2d273.mp3"
ls "$OUT" | wc -l
