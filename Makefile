# ReSettlered IV: Die Siedler IV Gold recompilation.
#
#   make GAME=/path/to/settlers4    translate the modules of that copy and build
#   make run GAME=/path/to/settlers4
#
# GAME is the game's install folder (the one holding Exe/, Gfx/, Snd/, ...).
# Nothing from it is part of this repository. Paths with spaces do not work
# with make: point a junction or symlink without spaces at the game (orig/).
#
# config/modules.json lists the modules to translate. The binary holds the
# code of exactly those files; the runtime refuses others (sha256).

GAME ?= orig

# All cores unless -j is given: the generated code is hundreds of large
# files, and one at a time takes many times as long. GNU Make 4.4 honours
# this; older versions ignore it and need -j on the command line.
ifeq ($(filter -j%,$(MAKEFLAGS)),)
MAKEFLAGS += -j$(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 1)
endif
GEN ?= gen
# macOS ships only python3
PYTHON ?= $(if $(shell command -v python 2>/dev/null),python,python3)

# make MINGW=llvm-arm64 and the like: the MinGW toolchain in the folder an environment
# variable names, here MINGW_LLVM_ARM64_PREFIX (docs/windows.md)
WINDRES ?= windres
ifdef MINGW
MINGW_ALL := gcc-x86_32 gcc-x86_64 llvm-x86_32 llvm-x86_64 llvm-arm32 llvm-arm64
ifeq ($(filter $(MINGW),$(MINGW_ALL)),)
$(error MINGW=$(MINGW) is not one of $(MINGW_ALL))
endif
MINGW_VAR := $(shell echo MINGW_$(subst -,_,$(MINGW))_PREFIX | tr a-z A-Z)
ifeq ($($(MINGW_VAR)),)
$(error MINGW=$(MINGW): the environment variable $(MINGW_VAR) is not set)
endif
MINGW_BIN := $(subst \,/,$($(MINGW_VAR)))/bin
ifneq ($(filter gcc-%,$(MINGW)),)
CC := $(MINGW_BIN)/gcc
WINDRES := $(MINGW_BIN)/windres
else
# LLVM has its own names for the architectures
MINGW_ARCH := $(subst x86_32,i686,$(subst arm32,armv7,$(subst arm64,aarch64,$(MINGW:llvm-%=%))))
MINGW_TRIPLE := $(MINGW_ARCH)-w64-mingw32
CC := $(MINGW_BIN)/$(MINGW_TRIPLE)-clang
WINDRES := $(MINGW_BIN)/$(MINGW_TRIPLE)-windres
endif
BUILD ?= build/$(MINGW)
endif
BUILD ?= build

# The tools the build runs. x86_64 Windows cannot run arm ones, nor Windows 11 arm32 ones at
# all, so for those targets MSYS2's own compiler builds them.
CROSS := $(filter llvm-arm32 $(if $(filter CLANGARM64,$(MSYSTEM)),,llvm-arm64),$(MINGW))
TOOLS := $(BUILD)$(if $(CROSS),/host)
# SDL3 for arm64 comes from MSYS2's arm64 folder
ifeq ($(CROSS),llvm-arm64)
export PKG_CONFIG_PATH := /clangarm64/lib/pkgconfig:$(PKG_CONFIG_PATH)
endif
BIN := $(BUILD)/resettlered4

CC ?= cc
OPT ?= -O2
# Generated code: tens of thousands of functions, so a lighter optimisation
# keeps the build time sane.
GEN_OPT ?= -O1
CFLAGS ?= -g
CFLAGS += -std=gnu11 -fno-strict-aliasing -fwrapv -MMD -MP
# the last one for fields left out on purpose: only Clang warns about ours
WARN := -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers
GEN_WARN := -w

# x86_64-w64-mingw32 (GCC), x86_64-w64-windows-gnu (LLVM-MinGW) or
# x86_64-pc-windows-msvc (Visual Studio's Clang, with Microsoft's C library)
TARGET := $(shell $(CC) -dumpmachine 2>/dev/null)
ifneq ($(findstring mingw,$(TARGET))$(findstring windows,$(TARGET)),)
WINDOWS := 1
EXE := .exe
BIN := $(BIN).exe
ifneq ($(findstring msvc,$(TARGET)),)
MSVC := 1
CFLAGS += -D_CRT_SECURE_NO_WARNINGS
else
# C99 printf (%zu) instead of msvcrt's
CFLAGS += -D__USE_MINGW_ANSI_STDIO=1
endif
endif

# i686-w64-mingw32, i386-pc-windows-msvc (Clang with -m32) or armv7-w64-windows-gnu
BITS32 := $(if $(filter i386-% i686-%,$(TARGET)),X86_32,$(if $(filter armv7-%,$(TARGET)),ARM32))
# MSYS2 has no SDL3 for 32-bit Windows, so an environment variable names its folder (docs/windows.md)
ifneq ($(and $(WINDOWS),$(BITS32)),)
SDL_VAR := SDL3_$(BITS32)_PREFIX
ifeq ($($(SDL_VAR)),)
$(error $(TARGET): the environment variable $(SDL_VAR) is not set)
endif
# in place of MSYS2's own folders, which hold a 64-bit SDL3
export PKG_CONFIG_PATH := $(subst \,/,$($(SDL_VAR)))/lib/pkgconfig
export PKG_CONFIG_LIBDIR := $(PKG_CONFIG_PATH)
endif

# ---- recompiler ----
RECOMP := $(TOOLS)/recomp/recomp$(EXE)
RC_SRCS := $(wildcard recomp/*.c) common/pe.c common/sha256.c common/compat.c
RC_OBJS := $(RC_SRCS:%.c=$(BUILD)/rc/%.o)
CS_SRCS := $(wildcard third_party/capstone/*.c third_party/capstone/arch/X86/*.c)
CS_OBJS := $(patsubst %.c,$(BUILD)/%.o,$(CS_SRCS))
CS_FLAGS := -DCAPSTONE_HAS_X86 -DCAPSTONE_USE_SYS_DYN_MEM -Ithird_party/capstone/include

# ---- runtime ----
# SDL3 from pkg-config (MSYS2: mingw-w64-ucrt-x86_64-sdl3; Linux: the
# distribution's SDL3 development package). Systems with a read-only /usr
# (Fedora Atomic and similar) often have only the runtime library: then
# the bundled headers and that library do, as long as the library is 3.4.20
# or newer (the bundled 3.4.22 headers declare nothing 3.4.20 lacks).
SDL_CFLAGS := $(shell pkg-config --cflags sdl3 2>/dev/null)
SDL_LIBS := $(shell pkg-config --libs sdl3 2>/dev/null)
ifeq ($(strip $(SDL_LIBS)),)
SDL_SO := $(if $(WINDOWS),,$(firstword $(wildcard /usr/lib64/libSDL3.so.0 \
    /usr/lib/x86_64-linux-gnu/libSDL3.so.0 /usr/lib/aarch64-linux-gnu/libSDL3.so.0 \
    /usr/lib/libSDL3.so.0)))
# Android builds SDL from source. Its host tools only turn assets into C.
ifneq ($(MAKECMDGOALS),android-assets)
ifeq ($(SDL_SO),)
$(error SDL3 not found: pkg-config has no sdl3 and no libSDL3.so.0 is installed)
endif
endif
SDL_CFLAGS := -Ithird_party/SDL3/include
SDL_LIBS := $(SDL_SO)
endif
ifneq ($(findstring windows,$(TARGET))$(MINGW),)
# A compiler from outside MSYS2 does not search MSYS2's folders, and pkg-config leaves them
# out. Its headers are no use anyway: MinGW's C library is in the same folder.
SDL_CFLAGS := -Ithird_party/SDL3/include
SDL_LIBS := $(shell pkg-config --variable=libdir sdl3)/libSDL3.dll.a
# no console window beside the game, as pkg-config's -mwindows does for GCC
SDL_LIBS += $(if $(MSVC),-Xlinker -subsystem:windows -Xlinker -entry:mainCRTStartup -Xlinker -manifest:no,-mwindows)
endif
ifeq ($(WINDOWS)$(BITS32),1X86_32)
# SDL3's SSE code needs the stack aligned to 16 bytes, where 32-bit Windows, GCC and Clang only
# promise 4. Without this it crashes now and then.
SDL_CFLAGS += $(if $(findstring windows,$(TARGET)),-mstackrealign -mstack-alignment=16,\
    -mincoming-stack-boundary=2 -mpreferred-stack-boundary=4)
endif
RT_SRCS := $(wildcard runtime/*.c runtime/win32/*.c) common/pe.c common/sha256.c common/compat.c
ifdef WINDOWS
RT_SRCS := $(filter-out runtime/host_posix.c,$(RT_SRCS))
LIBS := $(SDL_LIBS)
ifneq ($(filter gcc-%,$(MINGW)),)
# WinLibs' GCC needs libwinpthread-1.dll for __thread, which other PCs lack: link it in
LIBS += -static
endif
# Next to the program, where Windows looks first, with the MSYS2 DLLs SDL3
# imports (objdump -p): found through PATH instead, another libiconv (Git's,
# say) garbled the command lines SDL builds for child processes.
SDL_BIN := $(shell pkg-config --variable=prefix sdl3 2>/dev/null)/bin
# SDL's own packages need no libiconv.
SDL_DLL_SRC := $(SDL_BIN)/SDL3.dll $(wildcard $(SDL_BIN)/libiconv-2.dll)
SDL_DLL := $(SDL_DLL_SRC:$(SDL_BIN)/%=$(BUILD)/%)
ifneq ($(BITS32),)
# 4 GiB of address space instead of 2 on 64-bit Windows: the guest's heap alone takes 896 MiB.
# For Microsoft's C library the linker wants exception tables, which SDL3's import library lacks.
LIBS += $(if $(MSVC),-Xlinker -largeaddressaware -Xlinker -safeseh:no,-Wl,--large-address-aware)
endif
ifeq ($(MINGW),gcc-x86_32)
# Windows 2000 and older reserve this for each of the game's threads: HOST_STACK in runtime/thread.c
LIBS += -Wl,--stack,0x4000000
endif
else
RT_SRCS := $(filter-out runtime/host_win32.c,$(RT_SRCS))
LIBS := $(SDL_LIBS) -lm -lpthread
endif
# module_static.c links gen/ in; module_tcc.c compiles it with TinyCC at
# start (make tcc)
# the launcher window belongs to the program for players (make tcc); both builds show
# its Patches page from the game's main menu
RT_SRCS := $(filter-out runtime/module_tcc.c,$(RT_SRCS))

# Patches on top of the game (switchable, runtime/patchlist.h), with the
# address table of the supported version on the include path
PATCH_SRCS := $(wildcard patches/s4/*.c)
PATCH_CFLAGS := -Ipatches/s4/gog
RT_SRCS += $(PATCH_SRCS)
RT_OBJS := $(RT_SRCS:%.c=$(BUILD)/rt/%.o)
# the decoders runtime/inno.c unpacks GOG's offline installer with
RT_OBJS += $(patsubst %.c,$(BUILD)/%.o,third_party/lzma/LzmaDec.c $(wildcard third_party/tinf/*.c))
RT_CFLAGS := -Iruntime -Icommon -Ithird_party/stb

# Fonts built into the program: Liberation Sans stands in for Arial (GDI)
BIN2C := $(TOOLS)/tools/bin2c$(EXE)
FONTS := third_party/liberation-fonts/LiberationSans-Regular.ttf third_party/liberation-fonts/LiberationSans-Bold.ttf     third_party/cinzel/Cinzel-Black.ttf
FONT_OBJ := $(BUILD)/fonts.o

# The window icon: the pictures tools/logo.py drew, as C data in the
# program; on Windows also the program's icon in Explorer
PNGTOC := $(TOOLS)/tools/pngtoc$(EXE)
ICON_PNGS := $(wildcard assets/icon-*.png)
ICON_OBJ := $(BUILD)/icon.o
ifdef WINDOWS
RC_OBJ := $(BUILD)/resettlered4$(if $(MSVC),.res,-rc.o)
endif

GEN_SRCS := $(wildcard $(GEN)/*.c $(GEN)/hot/code_*.c)
GEN_OBJS := $(GEN_SRCS:$(GEN)/%.c=$(BUILD)/gen/%.o)
GEN_STAMP := $(GEN)/.stamp

# The git revision, shown by the launcher and written into gen/source.txt;
# "+" marks changes not committed. version.h also holds the time of the
# build, so it changes with every build; only version.c includes it.
REV := $(shell git rev-parse --short HEAD 2>/dev/null)
REV := $(if $(REV),$(REV)$(if $(shell git status --porcelain --untracked-files=no 2>/dev/null),+),dev)
REV_TIME := $(or $(shell git log -1 --format=%ct 2>/dev/null),0)
# A clean build of a release tag shows "v1.0.5 (2601b5e)", every other the
# revision alone. rt_revision stays the bare one: the update check compares it.
TAG := $(if $(findstring +,$(REV)),,$(shell git describe --tags --exact-match --match 'v[0-9]*' HEAD 2>/dev/null))
SHOWN := $(if $(TAG),$(TAG) ($(REV)),$(REV))
BUILD_TIME := $(shell date +%s)
VERSION_H := $(BUILD)/version.h

.PHONY: all recomp run clean clean-gen tcc objects shaders dist test FORCE
all: $(RECOMP)
	@$(MAKE) --no-print-directory $(GEN_STAMP)
	@$(MAKE) --no-print-directory $(BIN) $(SDL_DLL)

FORCE:

$(VERSION_H): FORCE
	@mkdir -p $(dir $@)
	@printf '#define S4R_REVISION "%s"\n#define S4R_SHOWN "%s"\n#define S4R_REVISION_TIME %sLL\n#define S4R_BUILD_TIME %sLL\n' '$(REV)' '$(SHOWN)' '$(REV_TIME)' '$(BUILD_TIME)' > $@.tmp
	@cmp -s $@.tmp $@ && rm $@.tmp || mv $@.tmp $@

$(BUILD)/rt/runtime/version.o: $(VERSION_H)
$(BUILD)/rt/runtime/version.o: RT_CFLAGS += -I$(BUILD)

recomp: $(RECOMP)

# The recompiler reads the game; a change to its sources or a config means
# new code. The binary itself is only order-only: after make clean it is
# rebuilt from the same sources and would produce the same files, so a
# regeneration (minutes) would buy nothing.
$(GEN_STAMP): $(RC_SRCS) $(CS_SRCS) $(wildcard recomp/*.h common/*.h) $(wildcard config/*.json) | $(RECOMP)
	$(RECOMP) $(GAME) $(GEN) config
	@touch $@

ifneq ($(TOOLS),$(BUILD))
$(TOOLS)/%: FORCE
	@$(MAKE) --no-print-directory MINGW= CC=cc BUILD=$(TOOLS) $@
endif

$(BUILD)/recomp/recomp$(EXE): $(RC_OBJS) $(CS_OBJS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ $^

$(BUILD)/rc/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(OPT) $(CFLAGS) $(WARN) $(CS_FLAGS) -c -o $@ $<

$(BUILD)/third_party/%.o: third_party/%.c
	@mkdir -p $(dir $@)
	$(CC) $(OPT) $(CFLAGS) -w $(CS_FLAGS) -Ithird_party/capstone -c -o $@ $<

$(BUILD)/tools/%$(EXE): tools/%.c
	@mkdir -p $(dir $@)
	$(CC) $(OPT) $(CFLAGS) -o $@ $<

$(BUILD)/fonts.c: $(BIN2C) $(FONTS)
	$(BIN2C) font_sans_regular third_party/liberation-fonts/LiberationSans-Regular.ttf > $@.tmp
	$(BIN2C) font_sans_bold third_party/liberation-fonts/LiberationSans-Bold.ttf >> $@.tmp
	$(BIN2C) font_cinzel third_party/cinzel/Cinzel-Black.ttf >> $@.tmp
	mv $@.tmp $@

$(FONT_OBJ): $(BUILD)/fonts.c
	$(CC) $(OPT) -c -o $@ $<

$(BUILD)/icon.c: $(PNGTOC) $(ICON_PNGS)
	$(PNGTOC) $(ICON_PNGS) > $@.tmp
	mv $@.tmp $@

$(ICON_OBJ): $(BUILD)/icon.c
	$(CC) $(OPT) -Iruntime -c -o $@ $<

ifdef RC_OBJ
$(RC_OBJ): packaging/windows/resettlered4.rc assets/icon.ico
	$(if $(MSVC),llvm-rc -FO $@ $<,$(WINDRES) $< -O coff -o $@)
endif

# the launcher's code uses the recompiler's file search and JSON reader
$(BIN): $(RT_OBJS) $(GEN_OBJS) $(FONT_OBJ) $(ICON_OBJ) $(RC_OBJ) $(BUILD)/rc/recomp/util.o $(BUILD)/rc/recomp/json.o
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS)

$(BUILD)/rt/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(OPT) $(CFLAGS) $(WARN) $(RT_CFLAGS) $(PATCH_CFLAGS) $(SDL_CFLAGS) -c -o $@ $<

# a text with other printf arguments than the English one stops the build
TEXTS_OK := $(BUILD)/texts.ok
$(TEXTS_OK): tools/check_texts.py runtime/launcher.h $(wildcard runtime/launcher_??.c)
	@mkdir -p $(dir $@)
	$(PYTHON) tools/check_texts.py
	@touch $@
$(BUILD)/rt/runtime/launcher.o: $(TEXTS_OK)

ifdef SDL_DLL
$(BUILD)/%.dll: $(SDL_BIN)/%.dll
	@mkdir -p $(dir $@)
	cp "$<" $@
endif

# Through a temporary name: a build stopped with Ctrl+C on Windows can leave
# an empty object newer than its source, which make then takes as done and
# the link fails on missing functions.
$(BUILD)/gen/%.o: $(GEN)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(GEN_OPT) $(CFLAGS) $(GEN_WARN) $(RT_CFLAGS) -I$(GEN) -MF $(@:.o=.d) -MT $@ -c -o $@.tmp $<
	@mv $@.tmp $@

# The build that compiles gen/ and the patches with TinyCC when it starts
# (runtime/module_tcc.c): to measure TinyCC's code, and the base for a
# launcher. Its headers and helpers go to tcc/ next to it.
TCC_BIN := $(BUILD)/resettlered4-tcc$(EXE)
# The recompiler is linked in, so the program translates the player's copy
# itself (--translate); common/ comes with the runtime's objects.
RC_LIB_OBJS := $(filter-out $(BUILD)/rc/recomp/main.o $(BUILD)/rc/common/%,$(RC_OBJS))
TCC_OBJS := $(filter-out $(BUILD)/rt/runtime/module_static.o $(PATCH_SRCS:%.c=$(BUILD)/rt/%.o),$(RT_OBJS))     $(BUILD)/rt/runtime/module_tcc.o $(BUILD)/third_party/libtcc.o $(RC_LIB_OBJS) $(CS_OBJS)
TCC_DIR := $(BUILD)/tcc
TCC_STAMP := $(TCC_DIR)/.stamp
TCC_FILES := $(wildcard third_party/tinycc/include/*.h runtime/tcclibc/*.h runtime/*.h third_party/tinycc/lib/*.c     third_party/tinycc/lib/*.S patches/s4/*.c patches/s4/*/*.h config/*.json)

ifeq ($(BITS32),)
tcc: $(TCC_BIN) $(TCC_STAMP) $(SDL_DLL)
else
tcc:
	$(error $(TARGET): the bundled TinyCC has no 32-bit code generator, so there is no launcher)
endif

# all of the program but the game's code, which needs the game: the CI's build for x86_32,
# which has no launcher
objects: $(RECOMP) $(RT_OBJS) $(FONT_OBJ) $(ICON_OBJ) $(RC_OBJ)

# the package for players of this system (tools/package.sh) in dist/; on Windows
# Inno Setup then makes the installer from it (packaging/windows/installer.iss). The
# x86_64 program may come from WinLibs' GCC (MINGW=gcc-x86_64, for XP x64); the compiler
# the package brings for the hot module is MSYS2's either way, whose packages list its licenses.
VERSION ?= $(REV)
dist: tcc
	$(if $(filter-out gcc-x86_64,$(MINGW)),$(error make dist packs the program of MSYS2's compiler or MINGW=gcc-x86_64, not of MINGW=$(MINGW)))
	BUILD=$(BUILD) tools/package.sh $(VERSION) dist

# the hot module gcc builds from gen/hot/ links against the program's runtime
ifdef MSVC
# what module_tcc.c lists as G(function) and V(variable); G(name) and V(name) are the macros
TCC_LDFLAGS := $(filter-out %:name,$(shell grep -o '\b[GV]([a-z_0-9]*)' runtime/module_tcc.c | \
    sed 's/.(\(.*\))/-Wl,-export:\1/'))
else ifdef WINDOWS
TCC_LDFLAGS := -Wl,--export-all-symbols
else
TCC_LDFLAGS := -rdynamic
endif

ifneq ($(filter gcc-%,$(MINGW)),)
# Some GCCs (WinLibs) link a manifest of their own that ld cannot merge with ours, and
# XP x64 does not start a program with both: an empty file takes its place.
LIBS += -B$(BUILD)/no-manifest/
$(BIN) $(TCC_BIN): | $(BUILD)/no-manifest/default-manifest.o
$(BUILD)/no-manifest/default-manifest.o:
	@mkdir -p $(dir $@)
	echo | $(CC) -x c -c -o $@ -
endif

$(TCC_BIN): $(TCC_OBJS) $(FONT_OBJ) $(ICON_OBJ) $(RC_OBJ)
	$(CC) $(CFLAGS) $(TCC_LDFLAGS) -o $@ $^ $(LIBS)

$(BUILD)/third_party/libtcc.o: runtime/libtcc/libtcc.c common/compat.h $(wildcard third_party/tinycc/*.[ch])
	@mkdir -p $(dir $@)
	$(CC) $(OPT) $(CFLAGS) -w -Ithird_party/tinycc -c -o $@ $<

.PHONY: android-assets
android-assets: $(TCC_STAMP) $(BUILD)/fonts.c $(BUILD)/icon.c $(VERSION_H)

$(TCC_STAMP): $(TCC_FILES)
	rm -rf $(TCC_DIR)
	mkdir -p $(TCC_DIR)/include $(TCC_DIR)/runtime $(TCC_DIR)/lib $(TCC_DIR)/patches $(TCC_DIR)/config
	cp config/*.json $(TCC_DIR)/config/
	cp third_party/tinycc/include/*.h runtime/tcclibc/*.h $(TCC_DIR)/include/
	cp runtime/*.h $(TCC_DIR)/runtime/
	cp third_party/tinycc/lib/*.c third_party/tinycc/lib/*.S $(TCC_DIR)/lib/
	cp -R patches/s4 $(TCC_DIR)/patches/
	touch $@

# test-paths creates its folders below $(BUILD)
TESTS := $(patsubst tests/%.c,$(BUILD)/test-%$(EXE),$(wildcard tests/*.c))
HOST_SRC := runtime/host_$(if $(WINDOWS),win32,posix).c
test: $(TESTS)
	$(BUILD)/test-host$(EXE)
	$(BUILD)/test-memory$(EXE)
	$(BUILD)/test-paths$(EXE) $(BUILD)

$(BUILD)/test-host$(EXE): $(HOST_SRC)
$(BUILD)/test-memory$(EXE): runtime/mem.c $(HOST_SRC)
$(BUILD)/test-paths$(EXE): runtime/vfs.c
$(TESTS): $(BUILD)/test-%$(EXE): tests/%.c common/compat.c $(wildcard common/*.h runtime/*.h)
	@mkdir -p $(dir $@)
	$(CC) $(OPT) $(CFLAGS) $(WARN) $(RT_CFLAGS) -o $@ $(filter %.c,$^) $(filter -static -lpthread,$(LIBS))

run: all
	$(BIN) -g $(GAME)

# the GPU shaders for every backend, into runtime/gpu_shaders.h (committed);
# needs glslc, spirv-cross and the Windows SDK's fxc
shaders:
	$(PYTHON) tools/shaders.py

clean:
	rm -rf $(BUILD)

clean-gen:
	rm -rf $(GEN)

-include $(RC_OBJS:.o=.d) $(RT_OBJS:.o=.d) $(GEN_OBJS:.o=.d)
