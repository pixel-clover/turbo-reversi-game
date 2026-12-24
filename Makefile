.PHONY: help assets rom bench-ai unit-test test lint format play play-retroarch clean setup-hooks test-hooks

SGDK_IMAGE ?= ghcr.io/stephane-d/sgdk:latest
ROM_OUT := out/turbo-reversi.smd
EMU ?= blastem
LIBRETRO_CORE ?= $(firstword $(wildcard \
	/usr/lib/libretro/genesis_plus_gx_libretro.so \
	/usr/lib/x86_64-linux-gnu/libretro/genesis_plus_gx_libretro.so \
	$(HOME)/.config/retroarch/cores/genesis_plus_gx_libretro.so))
C_SOURCES := $(wildcard src/*.c src/*.h src/boot/rom_head.c tests/*.c tests/stub/*.h)

.DEFAULT_GOAL := help

help: ## Show the help messages for all targets
	@grep -E '^[a-zA-Z0-9_-]+:.*?## ' Makefile | awk 'BEGIN {FS = ":.*?## "}; {printf "  %-16s %s\n", $$1, $$2}'

assets: ## Regenerate game assets
	@python3 scripts/prepare_assets.py

rom: assets ## Compile the Genesis ROM (with Dockerized SGDK)
	@if [ src/version.h -nt out/rom_head.o ]; then rm -f out/rom_head.o out/rom_head.bin; fi
	@docker run --rm --user $$(id -u):$$(id -g) -e HOME=/tmp -v "$$(pwd):/src" -w /src $(SGDK_IMAGE)
	@cp out/rom.bin $(ROM_OUT)

bench-ai: ## Benchmark game AI searches on the (emulated) Genesis CPU
	@mkdir -p out/bench/src/boot
	@cp src/*.h src/ai.c src/reversi.c src/puzzles.c out/bench/src/
	@cp src/boot/rom_head.c out/bench/src/boot/
	@cp tests/bench_ai.c out/bench/src/main.c
	@docker run --rm --user $$(id -u):$$(id -g) -e HOME=/tmp -v "$$(pwd)/out/bench:/src" -w /src $(SGDK_IMAGE)
	@LIBRETRO_CORE="$(LIBRETRO_CORE)" python3 scripts/verify_genesis.py --bench-ai

unit-test: ## Run host C unit/regression tests and Python asset tests
	@mkdir -p out
	@gcc -Wall -Wextra -Werror -std=c99 -O2 -fstack-protector-strong \
		-Itests/stub -Isrc tests/test_game.c src/reversi.c src/ai.c src/puzzles.c src/save.c \
		-o out/test_game
	@./out/test_game
	@python3 -m unittest discover -s tests -p "test_*.py" -v

test: unit-test rom ## Run unit tests, build the ROM, and run headless verification
	@LIBRETRO_CORE="$(LIBRETRO_CORE)" python3 scripts/verify_genesis.py

lint: ## Run linter checks
	@ruff check --isolated --select E4,E7,E9,F scripts tests
	@clang-format --dry-run --Werror $(C_SOURCES)
	@cppcheck --enable=warning,performance,portability --error-exitcode=1 \
		--suppress=missingIncludeSystem --suppress=missingInclude --inline-suppr \
		-I src src/

format: ## Format C source files with clang-format
	@clang-format -i $(C_SOURCES)

play: rom ## Build and launch the ROM in BlastEm (or $(EMU))
	@$(EMU) $(ROM_OUT)

play-retroarch: rom ## Build and launch the ROM in RetroArch
	@test -f "$(LIBRETRO_CORE)" || { echo "Missing Genesis libretro core. Set LIBRETRO_CORE=/path/to/genesis_libretro.so" >&2; exit 1; }
	@retroarch -L "$(LIBRETRO_CORE)" $(ROM_OUT)

clean: ## Remove build outputs and generated resource files
	@rm -rf out res/gen res/resources.h res/resources.rs res/resources.s res/resources.d res/*.o

setup-hooks: ## Install Git hooks (pre-commit and pre-push)
	@echo "Installing Git hooks..."
	@pre-commit install --hook-type pre-commit
	@pre-commit install --hook-type pre-push
	@pre-commit install-hooks

test-hooks: ## Run Git hooks on all files manually
	@echo "Running Git hooks..."
	@pre-commit run --all-files
