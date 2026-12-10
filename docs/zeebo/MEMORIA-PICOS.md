# SA2 Zeebo .bss high-water (zeebx v0.8.0, no rebuild) — snapshot of build/zeebo at 05:08 (sa2g.mod 47321724 B)
Method: run copy in run/ (mod+mif+elf+ovl copied; sonic2/res/hw hardlinked — symlinked dirs make the game STOP on OTHERPRINT.PRS),
sampler.py reads the emulator's guest RAM via /proc/PID/mem every 10 s wall (found by the mod's bytes), per region = highest non-zero byte
(WRITE high-water, lower bound of use) + number of touched 4K pages. Data: hw_story.jsonl (56 samples), hw_demo.jsonl (81), sampler.py.
Scenarios (virtual): story = recipe sub_story2 (boot->title->menu->Hero event 0 29..351 s->real City Escape stage mode 5 to 700 s); demo = idle title, no keys, 1400 s: attract stages d,15,10,e,9,12 (=13,21,16,14,9,18) x1-2 loops.
Addresses from sa2g.elf (nm). Zero-reads are invisible: untouched != unused if the game only READS zeroed bss.

| region | size | hw title/menu+event0 | hw City Escape | hw attract (6 stages) | touched pages (max) |
|---|---|---|---|---|---|
| zeebo_ram (DC 16MB arena) | 16 MiB | 16.14 MiB (top: stack/sysvars) | 16.14 MiB | 16.14 MiB | **7.2 MiB ev0 / 9.06 MiB CE / 7.2 MiB demo** |
| zeebo_vram | 8 MiB | 3.88 MiB | 3.88 MiB | 3.86 MiB | 3.91 MiB |
| zeebo_sq_ring | 4 MiB | 3.4 MiB | 3.92 MiB | 3.83 MiB | ring (wraps): hw=whole ring, not a live set |
| texbuf (hello.c) | 4 MiB | 1.00 MiB (1,050,496 B) | same | same | 1.03 MiB |
| ta_pos | 1.72 MiB | 0.0 | **1,800,000 B = TA_MAX_VERTS (90000) cap reached** | 0.51 MiB (26514 verts max/frame) | |
| zovl_prog | 3.44 MiB | 1.19 MiB | 3.44 MiB (hw = region end) | 3.44 MiB | |
| zovl_area | 1.88 MiB | 0 | 0.92 MiB | 1.36 MiB | |
| game_stack | 1 MiB | top only | 20 KiB touched (stack grows down from top; depth unmeasured beyond 20 KiB page granularity) | | 20 KiB |
| polygon_pool / sq_owner_* | 0.5 / 1.0 MiB | sq_owner is DEBUG ONLY (0x20000-word file/line arrays) | | | |
zeebo_ram layout (touched 4K runs, KiB offset): ~0-36 untouched except one page at 32K; **36..3072 never written (~3 MiB)**; 3072-~12000 static data/stage data (CE: 3072..4236 + 4236..10244 = ~7.2 MiB contiguous); 10244..12032 gap; 12032..16384 = DC heap (4 MiB, syMallocInit(MEMORY_END-4MiB)) of which only ~1.7-2 MiB touched (13088..14856 + small runs), top pages 16024..16148 = stack/sysvars.
Overlay sizes (image+bss): max stage 3.42 MB (stg34), cart.ovl 3.56 MB (> zovl_prog 3.44 MiB=3,604,480? cart 3,559,472 B fits).

## Recommendations (observed = writes only; sizes are GUESSES to validate on more scenarios)
1. sq_owner_file/line (1 MiB): debug aid, remove/compile out -> **-1.0 MiB**, no risk.
2. texbuf 4 -> 2 MiB (observed 1.00 MiB; one decoded texture at a time, max 512x512 RGBA=1 MiB + padding) -> **-2 MiB** (1.25 MiB would likely do).
3. zeebo_vram 8 -> 5-6 MiB (observed 3.9 MiB; allocator = first-fit over vblock[], failure returns KMSTATUS_NOT_ENOUGH_MEMORY(3) = graceful at the port level, game reaction unverified; only title/menu/CE/6 demos covered, bosses/chao/2P stages not) -> **-2..-3 MiB**.
4. zeebo_sq_ring: keep 4 MiB (CE hit the 90000-vertex cap; one frame stream up to 90000*32 B=2.9 MB). With a cap check could drop to 3 MiB; not proven.
5. zeebo_ram: touched 9.06 MiB max; never-written 3 MiB hole at the bottom -> bias ZA() by -0x300000 and shrink array to 13 MiB (**-3 MiB**, needs ZA()/asm/symbol changes; reads below 3 MiB of zero bss would wrap/crash: unverified). Going to ~10-11 MiB would also need moving the 4 MiB DC heap/ top vars (touched <=2 MiB) = heap 4->3 MiB + compaction: invasive.
Totals: 44.8 MiB now; items 1-3 (low-risk) -> ~38.8-39.8 MiB; + ram bias -> ~35.8-36.8; + zeebo heap 4->3 -> ~35. A ~30 MB image is NOT reachable without restructuring the ram arena (hardcoded ZA addresses) — overlay regions (3.44+1.88 MiB) are required (cart 3.56 MB). Real-HW question (is bss counted in the 30-32 MB heap, and does it need to be resident) is open; file is 47.3 MB regardless since elf2mod stores zeros.

## Exhaustion behaviour (code reading, not forced)
- zeebo_ram: no allocator for the arena itself; ZA(a)=&zeebo_ram[a&0xFFFFFF] wraps silently -> out-of-range = silent corruption, not a clean error. Heap = SDK syMalloc (closed/translated); NULL on exhaustion presumably (callers like mission_message.c/card.c check NULL) — not tested.
- Overlay loader program_loader_zeebo.c: reads image into zovl_prog/zovl_area with NO size check against the region -> an oversize ovl overwrites the neighbouring bss silently.
- vram: graceful error code (above). Missing file -> SA2G STOP (hard stop, port_stop).
