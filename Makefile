VERSION := $(shell cat VERSION)
export VERSION
# Linrad 2026
#
#   make            show this help
#   make linux      64 bit program for Linux    -> build/linux/
#   make windows    64 bit program for Windows  -> build/windows/
#   make installer  setup program for Windows (needs NSIS)
#   make clean      remove build/
#
# The source is sorted into folders under src/. The original Linrad
# makefiles expect all files in one folder, so the files are first
# collected in build/<system>-obj/ and compiled there. Edit the files in
# src/, never the copies in build/.

LINUX_OBJ   = build/linux-obj
WINDOWS_OBJ = build/windows-obj
PACKAGE     = src/data/errors.lir src/data/help.lir README.md LICENSE \
              $(wildcard licenses/*)

help:
	@sed -n '3,7s/^#//p' Makefile

define collect
	@mkdir -p $(1)
	@cp -Rpu upstream-build/. $(1)/
	@find src docs/upstream -type f ! -name '*.md' ! -path 'src/gui/*' -exec cp -pu -t $(1) {} +
endef

linux:
	$(call collect,$(LINUX_OBJ))
	cd $(LINUX_OBJ) && { [ -f Makefile ] && [ ! Makefile.in -nt Makefile ] || ./configure; }
	$(MAKE) -C $(LINUX_OBJ) xlinrad64
	@mkdir -p build/linux
	@rm -f build/linux/xlinrad64
	@cp -p --remove-destination $(PACKAGE) build/linux/
	@cp -p --remove-destination $(LINUX_OBJ)/xlinrad64 build/linux/linrad-engine
	$(MAKE) -f src/gui/gui.mk SYSTEM=linux
	@echo "Ready: build/linux/linrad-2026"

windows:
	$(call collect,$(WINDOWS_OBJ))
	@cp -pu $(WINDOWS_OBJ)/Makefile.msys2.nodebug $(WINDOWS_OBJ)/Makefile
	$(MAKE) -C $(WINDOWS_OBJ) linrad64.exe
	@mkdir -p build/windows
	@rm -f build/windows/linrad64.exe
	@cp -p --remove-destination $(PACKAGE) build/windows/
	@cp -p --remove-destination $(WINDOWS_OBJ)/linrad64.exe build/windows/linrad-engine.exe
	$(MAKE) -f src/gui/gui.mk SYSTEM=windows
	@echo "Ready: build/windows/linrad-2026.exe"

installer: windows
	cd installer && makensis -V2 -DVERSION=$(VERSION) linrad-2026.nsi
	@echo "Ready: build/linrad-2026-setup.exe"

clean:
	rm -rf build

.PHONY: help linux windows installer clean
