# Fallen Imperium - Windows and Steam Deck, and the Miyoo Mini Plus (brought back in 0.91.11, owner 2026-12-05: "update the miyoo
# mini version with all the bug fixes up until this point"; retired 2026-12-07; back again in 0.91.17, owner 2026-12-12: "can we
# also get the miyoo mini one updated to the most recent version to include all the bug fixes?"; and 0.91.35, 2026-12-15: "go ahead
# and update the miyoo version this time to accomodate the new bug fixes")
#
#   make toolchain   download the ARM cross-compiler (Linux x86-64 only, ~300 MB)
#   make miyoo       build the Miyoo program        -> build/miyoo/ti4
#   make package     build the SD-card zip           -> dist/TI4-Miyoo-<version>.zip
#   make host        build a PC version for testing  -> build/host/ti4
#   make windows     build the Windows version       -> build/win/TwilightImperium.exe
#   make windows-package  the Windows zip            -> dist/TI4-Windows-<version>.zip
#   make windows-toolchain  download llvm-mingw for the Windows build (~90 MB)
#   make macos       build the native macOS version (Apple Silicon, Apple Clang) -> build/macos/ti4
#   make macos-package    the macOS app (Fallen Imperium.app) -> dist/TI4-macOS-<version>.zip
#   make macos-test  the tests below, run with the macOS binary
#   make test        run the scripted screen tests   -> build/test/*.png
#   make font        regenerate the embedded fonts (needs Python + Pillow)
#   make icons       repack assets/icons/**.png into assets/icons.dat (Python + Pillow)
#   make retro       rebake the Retrowave tileset art -> assets/retro.dat + the sharp PC art assets/retro-pc.dat
#                    (Python + numpy, ~1 + ~5 min)
#   make voidfall    paint the Voidfall tileset -> assets/voidfall-pc.dat (4K: twice the size, 0.91.9) / -miyoo.dat (numpy + scipy)
#   make hatred      paint the Cosmic Hatred tileset -> assets/hatred-pc.dat / -miyoo.dat
#   make artificial  draw the Artificial tileset -> assets/artificial-pc.dat / -miyoo.dat
#   make classic     paint the Classic tileset from the printed tiles -> assets/classic-pc.dat / -miyoo.dat
#                    (needs AsyncTI4's tile scans: ASYNC_RES=.../TI4_map_generator_bot/src/main/resources; OpenCV; ~1 h)
#   make art         campaign backdrops -> assets/art/ (Python + numpy + Pillow; in git)
#   make monuments   Monuments+ monument pictures -> assets/monuments/ (Python + numpy + scipy + Pillow; in git)
#   make cards       Mobius's objective / relic cards -> assets/cards/ (the same tools; in git)
#   make portraits   faction codec portraits -> assets/art/portraits-pc.png (tools/portraits; in git)
#   make lines       negotiation lines tools/lines/*.txt -> src/ui/gen/lines.inc (in git)
#   make rules       the Rules Reference docs/rules/*.txt -> src/app/gen/rules_lrr.inc (in git)
#   make habits      the computer players' habits report (60 games, about 3 minutes)
#   make music       re-encode the owner's music tracks -> assets/music/ (ffmpeg; not in git; *_SRC=...)

VERSION   := $(shell sed -n 's/^\#define TI4_VERSION "\(.*\)"/\1/p' src/app/app.h)
MUSIC_SRC ?= /mnt/user-data/uploads/Action_Space_Opera_TTRPG_Music.mp3
INFIL_SRC ?= /mnt/user-data/uploads/Infiltration_Space_Opera_TTRPG_Music.mp3
TITLE_SRC ?= assets/music_src/The_Council_Keleres_-_Embers_of_the_Imperium.mp3
# 0.30.0: the three tracks under the names the game looks for next to it
COPY_MUSIC = for t in title:"The Council Keleres - Embers of the Imperium" action:"Action - Twilight Symposium" infiltration:"Infiltration - Embers of the Imperium"; do \
	  k=$${t%%:*}; n=$${t\#*:}; if [ -f assets/music/$$k-$(1).mp3 ]; then cp assets/music/$$k-$(1).mp3 "$(2)/$$n.mp3"; else echo "WARNING: no $$k music (make music)"; fi; done
TOOLCHAIN ?= $(HOME)/.ti4-toolchain/x64-gcc-10.3.0-glibc-2.28/arm-rpi-linux-gnueabihf
CROSS     ?= $(TOOLCHAIN)/bin/arm-rpi-linux-gnueabihf-
WINTOOLS  ?= $(HOME)/.ti4-toolchain/llvm-mingw-20240619-ucrt-ubuntu-20.04-x86_64
WINCROSS  ?= $(WINTOOLS)/bin/x86_64-w64-mingw32-

SRCS      := $(shell find src -name '*.cpp' | sort)
COMMON    := -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc -Ithird_party -Ithird_party/SDL12 -MMD -MP
ARMFLAGS  := -marm -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard

HOST_OBJS  := $(SRCS:src/%.cpp=build/host/obj/%.o)
MIYOO_OBJS := $(SRCS:src/%.cpp=build/miyoo/obj/%.o)
# (0.59.40) without the screen-test file: clang needs more than the build machine's 6 GB for it - a stub instead
WIN_SRCS   := $(filter-out src/platform/fbdev.cpp src/platform/sdl12.cpp src/sim/uitest.cpp src/sim/trailer.cpp,$(SRCS))
WIN_OBJS   := $(WIN_SRCS:src/%.cpp=build/win/obj/%.o) build/win/obj/uitest_stub.o
VERSION_NUM := $(shell echo $(VERSION) | tr '.' ',' ),0

APPDIR    := TwilightImperium
PKGROOT   := build/package
ZIP       := dist/TI4-Miyoo-$(VERSION).zip

.PHONY: art monuments cards portraits lines rules habits all host miyoo package windows windows-package windows-toolchain test macos macos-package macos-test font icons retro voidfall hatred artificial classic music linux linux-package toolchain clean

all: host

# ---- PC build (for automated tests) -------------------------------------
host: build/host/ti4
build/host/ti4: $(HOST_OBJS)
	g++ $(HOST_OBJS) -o $@ -ldl -lm -lpthread
build/host/obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	g++ $(COMMON) -g -c $< -o $@

# ---- Miyoo build ------------------------------------------------------------
miyoo: build/miyoo/ti4
build/miyoo/ti4: $(MIYOO_OBJS)
	$(CROSS)g++ $(ARMFLAGS) $(MIYOO_OBJS) -o $@ -static-libstdc++ -static-libgcc -ldl -lm -lpthread -s -Wl,-Map=build/miyoo/ti4.map
build/miyoo/obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CROSS)g++ $(COMMON) $(ARMFLAGS) -c $< -o $@

package: build/miyoo/ti4
	@max=$$($(CROSS)readelf -V build/miyoo/ti4 | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1); \
	  if [ "$$max" != "GLIBC_2.4" ]; then echo "ERROR: Miyoo build needs $$max (must be GLIBC_2.4 only)"; exit 1; fi
	rm -rf $(PKGROOT) && mkdir -p $(PKGROOT)/App/$(APPDIR) dist
	cp build/miyoo/ti4 package/launch.sh package/config.json package/icon.png $(PKGROOT)/App/$(APPDIR)/
	cp package/README.txt package/RULES-CHECK.txt assets/icons.dat assets/retro.dat assets/voidfall-miyoo.dat assets/hatred-miyoo.dat assets/artificial-miyoo.dat assets/classic-miyoo.dat $(PKGROOT)/App/$(APPDIR)/
	@$(call COPY_MUSIC,miyoo,$(PKGROOT)/App/$(APPDIR))
	mkdir -p $(PKGROOT)/App/$(APPDIR)/art && cp assets/art/eve_of_the_fall-miyoo.jpg assets/art/fated_expedition-miyoo.jpg assets/art/trade_wars-miyoo.jpg assets/art/twilights_fall-miyoo.jpg assets/art/action_back-miyoo.png assets/art/codec_space-miyoo.jpg assets/art/codec_alert-miyoo.jpg assets/art/superweapon_fortress.png assets/art/superweapon_spheres.png $(PKGROOT)/App/$(APPDIR)/art/
	python3 tools/portraits/split_strips.py assets/art/portraits-pc.png src/ui/gen/portrait_keys.inc $(PKGROOT)/App/$(APPDIR)/art/portraits  # (0.58.0: one strip per faction)
	mkdir -p $(PKGROOT)/App/$(APPDIR)/monuments && cp assets/monuments/*.png $(PKGROOT)/App/$(APPDIR)/monuments/  # (0.88.0: the Monuments+ pictures were missing on the Miyoo)
	mkdir -p $(PKGROOT)/App/$(APPDIR)/cards && cp assets/cards/*.png $(PKGROOT)/App/$(APPDIR)/cards/  # (0.89.93: Mobius's cards)
	chmod +x $(PKGROOT)/App/$(APPDIR)/ti4 $(PKGROOT)/App/$(APPDIR)/launch.sh
	rm -f $(ZIP) && cd $(PKGROOT) && python3 -c "import shutil; shutil.make_archive('../../dist/TI4-Miyoo-$(VERSION)', 'zip', '.')"
	cp build/miyoo/ti4.map dist/TI4-Miyoo-$(VERSION).map
	@echo "Built $(ZIP)"

# ---- Linux desktop / Steam Deck build (SDL2 opened at runtime) ---------------
# One x86-64 binary; libstdc++ / libgcc linked in. SDL2 comes from the system
# (SteamOS has it). Owner, 2026-10-24: a one-off build to test on his Steam Deck.
LINUX_SRCS := $(filter-out src/platform/win32.cpp,$(SRCS))
LINUX_OBJS := $(LINUX_SRCS:src/%.cpp=build/linux/obj/%.o)
linux: build/linux/ti4
build/linux/ti4: $(LINUX_OBJS)
	g++ $(LINUX_OBJS) -o $@ -static-libstdc++ -static-libgcc -ldl -lm -lpthread -s -Wl,-Map=build/linux/ti4.map
build/linux/obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	g++ $(COMMON) -DTI4_SDL2 -Ithird_party/SDL2 -c $< -o $@
linux-package: build/linux/ti4
	@# 0.58.3: refuse a binary that needs a glibc newer than 2.35 (SteamOS 3.5) - add a stand-in to glibc_compat.cpp
	@bad=$$(objdump -T build/linux/ti4 | grep -oE 'GLIBC_2\.(3[6-9]|[4-9][0-9])' | sort -u); \
	  if [ -n "$$bad" ]; then echo "build/linux/ti4 needs $$bad:"; objdump -T build/linux/ti4 | grep -E 'GLIBC_2\.(3[6-9]|[4-9][0-9])'; exit 1; fi
	rm -rf build/linuxpkg && mkdir -p build/linuxpkg/TwilightImperium dist
	cp build/linux/ti4 assets/icons.dat assets/retro.dat assets/retro-pc.dat assets/voidfall-pc.dat assets/hatred-pc.dat assets/artificial-pc.dat assets/classic-pc.dat package/linux/TwilightImperium.sh build/linuxpkg/TwilightImperium/
	@$(call COPY_MUSIC,pc,build/linuxpkg/TwilightImperium)
	mkdir -p build/linuxpkg/TwilightImperium/art && cp assets/art/eve_of_the_fall-pc.jpg assets/art/fated_expedition-pc.jpg assets/art/trade_wars-pc.jpg assets/art/twilights_fall-pc.jpg assets/art/action_back-pc.png assets/art/portraits-pc.png assets/art/codec_space-pc.jpg assets/art/codec_alert-pc.jpg assets/art/superweapon_fortress.png assets/art/superweapon_spheres.png build/linuxpkg/TwilightImperium/art/
	mkdir -p build/linuxpkg/TwilightImperium/monuments && cp assets/monuments/*.png build/linuxpkg/TwilightImperium/monuments/
	mkdir -p build/linuxpkg/TwilightImperium/cards && cp assets/cards/*.png build/linuxpkg/TwilightImperium/cards/
	mkdir -p "build/linuxpkg/TwilightImperium/My Music" && cp "package/My Music/Put your MP3 files here.txt" "build/linuxpkg/TwilightImperium/My Music/"  # (0.68.0: the music player)
	cp package/linux/README-SteamDeck.txt build/linuxpkg/TwilightImperium/README.txt
	cp package/README.txt build/linuxpkg/TwilightImperium/GUIDE.txt
	mkdir -p "build/linuxpkg/TwilightImperium/Font licences" && cp assets/fonts/OFL-*.txt "build/linuxpkg/TwilightImperium/Font licences/"  # (the PC interface's letters: SIL Open Font License)
	chmod +x build/linuxpkg/TwilightImperium/ti4 build/linuxpkg/TwilightImperium/TwilightImperium.sh
	rm -f dist/TI4-SteamDeck-$(VERSION).tar.gz && tar -czf dist/TI4-SteamDeck-$(VERSION).tar.gz -C build/linuxpkg TwilightImperium
	cp build/linux/ti4.map dist/TI4-SteamDeck-$(VERSION).map
	@echo "Built dist/TI4-SteamDeck-$(VERSION).tar.gz"

# ---- macOS build (Apple Silicon, Apple Clang) ---------------------------------
# The Linux / Steam Deck SDL2 backend (TI4_SDL2) built natively for macOS. SDL2 is opened at runtime, so building needs no
# SDL2 at all (its headers are in third_party). Running needs libSDL2-2.0.0.dylib: Homebrew's (brew install sdl2) for
# build/macos/ti4; the app made by macos-package carries its own copy in Contents/Frameworks. The player's files (profile,
# settings, saves, the log, bug reports, My Music) go into ~/Library/Application Support/Fallen Imperium (core/paths).
# (_XOPEN_SOURCE for every file: the engine's coroutine uses <ucontext.h>, which macOS only offers with it - and ucontext_t
# changes size with it, so all the files must agree. _DARWIN_C_SOURCE keeps the rest of the system headers whole.)
MACOS_ARCH ?= arm64
MACOS_MIN  ?= 13.0
MACOS_CXX  ?= xcrun clang++
MACOS_FLAGS := -arch $(MACOS_ARCH) -mmacosx-version-min=$(MACOS_MIN)
MACOS_SRCS := $(filter-out src/platform/win32.cpp src/platform/fbdev.cpp src/platform/sdl12.cpp src/platform/glibc_compat.cpp,$(SRCS))
MACOS_OBJS := $(MACOS_SRCS:src/%.cpp=build/macos/obj/%.o)
# The SDL2 put into the app. Homebrew's "sdl2" formula became sdl2-compat (SDL2 on top of SDL3, two libraries) in 2025;
# the classic one-library SDL2 is preferred when its keg is still there. Either works: sdl2-compat's SDL3 is bundled too.
BREW       := $(shell brew --prefix 2>/dev/null)
SDL2_DYLIB ?= $(firstword $(wildcard $(BREW)/Cellar/sdl2/*/lib/libSDL2-2.0.0.dylib) $(BREW)/lib/libSDL2-2.0.0.dylib)
SDL3_DYLIB ?= $(BREW)/lib/libSDL3.0.dylib
MACPKG     := build/macospkg
MACAPP     := $(MACPKG)/Fallen Imperium.app
macos: build/macos/ti4
build/macos/ti4: $(MACOS_OBJS)
	$(MACOS_CXX) $(MACOS_FLAGS) $(MACOS_OBJS) -o $@ -Wl,-dead_strip -Wl,-map,build/macos/ti4.map
build/macos/obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(MACOS_CXX) $(MACOS_FLAGS) $(COMMON) -DTI4_SDL2 -D_XOPEN_SOURCE=700 -D_DARWIN_C_SOURCE -Ithird_party/SDL2 -c $< -o $@
macos-test: build/macos/ti4
	$(MAKE) test TEST_BIN=build/macos/ti4
macos-package: build/macos/ti4
	@test -f "$(SDL2_DYLIB)" || { echo "no libSDL2-2.0.0.dylib: brew install sdl2 (or make macos-package SDL2_DYLIB=/path/to/it)"; exit 1; }
	rm -rf "$(MACPKG)"
	mkdir -p "$(MACAPP)/Contents/MacOS" "$(MACAPP)/Contents/Resources" "$(MACAPP)/Contents/Frameworks" dist
	cp build/macos/ti4 "$(MACAPP)/Contents/MacOS/ti4" && strip -x "$(MACAPP)/Contents/MacOS/ti4"
	@# SDL2 inside the app (with sdl2-compat its SDL3 too - it is opened at runtime, from beside it)
	cp -L "$(SDL2_DYLIB)" "$(MACAPP)/Contents/Frameworks/libSDL2-2.0.0.dylib"
	@if strings "$(SDL2_DYLIB)" | grep -q 'libSDL3\.0\.dylib'; then echo "sdl2-compat: bundling $(SDL3_DYLIB) too"; \
	  cp -L "$(SDL3_DYLIB)" "$(MACAPP)/Contents/Frameworks/libSDL3.0.dylib" || exit 1; fi
	chmod u+w "$(MACAPP)"/Contents/Frameworks/*.dylib
	for l in "$(MACAPP)"/Contents/Frameworks/*.dylib; do install_name_tool -id "@rpath/$$(basename "$$l")" "$$l" || exit 1; done
	cp assets/icons.dat assets/retro.dat assets/retro-pc.dat assets/voidfall-pc.dat assets/hatred-pc.dat assets/artificial-pc.dat assets/classic-pc.dat "$(MACAPP)/Contents/Resources/"
	@$(call COPY_MUSIC,pc,$(MACAPP)/Contents/Resources)
	mkdir -p "$(MACAPP)/Contents/Resources/art" && cp assets/art/eve_of_the_fall-pc.jpg assets/art/fated_expedition-pc.jpg assets/art/trade_wars-pc.jpg assets/art/twilights_fall-pc.jpg assets/art/action_back-pc.png assets/art/portraits-pc.png assets/art/codec_space-pc.jpg assets/art/codec_alert-pc.jpg assets/art/superweapon_fortress.png assets/art/superweapon_spheres.png "$(MACAPP)/Contents/Resources/art/"
	mkdir -p "$(MACAPP)/Contents/Resources/monuments" && cp assets/monuments/*.png "$(MACAPP)/Contents/Resources/monuments/"
	mkdir -p "$(MACAPP)/Contents/Resources/cards" && cp assets/cards/*.png "$(MACAPP)/Contents/Resources/cards/"
	cp "package/My Music/Put your MP3 files here.txt" "$(MACAPP)/Contents/Resources/"
	mkdir -p "$(MACAPP)/Contents/Resources/Font licences" && cp assets/fonts/OFL-*.txt "$(MACAPP)/Contents/Resources/Font licences/"  # (the PC interface's letters: SIL Open Font License)
	sh package/macos/make-icns.sh package/windows/ti4.ico "$(MACAPP)/Contents/Resources/ti4.icns"
	@# the oldest macOS the app runs on: the bundled SDL2's (Homebrew builds for the macOS it runs on), else MACOS_MIN
	@minos=$$(otool -l "$(MACAPP)/Contents/Frameworks/libSDL2-2.0.0.dylib" | awk '$$1=="minos" {print $$2; exit}'); \
	  [ -n "$$minos" ] || minos=$(MACOS_MIN); \
	  sed -e 's/@VERSION@/$(VERSION)/g' -e "s/@MINOS@/$$minos/g" package/macos/Info.plist > "$(MACAPP)/Contents/Info.plist"; \
	  echo "the app runs on macOS $$minos or newer (the bundled SDL2's minimum)"
	printf 'APPL????' > "$(MACAPP)/Contents/PkgInfo"
	@# an ad-hoc signature (Apple Silicon runs nothing unsigned): the libraries first, then the app around them
	codesign --force --sign - "$(MACAPP)"/Contents/Frameworks/*.dylib
	codesign --force --sign - "$(MACAPP)"
	codesign --verify --strict --deep "$(MACAPP)"
	cp package/macos/README-macOS.txt "$(MACPKG)/README.txt" && cp package/README.txt "$(MACPKG)/GUIDE.txt"
	rm -f dist/TI4-macOS-$(VERSION).zip
	cd "$(MACPKG)" && ditto -c -k --keepParent "Fallen Imperium.app" ../../dist/TI4-macOS-$(VERSION).zip && zip -q ../../dist/TI4-macOS-$(VERSION).zip README.txt GUIDE.txt
	cp build/macos/ti4.map dist/TI4-macOS-$(VERSION).map
	@echo "Built dist/TI4-macOS-$(VERSION).zip ($(MACAPP))"

# ---- Windows build (cross-compiled with llvm-mingw) ---------------------------
# One .exe with everything linked in: it only needs Windows 10 or 11.
windows: build/win/TwilightImperium.exe
build/win/TwilightImperium.exe: $(WIN_OBJS) build/win/obj/resources.o
	$(WINCROSS)g++ $^ -o $@ -static -mwindows -s -Wl,--stack,8388608 -Wl,-Map=build/win/TwilightImperium.map -lgdi32 -luser32 -lwinmm -lws2_32 -liphlpapi
build/win/obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(WINCROSS)g++ $(COMMON) -c $< -o $@
build/win/obj/uitest_stub.o: package/windows/uitest_stub.cpp
	@mkdir -p $(dir $@)
	$(WINCROSS)g++ $(COMMON) -c $< -o $@
build/win/obj/resources.o: package/windows/ti4.rc package/windows/ti4.ico src/app/app.h
	@mkdir -p $(dir $@)
	printf '#define TI4_VER_NUM %s\n#define TI4_VER_STR "%s"\n' "$(VERSION_NUM)" "$(VERSION)" > build/win/obj/version.h
	$(WINCROSS)windres -I package/windows -I build/win/obj $< -O coff -o $@

windows-package: build/win/TwilightImperium.exe
	rm -rf build/winpkg && mkdir -p build/winpkg/TwilightImperium dist
	cp build/win/TwilightImperium.exe assets/icons.dat assets/retro.dat assets/retro-pc.dat assets/voidfall-pc.dat assets/hatred-pc.dat assets/artificial-pc.dat assets/classic-pc.dat build/winpkg/TwilightImperium/
	@$(call COPY_MUSIC,pc,build/winpkg/TwilightImperium)
	mkdir -p build/winpkg/TwilightImperium/art && cp assets/art/eve_of_the_fall-pc.jpg assets/art/fated_expedition-pc.jpg assets/art/trade_wars-pc.jpg assets/art/twilights_fall-pc.jpg assets/art/action_back-pc.png assets/art/portraits-pc.png assets/art/codec_space-pc.jpg assets/art/codec_alert-pc.jpg assets/art/superweapon_fortress.png assets/art/superweapon_spheres.png build/winpkg/TwilightImperium/art/
	mkdir -p build/winpkg/TwilightImperium/monuments && cp assets/monuments/*.png build/winpkg/TwilightImperium/monuments/
	mkdir -p build/winpkg/TwilightImperium/cards && cp assets/cards/*.png build/winpkg/TwilightImperium/cards/
	mkdir -p "build/winpkg/TwilightImperium/My Music" && cp "package/My Music/Put your MP3 files here.txt" "build/winpkg/TwilightImperium/My Music/"  # (0.68.0: the music player)
	cp package/windows/README-Windows.txt build/winpkg/TwilightImperium/README.txt
	cp package/README.txt build/winpkg/TwilightImperium/GUIDE.txt
	mkdir -p "build/winpkg/TwilightImperium/Font licences" && cp assets/fonts/OFL-*.txt "build/winpkg/TwilightImperium/Font licences/"  # (the PC interface's letters: SIL Open Font License)
	cd build/winpkg/TwilightImperium && for f in README.txt GUIDE.txt "My Music/Put your MP3 files here.txt"; do sed -i 's/$$/\r/' "$$f"; done
	rm -f dist/TI4-Windows-$(VERSION).zip && cd build/winpkg && python3 -c "import shutil; shutil.make_archive('../../dist/TI4-Windows-$(VERSION)', 'zip', '.')"
	cp build/win/TwilightImperium.map dist/TI4-Windows-$(VERSION).map  # (0.43.3: names the addresses in a crash report)
	@echo "Built dist/TI4-Windows-$(VERSION).zip"

windows-toolchain:
	sh tools/get-windows-toolchain.sh

# ---- Tests --------------------------------------------------------------------
TEST_BIN ?= build/host/ti4
test: $(TEST_BIN)
	@rm -rf build/test && mkdir -p build/test
	@./$(TEST_BIN) --selftest
	@for s in tests/*.txt; do \
	  n=$$(basename $$s .txt); mkdir -p build/test/$$n; \
	  ./$(TEST_BIN) --headless $$s build/test/$$n > build/test/$$n/stdout.txt 2>&1 \
	    || { echo "FAILED: $$s"; tail -5 build/test/$$n/stdout.txt; exit 1; }; \
	  echo "ok   $$s"; \
	done
	@mkdir -p build/test/ui && ./$(TEST_BIN) --uitest build/test/ui > build/test/ui/stdout.txt 2>&1 \
	  || { echo "FAILED: ui screens"; tail -5 build/test/ui/stdout.txt; exit 1; }; echo "ok   decision screens"
	@mkdir -p build/test/audio && ./$(TEST_BIN) --audiotest build/test/audio > build/test/audio/stdout.txt 2>&1 \
	  || { echo "FAILED: sounds"; tail -5 build/test/audio/stdout.txt; exit 1; }; echo "ok   sounds"
	@mkdir -p build/test/hd && TI4_SCALE=2.25 ./$(TEST_BIN) --headless tests/01_tour.txt build/test/hd > build/test/hd/stdout.txt 2>&1 \
	  || { echo "FAILED: sharp picture"; tail -5 build/test/hd/stdout.txt; exit 1; }; echo "ok   sharp picture (1440x1080)"
	@mkdir -p build/test/music && TI4_MYMUSIC=tests/music ./$(TEST_BIN) --headless tests/music/music_player.txt build/test/music > build/test/music/stdout.txt 2>&1 \
	  && grep -q "^music_mode=1" build/test/music/settings.cfg && grep -q "^music_shuffle=1" build/test/music/settings.cfg \
	  && grep -q "^music_off=." build/test/music/settings.cfg && grep -q "My Music - 4 songs" build/test/music/ti4.log \
	  || { echo "FAILED: music player"; tail -5 build/test/music/stdout.txt; exit 1; }; echo "ok   music player (Options: your own MP3s)"
	@mkdir -p build/test/rivalhover && printf "unlock_all=1\n" > build/test/rivalhover/profile.cfg \
	  && ./$(TEST_BIN) --headless tests/rivals/rivals_hover.txt build/test/rivalhover > build/test/rivalhover/stdout.txt 2>&1 \
	  && python3 tools/ppm_same.py build/test/rivalhover/rv_m1.ppm build/test/rivalhover/rv_m2.ppm 30 342 610 432 \
	  || { echo "FAILED: the rivals list moved under a still mouse"; tail -5 build/test/rivalhover/stdout.txt; exit 1; }; echo "ok   the rivals list holds still under the mouse (0.91.13)"
	@mkdir -p build/test/issues0915 && rm -f build/test/issues0915/stdout.txt && for t in issues cabal deepwrought olergodt splitui nekro notewhose; do TI4_UITEST_ONLY=$$t ./$(TEST_BIN) --uitest build/test/issues0915 >> build/test/issues0915/stdout.txt 2>&1 || { echo "FAILED: $$t"; grep -E "WRONG|problems|NO |FAILED" build/test/issues0915/stdout.txt | tail -8; exit 1; }; done \
	  && grep -q "issues: 0 problems" build/test/issues0915/stdout.txt && grep -q "cabal: [0-9]* cases, 0 wrong" build/test/issues0915/stdout.txt \
	  && grep -q "deepwrought: [0-9]* cases, 0 wrong" build/test/issues0915/stdout.txt \
	  || { echo "FAILED: the 0.91.15 issues"; grep -E "WRONG|problems" build/test/issues0915/stdout.txt | tail -8; exit 1; }; echo "ok   the 0.91.15 issues (Keleres home, Carrina, ground forces split, It Feeds on Carrion's log, Olergodt's panel)"
	@mkdir -p build/test/issues0967 && TI4_UITEST_ONLY=issues0967 ./$(TEST_BIN) --uitest build/test/issues0967 > build/test/issues0967/stdout.txt 2>&1 \
	  && grep -q "issues0967: [0-9]* checked, 0 wrong" build/test/issues0967/stdout.txt \
	  || { echo "FAILED: the 0.91.67 GitHub reports"; grep -E "WRONG|checked" build/test/issues0967/stdout.txt | tail -8; exit 1; }; echo "ok   the 0.91.67 GitHub reports (#31 the Naalu mech, #33 Spy, #35 Freelancers' war sun, #36 a purged technology, #38 secret cards)"
	@mkdir -p build/test/issues0969 && TI4_UITEST_ONLY=issues0969 ./$(TEST_BIN) --uitest build/test/issues0969 > build/test/issues0969/stdout.txt 2>&1 \
	  && grep -q "issues0969: [0-9]* checked, 0 wrong" build/test/issues0969/stdout.txt \
	  || { echo "FAILED: GitHub #39 (leaving an asteroid field)"; grep -E "WRONG|checked" build/test/issues0969/stdout.txt | tail -8; exit 1; }; echo "ok   GitHub #39: ships leave an asteroid field without Antimass (d120 with Thunder's Edge too); a command token or a nebula's move 1 still stop them"
	@mkdir -p build/test/wide && TI4_SCREENW=854 ./$(TEST_BIN) --headless tests/wide/screen_buttons.txt build/test/wide > build/test/wide/stdout.txt 2>&1 \
	  || { echo "FAILED: screen buttons"; tail -5 build/test/wide/stdout.txt; exit 1; }; echo "ok   screen buttons in the top banner (16:9)"
	@mkdir -p build/test/intro && TI4_TITLEINTRO=1 ./$(TEST_BIN) --headless tests/intro/opening.txt build/test/intro > build/test/intro/stdout.txt 2>&1 \
	  && mkdir -p build/test/intro_skip && TI4_TITLEINTRO=1 ./$(TEST_BIN) --headless tests/intro/opening_skip.txt build/test/intro_skip > build/test/intro_skip/stdout.txt 2>&1 \
	  && TI4_UITEST_ONLY=titlebg ./$(TEST_BIN) --uitest build/test/intro > build/test/intro/uitest.txt 2>&1 \
	  && mkdir -p build/test/intro_void && echo "tileset=2" > build/test/intro_void/settings.cfg \
	  && TI4_TITLEINTRO=1 ./$(TEST_BIN) --headless tests/intro/opening_voidfall.txt build/test/intro_void > build/test/intro_void/stdout.txt 2>&1 \
	  && TI4_UITEST_ONLY=titlewar ./$(TEST_BIN) --uitest build/test/intro_void > build/test/intro_void/uitest.txt 2>&1 \
	  && TI4_UITEST_ONLY=titlewar_assets ./$(TEST_BIN) --uitest build/test/intro_void >> build/test/intro_void/uitest.txt 2>&1 \
	  || { echo "FAILED: title opening"; tail -5 build/test/intro/stdout.txt; exit 1; }; echo "ok   title opening (Lazaxian name, pan, Retrowave planet, Voidfall battlefield)"
	@mkdir -p build/test/waypoints && TI4_UITEST_ONLY=waypoints ./$(TEST_BIN) --uitest build/test/waypoints > build/test/waypoints/stdout.txt 2>&1 \
	  || { echo "FAILED: waypoints"; tail -5 build/test/waypoints/stdout.txt; exit 1; }; echo "ok   waypoints (routes, Waypoint Mode screens)"
	@mkdir -p build/test/codec && TI4_UITEST_ONLY=codec ./$(TEST_BIN) --uitest build/test/codec > build/test/codec/stdout.txt 2>&1 \
	  || { echo "FAILED: codec"; tail -5 build/test/codec/stdout.txt; exit 1; }; echo "ok   codec (every faction's portrait and voice)"
	@mkdir -p build/test/fog && TI4_UITEST_ONLY=fog ./$(TEST_BIN) --uitest build/test/fog > build/test/fog/stdout.txt 2>&1 \
	  || { echo "FAILED: fog of war"; grep -E "FAILED|fog:" build/test/fog/stdout.txt | tail -8; exit 1; }; echo "ok   fog of war (the same game with and without it; nothing leaks; the screens)"
	@mkdir -p build/test/artcards && TI4_UITEST_ONLY=artcards ./$(TEST_BIN) --uitest build/test/artcards > build/test/artcards/stdout.txt 2>&1 \
	  || { echo "FAILED: Mobius's cards"; tail -3 build/test/artcards/stdout.txt; exit 1; }; echo "ok   Mobius's cards (every objective and relic has its picture; every text fits)"
	@mkdir -p build/test/landcheck && TI4_UITEST_ONLY=landcheck ./$(TEST_BIN) --uitest build/test/landcheck > build/test/landcheck/stdout.txt 2>&1 \
	  || { echo "FAILED: ground forces in the activated system"; grep "landcheck" build/test/landcheck/stdout.txt | tail -5; exit 1; }; echo "ok   ground forces in the activated system (land from space; picked up by a ship moving in)"
	@mkdir -p build/test/prodsplit && TI4_UITEST_ONLY=prodsplit ./$(TEST_BIN) --uitest build/test/prodsplit > build/test/prodsplit/stdout.txt 2>&1 \
	  && grep -q "prodsplit: 12 cases, 0 wrong" build/test/prodsplit/stdout.txt \
	  || { echo "FAILED: ground forces split between planets"; grep "prodsplit" build/test/prodsplit/stdout.txt | tail -8; exit 1; }; echo "ok   ground forces split between planets (the rules, Mitosis, the Distribute page, a production in a game)"
	@mkdir -p build/test/splitfx && TI4_UITEST_ONLY=splitfx ./$(TEST_BIN) --uitest build/test/splitfx > build/test/splitfx/stdout.txt 2>&1 \
	  && grep -q "splitfx: 2 cases, 0 wrong" build/test/splitfx/stdout.txt \
	  || { echo "FAILED: split ground forces moved on"; grep "splitfx" build/test/splitfx/stdout.txt | tail -8; exit 1; }; echo "ok   split ground forces moved on (Trilossa Aun Mirik, Lakoe's Roots: one from each planet)"
	@mkdir -p build/test/tripcheck && TI4_UITEST_ONLY=tripcheck ./$(TEST_BIN) --uitest build/test/tripcheck > build/test/tripcheck/stdout.txt 2>&1 \
	  && grep -q "tripcheck: 9 cases, 0 wrong" build/test/tripcheck/stdout.txt \
	  || { echo "FAILED: out of the active system and back"; grep "tripcheck" build/test/tripcheck/stdout.txt | tail -8; exit 1; }; echo "ok   out of the active system and back (rule 58.4e: the move screen, Waypoints, the computer, capacity)"
	@mkdir -p build/test/endturn && TI4_UITEST_ONLY=endturn ./$(TEST_BIN) --uitest build/test/endturn > build/test/endturn/stdout.txt 2>&1 \
	  && grep -q "endturn: 3 cases, 0 wrong" build/test/endturn/stdout.txt \
	  || { echo "FAILED: the end-of-turn step"; grep "endturn" build/test/endturn/stdout.txt | tail -5; exit 1; }; echo "ok   the end-of-turn step (end turn, negotiate first, undo; off in Options)"
	@mkdir -p build/test/endturnscene && TI4_UITEST_ONLY=endturnscene ./$(TEST_BIN) --uitest build/test/endturnscene > build/test/endturnscene/stdout.txt 2>&1 \
	  && grep -q "endturnscene: 4 cases, 0 wrong" build/test/endturnscene/stdout.txt \
	  || { echo "FAILED: the end-of-turn question on the game screen"; grep "endturnscene" build/test/endturnscene/stdout.txt | tail -5; exit 1; }; echo "ok   the end-of-turn question on the game screen (Career and Casual games: it stays until answered; never shown when off)"
	@mkdir -p build/test/issues0911 && for t in warcheck dhwcheck scepcheck loancheck; do TI4_UITEST_ONLY=$$t ./$(TEST_BIN) --uitest build/test/issues0911 >> build/test/issues0911/stdout.txt 2>&1 || { echo "FAILED: $$t"; grep "$$t" build/test/issues0911/stdout.txt | tail -5; exit 1; }; done \
	  && grep -q "warcheck: 4 cases, 0 wrong" build/test/issues0911/stdout.txt && grep -q "dhwcheck: 3 cases, 0 wrong" build/test/issues0911/stdout.txt \
	  && grep -q "scepcheck: 4 cases, 0 wrong" build/test/issues0911/stdout.txt && grep -q "loancheck: 2 cases, 0 wrong" build/test/issues0911/stdout.txt \
	  && TI4_UITEST_ONLY=leakpips ./$(TEST_BIN) --uitest build/test/issues0911 >> build/test/issues0911/stdout.txt 2>&1 \
	  && TI4_UITEST_ONLY=legendplay ./$(TEST_BIN) --uitest build/test/issues0911 >> build/test/issues0911/stdout.txt 2>&1 \
	  || { echo "FAILED: the 0.91.11 issues"; grep -E "check|leakpips|legendplay" build/test/issues0911/stdout.txt | tail -8; exit 1; }; echo "ok   the 0.91.11 issues (Warfare on the screens, Destroy Heretical Works, the Scepter of Emelpar, loans, scoring dots, legendary cards)"
	@mkdir -p build/test/issues0912 && TI4_UITEST_ONLY=mendosaui ./$(TEST_BIN) --uitest build/test/issues0912 > build/test/issues0912/stdout.txt 2>&1 \
	  && grep -q "mendosaui: 1 cases, 0 wrong" build/test/issues0912/stdout.txt \
	  || { echo "FAILED: the 0.91.12 issues"; grep -E "mendosaui" build/test/issues0912/stdout.txt | tail -5; exit 1; }; echo "ok   the 0.91.12 issues (Captain Mendosa's ship on the move screen)"
	@mkdir -p build/test/flights && TI4_UITEST_ONLY=flights ./$(TEST_BIN) --uitest build/test/flights > build/test/flights/stdout.txt 2>&1 \
	  && grep -q "not a way; kinds found: 4" build/test/flights/stdout.txt && grep -q " 0 not a way" build/test/flights/stdout.txt \
	  || { echo "FAILED: fleets that fly"; grep "flights" build/test/flights/stdout.txt | tail -8; exit 1; }; echo "ok   fleets that fly (routes, wormhole jumps, several fleets, a retreat, the fog; every tileset)"
	@mkdir -p build/test/uisize && TI4_UISIZE=normal TI4_SCALE=2.25 TI4_SCREENW=854 TI4_UITEST_ONLY=choice ./$(TEST_BIN) --uitest build/test/uisize > build/test/uisize/stdout.txt 2>&1 \
	  && grep -q "interface size 2 - the game screen 1068x600" build/test/uisize/stdout.txt \
	  || { echo "FAILED: interface size"; tail -5 build/test/uisize/stdout.txt; exit 1; }; echo "ok   interface size (Normal at 1080p: the game screen, cards beside the questions, the menus over it)"
	@mkdir -p build/test/drawlist && TI4_UITEST_ONLY=drawlist ./$(TEST_BIN) --uitest build/test/drawlist > build/test/drawlist/stdout.txt 2>&1 \
	  && grep -q "drawlist: 206 pictures (.*), 0 differ" build/test/drawlist/stdout.txt \
	  || { echo "FAILED: the map recorded for the graphics card"; grep "drawlist" build/test/drawlist/stdout.txt | tail -6; exit 1; }; echo "ok   the map and the battles recorded for the graphics card (drawn back: the same pixels, every tileset and zoom)"
	@mkdir -p build/test/layered && TI4_UITEST_ONLY=layered ./$(TEST_BIN) --uitest build/test/layered > build/test/layered/stdout.txt 2>&1 \
	  || { echo "FAILED: the map under the interface"; grep "layered" build/test/layered/stdout.txt | tail -6; exit 1; }; echo "ok   the map under the interface, and the whole game screen recorded for the card (= drawn the old way)"
	@mkdir -p build/test/online && cd build/test/online && ../../../$(TEST_BIN) --online-test 3 > stdout.txt 2>&1 \
	  && grep -q "online: 0 wrong" stdout.txt \
	  || { echo "FAILED: online play"; grep "online" build/test/online/stdout.txt | tail -8; exit 1; }; echo "ok   online play (3 games over the network: friends join, a wrong code is refused, a dropped friend's seat is played by the computer until he rejoins, a game out of step is mended)"
	@mkdir -p build/test/heldsims && TI4_UITEST_ONLY=heldsims ./$(TEST_BIN) --uitest build/test/heldsims > build/test/heldsims/stdout.txt 2>&1 \
	  && grep -q "heldsims: 0 wrong" build/test/heldsims/stdout.txt \
	  || { echo "FAILED: the computer in people's seats"; grep "heldsims" build/test/heldsims/stdout.txt | grep -v ": OK" | tail -8; exit 1; }; echo "ok   the computer plays people's seats for whole games (6 games at Competitive, as for a dropped friend)"
	@mkdir -p build/test/warsweep && TI4_WARGAMES=8 TI4_UITEST_ONLY=warsweep ./$(TEST_BIN) --uitest build/test/warsweep > build/test/warsweep/stdout.txt 2>&1 \
	  && grep -q "warsweep: 0 wrong" build/test/warsweep/stdout.txt \
	  || { echo "FAILED: Warfare taking its token back"; grep "warsweep" build/test/warsweep/stdout.txt | tail -8; exit 1; }; echo "ok   Warfare takes its command token back every time (GitHub #7: 8 whole games, every seat a person's)"
	@mkdir -p build/test/tear && TI4_UITEST_ONLY=tear ./$(TEST_BIN) --uitest build/test/tear > build/test/tear/stdout.txt 2>&1 \
	  && grep -q "tear: 12 pictures, 0 wrong" build/test/tear/stdout.txt \
	  || { echo "FAILED: the Vuil'raith's tear"; grep "tear:" build/test/tear/stdout.txt | tail -8; exit 1; }; echo "ok   the Vuil'raith's tear in every tileset (Reaching Dark, round the dock's planet)"
	@mkdir -p build/test/onlineui && TI4_UITEST_ONLY=onlineui ./$(TEST_BIN) --uitest build/test/onlineui > build/test/onlineui/stdout.txt 2>&1 \
	  && grep -q "onlineui: 0 wrong" build/test/onlineui/stdout.txt \
	  || { echo "FAILED: the online screens"; grep "onlineui" build/test/onlineui/stdout.txt | grep -v ": OK" | tail -8; exit 1; }; echo "ok   the online screens (Online game, your name, Join a game, Host a game, the lobby, waiting for a friend, quick messages, the host leaving)"
	@mkdir -p build/test/onlinedraft && TI4_UITEST_ONLY=onlinedraft ./$(TEST_BIN) --uitest build/test/onlinedraft > build/test/onlinedraft/stdout.txt 2>&1 \
	  && grep -q "onlinedraft: 0 wrong" build/test/onlinedraft/stdout.txt \
	  || { echo "FAILED: the online faction draft"; grep "onlinedraft" build/test/onlinedraft/stdout.txt | grep -v ": OK" | tail -8; exit 1; }; echo "ok   the online faction draft (X in the lobby, picks on each screen, the computer seats, the game starts with them)"
	@mkdir -p build/test/riftroute && TI4_UITEST_ONLY=riftroute ./$(TEST_BIN) --uitest build/test/riftroute > build/test/riftroute/stdout.txt 2>&1 \
	  && grep -q "riftroute: 0 wrong" build/test/riftroute/stdout.txt \
	  || { echo "FAILED: gravity rift routes (GitHub #28)"; grep "riftroute:" build/test/riftroute/stdout.txt | grep -v ": OK" | tail -8; exit 1; }; echo "ok   gravity rift routes: a rift-free way with Gravity Drive before a rift's roll (GitHub #28)"
	@mkdir -p build/test/hazardmech && TI4_UITEST_ONLY=hazardmech ./$(TEST_BIN) --uitest build/test/hazardmech > build/test/hazardmech/stdout.txt 2>&1 \
	  && grep -q "hazardmech: 0 wrong" build/test/hazardmech/stdout.txt \
	  || { echo "FAILED: mechs onto unexplored hazardous planets (GitHub #30)"; grep "hazardmech:" build/test/hazardmech/stdout.txt | grep -v ": OK" | tail -8; exit 1; }; echo "ok   landing: a mech onto an unexplored hazardous planet when no fight needs it (GitHub #30)"
	@mkdir -p build/test/tutorial && TI4_UITEST_ONLY=tutorial ./$(TEST_BIN) --uitest build/test/tutorial > build/test/tutorial/stdout.txt 2>&1 \
	  && grep -q "tutorial: 0 wrong" build/test/tutorial/stdout.txt \
	  || { echo "FAILED: the tutorial"; grep "tutorial:" build/test/tutorial/stdout.txt | grep -v ": OK\|picture" | tail -8; exit 1; }; echo "ok   the tutorial: the fixed game, the lesson cards once each and in order, MENU > Lessons, its own save, the star on the title screen"
	@mkdir -p build/test/rules && TI4_UITEST_ONLY=rules ./$(TEST_BIN) --uitest build/test/rules > build/test/rules/stdout.txt 2>&1 \
	  && grep -q "rules: 0 wrong" build/test/rules/stdout.txt \
	  || { echo "FAILED: the Rules Reference"; grep "rules:" build/test/rules/stdout.txt | grep -v ": OK\|picture" | tail -8; exit 1; }; echo "ok   the Rules Reference: every topic, links and search, the codex on the title screen, MENU > Rules Reference at the question, the lessons' Why?"
	@mkdir -p build/test/dealmemory && TI4_UITEST_ONLY=dealmemory ./$(TEST_BIN) --uitest build/test/dealmemory > build/test/dealmemory/stdout.txt 2>&1 \
	  && grep -q "dealmemory: [0-9]* cases, 0 wrong" build/test/dealmemory/stdout.txt \
	  || { echo "FAILED: the bots' deal memory"; grep "dealmemory:" build/test/dealmemory/stdout.txt | grep -v ": OK" | tail -8; exit 1; }; echo "ok   the bots' deal memory: Ceasefires dearer each time and refused after one is used on them, demands resisted and bluffs called, no walking into a Ceasefire, the reasons said (0.91.55)"
	@mkdir -p build/test/levels && TI4_UITEST_ONLY=levels ./$(TEST_BIN) --uitest build/test/levels > build/test/levels/stdout.txt 2>&1 \
	  && grep -q "levels: [0-9]* cases, 0 wrong" build/test/levels/stdout.txt \
	  || { echo "FAILED: levels that think differently"; grep "levels:" build/test/levels/stdout.txt | grep -v ": OK" | tail -8; exit 1; }; echo "ok   levels that think differently: Easy's mistakes as often as set, never on the winning point, nobody else makes them; Hard and up see open planets, open homes, lone fleets (0.91.61)"
	@mkdir -p build/test/tfnoevents && TI4_UITEST_ONLY=tfdebug ./$(TEST_BIN) --uitest build/test/tfnoevents > build/test/tfnoevents/stdout.txt 2>&1 \
	  && grep -q "20c no galactic events in Twilight's Fall, even when ticked.*: OK" build/test/tfnoevents/stdout.txt \
	  || { echo "FAILED: galactic events in Twilight's Fall"; grep "20c" build/test/tfnoevents/stdout.txt; exit 1; }; echo "ok   no galactic events in a Twilight's Fall game (0.91.55)"
	@mkdir -p build/test/rivalreveal && TI4_UITEST_ONLY=rivalreveal ./$(TEST_BIN) --uitest build/test/rivalreveal > build/test/rivalreveal/stdout.txt 2>&1 \
	  && grep -q "rivalreveal: 0 wrong" build/test/rivalreveal/stdout.txt \
	  || { echo "FAILED: the rival reveal"; grep "rivalreveal:" build/test/rivalreveal/stdout.txt | grep -v ": OK\|picture" | tail -8; exit 1; }; echo "ok   a rival commander by name in the round-3 reveal, their personality under the name in Players after it"
	@mkdir -p build/test/recap && TI4_UITEST_ONLY=recap ./$(TEST_BIN) --uitest build/test/recap > build/test/recap/stdout.txt 2>&1 \
	  && grep -q "recap: 0 wrong" build/test/recap/stdout.txt \
	  || { echo "FAILED: the recap and the summary"; grep "recap:" build/test/recap/stdout.txt | grep -v ": OK\|picture" | tail -8; exit 1; }; echo "ok   Since your last turn and the end-of-game summary (one person, the replay, the menu, opens on Continue; hot-seat and watched games)"
	@TI4_SIMWAYPOINTS=1 ./$(TEST_BIN) --simulate 8 6 77 2>/dev/null | grep -E "waypoints|simulated"
	@./$(TEST_BIN) --simulate 30 0 1 2>/dev/null > build/test/sim30.txt; tail -1 build/test/sim30.txt
	@awk '/Support for the Throne points per game/ { gsub(/[(),]/, " "); for (i = 1; i <= NF; ++i) if ($$i == "2:") r2 = $$(i + 1) } \
	  END { if (r2 == "" || r2 + 0 > 0.6) { print "FAILED: Support for the Throne swapped by reflex in round 2 (" r2 " a game, aim <= 0.6)"; exit 1 } \
	  else print "ok   Support for the Throne in round 2: " r2 " a game (0.91.53: no reflex swaps)" }' build/test/sim30.txt
	@awk '/^game plans \(share/ { for (i = 1; i <= NF; ++i) if ($$i ~ /^(throne|scholar|expansion|conquest|broker)$$/) { split($$(i + 1), v, "%"); \
	  share[$$i] = v[1] + 0; ++n; if (v[1] + 0 < 2 || v[1] + 0 > 55) bad = bad " " $$i " " v[1] "%" } } \
	  END { if (n != 5 || bad != "") { print "FAILED: the bots'"'"' game plans (" (n != 5 ? "missing" : bad) ", aim 2-55% each)"; exit 1 } \
	  else print "ok   game plans: all five roads taken, none above 55% (throne " share["throne"] "%, scholar " share["scholar"] "%, expansion " share["expansion"] "%, conquest " share["conquest"] "%, broker " share["broker"] "%) (0.91.57)" }' build/test/sim30.txt
	@python3 tools/ppm2png.py build/test

font:
	python3 tools/gen_font.py src/gfx/font_data.inc

icons:
	python3 tools/gen_icons.py assets/icons assets/icons.dat

art:
	python3 tools/gen_campaign_art.py docs/owner assets/art
	python3 tools/gen_card_backs.py docs/owner assets/art

# Monuments+ (0.82.0): the animated monument pictures (Caco's card art -> 64-frame pixel loops) -> assets/monuments (in git)
monuments:
	python3 tools/gen_monument_anim.py docs/owner/monuments/art_src build/monanim
	python3 tools/pack_monuments.py build/monanim assets/monuments

# (0.89.93) Mobius's cards: his public objective and relic cards -> 64-frame pixel loops (+ his two objective backs) -> assets/cards
cards:
	CARD_GIF=0 python3 tools/gen_card_anim.py docs/owner/mobius/art_src build/cardanim
	python3 tools/gen_card_anim.py --backs docs/owner/mobius/art_src build/cardanim
	python3 tools/gen_card_anim.py --pack build/cardanim assets/cards

# the faction codec portraits (0.57.0): every animated portrait -> one atlas + the key list
portraits:
	python3 tools/portraits/bake_atlas.py assets/art/portraits-pc.png src/ui/gen/portrait_keys.inc

# (0.91.53, the Improvement Plan's step 5) the computer players' habits: 60 Competitive 6-player games (about 3 minutes) and
# how alike they play - Support for the Throne by round, the round Mecatol Rex is taken, the strategy cards picked, each
# personality's wins - each against the range we aim for ("ok" / "OUT"). Run it for every version; the numbers go in the notes.
habits: host
	cd /tmp && TI4_SIMLEVEL=3 $(CURDIR)/build/host/ti4 --simulate 60 6 9101 | sed -n '/^HABITS/,/personalities/p'

# the Rules Reference (0.91.49): docs/rules/lrr20.txt (tools/rules_extract.py from the owner's Living Rules Reference 2.0 PDF,
# which stays out of git) + docs/rules/rules_short.txt (our "In short" and "In this game") -> src/app/gen/rules_lrr.inc (in git)
rules:
	python3 tools/gen_rules.py docs/rules/lrr20.txt docs/rules/rules_short.txt src/app/gen/rules_lrr.inc

# the negotiation lines (0.57.0): tools/lines/*.txt -> src/ui/gen/lines.inc
lines:
	python3 tools/gen_lines.py tools/lines src/ui/gen/lines.inc

music:
	mkdir -p assets/music
	ffmpeg -hide_banner -loglevel error -y -i "$(MUSIC_SRC)" -map 0:a -map_metadata -1 -ac 1 -ar 44100 -c:a libmp3lame -b:a 64k assets/music/action-miyoo.mp3
	ffmpeg -hide_banner -loglevel error -y -i "$(MUSIC_SRC)" -map 0:a -map_metadata -1 -ac 2 -ar 44100 -c:a libmp3lame -b:a 96k assets/music/action-pc.mp3
	ffmpeg -hide_banner -loglevel error -y -i "$(INFIL_SRC)" -map 0:a -map_metadata -1 -ac 1 -ar 44100 -c:a libmp3lame -b:a 64k assets/music/infiltration-miyoo.mp3
	ffmpeg -hide_banner -loglevel error -y -i "$(INFIL_SRC)" -map 0:a -map_metadata -1 -ac 2 -ar 44100 -c:a libmp3lame -b:a 96k assets/music/infiltration-pc.mp3
	ffmpeg -hide_banner -loglevel error -y -i "$(TITLE_SRC)" -map 0:a -map_metadata -1 -ac 1 -ar 44100 -c:a libmp3lame -b:a 64k assets/music/title-miyoo.mp3
	ffmpeg -hide_banner -loglevel error -y -i "$(TITLE_SRC)" -map 0:a -map_metadata -1 -ac 2 -ar 44100 -c:a libmp3lame -b:a 128k assets/music/title-pc.mp3

retro: build/host/ti4
	./build/host/ti4 --dumpdata > build/retro_data.json
	python3 tools/gen_retro.py build/retro_data.json assets/retro.dat
	python3 tools/gen_retro.py build/retro_data.json assets/retro-pc.dat --scale 2

voidfall: build/host/ti4
	./build/host/ti4 --dumpdata > build/retro_data.json
	python3 tools/gen_voidfall.py build/retro_data.json assets
	VF_SCALE=2 python3 tools/gen_voidfall.py build/retro_data.json assets

# (0.88.0) the Cosmic Hatred tileset -> assets/hatred-pc.dat / -miyoo.dat (same engine and format as Voidfall)
hatred: build/host/ti4
	./build/host/ti4 --dumpdata > build/retro_data.json
	python3 tools/gen_hatred.py build/retro_data.json assets
	VF_SCALE=2 python3 tools/gen_hatred.py build/retro_data.json assets

# (0.88.0) the Artificial tileset (the galaxy as a machine maps it) -> assets/artificial-pc.dat / -miyoo.dat
artificial: build/host/ti4
	./build/host/ti4 --dumpdata > build/retro_data.json
	python3 tools/gen_artificial.py build/retro_data.json assets
	VF_SCALE=2 python3 tools/gen_artificial.py build/retro_data.json assets

# (0.91.65) the Classic tileset (the printed tiles, painted again; art (c) Fantasy Flight Games, supplied by Async) ->
# assets/classic-pc.dat / -miyoo.dat (both from one run)
classic: build/host/ti4
	./build/host/ti4 --dumpdata > build/retro_data.json
	python3 tools/gen_classic_pack.py build/retro_data.json assets --jobs 2

toolchain:
	sh tools/get-toolchain.sh

clean:
	rm -rf build dist

-include $(HOST_OBJS:.o=.d) $(MIYOO_OBJS:.o=.d) $(WIN_OBJS:.o=.d) $(LINUX_OBJS:.o=.d) $(MACOS_OBJS:.o=.d)
