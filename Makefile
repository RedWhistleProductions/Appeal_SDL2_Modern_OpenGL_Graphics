PLUGIN_NAME := Appeal_SDL2_Modern_OpenGL_Graphics
SRC_DIR := src
OBJ_ROOT := obj
CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall
LDFLAGS ?= -shared
IMGUI_DIR ?= .deps/imgui

IMGUI_SRCS := $(IMGUI_DIR)/imgui.cpp $(IMGUI_DIR)/imgui_draw.cpp $(IMGUI_DIR)/imgui_tables.cpp $(IMGUI_DIR)/imgui_widgets.cpp $(IMGUI_DIR)/backends/imgui_impl_sdl2.cpp $(IMGUI_DIR)/backends/imgui_impl_opengl3.cpp

ifeq ($(OS),Windows_NT)
  PLATFORM := windows
  TARGET := $(PLUGIN_NAME).dll
  DEPS_ROOT ?= .deps/windows-x64
  SDL_INCLUDE ?= $(DEPS_ROOT)/include
  SDL_LIB ?= $(DEPS_ROOT)/lib
  ASSIMP_ROOT ?= .deps/assimp/windows-x64
  CPPFLAGS += -I$(SDL_INCLUDE) -I$(SDL_INCLUDE)/SDL2 -I$(IMGUI_DIR) -I$(IMGUI_DIR)/backends
  LDFLAGS += -L$(SDL_LIB)
  LDLIBS += -lSDL2_image -lSDL2_ttf -lSDL2 -lopengl32
  ifneq ($(wildcard $(ASSIMP_ROOT)/include/assimp/Importer.hpp),)
    CPPFLAGS += -I$(ASSIMP_ROOT)/include -DAPPEAL_USE_ASSIMP
    LDFLAGS += -L$(ASSIMP_ROOT)/lib
    LDLIBS += -lassimp
  endif
else
  PLATFORM := linux
  TARGET := $(PLUGIN_NAME).so
  SDL2_CONFIG ?= sdl2-config
  CPPFLAGS += $(shell $(SDL2_CONFIG) --cflags) -I$(IMGUI_DIR) -I$(IMGUI_DIR)/backends
  CXXFLAGS += -fPIC
  LDLIBS += $(shell $(SDL2_CONFIG) --libs) -lSDL2_image -lSDL2_ttf -lGL
  ifneq ($(shell pkg-config --exists assimp && echo yes),)
    CPPFLAGS += $(shell pkg-config --cflags assimp) -DAPPEAL_USE_ASSIMP
    LDLIBS += $(shell pkg-config --libs assimp)
  endif
endif

OBJ_DIR := $(OBJ_ROOT)/$(PLATFORM)
PLUGIN_SRCS := $(wildcard $(SRC_DIR)/*.cpp)
PLUGIN_OBJS := $(patsubst $(SRC_DIR)/%.cpp,$(OBJ_DIR)/plugin/%.o,$(PLUGIN_SRCS))
IMGUI_OBJS := $(patsubst $(IMGUI_DIR)/%.cpp,$(OBJ_DIR)/imgui/%.o,$(IMGUI_SRCS))
OBJS := $(PLUGIN_OBJS) $(IMGUI_OBJS)

all: check-dependencies $(TARGET)

check-dependencies:
	@test -f "$(IMGUI_DIR)/imgui.h" || { echo "Missing $(IMGUI_DIR)/imgui.h"; exit 1; }
ifeq ($(OS),Windows_NT)
	@test -f "$(SDL_INCLUDE)/SDL2/SDL.h" || { echo "Missing $(SDL_INCLUDE)/SDL2/SDL.h"; exit 1; }
	@test -f "$(SDL_LIB)/libSDL2.dll.a" || { echo "Missing $(SDL_LIB)/libSDL2.dll.a"; exit 1; }
else
	@$(SDL2_CONFIG) --version >/dev/null
endif

$(TARGET): $(OBJS)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(OBJ_DIR)/plugin/%.o: $(SRC_DIR)/%.cpp $(wildcard src/*.h ../../../Modules/Appeal_Module_Graphics/src/*.h)
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(OBJ_DIR)/plugin/main.o: ../../../Source/Bananas_Units.h ../../../Modules/Appeal_Module_Graphics/src/Animations.h ../../../Modules/Appeal_Module_Graphics/src/Named_List.h ../../../Modules/Appeal_Module_Graphics/src/Base_List.h

$(OBJ_DIR)/imgui/%.o: $(IMGUI_DIR)/%.cpp $(wildcard src/*.h)
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJ_ROOT) $(PLUGIN_NAME).dll $(PLUGIN_NAME).so

.PHONY: all check-dependencies clean
