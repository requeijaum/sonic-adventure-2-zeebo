# SA2 Zeebo — voice path (EVENT_ADX*.AFS): analysis, decision, runtime spec

Legend: **[V]** verified here with tool output · **[S]** read in source/docs, not run · **[U]** unverified estimate.
Everything is under `~/.hermes/cache/scratch/sub_voice/` (nothing in the repo, no commit, no zeebx build).

## 0. Headline finding (corrects the premise)

The voices in `EVENT_ADX.AFS` / `EVENT_ADX_E.AFS` are **not standard ADX ADPCM**. Every one of the 2678 clips per language has an
ADX header with encoding type **0x10 = AHX**: *MPEG-2 LSF Layer II, mono, 22 050 Hz*, frames `FF F5 E0 C0` + payload (no CRC, bit-allocation
table with sblimit 30, 1152 samples/frame, frames 303–441 B), terminated by `80 01 00 0C "AHXE(c)CRI"` [V: `afs_info.py`, `ahx_frames.py`].
The previous audio report's "mono ADX 12.4 KB/s" for voices was wrong; the `adx_dec.c` prototype does **not** decode them. (The repo already
has the game's own AHX decoder in `sdk/sofdec/{ahx_header,ahxbsr,adxahx,mpeg_audio,mpeg_synth}.c`, but it is SH-4 float/asm
(`mpeg_window.src`, `mpeg_matrix.src`) tied to SJ joints, so I wrote a portable integer decoder instead.)
`DPETC/VOICE.AFS` (383 clips) *is* standard ADX (enc 3, 18 B frames, 22.05 kHz mono, cutoff 500, 0.5 s each, no loop): `adx_dec.c` handles it.
No game code in `src/`/`modules/` references VOICE.AFS [V grep]. [U what uses it]

## 1. The containers [V]

| | EVENT_ADX.AFS (JP) | EVENT_ADX_E.AFS (EN) | DPETC/VOICE.AFS |
|---|---|---|---|
| file | 77 922 304 B | 74 469 376 B | 3 661 824 B |
| entries | 2678 | 2678 | 383 |
| name table | none (TOC pair after the entries is 0/0, data starts 0x80000) | none | none |
| codec | AHX (enc 0x10) mono 22050 | AHX mono 22050 | ADX enc 3 mono 22050 |
| loop flag | 0 | 0 | 0 |
| total audio | 9402.6 s = 156.7 min | 8947.5 s = 149.1 min | 191.5 s |
| clip length min / median / p90 / max | 0.16 / 2.81 / 6.81 / 31.46 s | 0.13 / 2.61 / 6.66 / 31.79 s | 0.50 s all |
| payload (sum of clips) | 74 574 724 B (63.5 kbit/s) | 71 270 575 B (63.7 kbit/s) | 2 399 112 B |

EN length distribution: clips > 5 s: 545; > 10 s: 70; > 15 s: 21; > 20 s: 8; > 30 s: 1.
AHX frame count == ceil(samples/1152) for all 5356 clips [V]. Tool: `tools/afs_info.py AFS [--table] [--json f]`.

## 2. Options, with numbers (English; JP in brackets)

| option | size (EN) [JP] | extra storage over the AFS | ARM CPU per voice | notes |
|---|---|---|---|---|
| **S: software AHX decode (integer) → PCM buffer → IMedia** | AFS as is: 71.27 MB payload (74.47 MB file) [74.57 / 77.92] | **0** | **179 instr/sample = 3.9 M instr/s ≈ 1.0–1.5 % of 528 MHz [V instr count in qemu arm1136; CPI assumed 1.3–2.0 = U]** | no conversion, bit-faithful to the DC data (max 6 LSB vs ffmpeg EN, 9 LSB JP [V all 5356 clips]) |
| a. MP3 mono 22.05k 32 kbps | 36.3 MB (34.6 MiB) [38.1] ; 48 kbps: 54.4 MB [57.2] | −35 MB vs AFS | 0 (DSP) | **conflicts with the music**: the port plays music as MP3 through IMedia and the DSP has **one** MP3 decoder; a voice would cut the music (the platform note in `zaudio_zeebo.c` says so). Generation loss (L2→PCM→MP3). Encoded 60 clips with libmp3lame: real/predicted = +0.5 % [V] |
| b. IMA ADPCM 22.05k mono (SA1 recipe) | 100.1 MB (95.5 MiB) [105.2] ; at 16 kHz: 72.8 MB (loses > 8 kHz) | +29 MB vs the AFS payload | 0 (DSP, ≤ 4 objects) | needs a conversion run + a ~100 MB pack (over the 100 MB ideapad rule; not generated). Encoded 60 clips with `tools/afs2ima.py`: real/predicted = +0.1 % [V]. Clean, zero-CPU fallback |
| c. "ADX decode" | (not applicable: voices are AHX). Re-encoding to standard ADX = 111.1 MB [formula] | +40 MB | ~0.5 % | worse than b, and lossy |
| PCM16 22.05k | 394.7 MB | | 0 | no |

`tools/voice_sizes.py` prints all of this. MP3/ADPCM clips were really encoded for 60 sample clips, whole-language numbers are the validated formula.

### Decoder cost (S) [V instr, U cycles]
`player/ahx_dec.c` compiled with the port's flags (`arm-none-eabi-gcc -O2 -march=armv6 -mcpu=arm1136j-s -mfloat-abi=soft`, gcc 14.2):
6.7 KB text, 0 VFP, undefined refs only `__aeabi_uidiv`, `memcpy/memset/memcmp`; tables 2 KB (window) + 256 B.
Run under `qemu-system-arm -M versatilepb -cpu arm1136 -icount shift=0` on 8 real EN clips (619 675 samples, 28.1 s of audio): 110.8 M instructions
= **179 instr/sample**. Breakdown measured by disabling parts (before the last unrolling): parse+dequant ≈ 19 instr/sample, matrixing 198 with the plain 64×32 matrix → 145 with the Lee DCT → less after specialising N=2/4, window ≈ 100 → less after unrolling; final total 179.
ARM1136 has no cycle model in qemu: with CPI 1.3–2.0 → 230–360 cycles/sample → **5–8 Mcycles/s per voice**, 2 voices ≤ 3 % of 528 MHz.
A 3.35 s clip costs ~13 M instr ≈ 25–35 ms of CPU if decoded in one go (hence the time slicing below).

## 3. Recommendation

**Use S (software AHX decode of the disc's AFS as is), played as whole-clip PCM through the IMedia MMD_BUFFER path the SFX already use.**
Why: zero conversion, zero extra storage, no MP3-decoder conflict with the music, exact DC data, ~1–1.5 % CPU per active voice (2 max),
decode state 10.6 KB per voice, code 6.7 KB. Keep **b (ADPCM pack, `afs2ima.py`)** as the fallback if device profiling shows hitches or
heap trouble with big PCM buffers (b needs ≤ 175 KB per clip in memory instead of up to 1.4 MB, and no decode CPU).
Reject a (single MP3 decoder shared with the music) unless music moves off MP3.

Decision input I cannot verify here: free heap on the Zeebo for 2 PCM buffers, the real CPI, and DSP latency of MMD_BUFFER start.

## 4. Runtime design

### 4.1 Mapping of the ADXT calls (voice handle = `ADXT_Create(1, …)`, `maxnch < 2`; `struct zadxt.music == 0`)
| game call | implementation |
|---|---|
| `ADXF_LoadPartition(0, "event_adx[_e].afs", ptinfo, 2678)` | `zvoice_set_archive("SONIC2/EVENT_ADX_E.AFS")` (name from the call, upper-cased dir prefix `SONIC2/`; the file layer matches case-free); return `ADXF_ERR_OK` (0). The table is read lazily at the first clip. Replaces the `ADXF_LoadPartition` stub in `zstubs_hw.c` (remove it from the stub list / `replaced.txt`). Language change = the game calls it again → archive reopened. |
| `ADXT_StartAfs(adxt, ptid, flid)` (src/sound/adx.c:322, once per `voice_play`) | `zvoice_start(slot_of(adxt), flid, vol_percent(h->vol))`; `h->voice_done = 0`. Invalid id / unreadable clip / OOM → slot state PLAYEND (the game goes on, as when a clip ends). |
| `ADXT_GetStat(adxt)` (adx.c:327, once per sound-task step per voice) | `zvoice_poll(slot)`: decodes `ZVOICE_CHUNK` (8192) samples while PREP, starts the media when the buffer is full, returns **PREP (2)** while decoding, **PLAYING (3)** while the media plays, **PLAYEND (5)** after, **STOP (0)** after `ADXT_Stop`/before any start. `voice_can_start()` treats STOP/PLAYEND as free and PREP as busy — same as the original's DECINFO/PREP phase. |
| `ADXT_GetTime(adxt, &n, &s)` | `n = zvoice_time_ms(slot)`, `s = 1000` (0 while PREP). Time = media play time minus pauses, so lip-sync/event timing counts from the actual audio start. |
| `ADXT_Stop` | `zvoice_stop(slot)` (stops media, frees buffer). |
| `ADXT_Pause(adxt, sw)` | `zvoice_pause(slot, sw)` (IMEDIA_Pause/Resume; a pause during PREP is applied when the media starts). |
| `ADXT_SetOutVol(adxt, v)` | `zvoice_volume(slot, vol_percent(v))` (existing `vol_percent`). |
| `ADXT_Destroy` / `ADXT_Finish` | `zvoice_stop`; `zvoice_shutdown()` on the last `ADXT_Finish`. |

Slots: 2 (`VOICES`). They map 1:1 to the voice handles in creation order (`handles[]` index → voice slot: keep a small `voice_slot` field in `struct zadxt`).
IMedia objects: 2 voice + 1 music (MP3) + SFX pool (6) = 9 > the "4 encoded objects" figure in the SDK docs [S]; SA1 ran 4 voice objects + music + SFX in zeebx,
but on hardware this limit is **unverified [U]** — if it bites, the SFX pool, not the voices, should shrink (voices are the longest-lived objects only for ≤ 31 s).

### 4.2 File reading on BREW
`zeebo_file_open("SONIC2/EVENT_ADX_E.AFS")` once (one IFile held open per language; 74 MB file, 32-bit offsets), `zeebo_file_read(f, off, buf, n)` =
`IFILE_Seek(_SEEK_START)` + `IFILE_Read` (platform/zfile_zeebo.c, already there). The decoder reads through a sliding **2 KB window** per clip
(`AHX_FILE_BUF`; frames are ≤ 441 B, ~4–5 frames per read ≈ 4 reads per second of audio = ~5.8 KB/s of file traffic per voice). The AFS TOC (21 424 B = 2678×8)
is read once into a 21 KB static table (`toc[ZVOICE_MAX_CLIPS]`, 32 KB with the slack) in 64-entry reads. A decode slice is read-then-decode on the game thread (a read of
2 KB from SD/NAND is the only blocking call). No second thread, no ISource.
The AFS must be packaged **uncompressed** at its disc path (`SONIC2/EVENT_ADX_E.AFS` / `EVENT_ADX.AFS`); the package already stages the disc files lower-cased: the open falls back to lower case.

### 4.3 Memory budget (per voice slot, ×2)
* decoder state `ahx_stream` **10 640 B** (static in `zvoice.c`; 2 file window 2 052 + V ring 8 192 + small) → 21 KB for 2.
* PCM buffer: `44 + 2·samples` bytes, allocated at `StartAfs`, freed at stop/end. EN: median clip 2.6 s = 115 KB, p90 6.7 s = 294 KB, worst 31.8 s = 1.40 MB.
  Budget 2 × 300 KB typical, **2 × 1.4 MB worst case** (only 1 clip > 30 s; 21 clips > 15 s need > 660 KB). OOM → the clip is skipped (PLAYEND).
  If the heap cannot spare that: (1) preallocate 2 × 700 KB and skip/segment clips > 15.9 s, or (2) switch those to the ADPCM pack (b), or (3) stream (phase 2).
* TOC 21 KB + code 6.7 KB + window table 2 KB. Nothing else.

### 4.4 Latency and CPU of the time-sliced decode
`ZVOICE_CHUNK = 8192` samples per `ADXT_GetStat` poll = 371 ms of audio ≈ 1.5 M instructions ≈ 3–5 ms on the ARM [U cycles]. Time to the first sound: clip
length / 0.371 s polls: 3.35 s clip → 10 polls, 7.4 s → 20, 31.8 s → 86 (at 30 fps: 0.3 s / 0.7 s / 2.9 s). Tune `ZVOICE_CHUNK`: 16384 halves latency for 6–8 ms per frame.
**Phase 2 (removes the latency)**: when an `ISource`/MEDIAPCM mixer exists (SA1's `zmix.c`), call `ahx_read()` straight from the mixer's `Read` for the active voice slots
(`ahx_stream` is a pull API, 2 KB reads, no allocation) — then PCM RAM per voice is ~8 KB and start is immediate. `zvoice.c`'s state machine stays; only `zpcm_*` changes.

### 4.5 Minimal code changes
1. **New files** into `ports/zeebo/src/`: `ahx_dec.c`, `ahx_dec.h`, `ahx_tables.h`, `zvoice.c`, `zvoice.h` (all plain C, no BREW; add to the Makefile; no new link deps beyond `memcpy/memset/memcmp/__aeabi_uidiv`). `-mno-unaligned-access` is not required (all accesses are naturally aligned; the harness only needed it).
2. **`src/zaudio_zeebo.c`** (game side): add `int vslot;` to `struct zadxt`; in `ADXT_Create` set `h->vslot = (maxnch < 2) ? next_free_voice_slot : -1`; then
   * `ADXT_StartAfs`: `if (h && !h->music) { zvoice_start(h->vslot, flid, vol_percent(h->vol)); h->voice_done = 1; }` (drop the "PLAYEND at once" stub);
   * `ADXT_GetStat`: `if (!h->music) return zvoice_poll(h->vslot);` (before the existing `started` logic);
   * `ADXT_GetTime`: `if (!h->music) { *ncount = zvoice_time_ms(h->vslot); *tscale = 1000; return; }`;
   * `ADXT_Stop`, `ADXT_Pause`, `ADXT_SetOutVol`, `ADXT_Destroy`: add the `zvoice_*` twin for voice handles (they currently call `zmedia_*(slot_of(adxt))` on a slot that holds no media for a voice → harmless, but the volume/pause/stop must reach the voice);
   * `ADXT_Finish`: `zvoice_shutdown()`.
   * `ADXF_LoadPartition`: new function in this file (and remove its entry from `zstubs_hw.c`): `return zvoice_set_archive(fname_with_SONIC2_prefix) == 0 ? ADXF_ERR_OK : ADXF_ERR_FATAL;`.
3. **`platform/zaudio_zeebo.c`** (BREW side): add the 7 `zpcm_*` functions of `zvoice.h` (see `player/zpcm_platform.c.txt`: the same code as `zsfx_buffer/zsfx_start`, but a pool of 2 slots with
   malloc'd-per-clip buffers and `IMEDIA_Pause/Resume`). `zpcm_playing` = media status not DONE/FAILED (MM_STATUS notify) with `now - t0 < dur + 50 ms` as a safety net.
Nothing in `src/sound/adx.c` changes.

## 5. Verification [V]
* `tools/ahx_check.py AFS`: integer C decoder vs ffmpeg (frames padded to 1044 B → `-f mp3`), all 2678 clips × 2 languages (404.6 M samples): EN max |diff| 6 LSB (mean 0.77), JP max 9 LSB (one clip, id 2028; mean 0.78); 0 length mismatches, 0 read errors (`final_check.txt`).
* `player/zvoice_test` (ASan+UBSan, stub platform, real AFS): PREP→PLAYING→PLAYEND transitions, buffer == `ahx_read` output, pause/resume time accounting, bad id → PLAYEND, stop → STOP: ALL PASS.
* qemu ARM1136 build/run for the instruction count (`armbench/`).

## 6. Unverified / open
* Real CPI and total CPU on the Zeebo (qemu gave instructions only); IMedia start latency and gaps; number of simultaneously live IMedia objects on hardware (SDK says 4 encoded).
* Heap headroom for PCM buffers (up to 1.4 MB × 2 worst case).
* That the game's AHX playback has the same loudness/pan header semantics: `ahx_read_header` in the game reads per-channel out-vol/pan/fx options from the ADX header
  (`sdk/include/ahx_header.h`); I ignore them (SA2 voice headers have cutoff 0 and no option bytes here; I did not diff the optional fields across clips).
* Not tested on the target or in zeebx (the ideapad build is another agent's).
* Whether the Zeebo DSP could play the AHX frames directly as MPEG-2 L2 (re-wrapped with `ahx_frames.pad_to_mp2`: ffmpeg decodes that): the SDK lists MP3 only; not tried.
* The JP clip with max diff 9 LSB (id 2028): not investigated (most likely a clipped peak / different rounding vs ffmpeg).
