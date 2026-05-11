# Take 5 Controller — build & install
# Usage:
#   make              # configure (if needed) + build Debug
#   make release      # configure (if needed) + build Release
#   make install      # build Debug then install VST3 + AU + Standalone
#   make install-release  # build Release then install
#   make clean        # remove build directory
#   make configure    # force CMake reconfigure

BUILD_DIR   := build
BUILD_TYPE  ?= Debug
ARTIFACTS   := $(BUILD_DIR)/Take5Plugin_artefacts/$(BUILD_TYPE)

# macOS install paths
VST3_DEST       := $(HOME)/Library/Audio/Plug-Ins/VST3
AU_DEST         := $(HOME)/Library/Audio/Plug-Ins/Components
STANDALONE_DEST := $(HOME)/Applications

# Artifact names
VST3_BUNDLE       := Take 5 Controller.vst3
AU_BUNDLE         := Take 5 Controller.component
STANDALONE_BUNDLE := Take 5 Controller.app

# macOS 26 requires headers from SDK (CLT stub is empty)
SDK_CXX := /Library/Developer/CommandLineTools/SDKs/MacOSX26.4.sdk/usr/include/c++/v1
export CPLUS_INCLUDE_PATH := $(SDK_CXX)

CMAKE_FLAGS := -G Ninja -DCMAKE_BUILD_TYPE=$(BUILD_TYPE)

.PHONY: all release install install-release run run-release configure clean

all: $(BUILD_DIR)/build.ninja
	cmake --build $(BUILD_DIR) --parallel

release:
	$(MAKE) BUILD_TYPE=Release all

$(BUILD_DIR)/build.ninja:
	cmake -B $(BUILD_DIR) $(CMAKE_FLAGS)

configure:
	cmake -B $(BUILD_DIR) $(CMAKE_FLAGS)

install: all
	@echo "Installing VST3..."
	@mkdir -p "$(VST3_DEST)"
	@rm -rf "$(VST3_DEST)/$(VST3_BUNDLE)"
	cp -R "$(ARTIFACTS)/VST3/$(VST3_BUNDLE)" "$(VST3_DEST)/"
	@echo "Installing AU..."
	@mkdir -p "$(AU_DEST)"
	@rm -rf "$(AU_DEST)/$(AU_BUNDLE)"
	cp -R "$(ARTIFACTS)/AU/$(AU_BUNDLE)" "$(AU_DEST)/"
	@echo "Invalidating AU cache..."
	killall -9 AudioComponentRegistrar 2>/dev/null || true
	@echo "Installing Standalone..."
	@mkdir -p "$(STANDALONE_DEST)"
	@rm -rf "$(STANDALONE_DEST)/$(STANDALONE_BUNDLE)"
	cp -R "$(ARTIFACTS)/Standalone/$(STANDALONE_BUNDLE)" "$(STANDALONE_DEST)/"
	@echo "Done. VST3 → $(VST3_DEST)"
	@echo "      AU   → $(AU_DEST)"
	@echo "      App  → $(STANDALONE_DEST)"

install-release:
	$(MAKE) BUILD_TYPE=Release install

run: all
	-killall "Take 5 Controller" 2>/dev/null; sleep 0.5
	open "$(ARTIFACTS)/Standalone/$(STANDALONE_BUNDLE)"

run-release:
	$(MAKE) BUILD_TYPE=Release run

clean:
	rm -rf $(BUILD_DIR)
