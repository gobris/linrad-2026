VERSION ?= $(shell cat VERSION)
# Builds the user interface. Called by the main Makefile.
#   make -f src/gui/gui.mk SYSTEM=linux|windows
OUT  = build/$(SYSTEM)-gui
IM   = third_party/imgui
GL   = third_party/glfw
INC  = -I$(IM) -I$(GL)/include -Isrc/gui
CPP  = main.cpp audio.cpp platform_win.cpp platform_linux.cpp imgui.cpp imgui_draw.cpp \
       imgui_tables.cpp imgui_widgets.cpp imgui_impl_glfw.cpp imgui_impl_opengl2.cpp
GLFW = context.c init.c input.c monitor.c platform.c vulkan.c window.c egl_context.c \
       osmesa_context.c null_init.c null_monitor.c null_window.c null_joystick.c

# The long test of the sound path, without the window.
STRESS_CPP = stress.cpp audio.cpp platform_win.cpp platform_linux.cpp
STRESS_OBJ = $(addprefix $(OUT)/,$(STRESS_CPP:.cpp=.o))

ifeq ($(SYSTEM),windows)
CC   = x86_64-w64-mingw32-gcc
CXX  = x86_64-w64-mingw32-g++
GLFW += win32_init.c win32_joystick.c win32_module.c win32_monitor.c win32_thread.c \
       win32_time.c win32_window.c wgl_context.c
DEFS = -D_GLFW_WIN32 -DUNICODE -D_UNICODE
LIBS = -static -mwindows -lopengl32 -lgdi32 -lwinmm -lcomdlg32 -lshell32 -lole32 -limm32 -ldwmapi
EXE  = build/windows/linrad-2026.exe
STRESS = build/windows/linrad-2026-stress.exe
STRESS_LIBS = -static -lwinmm -lcomdlg32 -lshell32 -lole32
else
CC   = gcc
CXX  = g++
GLFW += x11_init.c x11_monitor.c x11_window.c xkb_unicode.c linux_joystick.c glx_context.c \
       posix_module.c posix_poll.c posix_thread.c posix_time.c
DEFS = -D_GLFW_X11 -D_DEFAULT_SOURCE
LIBS = -lGL -lX11 -lpthread -ldl -lm -lrt
EXE  = build/linux/linrad-2026
STRESS = build/linux/linrad-2026-stress
STRESS_LIBS = -lpthread -ldl -lm -lrt
endif

OBJ = $(addprefix $(OUT)/,$(CPP:.cpp=.o) $(GLFW:.c=.o))
vpath %.cpp src/gui $(IM)
vpath %.c $(GL)/src

all: $(EXE) $(STRESS)

$(STRESS): $(STRESS_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) -s -o $@ $(STRESS_OBJ) $(STRESS_LIBS)

$(EXE): $(OBJ)
	@mkdir -p $(dir $@)
	$(CXX) -s -o $@ $(OBJ) $(LIBS)

$(OUT)/%.o: %.cpp VERSION src/gui/platform.h src/gui/config.h src/gui/setup.h src/gui/classic.h src/gui/audio.h src/engine/engine_shared.h src/gui/gui.mk
	@mkdir -p $(OUT)
	$(CXX) -std=c++17 -O2 -Wall $(INC) $(DEFS) -DLINRAD2026_VERSION=\"$(VERSION)\" -c $< -o $@

$(OUT)/%.o: %.c src/gui/gui.mk
	@mkdir -p $(OUT)
	$(CC) -std=c99 -O2 $(INC) $(DEFS) -c $< -o $@
