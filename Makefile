# HALOCLINE — 64k Intro Makefile (Linux x86-64, Ubuntu 26.04, Vulkan 1.4 + RTX 4080 SUPER)
CC       := gcc
CFLAGS   := -O2 -march=native -fopenmp -I/usr/include/freetype2 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -Wno-missing-field-initializers
DEVFLAGS := -DHALOCLINE_DEV -g
LIBS     := -lX11 -lasound -lm -lpthread -ldl -fopenmp

.PHONY: all dev release synth_test shaders_pack clean test

all: dev

build:
	@mkdir -p build

synth_test: build src/synth.h src/score.h tools/synth_test.c
	$(CC) -O3 -march=native -ffast-math -fopenmp -Wall -Wextra -Wno-unused-function -o build/synth_test tools/synth_test.c -lm -fopenmp

dev: build src/main.c src/vk_loader.h src/platform.h src/shader_rt.h src/l3_sculpt.h src/mesh_gen.h src/nrc.h src/devtools.h src/synth.h src/score.h
	$(CC) $(CFLAGS) $(DEVFLAGS) -o build/halocline_dev src/main.c $(LIBS)
	@echo "Built build/halocline_dev ($$(stat -c %s build/halocline_dev) bytes)"

shaders_pack: tools/pack_shaders.py $(wildcard src/shaders/*.glsl src/shaders/*.comp)
	python3 tools/pack_shaders.py

release: build shaders_pack src/main.c src/vk_loader.h src/platform.h src/shader_rt.h src/l3_sculpt.h src/mesh_gen.h src/nrc.h src/synth.h src/score.h tools/build_release.sh
	bash tools/build_release.sh

test: dev
	./build/halocline_dev --sweep --size 1920x1080

clean:
	rm -rf build src/shaders_packed.h
