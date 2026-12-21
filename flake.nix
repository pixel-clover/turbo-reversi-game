{
  description = "Turbo Reversi's development environment";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  };

  outputs = { nixpkgs, ... }:
    let
      supportedSystems = [
        "x86_64-linux"
        "aarch64-linux"
        "aarch64-darwin"
      ];
      forAllSystems = nixpkgs.lib.genAttrs supportedSystems;
    in
    {
      devShells = forAllSystems (system:
        let
          pkgs = import nixpkgs {
            inherit system;
            config.allowUnfreePredicate = pkg:
              builtins.elem (nixpkgs.lib.getName pkg) [
                "libretro-genesis-plus-gx"
              ];
          };
          pythonEnv = pkgs.python3.withPackages (ps: [ ps.pillow ]);
          hasBlastem = pkgs.lib.meta.availableOn pkgs.stdenv.hostPlatform pkgs.blastem;
          hasRetroarch = pkgs.lib.meta.availableOn pkgs.stdenv.hostPlatform pkgs.retroarch-bare;
          hasGenesisCore = pkgs.lib.meta.availableOn pkgs.stdenv.hostPlatform pkgs.libretro.genesis-plus-gx;
        in
        {
          default = pkgs.mkShell {
            packages = [
              pythonEnv
              pkgs.gnumake
              pkgs.git
              pkgs.pre-commit
              pkgs.uv
              pkgs.ruff
              pkgs.clang-tools
              pkgs.cppcheck
            ]
            ++ pkgs.lib.optional hasBlastem pkgs.blastem
            ++ pkgs.lib.optional hasRetroarch pkgs.retroarch-bare
            ++ pkgs.lib.optional hasGenesisCore pkgs.libretro.genesis-plus-gx;

            shellHook =
              pkgs.lib.optionalString hasGenesisCore ''
                export LIBRETRO_CORE="${pkgs.libretro.genesis-plus-gx}/lib/retroarch/cores/genesis_plus_gx_libretro${pkgs.stdenv.hostPlatform.extensions.sharedLibrary}"
              '';
          };
        }
      );

      formatter = forAllSystems (system: nixpkgs.legacyPackages.${system}.nixfmt);
    };
}
