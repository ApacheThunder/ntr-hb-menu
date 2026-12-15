#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

include $(DEVKITARM)/ds_rules
include $(TOPDIR)/ncard.mk

#---------------------------------------------------------------------------------
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# INCLUDES is a list of directories containing extra header files
# DATA is a list of directories containing binary files embedded using bin2o
# GRAPHICS is a list of directories containing image files to be converted with grit
# all directories are relative to this makefile
#---------------------------------------------------------------------------------
BUILD		:= $(if $(XULUMENU_DIR),build-native,build)
SOURCES		:= source include
INCLUDES	:= include
DATA		:= ../data
GRAPHICS	:= gfx
MUSIC		:=  audio

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH	:=	-mthumb -mthumb-interwork

CFLAGS	:=	-g -Wall -O2 \
		-ffunction-sections -fdata-sections \
 		-march=armv5te -mtune=arm946e-s -fomit-frame-pointer\
		-ffast-math \
		$(ARCH)

CFLAGS	+=	$(INCLUDE) -DARM9
ASFLAGS  := -g $(ARCH) $(INCLUDE)
LDFLAGS   = -specs=dsi_arm9.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
# LDFLAGS   = -specs=../ds_arm9_hi.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

#---------------------------------------------------------------------------------
# any extra libraries we wish to link with the project
#---------------------------------------------------------------------------------
LIBS := -lfat -lmm9 -lnds9

#---------------------------------------------------------------------------------
# list of directories containing libraries, this must be the top level containing
# include and lib
#---------------------------------------------------------------------------------
LIBDIRS := $(LIBNDS) $(PORTLIBS)

ifneq ($(strip $(XULUMENU_DIR)),)
CFLAGS += -DXULU_NATIVE_LAUNCH -DXULU_STANDALONE_TWL -I$(XULUMENU_DIR)/arm9/source -I$(XULUMENU_DIR)/common
LDFLAGS = -specs=ds_arm9.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map) -Wl,-T,../ncard-stack.ld
export XULU_ARM9 := $(XULUMENU_DIR)/arm9
export XULU_CORE := twl-launch.o twl-modcrypt.o twl-jump.o retail-header.o
export XULU_RETAIL := ncard/launch.o ncard/launch-check.o ncard/retail-slot.o ncard/rom-map.o \
                     ncard/save-files.o ncard/save-record.o ncard/save-session.o \
                     ncard/save-stripe.o ncard/save-transport.o ncard/save-type.o
endif
CXXFLAGS := $(CFLAGS) -fno-rtti -fno-exceptions

#---------------------------------------------------------------------------------
# no real need to edit anything past this point unless you need to add additional
# rules for different file extensions
#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export ARM9ELF := $(CURDIR)/$(TARGET).elf

export AUDIOFILES	:=	$(foreach dir,$(notdir $(wildcard $(MUSIC)/*.*)),$(CURDIR)/$(MUSIC)/$(dir))

export VPATH := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))\
                $(foreach dir,$(DATA),$(CURDIR)/$(dir))\
                $(foreach dir,$(GRAPHICS),$(CURDIR)/$(dir)) $(addsuffix /source,$(XULU_ARM9))

export DEPSDIR := $(CURDIR)/$(BUILD)

CFILES   := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES   := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
PNGFILES := $(foreach dir,$(GRAPHICS),$(notdir $(wildcard $(dir)/*.png)))
BINFILES := load.bin $(if $(XULUMENU_DIR),xulu_native.bin nrio_v2.bin) soundbank.bin

ifneq ($(strip $(XULUMENU_DIR)),)
export XULU_NRIO := $(patsubst $(XULU_ARM9)/nrio-driver/%.c,nrio/%.o,\
    $(wildcard $(XULU_ARM9)/nrio-driver/card/*.c $(XULU_ARM9)/nrio-driver/dldi/*.c \
               $(XULU_ARM9)/nrio-driver/ftl/*.c $(XULU_ARM9)/nrio-driver/nand/*.c))
endif

#---------------------------------------------------------------------------------
# use CXX for linking C++ projects, CC for standard C
#---------------------------------------------------------------------------------
ifeq ($(strip $(CPPFILES)),)
#---------------------------------------------------------------------------------
  export LD := $(CC)
#---------------------------------------------------------------------------------
else
#---------------------------------------------------------------------------------
  export LD := $(CXX)
#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------

export OFILES_BIN   :=	$(addsuffix .o,$(BINFILES))

export OFILES_SOURCES := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)

export OFILES := $(PNGFILES:.png=.o) $(OFILES_BIN) $(OFILES_SOURCES) $(XULU_CORE) $(XULU_RETAIL) $(XULU_NRIO) $(XULU_SLOT)

export HFILES := $(PNGFILES:.png=.h) $(addsuffix .h,$(subst .,_,$(BINFILES)))

export INCLUDE  := $(foreach dir,$(INCLUDES),-iquote $(CURDIR)/$(dir))\
                   $(foreach dir,$(LIBDIRS),-I$(dir)/include)\
                   -I$(CURDIR)/$(BUILD)
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

.PHONY: $(BUILD) clean

#---------------------------------------------------------------------------------
$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).elf


#---------------------------------------------------------------------------------
else

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
.DEFAULT_GOAL := $(ARM9ELF)

$(OFILES_SOURCES): $(HFILES)
audio.o: soundbank.h
soundbank.h: soundbank.bin
ifneq ($(strip $(XULUMENU_DIR)),)
# Match the standalone build's stack usage and Slot-1 polling loops.
$(XULU_CORE) $(XULU_RETAIL) $(XULU_NRIO) $(XULU_SLOT): private CFLAGS += -Os
ncard-native.o: xulu_native_bin.h
ncard/%.o: $(XULU_ARM9)/source/native/%.c
	@mkdir -p "$(@D)"
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

nrio/%.o: $(XULU_ARM9)/nrio-driver/%.c
	@mkdir -p "$(@D)"
	$(CC) $(CFLAGS) -ffreestanding -MMD -MP -c $< -o $@

-include $(XULU_RETAIL:.o=.d) $(XULU_NRIO:.o=.d)
endif

$(ARM9ELF) : $(OFILES) $(if $(XULUMENU_DIR),../ncard-stack.ld)
	@echo linking $(notdir $@)
	@$(LD)  $(LDFLAGS) $(OFILES) $(LIBPATHS) $(LIBS) -o $@


#---------------------------------------------------------------------------------
# rule to build soundbank from music files
#---------------------------------------------------------------------------------
soundbank.bin : $(AUDIOFILES)
#---------------------------------------------------------------------------------
	@mmutil $^ -d -osoundbank.bin -hsoundbank.h


#---------------------------------------------------------------------------------
%.bin.o %_bin.h : %.bin
#---------------------------------------------------------------------------------
	@echo $(notdir $<)
	@$(bin2o)

#---------------------------------------------------------------------------------
# This rule creates assembly source files using grit
# grit takes an image file and a .grit describing how the file is to be processed
# add additional rules like this for each image extension
# you use in the graphics folders
#---------------------------------------------------------------------------------
%.s %.h: %.png %.grit
#---------------------------------------------------------------------------------
	grit $< -fts -o$*

-include $(DEPSDIR)/*.d

#---------------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------------
