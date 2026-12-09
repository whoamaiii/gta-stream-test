#!/bin/bash
cd "$(dirname "$0")"
F="http-25128/http-10368/bv*+ba/b"
while read name url; do
  echo "=== $(date +%H:%M) $name"
  yt-dlp --no-update -f "$F" --merge-output-format mp4 -o "$name.%(ext)s" "$url" 2>&1 | grep -vE '^\[download\] +[0-9.]+% ' | tail -5
done <<L
GTA6_38min_freeroam_GrandTheftDist https://x.com/GrandTheftDist/status/2124101169496969494
GTA6_27min_freeroam_r00t404t https://x.com/r00t404t/status/2123915338379051470
GTA6_19min_firstperson_r00t404t https://x.com/r00t404t/status/2126056237595038056
GTA6_14min_OceanDrive_r00t404t https://x.com/r00t404t/status/2127079417319150040
GTA6_GameGPU_4K_2123016310422421589 https://x.com/GameGPU_com/status/2123016310422421589
GTA6_GameGPU_4K_2123131319634817076 https://x.com/GameGPU_com/status/2123131319634817076
GTA6_GameGPU_4K_2123385579005972611 https://x.com/GameGPU_com/status/2123385579005972611
GTA6_GameGPU_4K_2123382824833028485 https://x.com/GameGPU_com/status/2123382824833028485
L
echo ALLDONE
