#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

export TARGET := HBMenuDeluxe
export TOPDIR := $(CURDIR)

# The default build uses the bundled sources for the N-Card variant.
ifneq ($(strip $(XULUMENU_DIR)),)
override export XULUMENU_DIR := $(abspath $(XULUMENU_DIR))
export TARGET := HBMenuDeluxe-NCard
NATIVE_LOADER := xulu-native-loader
endif

# GMAE_ICON is the image used to create the game icon, leave blank to use default rule
GAME_ICON :=

# specify a directory which contains the nitro filesystem
# this is relative to the Makefile
NITRO_FILES :=

# These set the information text in the nds file
#GAME_TITLE     := My Wonderful Homebrew
#GAME_SUBTITLE1 := built with devkitARM
#GAME_SUBTITLE2 := http://devitpro.org

include $(DEVKITARM)/ds_rules

.PHONY: data bootloader xulu-native-loader checkarm7 clean

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
ifeq ($(strip $(XULUMENU_DIR)),)
.PHONY: standard ncard
all: standard ncard
standard: $(TARGET).nds

# Both variants share data/load.bin. Finish the standard build before
# entering the second build so parallel make cannot race on that file.
ncard: standard
	$(MAKE) XULUMENU_DIR="$(TOPDIR)/vendor/xulumenu" all
else
all: $(TARGET).dsi

$(TARGET).dsi: $(TARGET).nds
	cp $< $@
endif

#---------------------------------------------------------------------------------
checkarm7:
	$(MAKE) -C arm7

#---------------------------------------------------------------------------------
checkarm9:
	$(MAKE) -C arm9

#---------------------------------------------------------------------------------
$(TARGET).nds : $(NITRO_FILES) arm7/$(TARGET).elf arm9/$(TARGET).elf
	@ndstool	-c $@ -7 arm7/$(TARGET).elf -9 arm9/$(TARGET).elf \
	-g HBDX 01 "HBMENU DX" -z 80040407 -u 00030004 -a 00000138 -p 0001 \
	-t banner.bin
	$(_ADDFILES)
ifeq ($(TARGET),HBMenuDeluxe)
	@cp $(TARGET).nds 00000000.app
endif

#	-g HBDX 01 "HBMENU DX" -z 80040407 -u 00030004 -a 00000138 -p 0001 \

data:
	@mkdir -p data

bootloader: data
	$(MAKE) -C bootloader LOADBIN=$(TOPDIR)/data/load.bin

#---------------------------------------------------------------------------------
xulu-native-loader: data
	cp "$(TOPDIR)/vendor/xulumenu/nrio.dldi" "$(TOPDIR)/data/nrio_v2.bin"
	$(MAKE) -C "$(XULUMENU_DIR)/bootloader" LOADBIN="$(TOPDIR)/data/xulu_native.bin"

arm7/$(TARGET).elf: checkarm7
	@test -f "$@"

#---------------------------------------------------------------------------------
arm9/$(TARGET).elf: bootloader $(NATIVE_LOADER)
	$(MAKE) -C arm9

#---------------------------------------------------------------------------------
clean:
	$(MAKE) -C arm9 clean TARGET=HBMenuDeluxe BUILD=build
	$(MAKE) -C arm7 clean TARGET=HBMenuDeluxe BUILD=build
	$(MAKE) -C arm9 clean TARGET=HBMenuDeluxe-NCard BUILD=build-native
	$(MAKE) -C arm7 clean TARGET=HBMenuDeluxe-NCard BUILD=build-native
	$(MAKE) -C bootloader clean
	$(MAKE) -C vendor/xulumenu/bootloader clean
	rm -rf data
	rm -f HBMenuDeluxe.nds HBMenuDeluxe-NCard.nds HBMenuDeluxe-NCard.dsi 00000000.app
