# Reproduce the real Hero story run (SA2 Zeebo, zeebx v0.8.0, ports/zeebo as cwd)
Key names: `0xe036` = AVK_SOFT1 = PDD_DGT_ST (Start); `select`/0xe064 = A; `up` = D-pad up (drives the stick).
Timeline (virtual ms, deterministic):
- 16000 Start  -> skips the boot menu event 350 (without it the title shows only ~37 s later); the title (mode e, title step 0..2) is up at ~17 s
- 19500 Start  -> title: no card -> warning (title step 5 = STEP_CARD_WARNING)
- 22500 A      -> dismisses the warning, save_set_drive(REFUSED), new menu (new menu step 0..2)
- 26000 A      -> Single (story); 29000 A -> Story/Hero => mode c, seq/step 0x100 (FLAG_SEQUENCE=1 HERO, step 0), mode 7/8, event 0 (Hero intro, 29.7 s..351.3 s, nothing pressed)
- 351.3 s      -> seq/step 0x101: GAME_MODE_STAGE 4/5, stage id 0xd (City Escape), stage_mode 0,1,2,7,10(PLAY) at 358.6 s
Command (faithful, no skip; use ZEEBX_GPU=1 for frames, --dump-gl=DIR writes EVERY frame ~0.9 MB: run sub_story2/clean.py DIR beside it):
  T=$(python3 gen_story.py 1500); ZEEBX_GPU=0 timeout 2000 ~/zeebx-bins/zeebx-current run ../../build/zeebo/sa2g.mod --seconds=1500 --frames=400000 --teclas=$T --serial=run.txt
Dev shortcut (documented skip): `gen_story.py END 45 skip` adds Start at 36 s which skips event 0 (stage starts ~40 s).
Dev knobs (files in build/zeebo, absent by default): autopilot13.bin (mkautopilot.py: attract-demo pad replay in a real CE), clear_test.txt (stage_clear(0) at 1200 steps).
Notes: grep "SA2G game mode|seq/step|stage_mode|stage id|stage rings|stage clock|player " run.txt ; tl_pos.py prints the position/speed table.
