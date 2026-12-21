{
  description = "Turbo Reversi's development environment";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    nix-gl-host.url = "github:numtide/nix-gl-host";
  };

  outputs = { nixpkgs, nix-gl-host, ... }:
    let
      supportedSystems = [
        "x86_64-linux"
        "aarch64-linux"
        "aarch64-darwin"
      ];
      forAllSystems = nixpkgs.lib.genAttrs supportedSystems;

      sandopolisVersion = "0.1.0-alpha.11";
      sandopolisAssets = {
        x86_64-linux = {
          file = "sandopolis-linux-x86_64.gz";
          hash = "sha256-jIwg0uB043YLWJM8Bl1N/J3fUoEXhHs1IxdcTr89N24=";
        };
        aarch64-linux = {
          file = "sandopolis-linux-aarch64.gz";
          hash = "sha256-EhnKsdAgcZYVxqxD5A7zZuE425/S+/RyrW6wdZtEi70=";
        };
        aarch64-darwin = {
          file = "sandopolis-macos-aarch64.gz";
          hash = "sha256-sgZFCxAe/Hsw5Gxl+YaWiPwx+4xK0zUR27GVIaEAXQ0=";
        };
      };

      mkPkgs = system:
        import nixpkgs {
          inherit system;
          config.allowUnfreePredicate = pkg:
            builtins.elem (nixpkgs.lib.getName pkg) [
              "libretro-genesis-plus-gx"
            ];
        };

      mkSandopolis = pkgs: system:
        let
          asset = sandopolisAssets.${system};
          linuxRuntimeLibs = with pkgs; [
            alsa-lib
            libpulseaudio
            libxkbcommon
            wayland
            libdecor
            libglvnd
            vulkan-loader
            libx11
            libxcursor
            libxi
            libxext
            libxrandr
          ];
        in
        pkgs.stdenvNoCC.mkDerivation {
          pname = "sandopolis";
          version = sandopolisVersion;

          src = pkgs.fetchurl {
            url = "https://github.com/pixel-clover/sandopolis/releases/download/v${sandopolisVersion}/${asset.file}";
            inherit (asset) hash;
          };

          dontUnpack = true;

          nativeBuildInputs = [ pkgs.gzip ]
            ++ pkgs.lib.optionals pkgs.stdenv.hostPlatform.isLinux [
              pkgs.patchelf
              pkgs.makeWrapper
            ];

          installPhase = ''
            mkdir -p "$out/bin"
            gzip -dc "$src" > "$out/bin/sandopolis"
            chmod +x "$out/bin/sandopolis"
          '';

          postFixup = pkgs.lib.optionalString pkgs.stdenv.hostPlatform.isLinux ''
            patchelf \
              --set-interpreter "${pkgs.stdenv.cc.bintools.dynamicLinker}" \
              --set-rpath "${pkgs.lib.makeLibraryPath ([ pkgs.stdenv.cc.libc ] ++ linuxRuntimeLibs)}" \
              "$out/bin/sandopolis"
            wrapProgram "$out/bin/sandopolis" \
              --prefix LD_LIBRARY_PATH : "${pkgs.lib.makeLibraryPath linuxRuntimeLibs}"
          '';
        };
    in
    {
      packages = forAllSystems (system:
        let
          pkgs = mkPkgs system;
        in
        pkgs.lib.optionalAttrs (builtins.hasAttr system sandopolisAssets) {
          sandopolis = mkSandopolis pkgs system;
        }
      );

      devShells = forAllSystems (system:
        let
          pkgs = mkPkgs system;
          pythonEnv = pkgs.python3.withPackages (ps: [ ps.pillow ]);
          hasBlastem = pkgs.lib.meta.availableOn pkgs.stdenv.hostPlatform pkgs.blastem;
          hasRetroarch = pkgs.lib.meta.availableOn pkgs.stdenv.hostPlatform pkgs.retroarch-bare;
          hasGenesisCore = pkgs.lib.meta.availableOn pkgs.stdenv.hostPlatform pkgs.libretro.genesis-plus-gx;
          hasSandopolis = builtins.hasAttr system sandopolisAssets;
          sandopolisPkg = mkSandopolis pkgs system;

          nixglhostPkg =
            if pkgs.stdenv.hostPlatform.isLinux && builtins.hasAttr system nix-gl-host.packages then
              nix-gl-host.packages.${system}.default
            else
              null;

          wrapGl = name: pkg: extraEnv:
            if nixglhostPkg == null then
              pkg
            else
              pkgs.writeShellScriptBin name ''
                ${extraEnv}
                if [ ! -e /etc/NIXOS ]; then
                  exec "${nixglhostPkg}/bin/nixglhost" "${pkg}/bin/${name}" "$@"
                fi
                exec "${pkg}/bin/${name}" "$@"
              '';

          blastemPkg = wrapGl "blastem" pkgs.blastem ''
            if [ -n "''${WAYLAND_DISPLAY:-}" ] && [ -z "''${SDL_VIDEODRIVER:-}" ]; then
              export SDL_VIDEODRIVER=wayland
            fi
          '';
          retroarchPkg = wrapGl "retroarch" pkgs.retroarch-bare "";
          sandopolisWrapped = wrapGl "sandopolis" sandopolisPkg "";

          basePackages = [
            pythonEnv
            pkgs.gnumake
            pkgs.git
            pkgs.pre-commit
            pkgs.uv
            pkgs.ruff
            pkgs.clang-tools
            pkgs.cppcheck
          ]
          ++ pkgs.lib.optional hasBlastem blastemPkg
          ++ pkgs.lib.optional hasRetroarch retroarchPkg
          ++ pkgs.lib.optional hasGenesisCore pkgs.libretro.genesis-plus-gx;

          baseShellHook =
            pkgs.lib.optionalString hasGenesisCore ''
              export LIBRETRO_CORE="${pkgs.libretro.genesis-plus-gx}/lib/retroarch/cores/genesis_plus_gx_libretro${pkgs.stdenv.hostPlatform.extensions.sharedLibrary}"
            ''
            + ''
              echo "Turbo Reversi's development shell"
              echo "Common commands (Docker is needed on the host machine for 'make rom'):"
              echo "  make all             # Regenerate game assets and build ROM"
              echo "  make assets          # Regenerate game assets"
              echo "  make rom             # Compile ROM (with Dockerized SGDK)"
              echo "  make test            # Build ROM and run headless verification"
              echo "  make lint            # Run linters on C and Python files"
              echo "  make play            # Launch ROM in BlastEm (or \$EMU)"
              echo "  make play-retroarch  # Launch ROM in RetroArch"
              echo "  make clean           # Remove out/ directory and generated files"
            '';
        in
        {
          default = pkgs.mkShell {
            packages = basePackages;
            shellHook = baseShellHook;
          };
        }
        // pkgs.lib.optionalAttrs hasSandopolis {
          sandopolis = pkgs.mkShell {
            packages = basePackages ++ [ sandopolisWrapped ];
            shellHook = baseShellHook + ''
              export EMU=sandopolis
              echo "  EMU=sandopolis       # Enable Sandopolis emulator (for 'make play')"
            '';
          };
        }
      );

      formatter = forAllSystems (system: nixpkgs.legacyPackages.${system}.nixfmt);
    };
}
