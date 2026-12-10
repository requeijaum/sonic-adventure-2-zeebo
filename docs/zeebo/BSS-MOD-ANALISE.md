# SA2 .mod bss verdict
Mod header (BREW, 0x48 B): +0x1c rw-base=0x22c740, +0x20 data=0x2e390, +0x24 bss=0x2ac6530 (44.8MiB), +0x40 body=0x2d21200, +0x44 trailer=0x7c.
File layout: [text/rodata/data 0..0x265d88][ZERO bss 0x265d88..0x2d21200][0x7c-byte Thumb trailer][EOF]. elf2mod.exe (closed, wine) pads bss with zeros; SA1 (24.2MB file, 16.5MB bss) and Mania (9.4MB, 6.9MB bss) do the same -> elf2mod ALWAYS stores bss.
Loader zeebx: zeebx-core layout.rs:30-33 MODULE_BSS_SLACK=1MiB; src/loader/mod.rs:126-128 maps file image + 1 MiB zeros; header bss field not read ("until we know how to read its real size").
Test: shrunk.mod (zero run cut, +0x40 patched) -> "invalid access at 0x02d311fc"; orig -> 2000 timer firings. So no shrink possible in zeebx; real HW loader unknown.
