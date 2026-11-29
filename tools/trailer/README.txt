The trailer (0.89.90, owner 2026-11-28): every shot drawn by the game's own code (src/sim/trailer.cpp), the sound mixed here.

1. Work folder W with: cohort48.f32 (the owner's "Cohort" MP3 decoded: ffmpeg -i Cohort.mp3 -f f32le -ac 2 -ar 48000 cohort48.f32),
   sfx/ (ti4 --audiotest W/sfx: the game's sounds as WAVs), and this folder's mix_trailer.py copied in.
2. Shots: TI4_UITEST_ONLY=trailer TI4_VOIDFALL_PC=1 build/host/ti4 --uitest W/video   (-> W/video/shot_00..13.mp4, ~3 min;
   TI4_TRAILER_SHOTS=3,4 for some, TI4_TRAILER_STILLS=12.5,30 for still frames instead)
3. Join: ls W/video/shot_*.mp4 -> list.txt ("file '...'"), ffmpeg -f concat -safe 0 -i list.txt -c copy video_only.mp4
4. Sound: python3 mix_trailer.py (-> mix.wav), measure with loudnorm (print_format=json), then
   ffmpeg -i video_only.mp4 -i mix.wav -map 0:v -map 1:a -c:v copy -af "loudnorm=I=-14:TP=-1.5:LRA=11:measured_...:linear=true"
   -c:a aac -b:a 192k -movflags +faststart Fallen_Imperium_Trailer.mp4
The music edit: the track's opening 0.40 - 18.546 s (the boom lands at 11.50 s of the trailer), then from its crash at 1:22.52 to the
end (29.57 s); 2:26.47 - 2:42.41 (the owner's 2:25 - 2:40) runs under the space and ground combat (93.51 - 109.46 s).
