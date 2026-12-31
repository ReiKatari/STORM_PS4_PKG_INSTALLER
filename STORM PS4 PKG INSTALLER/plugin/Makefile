# STORM PS4 PKG INSTALLER - Background PRX Daemon Plugin (storm_bg_daemon.prx)
TITLE       := STORM BG DAEMON
PRX_NAME    := storm_bg_daemon
ifeq ($(OS),Windows_NT)
VERSION_RAW := $(strip $(shell powershell -NoProfile -Command "Select-String -Path '../Makefile' -Pattern '^VERSION\s*:=\s*(.+)' | Select-Object -First 1 | ForEach-Object { $$_.Matches.Groups[1].Value.Trim() }" 2>nul))
else
VERSION_RAW := $(strip $(shell sed -n 's/^VERSION[[:space:]]*:=[[:space:]]*//p' ../Makefile 2>/dev/null | head -n1 | tr -d ' \r'))
endif
VERSION     ?= $(if $(VERSION_RAW),$(VERSION_RAW),2.2.0)

TOOLCHAIN   := $(OO_PS4_TOOLCHAIN)
GOLDHEN_SDK ?= $(HOME)/GoldHEN_Plugins_SDK
INTDIR      := build
TARGET_PRX  := $(PRX_NAME).prx

LIBS        := -lc -lkernel -lc++ -lSceSysmodule -lSceNet -lSceNetCtl -lSceBgft -lSceHttp -lSceSsl -lSceAppInstUtil -lScePosix -lSceUserService

PLUGIN_SRCS := source/plugin_main.cpp
SHARED_SRCS := ../source/WebServer.cpp ../source/Installer.cpp ../source/HttpHelper.cpp ../source/PkgUtils.cpp ../source/SystemInfo.cpp ../source/ThreadHelper.cpp ../source/libjbc.cpp ../source/Localization.cpp

OBJS        := $(patsubst source/%.cpp,$(INTDIR)/%.o,$(PLUGIN_SRCS)) \
               $(patsubst ../source/%.cpp,$(INTDIR)/%.o,$(SHARED_SRCS))

GOLDHEN_INC := $(if $(wildcard $(GOLDHEN_SDK)/include),-I$(GOLDHEN_SDK)/include,)
CXXFLAGS    := --target=x86_64-pc-freebsd12-elf -std=c++17 -fPIC -O2 -fno-exceptions -fno-rtti -Wall -Wextra -Wno-unused-parameter -DSTORM_PRX_DAEMON=1 -DAPP_VERSION=\"$(VERSION)\" -I../include $(GOLDHEN_INC) -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include -isystem $(TOOLCHAIN)/include/c++/v1

LINK_SCRIPT := $(firstword $(wildcard $(TOOLCHAIN)/link.x) $(wildcard $(GOLDHEN_SDK)/link.x))
ifeq ($(LINK_SCRIPT),)
$(error Neither $(TOOLCHAIN)/link.x nor $(GOLDHEN_SDK)/link.x found; PRX link requires OpenOrbis or GoldHEN link.x)
endif

CRT_OBJ     := $(firstword $(wildcard $(GOLDHEN_SDK)/build/crtprx.o) $(wildcard $(GOLDHEN_SDK)/crtprx.o) $(wildcard $(TOOLCHAIN)/lib/crtprx.o))
ifeq ($(CRT_OBJ),)
$(error Neither $(GOLDHEN_SDK)/build/crtprx.o nor $(TOOLCHAIN)/lib/crtprx.o found; PRX link requires crtprx.o)
endif

ENTRY_FLAG  := -e _init
LDFLAGS     := -m elf_x86_64 -pie --script $(LINK_SCRIPT) $(ENTRY_FLAG) --eh-frame-hdr -L$(TOOLCHAIN)/lib $(LIBS)

ifeq ($(OS),Windows_NT)
	CCX     := clang++
	LD      := ld.lld
	CDIR    := windows
	MKDIR   := powershell -Command "New-Item -ItemType Directory -Force -Path '$(INTDIR)'" > nul
else
	CCX     := clang++
	LD      := ld.lld
	CDIR    := linux
	MKDIR   := mkdir -p $(INTDIR)
endif

all: $(TARGET_PRX)

$(TARGET_PRX): $(INTDIR)/$(PRX_NAME).elf
	$(TOOLCHAIN)/bin/$(CDIR)/create-fself -in=$(INTDIR)/$(PRX_NAME).elf -out=$(INTDIR)/$(PRX_NAME).oelf --lib=$(TARGET_PRX) --paid 0x3800000000000011

$(INTDIR)/$(PRX_NAME).elf: $(INTDIR) $(OBJS)
	$(LD) $(CRT_OBJ) $(OBJS) -o $@ $(LDFLAGS)

$(INTDIR)/%.o: source/%.cpp | $(INTDIR)
	$(CCX) $(CXXFLAGS) -c -o $@ $<

$(INTDIR)/%.o: ../source/%.cpp | $(INTDIR)
	$(CCX) $(CXXFLAGS) -c -o $@ $<

$(INTDIR):
	@$(MKDIR)

clean:
ifeq ($(OS),Windows_NT)
	@if exist $(TARGET_PRX) del /F /Q $(TARGET_PRX)
	@if exist $(INTDIR) rmdir /S /Q $(INTDIR)
else
	@rm -rf $(TARGET_PRX) $(INTDIR)
endif

.PHONY: all clean
