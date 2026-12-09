# SA2 Zeebo port — audio (ADX/SFX) and FMV plan (Z5) — 2026-12-09

Read-only research. Nothing in the repo was changed; everything below is in `~/.hermes/cache/scratch/sub_audio/`.
Legend: **[V]** verified here (tool output), **[S]** from a source/doc/code I read but did not run, **[U]** unverified estimate/hypothesis.

Files produced: `adx_dec.h/.c` (decoder), `adx_test.c`, `adx_ref.py` (independent reference), `run_tests.py`, `oracle.c` + `oracle_check.sh` (game's own decoder as oracle), `ffmpeg_check.py`, `plm_bench.c`, `mlt_survey.py`, `survey.py`, `cmp.py`, `win.py`, this report.

---------------------------------------------------------------------------------------------------

## 1. Zeebo audio APIs and what SA1 did

**Hardware/API facts [S]** (skill `sonic-adventure-zeebo-port/references/zeebo-audio-formats.md`, `zsdk-src/docs/08`, zeebo Developer Guide ch. 9 as quoted there):
- Decoded on the MSM7201A DSP (no ARM11 cycles): MP3 (only **one** MP3 decoder, "decoder #1"), IMA ADPCM `.wav` (4-bit, ≤48 kHz), linear PCM `.wav` (8/16 bit, ≤44.1 kHz), QCP, MIDI/XMF. Limit: **4 encoded objects + 4 MIDI** at once; a 5th is undefined. AAC/Ogg/Opus are not in the support summary (ROM string check in `relatorio-qualidade-audio…2026-12-08.md`: 0 hits for OggS/vorbis/opus — that is a string search, not proof).
- BREW classes: `AEECLSID_MEDIA` via `AEEMediaUtil_CreateMedia` with `MMD_FILE_NAME` (stream a file) or `MMD_BUFFER` (RIFF in memory); `IMEDIA_EnableChannelShare(TRUE)` is needed for >1 simultaneous media per the DevGuide (zsdk does it; SA1's `zaudio.c` does not — hypothesis, unverified on hardware). `IMEDIA_SetMediaParm(MM_PARM_PLAY_REPEAT)`, `RegisterNotify` (MM_STATUS_DONE), `SetVolume`.
- Software PCM path: `AEECLSID_MEDIAPCM` (0x01005511) with an `ISource` whose `Read` is called by the media layer; `AEEMediaDataEx` clsData 0x01001012. SA1 `zmix.c` does exactly this: one IMedia plays 16-bit stereo PCM @ **44.1 kHz**, `BUFFER_BYTES = 8192` per Read (= 2048 frames ≈ **46 ms**), mixes 2 ADX streams (music, voice/movie) + 16 PCM effect voices, all integer. [S: `zmix.c`]
- zeebx: `src/audio/{mod,mp3,wav,midi,soundfont}.rs`; IMedia exposed as 14-slot vtable (`brew/aee_slots.rs`); MP3 via symphonia, WAV PCM/IMA-ADPCM. **zeebx keeps ~0.5 s per stream and drops the backlog after game stalls** (SA1 note) [S]. I found no explicit `MEDIAPCM` string in zeebx's `.rs` with my grep (the class might be matched by id elsewhere) — SA1's mixer is documented as working in zeebx, so treat my grep miss as a search artefact [U].

**What SA1 shipped [S]:** *music* = offline ADX→MP3 128k (`tools/adx2media.py`, loop part split into `name_lp.mp3`, chained on `MM_STATUS_DONE`, seam gap **unmeasured**), played by IMedia from file → 0 ARM CPU, but only 1 MP3 at a time. *Voices* = AFS→IMA-ADPCM `.zva`, loaded to RAM, played as `MMD_BUFFER` (pool ≤4 objects). *SFX* = MLT rendered **offline** on the host by the PC AICA-emulating backend (`engine/pc/sound.cpp`, 1.5 kLOC) → IMA ADPCM mono `.zsf`/ZSF2, 14–22 kHz, played from a pool of 3 IMedia buffers (limits: no pitch/pan, 3 voices, sustained clips repeat whole). `zmix.c` stayed as software fallback (ADX streaming) and was *not* used for long audio because of the zeebx 0.5 s/stalls issue. *FMV audio* = SFD's ADX extracted offline (`tools/sfd_adx.py`) → MP3. Release verified only in zeebx (`--dump-audio`), never on hardware; **CPU cost of AUDIO=1 was never measured (item X14 open)** and latency on hardware is unmeasured.

SA1 numbers worth reusing: 46 ms per Read, 44.1 kHz mixer, 16 voices, 4 stream-objects budget, 528 MHz guest clock (zeebx virtual).

---------------------------------------------------------------------------------------------------

## 2. What the SA2 code asks of the sound system (call surface) [V from grep]

Game code (src/ + modules/, 119 call sites per the plan) talks to two layers:

**A. CRI ADX (`src/sound/adx.c`, 975 lines)** — `ADXT_Create` (music handle: 2 ch, work 0x391c4 B; one voice handle: 1 ch, 0x8482 B; `VOICES`=2 concurrent voice streams, `VOICE_FILES`=0xa76=2678), `ADXT_StartFname(name)` (music), `ADXT_StartAfs(partition, id)` (voice from `ADXF_LoadPartition(0,"event_adx.afs"/"event_adx_e.afs")`), `ADXT_Stop/Pause/GetStat/GetTime/SetOutVol/GetOutVol`, `SetSvrFreq`, `SetAutoRcvr`, `EntryErrFunc`, `Init/Finish`, `ADXF_LoadPartition`. `MUSIC_NAMES`=137 (matches the 137 .ADX files). Game-level wrappers: `music_play/_name/_change/_play_next/_stop/_pause/_resume/_fade_in/_fade_out`, `jingle_play`, `voice_play(id,prio)`, `voice_stop`, `voices_stop`, `voice_status`.
Call counts: SetOutVol 9, Pause 4, Stop 3, GetStat 3, StartFname 2, GetTime 2, Create 2, StartAfs 1.

**B. Sega sound driver "Manatee" (`src/sound/sound.c`, 3639 lines + `lists.c`)** — public wrappers in `sound.h`: `sound_play[_at|_held|_for|_repeating|_ring|_sequence]`, `sound_play_task_*`, `sound_stop[_id|_key|_all]`, `sound_set_volume/pan/pitch`, `sound_pan_by_pos`, `sound_pitch_by_pos`, `sound_update`, `sound_pause_all/resume_all`, `sound_fx_on/off`, `sound_hold_fx_level`, loaders `sound_load_stage/_event/_cart/_menus/_chao/_stage_and_voices/_player_sounds`, `sound_system_init`. Underneath they call (counts in game code): `sdMidiSetMes 8`, `sdMidiSendMes 8`, `sdSndSetFxPrg 7`, `sdSndClearFxPrg 6`, `sdSndSetPanMode 4`, `sdSndSetMasterVol 4`, `sdMemBlkCreate/SetPrm/Destroy 4`, `sdMidiPlay 3`, `sdMidiGetStat 3`, `sdMemBlkSetTransferMode 3`, `sdMultiUnitDownload 2`, `sdBankDownload 2`, `sdMidiSetFxLev 2`, `sdMidiResetAllPrm 2`, `sdLibInit 2`, `sdDrvInit 2`, and 1× each `sdMidiStop/SetVol/SetPitch/SetPan/Pause/Continue/OpenPort`, `sdSysSetSlotMax/Server/Finish/…`. **≈ 30 distinct functions** replace 149 stubbed sdk/sound files. A sound "slot" = (MIDI port, channel) with CC/program-change/note-on; sequences = `sdMidiPlay(port, bank, number)` (SA1 notes confirm: SE = bank (CC32) + program + note-on; sequence = sdMidiPlay).

**C. Sofdec movies** (`modules/event/fullscreen.c`, `movie_scene.c`): `mwPlyInitSofdec/CreateSofdec/StartFrame/ExecServer/ExecDrawSvr/ExecTexSvr/SetVideoSw/SetAudioSw/SetBright/SetDispPos/SetDispZ/SetCompoMode/GetMvFrm/Finish…`, `SFD_SetAudioCh/VideoCh/ErrFn`. ~25 calls.

**Minimal set to get music + SFX + voices (re-implementation list):**
1. Output: one `IMediaPCM` mixer (port `zmix.c`).
2. ADXT shim (≈12 functions above) over `adx_stream` (prototype done) — gives music, jingles, fades, pause, voices (AFS = `'AFS\0'`, count, (offset,size) TOC [V: header `AFS\0`, 2678 entries]).
3. sd* shim (≈30 fns) over an SMLT/SMPB/SMSB bank loader + voice synth.
4. mw*/SFD shim (FMV) or "skip movies" stub.

---------------------------------------------------------------------------------------------------

## 3. Data on the disc (`~/projects/sa2-zeebo-stuff/disc/files`) [V]

| set | count | size |
|---|---|---|
| `SONIC2/*.ADX` (music/jingles) | 137 | **330.2 MiB**; all ADX v3 (`enc=3, blk=18, bits=4`), **cutoff=500**; 120 stereo 32 kHz, 4 stereo 44.1 kHz, 13 mono 22.05 kHz; **88 of 137 have a loop** (header 0x18 flag, 0x1c start sample, 0x20 start byte, 0x24 end sample) |
| `EVENT_ADX.AFS` / `EVENT_ADX_E.AFS` (voices JP/EN) | 2678 clips each | 74.3 / 71.0 MiB (ADX mono 22.05 kHz) |
| `DPETC/VOICE.AFS`, `DP2SOUND.MLT`, `MANATEE.DRV` | | 3.5 MiB / 1.7 MiB / 36 KB |
| `EVENT/E0000…E0609.MLT` (event SFX) + `E_TEST.MLT` | 53 | 8.4 MiB |
| `SE_*.PRS` (stage/char/kart/vs SFX, PRS-packed MLT) | 48 | 21 MiB packed, **21.8 MiB** unpacked (verified with `prskit decompress`; e.g. `SE_AC_CC_SO` → 552,736 B, `SMLT v2`, 19 records) |
| `*.MPB` (boss/B03 banks) | 30 | 1.7 MiB |
| `.SFD` | 10 | 159.0 MiB |

Largest music: BOSS_07 8.97 MB (≈ 250 s), E210_SN1 9.0 MB.

**ADX format (as implemented and checked)** [V]: header big-endian: `80 00`, `dtofs`(u16, data starts at dtofs+4), enc=3, blocksize=18, bps=4, ch, rate(u32), total samples(u32), cutoff(u16 @0x10), version(@0x12 =3), loop info as above. Data = frame groups: for each 32 samples, `ch` consecutive 18-byte frames: BE16 `scale` (low 13 bits, +1; bit 15 = end-of-data marker) + 16 bytes = 32 signed 4-bit codes (high nibble first). Predictor: `x = code*scale + (c1*s1 + c2*s2)/4096`, `c1,c2` Q12 from `a=√2−cos(2π·cutoff/rate), b=√2−1, c=(a−√(a²−b²))/b, c1=2c·4096, c2=−c²·4096` → for cutoff 500: **22050→(6569,−2634), 32000→(7034,−3020), 44100→(7334,−3283)** (table in the C file; matches the game's `ADX_GetCoefficient` with its `(Sint16)` truncation: checked 7034/−3020 printed by the oracle). Bitrate: 0.5625 B/sample/ch → 32 kHz stereo = 36 KB/s (288 kbps).

**Important finding — which decoder semantics?** The game's own expander (`sdk/sofdec/adx_dcd3.c`, `ADX_DecodeSteFloat`) predicts in **float with 16 fraction bits and does not clamp the history**; ffmpeg/vgmstream-style decoders (16-bit integer history) differ by up to 222 LSB on ADVSNG_1 (max|diff|, 93 % of samples differ) [V: `ffmpeg_check.py`]. My decoder has two modes: mode 1 ("Q16", default) = integer emulation of the game (int64 history, SMLAL on ARMv6); mode 0 = 16-bit history (faster). Against the game's own C code compiled on x86 (`oracle`): **98.7 % bit-identical, 100 % within ±1 LSB** except samples where the original **wraps** int16 and mine saturates (ADVSNG_1: 5 of 417,824; BOSS_02A: 2,051 of 4.8 M; E_ENGINE: 2,695 of 8.0 M) [V: `oracle_check.sh`]. The ±1 differences are float-rounding noise of the original.

**CPU estimate on ARM1136J-S @ 528 MHz [U — not run on target]:** ARM1136 build of `adx_dec.c` (arm-none-eabi-gcc -O2 -mcpu=arm1136j-s, soft-float): 3.2 KB text, **0 VFP instructions**, undefined refs only `__aeabi_idiv/uidiv` (loop bookkeeping), `memcpy`, `memset`. Mode 1 inner loop compiled to ~50–60 instrs per 2 samples (gcc used UMULL+MLA sequences instead of SMLAL; hand-written SMLAL would shrink it) → ≈ 30 instr ≈ **30–40 cycles/sample**; mode 0 ≈ 12–15 cycles/sample. 32 kHz stereo = 64 k samples/s → **≈ 2.5 Mcycles/s ≈ 0.5 % CPU** for music (Q16), + a linear resampler to 44.1 kHz ≈ 10 cycles × 88 k = 0.9 Mcycles/s ≈ 0.2 %, + 2 mono voice streams ≈ +0.3 %. Even 5× pessimistic (cache misses, SD reads) is <3 %. Host sanity: 105–140 Mframes/s on x86 [V]. So **decoding ADX in software is cheap; the reason to convert to MP3 is only size, not CPU.**

**Memory** [V sizes from struct]: `adx_stream` ≈ 5.4 KB per stream (4 KB decoded block + 1.1 KB file buffer + state) ×3 streams (music + 2 voice) ≈ 16 KB; mixer ring: 8 KB per Read (SA1) up to 32 KB for stall tolerance; SFX bank RAM see §4. The original used 0x391c4 (233 KB) work area for the music handle; we need none of it.

---------------------------------------------------------------------------------------------------

## 4. Proposed design

### 4.1 Layers
```
game: music_*/voice_*/sound_* (unchanged)
  │
  ├─ ADXT_* shim  (zadxt.c)  ── adx_stream (adx_dec.c, DONE) ── file reader (zgdfs/IFileMgr, 2 KB–16 KB read-ahead)
  ├─ sd* shim     (zsd.c)    ── bank loader (SMLT/SMPB/SMSB) ── sample voices (PCM/8/16-bit/AICA-ADPCM)
  │                            ▲ both feed ↓
  └─ zmix (SA1 zmix.c port)  ── ISource.Read(8 KB) ── IMediaPCM @44.1 kHz stereo
mw*/SFD shim (zmovie.c)      ── pl_mpeg video + ADX audio from SFD → slot 1 of zmix
```
Streams in zmix: 0 = music, 1 = voice A, 2 = voice B, 3 = movie audio (SA1 had 2). Voices: the game already limits to `VOICES=2`.

### 4.2 Decoder (done)
`adx_dec.{h,c}` — integer only, no malloc, no libm (coef table for the three on-disc (cutoff,rate) pairs; `ADX_WITH_DOUBLE` optional for other pairs), streaming reader with loop support (history snapshot at the loop-start group so loop passes are identical to the first pass; handles loop start mid-group; finite/infinite loops), `read(user, offset, buf, n)` callback so the file layer stays outside. API: `adx_stream_open(s, rd, user, loops, mode)`, `adx_stream_read(s, out, frames)`.

**Host tests [V]** (`python3 run_tests.py` → ALL PASS, 20 cases): C output vs the independent pure-Python reference (`adx_ref.py`, written from the format spec using Python big ints and float coefficients, not from the C), byte-for-byte, on real disc files: stereo 32 kHz looped (ADVSNG_1, loops 0 and 2, odd read sizes 777), stereo non-looped (CHAO_NEW_GARDEN, CONTINUE 966 k frames, CHAO_G_BORN_C), 44.1 kHz stereo (CHAO_R_ITEM_GET), mono 22.05 kHz looped with loop start mid-group (CHAO_G_RADICASE4, ls=192) and non-looped (CHAO_K_SING_DARK1), read chunk sizes from 1 frame to 4096, both modes. Plus coefficient table == double computation, plus oracle comparison above. Caveat: the reference and the C share my interpretation of the loop-history semantic (snapshot = state of the first pass); the **original's loop-seam behaviour is unverified** (the game's ADXB loop code in `adx_bsc.c` could be diffed).

### 4.3 PCM output layer
Port `zmix.c`/`zmix.h` from SA1 (already integer, 44.1 kHz, ISource+IMediaPCM). Changes: swap its internal ADX decode for `adx_stream`; 4 stream slots; keep the lazily-opened stream trick (zeebx recorder), keep the 8 KB Read. **Latency** = ring (46 ms/Read × however many pre-queued; SA1 hardware numbers do not exist). **Risk:** a single-threaded BREW app — if the game takes >46 ms/frame the Read callback is starved (SA1 hit exactly this at ~7 fps in zeebx and saw 2 s of 13 s dropped). SA2 will be slower than SA1 per frame; so (a) prefill ≥250 ms, (b) test whether `ISource.Read` is invoked from a DSP/other context (SA1 notes imply it is driven by the media layer, not the app loop) [U], (c) fall back to SA1's DSP-decoded MP3 for music if hardware shows glitches. Optional: run the mixer at 32 kHz (native for 120/137 tracks) — IMediaPCM acceptance of 32 kHz unverified; SA1 only proved 44.1 kHz.

### 4.4 Size/format choice for music/voice (decision to make with the user)
| option | disk | ARM CPU | loops | polyphony | note |
|---|---|---|---|---|---|
| A. keep ADX, software decode (this prototype) | 330 + 71..74 (one language) ≈ **403 MiB** | ~0.5–1 % | exact (header) | unlimited | simplest, exact; breaks the ≤450 MiB target unless textures shrink |
| B. SA1 route: ADX→MP3 offline (DSP) | ≈111 + ≈54 ≈ **165 MiB** [S: plan estimates, not encoded] | 0 | `_lp` file chain, gap unmeasured | **1 MP3 at a time**, voices ADPCM ≤4 objects | proven in zeebx only |
| C. ADX→IMA ADPCM offline | ≈ same as ADX | 0 | WAV loop? | 4 objects | no size gain, lossy re-quantisation → no reason |
Recommendation: **A first** (bring-up, exact semantics, `ADXT_GetTime` accuracy for lip-sync/events), then **B as an optional size pass** reusing SA1 `adx2media.py` once total package size is known (plan target ≤450 MiB). Voices: B route is almost mandatory for size (`.zva` style) but A also works (mono ADX = 12.4 KB/s).

### 4.5 SFX (the hard part — be explicit)
- Data layout [V]: `SMLT` multi-unit, version **2** in SA2 (SA1 MLT was version 0x0101, SA1 driver `MASARU.DRV` `SDRV 01 01`, SA2 `MANATEE.DRV` `SDRV 02 00`; SA2 header has extra "GM" bytes). Records are 0x20 B at +0x20: `{tag[4], bank, sound-RAM address, size, file offset, length}` — same record layout as SA1 [V: E0000.MLT, SE_AC_CC_SO]. Tags in SA2: `SFPB` (FX program bank, +`SFPW` work, +`SFOB` FX output), `SMPB` (MIDI program bank = tones/samples), `SMSB` (MIDI sequence bank). In SA2 stage MLTs **SMPB banks 0–2 have file offset 0xFFFFFFFF** (addresses `0x3a040…`, sizes 0x47b40/0x60b20/0x390a0: data supplied elsewhere — probably by the character/common bank loads via `sound_load_player_sounds`/`sound_load_character`, or a different file; **not resolved here**). Stage MLT is only 0.55 MB; MLT total ≈ 30 MiB unpacked.
- SA1's backend `engine/pc/sound.cpp` documents SMPB = header + programs ≤4 layers + 48-byte splits holding AICA channel registers, sample address from bank start (formats PCM16/PCM8/ADPCM) [S]. SA2 banks are version 2 and FX programs differ → **reuse not guaranteed [U]**.
- Option S1 (SA1): offline render each (bank,program) with a host AICA emulation → IMA ADPCM → IMedia pool. Needs the AICA/FX emulator working on v2 banks (large), loses pitch/pan/continuous-sound control that SA2 uses (`sound_set_pitch`, `sound_pan_by_pos`, `_pitch_by_pos`, `_held`, `_repeating`).
- **Option S2 (recommended): runtime sample playback in zmix.** Parse SMPB at `sdBankDownload`, keep samples in RAM (stage ≤ ~1 MB if converted to 16-bit mono at load; AICA 4-bit ADPCM samples can stay packed and be decoded on the fly; Yamaha AICA ADPCM is a ~30-line decoder [U, from MAME knowledge, not verified here]); `sdMidiSendMes` (program change → (bank,program); note-on → start voice with split's key range/pitch/loop/envelope AR/DR/SL/RR); `sdMidiSetPan/SetVol/SetPitch` → per-voice gain/pan/rate. 16–24 voices × 44.1 kHz × ~15 cycles ≈ 10–16 Mcycles/s ≈ **2–3 % CPU [U]**. FX/DSP programs (reverb, `sdSndSetFxPrg`) → ignore initially.
- Fallback (cheap, silent-but-safe): make `sdMidiSendMes` select a per-ID table of pre-rendered clips; or skip SFX entirely for a "music + voice only" milestone.

### 4.6 Task list in dependency order (person-days, one engineer who knows the codebase) [U]
| # | task | depends | effort |
|---|---|---|---|
| 1 | Port `zmix` (IMediaPCM ISource mixer, 4 stream slots, 24 voices) into `ports/zeebo`, prove 440 Hz + ADX file in zeebx `--dump-audio` | — | 2 |
| 2 | Integrate `adx_dec` (done) with file layer (IFileMgr/zgdfs, 8–16 KB read-ahead, SD streaming), loops, resample 32/22.05→44.1 | 1 | 1.5 |
| 3 | `ADXT_*`/`ADXF_LoadPartition`/AFS TOC shim (strong symbols over `zstubs_*`; `GetStat/GetTime/SetOutVol/Pause/Stop`), music fades/jingles | 2 | 3 |
| 4 | zeebx run: music in title/menu/City Escape; voices from AFS; check loop seams vs. DC (diff against game's `adx_bsc` loop logic) | 3 | 2 |
| 5 | Bank-format RE: SMLT v2 / SMPB / SMSB parser + unit tests on all 53 MLT + 48 SE PRS + 30 MPB; resolve the 0xFFFFFFFF banks; AICA-ADPCM decoder | — (parallel to 1–4) | 6–8 |
| 6 | sd* shim (≈30 fns: MemBlk*, MultiUnitDownload, BankDownload, MidiOpenPort/SetMes/SendMes/Play/Stop/Pause/Continue/SetVol/SetPan/SetPitch/GetStat, SndSet*) + voice synth (pitch, pan, envelope, loop, priority/steal) | 1, 5 | 6–8 |
| 7 | zeebx validation on SFX: rings, jump, stage ambience, Chao garden; compare vs recorded PC/DC | 6 | 3 |
| 8 | (optional) offline MP3/ADPCM size pass (SA1 `adx2media.py`) + packaging | 4 | 2 |
| 9 | FMV (see §5) | 1, 2 | 5–7 |
| 10 | On-device test pass (stalls, latency, SD read underrun, simultaneous voices) | all | 3 |
Audio-only (1–4, 8) ≈ 8.5–10 days; with SFX (5–7) ≈ 24–29 days; with FMV ≈ 32–38 days → **the plan's "Z5 = 2–3 weeks" is optimistic if SFX needs real RE (my estimate: 5–6 weeks); music+voice alone fits in 2.**

---------------------------------------------------------------------------------------------------

## 5. FMV

**Data [V: ffprobe]:** 10 SFD (8 in `SONIC2/EVENT/`, 2 in `SONIC2/`), 159.0 MiB; **MPEG-1 video 480×336, 29.97 fps, 2.4–3.4 Mbps**, plus **two ADX streams** (stereo 32 kHz, 288 kbps each — presumably JP/EN or two mixes; which is which is unverified; the game picks with `SFD_SetAudioCh`). Durations: 10.6, 79.1, 79.7, 24.6, 22.2, 33.5, 33.0, 29.7, 33.3, 28.0 s ≈ **374 s ≈ 11,200 frames**. Container = MPEG-1 PS with Sofdec's header (SA1 note: system header declares only audio → demux video packets directly, as `zplm.c` does; 0xC0 = first ADX). ffprobe/ffmpeg read them as-is [V]. SA2 `sdk/sofdec` (32 kLOC incl. `mpv_*` MPEG decoder + SH-4 `.src` asm) is not worth porting (plan agrees).

**Codec/lib:** MPEG-1 → `pl_mpeg` (MIT, single header; SA1 already integrates it: `zplm.c`, `zmovie.c`, 320×240 → RGB565 → 512×256 texture). Audio: feed the ADX of the chosen channel to `adx_stream` (loop off) into zmix slot 3 — extract offline from SFD (like `sfd_adx.py`) or demux 0xC0/0xC1 at runtime.

**Cost [host measured, target projected]:** `plm_bench` (pl_mpeg, video decode only, no YUV→RGB), x86 -O2 [V]:
- native 480×336 @ 2.4–3.4 Mbps: **0.91 ms/frame** (E0409), **1.60 ms/frame** (E0430, 3.4 Mbps), 0.67 ms with B-frame skip;
- re-encoded 320×240 @ ~0.8 Mbps: 0.30 ms/frame; 240×168 @ ~0.5 Mbps: 0.18 ms/frame.
SA1 measured **5–11 ms/frame at 320×240 on zeebx** (virtual ARM clock) [S] → implied host→ARM factor ≈ 17–37× [U: includes YUV→RGB in SA1's number, mine excludes it]. Projecting that factor: 480×336 original ≈ **15–60 ms/frame** (budget 33.3 ms at 29.97 fps) → heavy scenes miss real time; plus YUV→RGB565 + texture upload of 480×336 (≈ +3–8 ms [U]). 320×240 re-encode ≈ 5–11 ms [S] fits; 240×168 even more. Plan's "10–23 ms" for 480×336 (pixel-ratio scaling) ignores bitrate (VLC/IDCT cost scales with bits) — my host data shows bitrate matters (1.6 vs 0.9 ms for same size).
**Options:** (1) play as-is, risk of dropped frames (pl_mpeg `skip_b` helper in zplm gives ~2.3× headroom at the cost of 15 fps judder); (2) offline reencode to 320×240 / ~0.8 Mbps MPEG-1 (`ffmpeg -vf scale=320:240 -c:v mpeg1video -b:v 800k`): ≈ 37 MiB video + audio (one ADX stream 13 MiB, or MP3 6 MiB) ≈ **45–55 MiB** vs 159 MiB; (3) **skip FMVs** (`mwPlyCreateSofdec` returns a handle that reports "finished"; the game proceeds — risk: story events using movies (E0409/E0411/E0420 intros etc.) may rely on `mwPlyGetStat` → must make the stub report PLAYEND, not zero). Recommend: ship (3) first (1 day: finish stubs), then (2) as a quality pass.
Tasks: mw*/SFD shim with the ~25 calls (2–3 d) reusing `zmovie.c` frame pacing; reencode script (1 d); A/V sync via zmix clock (1–2 d); test all 10 (1 d).
Also 15 `.m1v` (16.7 MiB, 320×240) used as textures — can use `pl_mpeg` as is (plan).

---------------------------------------------------------------------------------------------------

## 6. Unverified / open items
- All ARM timings (ADX, resample, SFX synth, FMV) are estimates; nothing was run on the Zeebo or on zeebx. The ARM object compiled but was not executed.
- IMediaPCM at 32 kHz, `EnableChannelShare` need, ISource.Read context/threading, real latency: unknown on hardware.
- Loop-seam semantics versus the original (history restore) and original wrap-on-overflow (mine clips) — differences are audibly irrelevant but not proven.
- SA2 bank format (SMPB v2, FX programs, the banks with file offset 0xFFFFFFFF, who loads them) not decoded; SA1 backend reuse is a hypothesis.
- Which SFD ADX channel is which; whether `SFD_SetAudioCh` is what selects the language.
- MP3 size estimates (111/54 MiB) come from the plan doc, not from an encode.
- Host ffmpeg's ADX decoder differs from the game's (max|diff| 222 on one file) — don't use ffmpeg output as a reference for bit-exactness; the offline MP3 conversion path inherits ffmpeg's slightly different decode (inaudible in practice, unverified by ear).
