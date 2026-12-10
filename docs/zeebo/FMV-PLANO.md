# SA2 Zeebo FMV decision (2026-12-10)  [V]=measured here, [S]=read in source, [U]=unverified

## Decision
Software MPEG-1 (pl_mpeg, already used by SA1 `ports/zeebo/zplm.c`/`zmovie.c`) on **offline re-encoded 320x240 MPEG-1 elementary streams**
(29.97 fps, ~1 Mbps, no PS mux) + **MP3 audio per language through the existing IMedia path** (`zmedia_play`). Not H.264/IMedia-video (codec support on device unverified,
zeebx cannot test it). Not native 480x336 (70 ms/frame at CPI 1.5).

## (a) Inventory [V ffprobe, grid/*.json]
All 10: MPEG-1 video 480x336, 29.97 fps (GOP I B B P..), 2.4-3.4 Mbps; **two ADX streams** (0xC0 JP, 0xC1 EN: 32 kHz stereo, 288 kbps each; game picks with SFD_SetAudioCh 0/1).
E0409 10.6 s 4.0 MiB | E0411 79.1 s 33.3 | E0420 79.7 s 31.8 | E0428 33.3 s 14.1 (SONIC2/) | E0429 24.6 s 11.5 | E0430 22.2 s 10.7 (3.4 Mbps, heaviest)
E0524 33.5 s 13.2 | E0532 33.0 s 14.4 | E0602 29.7 s 12.7 | E0609 28.0 s 13.3 (SONIC2/). Total 373.7 s = 159.0 MiB; ADX one language 12.9 MiB.
Also 15 `*.M1V` (320x240, 25 fps, in-scene overlays/textures, 16.7 MiB) used by script cues (MOVIE_OVERLAY/OPAQUE/MASKED/TEXTURE) via mwPly*.

## (b) Game API [S]
Fullscreen (`modules/event/fullscreen.c`, `event_movie_play(req)`): mwPlyInitSofdec, mwPlyCalcWorkSofdec, mwPlyCreateSofdec -> MWPLY object with vtbl
{Destroy, StartFname, Stop, GetStat, Pause (+GetTime,SetOutVol,...)}, mwPlySetVideoSw/SetAudioSw/EntryErrFunc/SetBright/StartFrame/ExecServer/FinishSofdec,
SFD_SetVideoCh/SetAudioCh/SetErrFn on global `sfd_hn_last`. Loop: Pause(FALSE); each vsync mwPlyStartFrame; GetStat==PLAYEND/ERROR -> done;
Start button (PDD_DGT_ST) -> break (skip) -> fade -> Stop/Destroy. Open phase waits for GetStat==PLAYING (ERROR/STOP/!stream => returns -1 in NONMATCHING build).
Callers: loader.c (event select: failed play => failed_load), scene.c play_ending_movie (ignores result).
In-scene (`movie_scene.c`, `movie_texture.c`): mwPlyCreateSofdec(FTYPE_MPV,320x480) once per event (`event_movie_start_scenes`), per cue StartFname + SetDispPos/SetDispZ/
SetCompoMode(OPEQ/LUMI/ADD)/SetAlphTbl, per frame mwPlyExecTexSvr/ExecDrawSvr, mwPlyGetMvFrm(&frm)==1 -> frm.srf is the texture surface (MOVIE_TEXTURE).
**Current port stubs** (`ports/zeebo/src/zstubs_hw.c`: every mwPly*/SFD_* returns 0 and logs): mwPlyCreateSofdec()==NULL ->
 * fullscreen: NONMATCHING (-DNONMATCHING in ports/zeebo/Makefile) `open_stream` returns -1 -> `event_movie_play` returns FALSE -> loader.c `failed_load()` (EVENT_LOAD_FAILED),
   NOT "end of movie immediately". PATCHES.md says "stub returns terminou": that is not what the code does. How the caller reacts to EVENT_LOAD_FAILED not traced.
 * in-scene: `event_movie_start_scenes` with NULL player and any movie cue (largest_kind!=0) **loops forever** ("Sofdec no nazono era-") => hang in those events. Not run, from code.

## (c) Measurements (ryzen, qemu-system-arm -M versatilepb -cpu arm1136 -icount shift=0; calibrated 3,000,000 insn = 3000 timer ticks) [V]
Bench = pl_mpeg + SA1 patch_plm.py (fast bit reads), -O2 -mcpu=arm1136j-s soft-float, video ES from RAM; YUV->RGB565 = SA1 zplm_convert. First 10 s of E0430 (worst bitrate).
| stream | decode Minsn/frame mean (p95 / max) | RGB565 convert | decode+convert | ms/frame @528MHz CPI 1.0/1.5/2.0 | CPU at native fps |
| 480x336 orig 3.4M 29.97 | 19.5 (33.5 / 70.9) | 5.17 (32 insn/px) | 24.7 | 47 / 70 / 93 | 140/210/280 % |
| same, skip B (decode only 8.5) | 8.5 | 5.17 | 13.6 | 26 / 39 / 52 (but 15 fps judder) | |
| 320x240 29.97 1.0M | 3.99 (6.7 / 15.7) | 2.47 | 6.45 | 12 / 18 / 24 | 37/55/73 % |
| 320x240 23.976 0.8M | 3.80 (6.4 / 14.6) | 2.47 | 6.27 | 12 / 18 / 24 | 28/43/57 % |
| 256x192 29.97 0.6M | 2.83 (4.5 / 11.4) | 1.58 | 4.41 | 8 / 12.5 / 17 | 25/38/50 % |
Worst single frame (I) at 320x240: 15.7+2.5 Minsn = 27 Mcyc@1.5 = 52 ms (needs the SA1 "late -> skip B" logic). Table-based convert (2 px/iter, LUT clamp) measured 29.6 insn/px: only -8 %, so convert
needs a different trick (ARMv6 SIMD / process half-res chroma / upload YUV planes) to matter [U].
CPI is an assumption (no cycle model in qemu; ARM1136 is in-order single-issue, VLC table lookups hit D-cache misses): range 1.0-2.0 shown. Real cycles: unverified. GL texture upload of 150 KB: not measured.
Host: pl_mpeg 0.9 ms/frame native (x86). Host prototype correctness [V]: pl_mpeg(orig) == pl_mpeg(fast patch) bit-exact over 300 frames; vs ffmpeg decode (yuv420p, 480x336, 300 frames): Y PSNR 52.5 dB avg
(worst 48.3, max abs diff 20), C 55.1 dB (MPEG-1 IDCT mismatch drift, expected); RGB565 vs swscale 40.4 dB avg (converter rounding, dither); identical pixels 67-69 %.
Re-encode quality (E0430 10 s): 320x240 1.0M vs scaled source Y 47.5 dB avg (worst 39.2); 256x192 0.6M 45.7 dB.

## Sizes, all 10 movies (373.7 s) [V encgrid.py, libx264 baseline preset slow, ffmpeg mpeg1video -g 15 -bf 2]
MPEG-1 320x240 30fps: 600k 24.7 MiB | 1000k 39.1 | 1500k 53.1 ; 24fps 800k 31.6 ; 256x192 600k 24.2   (video 600k hit 'rc buffer underflow' warnings: pick >=1000k)
H.264 baseline 320x240: 15fps 250k 11.0 | 400k 17.6 | 600k 26.5 ; 24fps 400k 17.5 | 700k 30.8 ; 480x336 24fps 900k 39.5
Audio (all 10): ADX 1 lang 12.9 MiB (2 lang 25.8) ; MP3 32 kHz stereo 64k 2.9 | 96k 4.3 | 128k 5.7 per language ; (22.05k/64k 2.9)
Package: 1000k MPEG-1 + 2x MP3 96k = 39.1 + 8.6 = **47.7 MiB** (vs 159 MiB; 1.5M/128k: 53.1+11.4 = 64.5). NAND 1 GB: budget fine (BGM MP3 203 MB + EN voice 71 MB + 48 MiB).
15 M1V (16.7 MiB) play as-is with the same decoder (already 320x240).

## IMedia hardware decode [U]
zeebo-wiki: class AEECLSID_MEDIAMPEG4 0x01005507 "video and audio container", AAC 0x0100550b exist as class IDs. DevGuide audio list (MP3/ADPCM/PCM/QCP/MIDI) has no video. zeebx maps the whole
MPEG4/AAC/etc family to one audio-only media object; no video decode => cannot be tested off-device. SA1 `tests/mp4probe` (probe.mp4/probe264.mp4) was written but NEVER run on a real Zeebo. So H.264/MPEG-4 via IMedia
is plausible (MSM7201A QDSP) but unproven; IMEDIA video also draws on its own overlay rect (interaction with the GLES framebuffer, fade/SetBright, in-scene compositing, event-time compositing LUMI/ADD all impossible).
Run mp4probe first; keep as upside only for the 10 fullscreen files (H.264 320x240 15fps 400k = 17.6 MiB).

## Recommended implementation (see summary)
1. tools/sfd_to_zeebo.py (host): per SFD demux 0xE0 -> `eNNNN.m1v` (ffmpeg scale 320x240 bicubic, mpeg1video -g 15 -bf 2 -b:v 1000k -maxrate 1000k -bufsize 300k);
   ADX ch0/ch1 -> `eNNNN_j.mp3`, `eNNNN_e.mp3` (96k stereo 32 kHz; tools exist: SA1 adx2media.py, sfd_adx.py). Keep M1V files as is.
2. ports/zeebo/src/zmovie_zeebo.c: strong `mwPly*`/`SFD_*` symbols overriding zstubs_hw.c; a static MWPLY object (vtbl Destroy/StartFname/Stop/GetStat/Pause/GetTime/SetOutVol...), state machine
   STOP -> PREP(open file, plm_video created, start MP3 via zmedia_play, first frame decoded) -> PLAYING (clock from ADXT/zmedia_time_ms, decode until frame==want, skip-B when >3 frames late) -> PLAYEND (EOF or MP3 done) / ERROR.
   mwPlyExecServer = decode+convert+upload+draw one frame (fullscreen quad 640x480, SetBright -> vertex color), mwPlyStartFrame = no-op, mwPlySetVideoSw/AudioSw/EntryErrFunc stored, mwPlyInitSofdec/FinishSofdec no-ops (free buffers),
   mwPlyCalc*Work* -> small nonzero size (the game's 'work' pointer is ignored), SFD_SetAudioCh(h, ch) selects _j/_e MP3 (sfd_hn_last must be non-NULL: return a static dummy struct), SFD_SetVideoCh/SetErrFn no-op.
   Skip: Start button handled by the game loop (PDD_DGT_ST -> break -> Stop/Destroy): Stop must stop MP3 and free the decoder. Completion: GetStat()==PLAYEND when plm decode returns NULL AND audio done.
   In-scene: mwPlyExecTexSvr/ExecDrawSvr decode the M1V into RGB565 texture (reuse zstrip_movie_upload); mwPlyGetMvFrm returns 1 with a surface for MOVIE_TEXTURE; start with MOVIE_OPAQUE/OVERLAY first, ADD/LUMI (blend modes) after; until done make mwPlyCreateSofdec succeed and play nothing (GetStat -> PLAYEND) so event_movie_start_scenes does not hang.
3. Milestone 0 (hours): minimal stub MWPLY whose StartFname -> PLAYEND immediately (fixes the in-scene hang + the failed_load on fullscreen); then 1 = decoder; 2 = audio; 3 = in-scene textures.
