# SPDX-License-Identifier: MIT
#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------
ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>devkitPro)
endif

include $(DEVKITPRO)/libounce/switch2_rules

#---------------------------------------------------------------------------------
TARGET		:=	allnrostore
BUILD		:=	build
SOURCES		:=	source source/usbmtp
DATA		:=	assets
INCLUDES	:=	include
APP_TITLE	:=	AllNROStore
APP_AUTHOR	:=	theeteempire
APP_VERSION	:=	6.2.0-beta.12

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH	:=	$(SWITCH2_CPU) -mtp=soft -fPIE
ORBIT_GPU ?= 0
GPU_FLAGS := $(if $(filter 1,$(ORBIT_GPU)),-DORBIT_GPU,)
GPU_LIBS := $(if $(filter 1,$(ORBIT_GPU)),-lEGL,)
ENGINE_DEFINE = $(if $(filter orbit_engine.bin.o,$(OFILES_BIN)),-DORBIT_ENGINE_EMBEDDED,)
LD	:=	$(PREFIX)gcc

CFLAGS	:=	-Wall -Wextra -O2 -std=gnu11 \
			$(ARCH) $(DEFINES) -D_GNU_SOURCE
CFLAGS	+=	$(INCLUDE) -D__SWITCH__ -D__SWITCH2__ -DNS2USB_BUFFER_MIB=4 -DNS2USB_RX_MIB=8 -DAPP_VERSION=\"$(APP_VERSION)\"

ASFLAGS	:=	-g $(ARCH)
LDFLAGS	=	-specs=$(DEVKITPRO)/libounce/switch.specs $(ARCH) -Wl,--gc-sections -Wl,-Map,$(notdir $*.map)

LIBS	:=	-lminizip -lz -llzma -lounce_core -lm
CFLAGS += -I$(DEVKITPRO)/portlibs/switch2/include

#---------------------------------------------------------------------------------
# list of directories containing libraries, this must be the top level containing
# include and lib
#---------------------------------------------------------------------------------
LIBDIRS	:=	$(LIBNX) $(PORTLIBS)

#---------------------------------------------------------------------------------
# no real need to edit anything past this point unless you need to add additional
# rules for different file extensions
#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(TARGET)
export TOPDIR	:=	$(CURDIR)

export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
			$(foreach dir,$(DATA),$(CURDIR)/$(dir))

export DEPSDIR	:=	$(CURDIR)/$(BUILD)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

export OFILES_BIN	:=	$(addsuffix .o,$(BINFILES))
export OFILES_SRC	:=	$(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export OFILES	:=	$(OFILES_BIN) $(OFILES_SRC)
export HFILES	:=	$(addsuffix .h,$(subst .,_,$(BINFILES)))

export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
			$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
			-I$(CURDIR)/$(BUILD)

export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

.PHONY: $(BUILD) clean all

#---------------------------------------------------------------------------------
all: $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).nro $(TARGET).nacp $(TARGET).elf

#---------------------------------------------------------------------------------
else
.PHONY:	all

DEPENDS	:=	$(OFILES:.o=.d)

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
all	:	$(OUTPUT).nro

$(OUTPUT).nro	:	$(OUTPUT).elf $(OUTPUT).nacp
	@elf2nro $< $@ --nacp=$(OUTPUT).nacp --icon=$(TOPDIR)/icon.jpg

$(OUTPUT).elf	:	$(wildcard $(TOPDIR)/source/*.c) $(wildcard $(TOPDIR)/source/usbmtp/*.c) $(wildcard $(TOPDIR)/source/*.inc $(TOPDIR)/source/*.h $(TOPDIR)/source/usbmtp/*.h) $(OFILES_BIN)
	$(PREFIX)gcc $(ARCH) $(ENGINE_DEFINE) $(GPU_FLAGS) -std=gnu11 -O2 -Wall -Wextra -DNS2USB_BUFFER_MIB=4 -DNS2USB_RX_MIB=8 -D__SWITCH__ -D__SWITCH2__ -D_GNU_SOURCE -DAPP_VERSION=\"$(APP_VERSION)\" -I$(DEVKITPRO)/libounce/include -I$(DEVKITPRO)/portlibs/switch2/include -I$(PORTLIBS)/include -I$(TOPDIR)/include -I$(TOPDIR)/source -I$(CURDIR) -specs=$(DEVKITPRO)/libounce/switch.specs -Wl,--gc-sections $(TOPDIR)/source/*.c $(TOPDIR)/source/usbmtp/*.c $(OFILES_BIN) -L$(DEVKITPRO)/libounce/lib -L$(DEVKITPRO)/portlibs/switch2/lib -L$(PORTLIBS)/lib -lminizip -lz -llzma $(GPU_LIBS) -lounce_core -lm -o $@

#---------------------------------------------------------------------------------
%.o: %.png
	@echo $(notdir $<)
	$(SILENTCMD)bin2s -a 4 $< | $(AS) -o $@

define bin2o
	bin2s -a 4 $< | $(AS) -o $(@)
	echo "extern const u8" `(echo $(<F) | sed -e 's/^\([[:digit:]]\)\(.*\)$$/_\1\2/g' -e 's/[^A-Za-z0-9_]/_/g')`"[];" > `(echo $(<F) | sed -e 's/^\([[:digit:]]\)\(.*\)$$/_\1\2/g' -e 's/[^A-Za-z0-9_]/_/g')`.h
	echo "extern const u32" `(echo $(<F) | sed -e 's/^\([[:digit:]]\)\(.*\)$$/_\1\2/g' -e 's/[^A-Za-z0-9_]/_/g')`"_size;" >> `(echo $(<F) | sed -e 's/^\([[:digit:]]\)\(.*\)$$/_\1\2/g' -e 's/[^A-Za-z0-9_]/_/g')`.h
endef

$(OFILES_BIN): %.o: %
	@echo $(notdir $<)
	$(SILENTCMD)$(bin2o)

-include $(DEPENDS)

endif

