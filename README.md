# GTA Stream Test

Experiments for streaming and analysing PS5 gameplay video on a Mac.

- `mv_dump.c`: proof of concept that extracts H.264 motion vectors through FFmpeg (build command at the top of the file).
- `count_colored.py`: counts colored pixels in raw RGB24 frames, to check the motion-vector overlays drawn by `codecview`.
- `ps5_sim.mp4`, `ps5_sim_high.mp4`, `graymb.mp4`: short synthetic test clips (1080p, 2 s).
- `mv_proof_frame30.png`: frame 30 with motion vectors drawn on it.
- `x_downloads/`: yt-dlp scripts that fetched reference gameplay footage (the videos themselves are not in this repo).
