# MMBN4 disassembly — build and byte-compare against the original ROM.
#
#   make                 # VERSION=rs (US Red Sun, B4WE)
#   make VERSION=bm      # US Blue Moon (B4BE) — enabled at DC-4
#   make compare         # build + SHA-1 check (must match)
#   make clean
#
# Runs in WSL (Ubuntu): needs binutils-arm-none-eabi, make, sha1sum.
# ROM bytes are only read from ../roms/ at build time (never committed).

VERSION ?= rs

ifeq ($(VERSION),rs)
  BASEROM  := ../roms/bn4_rs_us.gba
  SHA1     := a97e96a7da03abd70f7953328e511b9fa29179f1
else ifeq ($(VERSION),bm)
  BASEROM  := ../roms/bn4_bm_us.gba
  SHA1     := 5e017c803ddc768efb8010314b46bc17e9757f71
else
  $(error VERSION must be rs or bm)
endif

PREFIX  := arm-none-eabi-
AS      := $(PREFIX)as
LD      := $(PREFIX)ld
OBJCOPY := $(PREFIX)objcopy

BUILD   := build/$(VERSION)
ROM     := $(BUILD)/bn4_$(VERSION).gba
ELF     := $(BUILD)/bn4_$(VERSION).elf
OBJ     := $(BUILD)/rom.o
SRC     := $(BUILD)/rom.s

ASFLAGS := -mcpu=arm7tdmi -mthumb-interwork -I $(BUILD) -I $(BUILD)/assets -I include -I . \
           --defsym VERSION_RS=$(if $(filter rs,$(VERSION)),1,0) \
           --defsym VERSION_BM=$(if $(filter bm,$(VERSION)),1,0)

.PHONY: all compare modern-check modern-lib modern-test clean
all: $(ROM)

# RT-1: the splitter and the C helper are the Rust tool tools/rust/mmbn-split, byte-identical to
# tools/split.py and tools/c_to_inc.py (docs/tests/rust-port-rt1.md), which stay as the
# references. MMBN_PY_TOOLS=1 runs the Python tools. With cargo, make (re)builds the binary when
# it is missing or older than its sources; without cargo, an up-to-date binary is used if there
# is one, and Python otherwise.
CARGO         := $(shell command -v cargo 2>/dev/null)
RS_SPLIT      := tools/rust/target/release/mmbn-split
RS_SPLIT_SRCS := tools/rust/Cargo.toml tools/rust/mmbn-split/Cargo.toml \
                 $(wildcard tools/rust/mmbn-split/src/*.rs)
RS_ASSETS      := tools/rust/target/release/mmbn-assets
RS_ASSETS_SRCS := tools/rust/Cargo.toml tools/rust/mmbn-assets/Cargo.toml \
                  $(wildcard tools/rust/mmbn-assets/src/*.rs)

USE_RS :=
ifeq ($(MMBN_PY_TOOLS),)
  ifneq ($(CARGO),)
    USE_RS := 1
  else ifneq ($(wildcard $(RS_SPLIT)),)
    ifeq ($(shell find $(RS_SPLIT_SRCS) -newer $(RS_SPLIT)),)
      USE_RS := 1
    endif
  endif
endif

ifeq ($(USE_RS),1)
  SPLIT      := $(RS_SPLIT)
  SPLIT_DEPS := $(RS_SPLIT)
  C2INC      := $(RS_SPLIT) c-to-inc
  C2INC_DEPS := $(RS_SPLIT)
else
  SPLIT      := python3 tools/split.py
  SPLIT_DEPS := tools/split.py tools/merge_bm.py
  C2INC      := python3 tools/c_to_inc.py
  C2INC_DEPS := tools/c_to_inc.py
endif

# The test inside the recipe keeps `make -B` from calling cargo when nothing changed.
ifneq ($(CARGO),)
$(RS_SPLIT): $(RS_SPLIT_SRCS)
	@if [ ! -x $@ ] || [ -n "$$(find $(RS_SPLIT_SRCS) -newer $@)" ]; then \
	  echo "cargo build --release -p mmbn-split"; \
	  (cd tools/rust && $(CARGO) build --release -p mmbn-split) && touch $@; \
	fi

$(RS_ASSETS): $(RS_ASSETS_SRCS)
	@if [ ! -x $@ ] || [ -n "$$(find $(RS_ASSETS_SRCS) -newer $@)" ]; then \
	  echo "cargo build --release -p mmbn-assets"; \
	  (cd tools/rust && $(CARGO) build --release -p mmbn-assets) && touch $@; \
	fi
endif

$(BUILD)/assets/.extracted: $(BUILD)/baserom.gba assets/manifest.toml $(RS_ASSETS)
	@mkdir -p $(BUILD)/assets
	$(RS_ASSETS) extract $(BUILD)/baserom.gba assets/manifest.toml $(BUILD)/assets --version $(VERSION)
	@touch $@

# baserom.gba inside the build dir, so .incbin "baserom.gba" finds it via -I.
$(BUILD)/baserom.gba: $(BASEROM)
	@mkdir -p $(BUILD)
	@echo "$(SHA1)  $<" | sha1sum -c --quiet - || (echo "baserom $< has the wrong SHA-1"; exit 1)
	ln -sf ../../../roms/$(notdir $<) $@

# The splitter writes a version-addressed ROM source and its external-symbol
# table. Both versions assemble the shared source in asm/ (DC-4); version
# differences are .if VERSION_BM blocks. A freshly regenerated, not yet merged
# asm/bm/<seg>.s is picked up too (see tools/split.py and tools/merge_bm.py).
$(SRC): config/segments_$(VERSION).toml symbols/functions_$(VERSION).txt symbols/names.txt \
        symbols/datarefs_$(VERSION).txt symbols/datashift_rs_bm.txt \
        $(wildcard asm/*.s) $(wildcard asm/$(VERSION)/*.s) $(wildcard data/*.s) \
        $(wildcard include/*.inc) $(SPLIT_DEPS)
	@mkdir -p $(BUILD)
	$(SPLIT) $(VERSION)

$(BUILD)/externs.inc: $(SRC)
	@test -f $@

C_SRCS  := $(wildcard src/*.c)
C_INCS  := $(patsubst src/%.c,$(BUILD)/c/%.s,$(C_SRCS))

$(BUILD)/c/m4a_api.s: src/m4a_api.c $(C2INC_DEPS)
	@mkdir -p $(BUILD)/c
	$(C2INC) --old-agbcc $< $@

$(BUILD)/c/m4a_body.s: src/m4a_body.c $(C2INC_DEPS)
	@mkdir -p $(BUILD)/c
	$(C2INC) --old-agbcc $< $@

$(BUILD)/c/m4a_cgb.s: src/m4a_cgb.c $(C2INC_DEPS)
	@mkdir -p $(BUILD)/c
	$(C2INC) --old-agbcc $< $@

$(BUILD)/c/m4a_ctrl.s: src/m4a_ctrl.c $(C2INC_DEPS)
	@mkdir -p $(BUILD)/c
	$(C2INC) --old-agbcc $< $@

$(BUILD)/c/m4a_lfo.s: src/m4a_lfo.c $(C2INC_DEPS)
	@mkdir -p $(BUILD)/c
	$(C2INC) --old-agbcc $< $@

$(BUILD)/c/m4a_start.s: src/m4a_start.c $(C2INC_DEPS)
	@mkdir -p $(BUILD)/c
	$(C2INC) --old-agbcc $< $@

$(BUILD)/c/m4a_xwave.s: src/m4a_xwave.c $(C2INC_DEPS)
	@mkdir -p $(BUILD)/c
	$(C2INC) --old-agbcc $< $@

$(BUILD)/c/m4a_%.s: src/m4a_%.c $(C2INC_DEPS)
	@mkdir -p $(BUILD)/c
	$(C2INC) --agbcc $< $@

$(BUILD)/c/agb_%.s: src/agb_%.c $(C2INC_DEPS)
	@mkdir -p $(BUILD)/c
	$(C2INC) --agbcc --O1 $< $@

$(BUILD)/c/%.s: src/%.c $(C2INC_DEPS)
	@mkdir -p $(BUILD)/c
	$(C2INC) $< $@

$(OBJ): $(SRC) $(BUILD)/externs.inc $(BUILD)/baserom.gba $(BUILD)/assets/.extracted $(C_INCS)
	$(AS) $(ASFLAGS) -o $@ $(SRC)

$(ELF): $(OBJ) ld_script.ld
	$(LD) -T ld_script.ld -Map $(BUILD)/bn4_$(VERSION).map -o $@ $(OBJ)

$(ROM): $(ELF)
	$(OBJCOPY) -O binary $< $@

compare: $(ROM)
	@echo "$(SHA1)  $(ROM)" | sha1sum -c -

MODERN_SRCS := $(wildcard src/modern/*.c)
modern-check: $(MODERN_SRCS)
	@mkdir -p build/modern
	@for f in $(MODERN_SRCS); do \
	  $(PREFIX)gcc -mcpu=arm7tdmi -mthumb -O2 -Wall -Wextra -Werror -I include -c $$f -o build/modern/$$(basename $$f .c).o || exit 1; \
	done
	@echo "modern-check: OK ($(words $(MODERN_SRCS)) files)"

MODERN_HOST_OBJS := $(patsubst src/modern/%.c,build/modern/host_%.o,$(MODERN_SRCS))
MODERN_LIB := build/modern/libmmbn4_modern.a

build/modern/host_%.o: src/modern/%.c
	@mkdir -p build/modern
	gcc -O2 -Wall -Wextra -Werror -I include -c $< -o $@

$(MODERN_LIB): $(MODERN_HOST_OBJS)
	ar rcs $@ $(MODERN_HOST_OBJS)

modern-lib: $(MODERN_LIB) include/modern_api.h
	gcc -O2 -Wall -Wextra -Werror -I include -fsyntax-only -x c include/modern_api.h
	g++ -O2 -Wall -Wextra -Werror -I include -fsyntax-only -x c++ include/modern_api.h
	@echo "modern-lib: OK ($(MODERN_LIB), $(words $(MODERN_SRCS)) modules)"

modern-test: $(MODERN_LIB) tests/test_modern.c
	gcc -O2 -Wall -Wextra -Werror -I include tests/test_modern.c $(MODERN_LIB) -o build/modern/test_modern
	./build/modern/test_modern

clean:
	rm -rf build
