{
  description = "Native Markdown sticky notes for KDE Plasma";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; overlays = [ self.overlays.default ]; };
    in {
      homeManagerModules.default = import ./nix/home-manager.nix;
      overlays.default = final: prev: { zettick = final.callPackage ./nix/package.nix { }; };
      packages.${system} = { inherit (pkgs) zettick; default = pkgs.zettick; };
      apps.${system}.default = { type = "app"; program = "${pkgs.zettick}/bin/zettick"; };
      devShells.${system}.default = pkgs.mkShell { inputsFrom = [ pkgs.zettick ]; };
      checks.${system}.zettick = pkgs.zettick;
      formatter.${system} = pkgs.nixfmt;
    };
}
