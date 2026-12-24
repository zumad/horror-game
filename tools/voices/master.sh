#!/bin/sh
# Turns the takes in $1 (24 kHz wav) into assets/voices/*.mp3: rumble out, all as loud as each other, ends faded.
set -e
export TAKES=$(cd "$1" && pwd)
cd "$(dirname "$0")/../.."
mkdir -p assets/voices
export OUT=assets/voices
{
  # A recording that is a piece of a take: its name, the take, and from when to when. It is as loud as in the whole take.
  cat <<PIECES
vo-it-was-raining-and-9d94fb00 vo-it-was-raining-and-c218900d 0 5.80
vo-hungry-05038916 vo-it-was-raining-and-c218900d 5.79 99
girl-yan-tan-teth-cacfc2bd girl-yan-tan-teth-cacfc2bd 0 1.83
lorraine-she-was-b76f6a2c lorraine-she-was-b76f6a2c 0 0.48
PIECES
  ls "$TAKES" | sed -n 's/\.wav$//p' | sed 's/.*/& & 0 99/'
} | awk '!seen[$1]++' | xargs -P 4 -L 1 sh -c '
  name=$1 take=$TAKES/$2.wav from=$3 to=$4
  [ -f "$take" ] || exit 0
  # Short words are too brief for a loudness meter, so level by average and peak instead.
  mean=$(ffmpeg -nostdin -hide_banner -i "$take" -af highpass=f=65,silenceremove=stop_periods=-1:stop_duration=0.15:stop_threshold=-45dB,volumedetect -f null - 2>&1 | sed -n "s/.*mean_volume: \(.*\) dB/\1/p")
  gain=$(awk "BEGIN { g = -21 - ($mean); if (g > 24) g = 24; print g }")
  ffmpeg -nostdin -v error -y -i "$take" -af "atrim=$from:$to,asetpts=PTS-STARTPTS,highpass=f=65,volume=${gain}dB,alimiter=limit=0.71:level=false,afade=t=in:d=0.008,areverse,afade=t=in:d=0.05,areverse" -ac 1 -ar 24000 -b:a 56k -map_metadata -1 "$OUT/$name.mp3"
' _
# In the meetinghouse the voice on the wire says back what he said in the well house, so it is the same take, cut short.
said="$TAKES/walt-all-right-all-right-93342843.wav"
[ ! -f "$said" ] || ffmpeg -v error -y -i "$said" -t 1.55 -af "highpass=f=65,volume=3dB,alimiter=limit=0.71:level=false,afade=t=out:st=1.45:d=0.1" -ac 1 -ar 24000 -b:a 56k -map_metadata -1 "$OUT/walt-all-right-all-right-7da2d273.mp3"
ls "$OUT" | wc -l
