CXXFLAGS = -std=c++17 -O2 -march=native -Wall -Wextra
CORE = core/match.h core/bot.h core/brain.h
GENERATIONS ?= 300
TEAMS ?= learned
SEED ?= $(shell date +%s)
ESP_CXX = $(lastword $(sort $(wildcard $(HOME)/.arduino15/packages/esp32/tools/esp-rv32/*/bin/riscv32-esp-elf-g++)))
ESP_FLAGS = -std=c++17 -Os -Wall -Wextra -mabi=ilp32 -fno-exceptions -fno-rtti
ESP_SIZE = $(ESP_CXX:g++=size)

# Compares the game with real football.
realism:
	@mkdir -p build
	@$(CXX) -std=c++17 -O2 -o build/stats tools/stats.cpp
	@./build/stats

.PHONY: school realism night play play3d live live3d update flash firmware match train test sanitize esp-check clean

play: match
	@xdg-open viewer/match.html

match: build/sim
	@./build/sim --seed $(SEED) --teams $(TEAMS) --replay viewer/replay.js
	@# One self-contained page: sandboxed browsers cannot load a second file.
	@sed -e '/<script src="replay.js">/{' -e 's/.*/<script>/' -e 'r viewer/replay.js' -e 'a </script>' -e '}' viewer/index.html > viewer/match.html

# The same match in 3D: third-person camera, slide tackles, dives.
play3d: build/sim
	@./build/sim --seed $(SEED) --teams $(TEAMS) --replay viewer/replay.js
	@python3 tools/pack3d.py
	@xdg-open viewer/match3d.html

build/sim: tools/sim.cpp $(CORE) $(wildcard brains/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ tools/sim.cpp

build/train: tools/train.cpp $(CORE)
	@mkdir -p build brains
	$(CXX) $(CXXFLAGS) -O3 -pthread -o $@ tools/train.cpp

# Start again from random weights, without a coach. REPLACES the teams in brains/.
train: build/train
	@./build/train $(GENERATIONS)

# From zero, the way our teams really began: copy a coach first, then practise.
# REPLACES the teams in brains/.
build/copy: tools/copy.cpp $(CORE)
	@mkdir -p build brains
	$(CXX) $(CXXFLAGS) -O3 -o $@ tools/copy.cpp

school: build/copy build/train
	@./build/copy attacking brains/c3.weights
	@./build/copy patient brains/c6.weights
	@./build/train $(GENERATIONS) --resume

# Simulate nights of on-chip learning, to choose its settings.
night: tools/night.cpp core/learner.h $(CORE) $(wildcard brains/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -O3 -pthread -o build/night tools/night.cpp
	@./build/night

test: build/sim
	@./build/sim --test

# The same tests, but crash on number overflows and out-of-range array access.
sanitize: tools/sim.cpp $(CORE)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -g -fsanitize=undefined -fsanitize-undefined-trap-on-error -o build/sim-sanitize tools/sim.cpp
	@./build/sim-sanitize --test

# Compiles the shared core for the chips. Flashes nothing.
esp-check: $(CORE)
	@mkdir -p build
	@printf '#include "../brains/c3.h"\n#include "../brains/c6.h"\nusing namespace cf;\nvoid tick(Match& m, Events& e) {\n  step(m, think(lookFrom(m, 0), BRAIN_C3), think(lookFrom(m, 1), BRAIN_C6), e);\n}\n' > build/esp.cpp
	$(ESP_CXX) $(ESP_FLAGS) -march=rv32imc_zicsr_zifencei -c build/esp.cpp -o build/esp-c3.o
	$(ESP_CXX) $(ESP_FLAGS) -march=rv32imac_zicsr_zifencei -c build/esp.cpp -o build/esp-c6.o
	@$(ESP_SIZE) build/esp-c3.o build/esp-c6.o

clean:
	rm -rf build viewer/replay.js viewer/match.html viewer/match3d.html

# The real chips. Ports are found by asking each board what it is.
ARDUINO = $(firstword $(shell command -v arduino-cli) $(wildcard $(HOME)/.local/share/flatpak/app/cc.arduino.IDE2/x86_64/stable/*/files/arduino-ide/resources/app/lib/backend/resources/arduino-cli))
BUILD_CHIP = "$(ARDUINO)" compile --warnings default --build-property "compiler.cpp.extra_flags=-I$(CURDIR)" --build-property "compiler.optimization_flags=-O2" firmware/team

# The live page, packed for the chip.
firmware/team/page.h: viewer/index.html tools/page.py
	@python3 tools/page.py

firmware: firmware/team/page.h
	$(BUILD_CHIP) --fqbn esp32:esp32:esp32c3 --output-dir build/c3
	$(BUILD_CHIP) --fqbn esp32:esp32:esp32c6:PartitionScheme=min_spiffs --output-dir build/c6

# New program, same brains: keeps everything the chips have learned.
update: firmware
	@./tools/flash.sh update

# Starts again with the laptop's teams. ERASES everything the chips learned.
flash: firmware
	@./tools/flash.sh

# Watch the chips play. They don't need the laptop, only power.
live: build/sim
	@python3 tools/live.py

# The same, in 3D.
live3d: build/sim
	@python3 tools/live.py --3d
