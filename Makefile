# ps2-psx-router - build with the ps2dev toolchain (see build.ps1 / build.sh)

EE_BIN          = build/router-unpacked.elf
EE_BIN_PACKED   = build/router.elf
EE_OBJS_DIR     = build/obj/

VERSION        ?= $(shell git describe --tags --always --dirty 2>/dev/null || echo dev)
MMCEMAN_URL    ?= https://github.com/ps2-mmce/mmceman/releases/download/latest/mmceman.irx

SDK_IRX         = sio2man mcman mcserv iomanX fileXio
EXTRA_IRX       = mmceman
IRX_OBJS        = $(addprefix $(EE_OBJS_DIR),$(addsuffix _irx.o,$(SDK_IRX) $(EXTRA_IRX)))

EE_OBJS         = $(EE_OBJS_DIR)main.o $(IRX_OBJS)
EE_INCS        += -Isrc
EE_CFLAGS      += -Os -fdata-sections -ffunction-sections -DROUTER_VERSION=\"$(VERSION)\"
EE_LDFLAGS     += -Wl,--gc-sections -s
EE_LIBS        += -lelf-loader-nocolour -lfileXio -lpatches -ldebug

all: $(EE_BIN_PACKED)

$(EE_BIN_PACKED): $(EE_BIN)
	ps2-packer $< $@ > /dev/null
	@echo "Built $@ ($(VERSION))"

$(EE_OBJS_DIR):
	mkdir -p $@

$(EE_OBJS_DIR)main.o: src/main.c | $(EE_OBJS_DIR)
	$(EE_CC) $(EE_CFLAGS) $(EE_INCS) -c $< -o $@

# IRX from the PS2SDK
$(EE_OBJS_DIR)%_irx.c: | $(EE_OBJS_DIR)
	bin2c $(PS2SDK)/iop/irx/$*.irx $@ $*_irx

# MMCEMAN is not part of the PS2SDK: fetched from github.com/ps2-mmce/mmceman (MIT)
$(EE_OBJS_DIR)mmceman.irx: | $(EE_OBJS_DIR)
	wget -q -O $@ $(MMCEMAN_URL) || curl -sSLf -o $@ $(MMCEMAN_URL)

$(EE_OBJS_DIR)mmceman_irx.c: $(EE_OBJS_DIR)mmceman.irx
	bin2c $< $@ mmceman_irx

$(EE_OBJS_DIR)%_irx.o: $(EE_OBJS_DIR)%_irx.c
	$(EE_CC) $(EE_CFLAGS) -c $< -o $@

clean:
	rm -rf build

.PHONY: all clean

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
