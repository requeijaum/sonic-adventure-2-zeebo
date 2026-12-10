# SA2 port, Z1: the bring-up applet (ports/zeebo/hello). Same pipeline as the SA1 port:
# arm-none-eabi-gcc -> ld (elf2mod.x) -> elf2mod.exe under wine -> .mod, run on zeebx.
#
#   make            build/zeebo/sa2z.mod + sa2z.mif
#   make run        zeebx run, 12 s, the game log grepped for SA2Z lines
#   make novfp      no VFP instruction in the objects
#   make limpar
ROOT    := $(abspath $(CURDIR)/../..)
-include $(CURDIR)/local.mk
VENDOR  ?= $(abspath $(ROOT)/../zeebo_demoscene/vendor)
BUILD   := $(ROOT)/build/zeebo
SRC     := $(CURDIR)
CC      := arm-none-eabi-gcc
LD      := arm-none-eabi-ld
OBJDUMP := arm-none-eabi-objdump
APP     := sa2z

GEN_DIR  := $(VENDOR)/zeebo/samples/samples/conftest_source/conftest
LDSCRIPT := $(VENDOR)/toolset/bin/elf2mod/src/gnu/elf2mod.x
ELF2MOD  := $(VENDOR)/toolset/bin/elf2mod.exe

ARCH := -march=armv6 -mcpu=arm1136j-s -mfloat-abi=soft -mapcs-frame -mno-thumb-interwork
COMMON := -c -Os -fno-builtin -ffreestanding -nostdinc -fno-common -ffunction-sections \
          -fno-unwind-tables -fno-asynchronous-unwind-tables $(ARCH) -Wall -Wno-unused-function \
          -ffile-prefix-map=$(ROOT)=. -ffile-prefix-map=$(VENDOR)=vendor \
          -I$(shell $(CC) -print-file-name=include)
# BREW's applet files: the SDK's headers
BREW := $(COMMON) -DDYNAMIC_APP -DBREW_STATIC_APP -DAEE_SIMULATOR=0 -D'__declspec(x)=' \
        -I$(SRC)/hello -I$(SRC)/platform -I$(VENDOR)/shadow40/inc -I$(VENDOR)/inc -I$(VENDOR)/brew40/sdk/inc \
        -I$(VENDOR)/brew40/sdk/inc/gles/gles_1_1
# the tree's own sources (ported code): the tree's headers, none of BREW's
TREE := $(COMMON) -DNONMATCHING -DZEEBO -DNDEBUG -I$(SRC)/include -isystem $(ROOT)/tools/sh4zam/include -include $(SRC)/include/zeebo_prelude.h \
       -I$(ROOT)/sdk/include -I$(ROOT)/src

OBJS := $(BUILD)/hello.o $(BUILD)/selftest.o $(BUILD)/prs_zeebo.o $(BUILD)/setjmp_zeebo.o $(BUILD)/softfloat_arm.o $(BUILD)/vmsasm_zeebo.o $(BUILD)/fiber_zeebo_s.o $(BUILD)/fiber_zeebo.o $(BUILD)/sg_syfb.o $(BUILD)/memset.o $(BUILD)/memcpy.o $(BUILD)/zfile_zeebo.o $(BUILD)/zaudio_zeebo.o $(BUILD)/zeebo_egl.o $(BUILD)/sdk-egl-1x.o $(BUILD)/sdk-gles-1x.o $(BUILD)/sdk-gles-ext.o $(BUILD)/AEEModGen.o $(BUILD)/AEEAppGen.o

LIBGCC := $(dir $(shell $(CC) $(ARCH) -print-libgcc-file-name))
LDLIBS := -L$(LIBGCC) -lgcc
TARGET := $(BUILD)/$(APP).mod
MIF    := $(BUILD)/$(APP).mif

.SECONDARY:
.DEFAULT_GOAL := tudo
.PHONY: tudo run novfp limpar game
tudo: $(TARGET) $(MIF)

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/hello.o: $(SRC)/hello/hello.c | $(BUILD)
	@echo "  CC   hello.c"
	@$(CC) $(BREW) -o $@ $<
$(BUILD)/selftest.o: $(SRC)/hello/selftest.c $(SRC)/hello/selftest_data.h | $(BUILD)
	@echo "  CC   selftest.c"
	@$(CC) $(COMMON) -I$(SRC)/hello -o $@ $<
$(BUILD)/prs_zeebo.o: $(SRC)/src/prs_zeebo.c | $(BUILD)
	@echo "  CC   prs_zeebo.c"
	@$(CC) $(TREE) -o $@ $<
$(BUILD)/setjmp_zeebo.o: $(SRC)/src/setjmp_zeebo.S | $(BUILD)
	@echo "  AS   setjmp_zeebo.S"
	@$(CC) $(ARCH) -c -o $@ $<
$(BUILD)/softfloat_arm.o: $(SRC)/src/softfloat_arm.S | $(BUILD)
	@echo "  AS   softfloat_arm.S"
	@$(CC) $(ARCH) -c -o $@ $<
$(BUILD)/fiber_zeebo_s.o: $(SRC)/src/fiber_zeebo.S | $(BUILD)
	@echo "  AS   fiber_zeebo.S"
	@$(CC) $(ARCH) -c -o $@ $<
$(BUILD)/fiber_zeebo.o: $(SRC)/src/fiber_zeebo.c | $(BUILD)
	@echo "  CC   fiber_zeebo.c"
	@$(CC) $(TREE) -o $@ $<
$(BUILD)/sg_syfb.o: $(ROOT)/sdk/shinobi/sg_syfb.c | $(BUILD)
	@echo "  CC   sg_syfb.c"
	@$(CC) $(TREE) -o $@ $<
$(BUILD)/zfile_zeebo.o: $(SRC)/platform/zfile_zeebo.c | $(BUILD)
	@echo "  CC   zfile_zeebo.c"
	@$(CC) $(BREW) -I$(SRC)/include -o $@ $<
$(BUILD)/memset.o: $(ROOT)/sdk/runtime/memset.c | $(BUILD)
	@echo "  CC   memset.c"
	@$(CC) $(TREE) -o $@ $<
$(BUILD)/memcpy.o: $(ROOT)/sdk/runtime/memcpy.c | $(BUILD)
	@echo "  CC   memcpy.c"
	@$(CC) $(TREE) -o $@ $<
$(BUILD)/vmsasm_zeebo.o: $(SRC)/src/vmsasm_zeebo.c | $(BUILD)
	@echo "  CC   vmsasm_zeebo.c"
	@$(CC) $(TREE) -o $@ $<
$(BUILD)/zaudio_zeebo.o: $(SRC)/platform/zaudio_zeebo.c | $(BUILD)
	@echo "  CC   zaudio_zeebo.c"
	@$(CC) $(BREW) -I$(SRC)/include -o $@ $<
$(BUILD)/zmovie_plat.o: $(SRC)/platform/zmovie_plat.c $(SRC)/platform/pl_mpeg.h | $(BUILD)
	@echo "  CC   zmovie_plat.c"
	@$(CC) $(BREW) -O2 -I$(SRC)/platform/zplm_shim -I$(SRC)/include -o $@ $<
$(BUILD)/zeebo_egl.o: $(SRC)/platform/zeebo_egl.c | $(BUILD)
	@echo "  CC   zeebo_egl.c"
	@$(CC) $(BREW) -I$(SRC)/platform -o $@ $<
$(BUILD)/sdk-egl-1x.o: $(VENDOR)/sdk40/src/EGL_1x.c | $(BUILD)
	@echo "  CC   EGL_1x.c (SDK)"
	@$(CC) $(BREW) -o $@ $<
$(BUILD)/sdk-gles-1x.o: $(VENDOR)/sdk40/src/GLES_1x.c | $(BUILD)
	@echo "  CC   GLES_1x.c (SDK)"
	@$(CC) $(BREW) -o $@ $<
$(BUILD)/sdk-gles-ext.o: $(VENDOR)/sdk40/src/GLES_ext.c | $(BUILD)
	@echo "  CC   GLES_ext.c (SDK)"
	@$(CC) $(BREW) -o $@ $<
$(BUILD)/AEEModGen.o: $(GEN_DIR)/AEEModGen.c | $(BUILD)
	@echo "  CC   AEEModGen.c (SDK)"
	@$(CC) $(BREW) -o $@ $<
$(BUILD)/AEEAppGen.o: $(GEN_DIR)/AEEAppGen.c | $(BUILD)
	@echo "  CC   AEEAppGen.c (SDK)"
	@$(CC) $(BREW) -o $@ $<

$(BUILD)/$(APP).elf: $(OBJS) $(LDSCRIPT)
	@echo "  LD   $@"
	@$(LD) --emit-relocs -T $(LDSCRIPT) -o $@ $(OBJS) $(LDLIBS)

$(TARGET): $(BUILD)/$(APP).elf $(ELF2MOD)
	@echo "  MOD  $@"
	@WINEDEBUG=-all wine $(ELF2MOD) -output $@ $<

$(MIF): $(SRC)/tools/gen_mif.py | $(BUILD)
	@python3 $(SRC)/tools/gen_mif.py $@ 0x0BE07101

run: $(TARGET) $(MIF)
	@ZEEBX_GPU=0 zeebx run $(TARGET) --seconds=12 2>&1 | grep -E "SA2Z|erro|fault|panic" || true

novfp: $(OBJS)
	@n=$$($(OBJDUMP) -d $(OBJS) | grep -cE "[[:space:]](vldr|vstr|vmov|vadd|vsub|vmul|vdiv|vcvt|vcmp|vsqrt|vpush|vpop|vmrs|vmsr)[[:space:]]"); \
	echo "VFP instructions: $$n"; test $$n -eq 0

limpar:
	@rm -rf $(BUILD)

# ---- the applet that carries the resident program (the game's C, built by tools/zeebo/arm_census.py with SA2_OBJ=build/zeebo/res)
#   SA2_OBJ=build/zeebo/res SA2_OPT="-O2 ..." python3 tools/zeebo/arm_census.py ...; python3 tools/zeebo/link_census.py build/zeebo/res
#   make game          build/zeebo/sa2g.mod
RES        := $(BUILD)/res
APPLET_O   := $(addprefix $(BUILD)/,hello.o selftest.o zfile_zeebo.o zaudio_zeebo.o zmovie_plat.o zeebo_egl.o sdk-egl-1x.o sdk-gles-1x.o sdk-gles-ext.o AEEModGen.o AEEAppGen.o game_entry.o)
GAME_O     := $(APPLET_O) $(shell cat $(RES)/resident_objs.txt 2>/dev/null)
# what the programs take from the resident (kept against --gc-sections) and the sizes of their regions: tools/zeebo/link_programs.py
ZOVL_U     := $(addprefix -u ,$(shell cat $(BUILD)/progs/needed_symbols.txt 2>/dev/null))
ZOVL_DEFS  := $(addprefix --defsym ,$(shell cat $(BUILD)/progs/regions.txt 2>/dev/null))
$(BUILD)/game_entry.o: $(SRC)/hello/game_entry.c | $(BUILD)
	@echo "  CC   game_entry.c"
	@$(CC) $(BREW) -o $@ $<
$(BUILD)/sa2g.elf: $(GAME_O) $(SRC)/elf2mod_sa2.x
	@echo "  LD   $@"
	@$(LD) --emit-relocs --gc-sections -u AEEMod_Load -u AEEClsCreateInstance $(ZOVL_U) $(ZOVL_DEFS) -T $(SRC)/elf2mod_sa2.x -o $@ $(GAME_O) $(LDLIBS)
$(BUILD)/sa2g.mod: $(BUILD)/sa2g.elf $(ELF2MOD)
	@echo "  MOD  $@"
	@WINEDEBUG=-all wine $(ELF2MOD) -output $@ $<
# the overlay images are tied to the resident's addresses: they are made again with every resident, and put beside the module
# (the game opens them by name like disc files)
.PHONY: ovl
ovl: $(BUILD)/sa2g.elf
	python3 $(ROOT)/tools/zeebo/gen_ovl.py $(BUILD)/sa2g.elf $(BUILD)/progs $(BUILD)/ovl | tail -1
	for f in $(BUILD)/ovl/*.ovl; do ln -f $$f $(BUILD)/$$(basename $$f); done

game: $(BUILD)/sa2g.mod ovl
