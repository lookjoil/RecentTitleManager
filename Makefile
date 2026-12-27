#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

TOPDIR ?= $(CURDIR)
ifneq ($(wildcard $(DEVKITPRO)/3ds_rules),)
    include $(DEVKITPRO)/3ds_rules
else
    include $(DEVKITARM)/3ds_rules
endif

#---------------------------------------------------------------------------------
# 目标名称与程序信息 (自动生成 Fast3DSBank.elf 和 Fast3DSBank.smdh)
#---------------------------------------------------------------------------------
TARGET		:= Fast3DSBank
BUILD		:= build
SOURCES		:= source
DATA		:= data
INCLUDES	:= include

APP_TITLE	:= Fast3DSBank
APP_DESCRIPTION	:= Fast Native 3DSBank Slot Switcher
APP_AUTHOR	:= Homebrew
ICON		:= $(TOPDIR)/icon.png

#---------------------------------------------------------------------------------
# 编译与链接选项
#---------------------------------------------------------------------------------
ARCH		:= -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS		:= -g -Wall -O2 -mword-relocations \
			   -fomit-frame-pointer -ffunction-sections \
			   $(ARCH)

CFLAGS		+= $(INCLUDE) -D__3DS__

CXXFLAGS	:= $(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++17

ASFLAGS		:= -g $(ARCH)
LDFLAGS		= -specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

LIBS		:= -lctru -lm

LIBDIRS		:= $(CTRULIB)

#---------------------------------------------------------------------------------
# 自动搜索源文件与资源
#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT	:= $(CURDIR)/$(TARGET)
export TOPDIR	:= $(CURDIR)

export VPATH	:= $(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
				   $(foreach dir,$(DATA),$(CURDIR)/$(dir))

export DEPSDIR	:= $(CURDIR)/$(BUILD)

CFILES		:= $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:= $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES		:= $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
BINFILES	:= $(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

ifeq ($(strip $(CPPFILES)),)
	export LD	:= $(CC)
else
	export LD	:= $(CXX)
endif

export OFILES_SOURCES := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export OFILES_BIN := $(addsuffix .o,$(BINFILES))
export OFILES := $(OFILES_BIN) $(OFILES_SOURCES)

export HFILES_BIN := $(addsuffix .h,$(subst .,_,$(BINFILES)))

export INCLUDE	:= $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
				   $(foreach dir,$(LIBDIRS),-I$(dir)/include) \
				   -I$(CURDIR)/$(BUILD)

export LIBPATHS	:= $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

ifeq ($(strip $(ICON)),)
	icons := $(wildcard *.png)
	ifneq (,$(findstring $(TARGET).png,$(icons)))
		export APP_ICON := $(TOPDIR)/$(TARGET).png
	else
		ifneq (,$(findstring icon.png,$(icons)))
			export APP_ICON := $(TOPDIR)/icon.png
		endif
	endif
else
	export APP_ICON := $(ICON)
endif

ifeq ($(strip $(NO_SMDH)),)
	export USE_SMDH := 1
endif

.PHONY: $(BUILD) clean all

all: $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).3dsx $(TARGET).smdh $(TARGET).elf

else

DEPENDS	:= $(OFILES:.o=.d)

$(OUTPUT).3dsx	: $(OUTPUT).elf
$(OFILES_SOURCES) : $(HFILES_BIN)

-include $(DEPENDS)

endif
