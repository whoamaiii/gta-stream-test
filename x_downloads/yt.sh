#!/bin/bash
cd ~/Downloads
while read id name; do
  echo "=== $(date +%H:%M) $name"
  yt-dlp --no-update -f "315+bestaudio/628+bestaudio/bv*+ba" --merge-output-format mkv -o "$name.%(ext)s" "https://www.youtube.com/watch?v=$id" 2>&1 | grep -vE '^\[download\] +[0-9.]+% ' | tail -4
done <<L
072Z5TcIVUY GTA6_40min_freeroam_4K60_DubStepZz
kT6fs5zlw-Y GTA6_83min_PS5Pro_freeroam_4K60_DubStepZz
L
echo ALLDONE
