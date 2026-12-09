{ config, lib, pkgs, ... }:

let
  inherit (lib) mkEnableOption mkIf mkOption types;
  cfg = config.programs.zettick;
  appearance = cfg.settings.appearance;
  ini = pkgs.formats.ini { };
  option = type: default: description: mkOption { inherit type default description; };
in {
  options.programs.zettick = {
    enable = mkEnableOption "Zettick Markdown sticky notes";
    package = option types.package (pkgs.callPackage ./package.nix { }) "The wrapped Zettick package.";
    autostart = mkEnableOption "starting Zettick at desktop login";
    settings = {
      general = {
        startupAction = option (types.enum [ "tray" "restore" "show" ]) "tray" "Action at login.";
        closeAction = option (types.enum [ "tray" "quit" "ask" ]) "tray" "Action when the last window closes.";
        minimizeAction = option (types.enum [ "normal" "tray" ]) "normal" "Action when minimizing.";
      };
      tray = {
        enabled = option types.bool true "Whether to register a KDE status notifier.";
        primaryAction = option (types.enum [ "toggle" "show" ]) "toggle" "Action on primary tray activation.";
      };
      appearance = {
        fontSize = option (types.ints.between 0 40) 0 "Rendered text size in points, or 0 for the system default.";
        interfaceFontSize = option (types.ints.between 0 24) 0 "Interface text size in points, or 0 for the system default.";
        monoFontSize = option (types.ints.between 0 40) 0 "Source text size in points, or 0 for the system default.";
        wrapText = option types.bool true "Wrap the checklist source editor.";
        wrapCompanion = option types.bool true "Wrap the companion editor.";
      };
      window = {
        defaultWidth = option (types.ints.between 240 4096) 360 "Initial logical width before saved geometry.";
        defaultHeight = option (types.ints.between 180 4096) 600 "Initial logical height before saved geometry.";
      };
      storage = {
        directory = option (types.strMatching "/.*") "${config.xdg.dataHome}/zettick" "Absolute directory for Markdown notes.";
        autosaveIntervalMs = option (types.ints.between 0 10000) 500 "Autosave delay in milliseconds.";
      };
    };
  };

  config = mkIf cfg.enable {
    assertions = [ {
      assertion = !cfg.autostart || cfg.settings.general.startupAction != "tray" || cfg.settings.tray.enabled;
      message = "Zettick tray-only login startup requires programs.zettick.settings.tray.enabled.";
    } ];
    home.packages = [ cfg.package ];
    xdg.configFile."zettick/zettickrc".source = ini.generate "zettickrc" {
      general = cfg.settings.general // { autostartManaged = true; };
      inherit appearance;
      inherit (cfg.settings) tray window storage;
    };
    xdg.configFile."autostart/org.zettick.Zettick.desktop" = mkIf cfg.autostart {
      text = ''
        [Desktop Entry]
        Type=Application
        Name=Zettick
        Icon=org.zettick.Zettick
        Exec=${cfg.package}/bin/zettick --autostart
        Terminal=false
      '';
    };
  };
}
