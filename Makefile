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
PACKAGE     = src/data/help.lir src/data/errors.lir README.md LICENSE \
              licenses/LICENSE-DejaVu.txt licenses/THIRD-PARTY-NOTICES.md

help:
	@sed -n '3,7s/^#//p' Makefile

define collect
	@mkdir -p $(1)
	@cp -Rpu upstream-build/. $(1)/
	@find src docs/upstream -type f ! -name '*.md' -exec cp -pu -t $(1) {} +
endef

linux:
	$(call collect,$(LINUX_OBJ))
	cd $(LINUX_OBJ) && { [ -f Makefile ] && [ ! Makefile.in -nt Makefile ] || ./configure; }
	$(MAKE) -C $(LINUX_OBJ) xlinrad64
	@mkdir -p build/linux
	@cp -p --remove-destination $(LINUX_OBJ)/xlinrad64 $(PACKAGE) build/linux/
	@echo "Ready: build/linux/xlinrad64"

windows:
	$(call collect,$(WINDOWS_OBJ))
	@cp -pu $(WINDOWS_OBJ)/Makefile.msys2.nodebug $(WINDOWS_OBJ)/Makefile
	$(MAKE) -C $(WINDOWS_OBJ) linrad64.exe
	@mkdir -p build/windows
	@cp -p --remove-destination $(WINDOWS_OBJ)/linrad64.exe $(PACKAGE) build/windows/
	@echo "Ready: build/windows/linrad64.exe"

installer: windows
	cd installer && makensis -V2 linrad-2026.nsi
	@echo "Ready: build/linrad-2026-setup.exe"

clean:
	rm -rf build

.PHONY: help linux windows installer clean
