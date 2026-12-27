Packing a music track for Quagmire 3

1. From the composer's WAV (48 kHz stereo), raw 16-bit, raised so its peaks are near full scale (the game plays it
   back down by the same amount, kMusicGain in src/sound.cpp: 0.468 for +6.6 dB):
     ffmpeg -i theme.wav -af volume=6.6dB -ar 48000 -ac 2 -f s16le -acodec pcm_s16le in.s16
2. Pack it, naming the track and the sample where its beginning comes in again over its end (the loop point):
     cc -O2 -o encode encode.c -lm
     ./encode in.s16 title ../../src/music_title.inc 48000 2812800
   (It prints the packing's signal-to-noise ratio, and writes decoded.s16 to listen to.)
3. Add the track to kTracks in src/sound.cpp, and its number to the enum in src/sound.h.

The title theme: 61.02 s; its six phrases start at about 0, 9.5, 19.2, 29.5, 38.8 and 50.1 s, and the last one would
hand on at about 60 s, so the beginning (which swells in over its first second) comes in at 58.6 s, crossfading with
the end's tail over its last 2.4 s.
