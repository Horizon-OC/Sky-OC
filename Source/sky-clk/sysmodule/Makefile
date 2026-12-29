#---------------------------------------------------------------------------------
# hoc-clk: Sky OC clock plugin for Switch 2, built as a kaiHEN plugin (NSO)
# with libounce.
#
#   make            builds sky-clk.nso
#   make clean
#
# Install: copy sky-clk.nso to /kaihen/plugins/ on the SD card.
#
# Packaging mirrors nx-ovlloader: a plain NSO via elf2nso, no custom NPDM
# (ns2jb cannot use one for plugins), pluginRuntimeInitializeWithService,
# empty __appInit/__appExit, and link order -lkaihen_plugin -lounce_core.
#---------------------------------------------------------------------------------
ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>/devkitpro")
endif

include $(DEVKITPRO)/libounce/switch2_rules

# kaiHEN names a plugin by its /kaihen/plugins/<name>.nso filename; the overlay
# client opens SKYCLK_KAIHEN_PLUGIN_NAME (common/include/skyclk/kaihen_proto.h), so the
# two must match.
TARGET          := sky-clk
CONFIG_DIR      := sky-oc
BUILD           := build
SRCDIR          := src
LIBNAMES        := minIni
TARGET_VERSION  := 1.0.0

#---------------------------------------------------------------------------------
# Sources: everything under src/, plus the shared headers in ../common/include.
#---------------------------------------------------------------------------------
CFILES   := $(shell find $(SRCDIR) -name '*.c')
CPPFILES := $(shell find $(SRCDIR) -name '*.cpp')
OFILES   := $(patsubst $(SRCDIR)/%.c,$(BUILD)/%.o,$(CFILES)) \
            $(patsubst $(SRCDIR)/%.cpp,$(BUILD)/%.o,$(CPPFILES))
DEPFILES := $(OFILES:.o=.d)

INCLUDES := ../common/include $(foreach d,$(shell find $(SRCDIR) -type d),$(d))

#---------------------------------------------------------------------------------
# Flags
#---------------------------------------------------------------------------------
ARCH     := $(SWITCH2_CPU) -mtp=soft -fPIE
DEFINES  := -DTARGET=\"$(TARGET)\" -DTARGET_VERSION=\"$(TARGET_VERSION)\" \
            -DKIP_VERSION=$(KIP_VERSION) -DCUST_REV=$(CUST_REV) -DCONFIG_DIR=\"$(CONFIG_DIR)\"
INCFLAGS := $(foreach d,$(INCLUDES),-I$(d)) $(foreach l,$(LIBNAMES),-I$(CURDIR)/lib/$(l)/include)
CFLAGS   := -g -Wall -O2 -ffunction-sections -fdata-sections \
            $(ARCH) $(CPPFLAGS) $(DEFINES) $(INCFLAGS) -I$(LIBNX)/include -DNDEBUG
CXXFLAGS := $(CFLAGS) -std=gnu++23 -fno-rtti -fno-exceptions
ASFLAGS  := -g $(ARCH)
LDFLAGS  := -specs=$(LIBNX)/switch.specs -g $(ARCH) -Wl,-Map,$(BUILD)/$(TARGET).map
# libounce without mimalloc (see <kaihen/plugin.h>).
LIBS     := $(foreach l,$(LIBNAMES),-l$(l)) -lkaihen_plugin -lounce_core
# libkaihen from the kaiHEN tree once it is built (../kaihen): the devkit's predates the multi-core
# handoff, so a plugin linked against it runs on one core only. Multi-core needs the tree's.
KAIHEN_LIB ?= $(abspath $(CURDIR)/../../../../kaihen/libkaihen)
ifneq ($(wildcard $(KAIHEN_LIB)/build/libkaihen_plugin.a),)
CFLAGS   := -I$(KAIHEN_LIB)/include $(CFLAGS)
CXXFLAGS := -I$(KAIHEN_LIB)/include $(CXXFLAGS)
LIBDIRS  := -L$(KAIHEN_LIB)/build
endif
LIBDIRS  += -L$(PORTLIBS_SWITCH2)/lib -L$(LIBNX)/lib $(foreach l,$(LIBNAMES),-L$(CURDIR)/lib/$(l)/lib)

export LD := $(CXX)

.PHONY: all clean libs

all: $(TARGET).nso

libs:
	@$(foreach l,$(LIBNAMES),$(MAKE) --no-print-directory -C $(CURDIR)/lib/$(l) && ) true

$(BUILD):
	@mkdir -p $@

$(BUILD)/%.o: $(SRCDIR)/%.c | libs
	@mkdir -p $(dir $@)
	@echo $(notdir $<)
	@$(CC) -MMD -MP $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(SRCDIR)/%.cpp | libs
	@mkdir -p $(dir $@)
	@echo $(notdir $<)
	@$(CXX) -MMD -MP $(CXXFLAGS) -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OFILES) $(foreach l,$(LIBNAMES),lib/$(l)/lib/lib$(l).a)
	@echo linking $(notdir $@)
	@$(LD) $(LDFLAGS) $(OFILES) $(LIBDIRS) $(LIBS) -o $@

$(TARGET).nso: $(BUILD)/$(TARGET).elf
	@elf2nso $< $@
	@echo built ... $(notdir $@)

clean:
	@rm -rf $(BUILD) $(TARGET).nso
	@$(foreach l,$(LIBNAMES),$(MAKE) --no-print-directory -C $(CURDIR)/lib/$(l) clean && ) true

-include $(DEPFILES)
