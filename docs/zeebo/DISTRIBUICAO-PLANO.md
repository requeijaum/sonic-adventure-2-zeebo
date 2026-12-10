# SA2 Zeebo distribution plan (measured 2026-12-10; MiB = 2^20)

Sources: disc `SONIC2/` (2484 files recursive: 1722 top-level + EVENT/ 762), `build/zeebo` (sa2g.mod, ovl/, sonic2/ staged copy + converted mp3 + movie_zeebo/).
Tools: `make_dist.py` (dry run, `size_report.txt`, `manifest.json`), `prscensus.c` (PRS decode + PVRT census, `prs_census.txt`).

## 1. Runtime inventory (what the port opens)
File layer: `gdfs_zeebo.c` -> `zeebo_file_open(cwd + "/" + name)` (cwd = "sonic2"), lower-case fallback, miss cache; `program_loader_zeebo.c` opens `<name>.ovl` at the applet root; `zmovie_zeebo.c` opens `movie_zeebo/eNNNN.m1v|_j.mp3|_e.mp3`; `zaudio_zeebo.c` plays `sonic2/<stem>.mp3` (+`_lp.mp3`) by FILE NAME through IMedia; `adx.c` picks `event_adx.afs` (JP) or `event_adx_e.afs` (EN) by `game_state.voice_language`; voices decoded by `zvoice.c`/`ahx_dec.c`.

| category | files | MiB | ship? |
|---|---|---|---|
| ovl (replace SH-4 programs, 67) | 67 | 123.2 | yes (loader: `<name>.ovl`) |
| data PRS (non-program; 1140 non-tex 89.5 MiB disk, 497+64 tex 142.9 MiB disk) | 1701 | 232.4 | yes (610 in EVENT/) |
| BIN/MLT/SCR/MPB/PVM/PVR/PVP/DRV | 552 | 29.8 | yes |
| voices EVENT_ADX_E.AFS (EN) / EVENT_ADX.AFS (JP) | 1+1 | 71.0 / 74.3 | per scenario |
| movies (10 m1v 320x240 + 20 mp3 j/e) | 30 | 39.6 + 8.6 | per scenario |
| BGM mp3 as built now (137 whole + 88 `_lp`, 96k) | 225 | 194.6 | re-encode |
| sa2g.mod | 1 | 45.0 | yes (see issue A) |
| NEVER OPENED: 67 SH-4 program PRS | 67 | 40.1 | no (replaced by .ovl; confirm 0 `TRAP OPEN` in zeebx) |
| NEVER: ADX BGM (137) | | 330.2 | no |
| NEVER: SFD (10) | | 159.0 | no |
| not opened today: 15 disc `.M1V` scene movies | 15 | 16.7 | no (zmovie only looks in movie_zeebo/; `movie_scene.c` TODO) |
| outside SONIC2 (1ST_READ, 2_DP.BIN, DP*/ dirs, DPWWW...) | | ~17 | no (game chdirs to sonic2) |
Build intermediates not shipped: progs/ 322, ovl/*.bin|elf|ld 273, res/ 71, hw/ 2, sa2g.elf 3.5.

Language: only voices (AFS) and movie audio (`_j/_e`) are big. Text/texture language variants (`_E/_J/_F/_G/_S` PRS/BIN/PVR) total ~4 MiB: ship all, no pruning. DC-only data: VMU icons are tiny PVP/BIN; no DC-specific texture set worth dropping found. JP vs EN AFS: ship EN (71.0) as default, JP (74.3) as optional pack. Caveat: if a player selects JP voices with only EN present the voice partition open fails (no code fallback checked) -> add a fallback or hide the option.

BGM numbers (ADX total 9878 s = 164.6 min; estimate vs measured at 96k: 193.4 vs 194.6 MiB): the current layout stores `<stem>.mp3` = WHOLE track plus `<stem>_lp.mp3` = loop body, so the loop body (80.8 MiB at 96k) is stored twice. `ADXT_StartFname` plays name.mp3 then repeats _lp, so making `name.mp3` intro-only ([0..loop_start]) needs no code change (the build's `adx2mp3.py` should emit it; gapless join + min 0.5 s intro unverified).
| BGM option | MiB |
|---|---|
| 96k whole+lp (now) | 194.6 |
| 96k intro+lp (no dup) | 112.5 |
| 64k whole+lp / split | 129.7 / 75.0 |
| 48k split | 56.3 |
(CBR size is bitrate-bound: mono at the same kbps = same bytes, better quality per bit; stereo 48k is poor. MP3 must stay loose: IMedia opens by file name; SA1 only packed <=512 KB mp3 via MMD_BUFFER.)

## 2. Compression
- PRS already compressed. zstd-19 over 300 EVENT PRS: 58.6 -> 44.7 MB (-24%); not worth a decoder.
- Textures (PVRT census of all PRS, decoded in memory): 16,134 textures, 249.0 MiB decompressed; formats: VQ+mip (df4) 4463, twiddled+mip (df18/2) 6166, twiddled 2549, smallVQ+mip 2180, VQ 333, rect 236, smallVQ 186, pal4 19. Mip chains ~46.8 MiB (19%) -> dropping mips saves ~27 MiB on disk (PRS-compressed ~143 -> ~116 MiB). VQ is already 2 bpp (smaller than ATITC 4 bpp), so keep VQ. Estimate only; at 640x480 mips matter for GL_LINEAR_MIPMAP, so dropping them is a quality/code choice, not measured.
- ovl images: 123.2 MiB, **zstd-19 -> 20.6 MiB (x0.168)**, gzip-6 -> 50.6. Best lever: -102 MiB. Needs a decompress step in `program_loader_zeebo.c` (zstd/LZ4 decoder ~ tiny; ovl load happens at stage boundaries) or fix at the source (28.7 MiB are zero bytes, 11.7 MiB relocation tables).
- BIN/MLT/SCR/MPB 20.5 MiB -> 6.3 (zstd-19); AFS (AHX) incompressible (zstd-3: -9%).
- Movies: m1v 1000k is 39.6 MiB; 700k -> ~27.7 MiB (estimate, quality not checked). Several `_j/_e` mp3 pairs are byte-identical (e0409,e0428,e0609 and equal sizes in most others) -> ship once (needs a name alias in zmovie_zeebo.c; `make_dist` notes them).
- sa2g.mod: 45 MiB but 44.7 MiB is `.bss` stored as zeros (95.5% zero bytes; text 2.2 MB, data 0.2 MB). If the Zeebo loader zero-fills bss the file could be ~2.4 MiB (unverified vs elf2mod/real BREW).

## 3. Scenarios (make_dist dry run, pack layout = ZPAK-2048, loose layout in parentheses)
| scenario | BGM | voices | movies | total MiB | files | 1 GB | 512 MB | with ovl/bin zstd |
|---|---|---|---|---|---|---|---|---|
| Full | 96k split | EN+JP | yes (EN+JP audio) | 739.2 (736.5) | 253 (2579) | 72% | OVER | 615.9 |
| Full as-is BGM (96k whole+lp) | | | | 820.0 | | 80% | OVER | 696.8 |
| Lite | 64k split | EN | no | 579.2 (576.5) | 231 (2548) | 57% | OVER (113%) | 455.9 |
| Minimal | 48k split | none | no | 489.4 (486.7) | 230 (2547) | 48% | fits (96%) | 366.1 |
Further, if sa2g.mod bss were not stored: -42.6 MiB each. Lite + ovl zstd + mod fix = ~413 MiB; Minimal ~323 MiB (fits 512 MB with margin). Nothing fits 512 MB with raw ovl except Minimal.
File count: loose 2.5-2.6k files vs ~230-250 with ZPAK (225 BGM mp3 + 20 movie mp3 must remain loose).

## 4. Loading + pack recommendation
- BREW `IFileMgr_OpenFile` per file; `zeebo_file_read(f, off, buf, n)` = `IFILE_Seek` + `IFILE_Read` (so offset reads on one big file already work; `zvoice` reads AFS the same way). zeebx mounts `mod/<id>/` as cache/package dir with writable overlay `saves/mod/<id>/` (storage.rs); not an exact eNAND model.
- Port has NO pack reader (`zfile_zeebo.c` header says a ZPAK can be added behind `zeebo_file_open`). SA1's `zfile.c` has ZPAK v1 (name[32], offset, size; 2048-aligned; one persistent IFile per pak; bypass for udata/vmu).
- Recommendation: reuse SA1 ZPAK v1 in `zfile_zeebo.c` behind `zeebo_file_open`: paks `sa2_ovl.pak`, `sa2_data.pak`, `sa2_event.pak`, `sa2_video.pak`; pak names relative to `sonic2/` (max 31 chars, verified on all 2.2k entries; makes name[32] fit); AFS and mp3 stay loose. Gains: 2579 -> 253 files (-90%), fewer miss lookups (the event scan asks ~1000 names/pass; already hash-cached), +2.7 MiB padding. Caveat: gdfs HANDLES=8 and each `zeebo_file_open` returns a sub-handle; the pak reader must return an object with the same `zeebo_file_read(file, off, ...)` contract (offset = base + off, clamp to size).
- No file-count/size limit for BREW IFile/EFS2 found in zeebo-wiki (10-storage-vfs.md; only small-file/EFS2 overhead argument used by SA1: 2677 -> 76 files). Unverified: per-file block rounding on EFS2, max file size (AFS 74 MiB, ovl <=3.7 MiB), max open IFiles.

## 5. Real device constraints / unverified
- 1 GB shared eNAND (README SA1); SA1 notes (skill, unverified) say stock Z-Wheel launch copies `mod/<id>/` into a ~128 MB MCP NAND with 30-60 MB free and recommend mif+small .mod there and assets on SD (`fs:/card0/`). If true, SA2's 45 MiB .mod is at risk until bss is not stored, and assets belong in `sd:/sa2/` -> `fs:/card0/sa2/` with a probe order. NOT verified for SA2; real free space unknown.
- BSS 44.7 MiB vs the ~32 MB BREW heap (SA1 notes ~30.5 MiB usable): flag to the build owner; RAM budget for the SA2 port is not proven.
- `movie_scene` .M1V scene movies (16.7 MiB) not wired; JP-voice fallback; intro/loop split gapless; the 4 numbers estimated from bitrate (not re-encoded): 64k/48k BGM, m1v 700k.
- Not done: real tree on the ryzen (re-encoding needs ADX->mp3 for 137 tracks; ZPAK writer verified on 40 SCR files round-trip; `--execute` path with ffmpeg untested).

## README text (install)
Real Zeebo (SD/USB route as SA1):
1. `python3 tools/zeebo/make_dist.py --disc <SONIC2> --build build/zeebo --scenario lite --out dist/sa2 --execute` (needs ffmpeg for BGM; keep `--max-write-mib` default 1100). The tree: `mod/<appid>/sa2g.mod`, `mif/<appid>.mif`, `*.ovl` at root, `sa2_*.pak`, `sonic2/*.mp3`, `sonic2/event_adx_e.afs`, optional `sonic2/movie_zeebo/`.
2. Copy `mod/` and `mif/` to the console's `mod/` and `mif/` (same as SA1), plus the rest of the files into `mod/<appid>/` (or `sd:/sa2/` when the card0 probe lands). Back up first; free space >= total + 10%.
3. Voices JP pack: `--voices en,jp` (adds `event_adx.afs`, 74.3 MiB). Movies: `--movies 1`.
4. Launch from Z-Wheel; first boot logs `TRAP OPEN`/`gdFsOpen MISS` counts (should be 0).
zeebx: `zeebx run` the same tree (package dir = `mod/<appid>/`); saves go to `saves/mod/<appid>/`.
