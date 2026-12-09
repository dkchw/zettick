# Install Zettick from your flake

Zettick exports an `x86_64-linux` package and a Home Manager module. The module installs the app and can manage its settings and login startup. Use the NixOS or standalone Home Manager example that matches how you already activate your configuration. Run installation commands from your configuration flake on the host, with the Nix features `nix-command` and `flakes` enabled.

## 1. Add the Zettick input

For the current local checkout, you can vendor the build inputs into your configuration flake today. Run this from the configuration flake’s root, choosing an unused `vendor/zettick` directory. The host path below is the one for this checkout.

```sh
zettick_src=/home/dkchw/Documents/Code/Ongoing/Repo/zettick
mkdir -p vendor/zettick
for entry in flake.nix flake.lock CMakeLists.txt LICENSE nix src qml data tests; do
  cp -R "$zettick_src/$entry" vendor/zettick/
done
```

Add this entry to your existing flake’s `inputs`.

```nix
zettick.url = "path:./vendor/zettick";
```

The allowlist keeps the checkout’s private `.local/` notes, recovery drafts and settings outside the flake source. In a Git-backed configuration, stage `vendor/zettick` and any new module files before evaluating. Nix reads tracked files from a Git flake. To update a vendored copy later, refresh those build inputs and review the diff, including files removed upstream.

**Using Git instead.** The checkout has `origin` configured as `dkchw/zettick`. Once a commit containing the flake and all build inputs is available there, you can use the following input in place of the vendored one. During this handoff the application files were untracked locally, so the guide’s verified path uses the vendored source.

```nix
zettick.url = "github:dkchw/zettick";
```

Include `zettick` in your existing `outputs` arguments, such as `outputs = { self, nixpkgs, home-manager, zettick, ... }:`. Keep your existing nixpkgs and Home Manager inputs. Zettick’s module builds with your configuration’s `pkgs` by default. To use the exact package from Zettick’s own locked nixpkgs, set `programs.zettick.package = zettick.packages.x86_64-linux.default;` in an inline module where the `zettick` input is in scope.

## 2. Configure the app

For either Home Manager setup below, create `home/zettick.nix` in your configuration flake.

```nix
{
  programs.zettick.enable = true;
}
```

After you switch to that Home Manager generation, search for **Zettick** in the KDE Application Launcher or open **Utilities → Zettick**. Home Manager installs the package’s desktop entry and icon through your profile, just as it does for other desktop applications.

**Login startup is optional.** Set `programs.zettick.autostart = true;` if you also want Zettick to start at sign-in. It starts in the tray by default. Set `programs.zettick.settings.general.startupAction = "show";` to open the window at login, or use `"restore"` to follow its saved visibility. [Module options](../nix/home-manager.nix)

## 3A. Home Manager inside NixOS

Inside your existing `nixpkgs.lib.nixosSystem` modules list, include Home Manager once and extend your user’s module imports. Replace `dkchw` with your NixOS username. Keep your other host and home modules in place.

```nix
modules = [
  ./configuration.nix
  home-manager.nixosModules.home-manager
  {
    home-manager.users.dkchw.imports = [
      zettick.homeManagerModules.default
      ./home/zettick.nix
    ];
  }
];
```

For a Git configuration using the vendored example, stage the new source and module. Update the lock, build the configuration, then activate the generation you intend to use. Replace `HOST` with the name under your flake’s `nixosConfigurations`.

```sh
git add -- vendor/zettick home/zettick.nix
nix flake lock
nixos-rebuild build --flake '.#HOST'
sudo nixos-rebuild switch --flake '.#HOST'
```

## 3B. Standalone Home Manager

If you already use `homeConfigurations`, add the two Zettick imports to the existing home configuration. The example assumes your current `./home.nix` defines the username, home directory and state version.

```nix
homeConfigurations.dkchw = home-manager.lib.homeManagerConfiguration {
  pkgs = nixpkgs.legacyPackages.x86_64-linux;
  modules = [
    ./home.nix
    zettick.homeManagerModules.default
    ./home/zettick.nix
  ];
};
```

Use your existing configuration name in place of `dkchw`. The commands below use the vendored source in a Git-backed configuration.

```sh
git add -- vendor/zettick home/zettick.nix
nix flake lock
home-manager build --flake '.#dkchw'
home-manager switch --flake '.#dkchw'
```

Review and commit the configuration changes and lock file together. For a published Git input, `nix flake update zettick` advances its locked revision when you choose to upgrade.

## Package-only NixOS installation

If you prefer to change settings inside Zettick, use the flake input from step 1 and add this inline module to the NixOS `modules` list. This route only requires the Zettick input and your existing nixpkgs. Build and switch your host configuration as in 3A.

```nix
({ pkgs, ... }: {
  environment.systemPackages = [
    zettick.packages.${pkgs.stdenv.hostPlatform.system}.default
  ];
})
```

## Launch and verify

From a KDE Plasma session, launch **Zettick** in the application menu, or use the terminal.

```sh
zettick --show
zettick --diagnostics
```

On Plasma Wayland, look for `platform=wayland` and `windowVisible=true`. The installed package includes the desktop entry, icons and qpdf. Home Manager writes `zettick/zettickrc` under your XDG config directory, and an `autostart/org.zettick.Zettick.desktop` entry when enabled. Edit managed settings in your flake and switch again.

**Where your notes go.** The installed default is `$XDG_DATA_HOME/zettick/notes/`, normally `~/.local/share/zettick/notes/`. The checkout launcher uses the project’s `.local/`, so the first installed launch can show an empty checklist. To continue using your checkout’s library, set `programs.zettick.settings.storage.directory` to its absolute host path ending in `.local/data/zettick`. Quit the checkout instance with `./run-local --quit` before opening that same library with the installed app. The library lock permits one writer. Recovery and window state remain scoped to the launcher’s XDG state directory.

**Verification scope.** The vendored input, both Home Manager import patterns, generated settings and autostart command, and package-only NixOS option were checked in a disposable consumer flake. All three resolved to the built package, and the generated `zettickrc` was built and inspected. The available Home Manager 26.11 snapshot warned about the pinned nixpkgs 27.05 release. Keep the matching Home Manager and nixpkgs versions from your own configuration. Activation on your host and the next real login are local verification steps. [Test results](VERIFICATION.md)
