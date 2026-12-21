.PHONY: help all assets rom test lint format play play-retroarch clean setup-hooks test-hooks

SGDK_IMAGE ?= ghcr.io/stephane-d/sgdk:latest
ROM_OUT := out/turbo-reversi.md
EMU ?= blastem
LIBRETRO_CORE ?= $(firstword $(wildcard \
	/usr/lib/libretro/genesis_plus_gx_libretro.so \
	/usr/lib/x86_64-linux-gnu/libretro/genesis_plus_gx_libretro.so \
	$(HOME)/.config/retroarch/cores/genesis_plus_gx_libretro.so))
C_SOURCES := $(wildcard src/*.c src/*.h src/boot/rom_head.c)

.DEFAULT_GOAL := help

help: ## Show the help messages for all targets
	@grep -E '^[a-zA-Z0-9_-]+:.*?## ' Makefile | awk 'BEGIN {FS = ":.*?## "}; {printf "  %-16s %s\n", $$1, $$2}'

all: assets rom ## Regenerate assets and build the Genesis ROM

assets: ## Regenerate game assets
	@python3 tools/prepare_assets.py

rom: ## Compile the Genesis ROM (with Dockerized SGDK)
	@docker run --rm --user $$(id -u):$$(id -g) -e HOME=/tmp -v "$$(pwd):/src" -w /src $(SGDK_IMAGE)
	@cp out/rom.bin $(ROM_OUT)

test: all ## Build the ROM and run headless verification
	@LIBRETRO_CORE="$(LIBRETRO_CORE)" python3 scripts/verify_genesis.py

lint: ## Run linter checks
	@ruff check --isolated --select E4,E7,E9,F tools scripts
	@clang-format --dry-run --Werror $(C_SOURCES)
	@cppcheck --enable=warning,performance,portability --error-exitcode=1 \
		--suppress=missingIncludeSystem --suppress=missingInclude --inline-suppr \
		-I src src/

format: ## Format C source files with clang-format
	@clang-format -i $(C_SOURCES)

play: all ## Build and launch the ROM in BlastEm (or $(EMU))
	@$(EMU) $(ROM_OUT)

play-retroarch: all ## Build and launch the ROM in RetroArch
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
