{ lib, stdenv, cmake, ninja, qpdf, cmark-gfm, kdePackages, enableEvidenceRunner ? false }:

stdenv.mkDerivation {
  pname = "zettick";
  version = "0.2.0";
  src = lib.fileset.toSource {
    root = ../.;
    fileset = lib.fileset.unions [
      ../CMakeLists.txt ../src ../qml ../data ../tests
    ];
  };
  nativeBuildInputs = [ cmake ninja qpdf kdePackages.wrapQtAppsHook ];
  buildInputs = with kdePackages; [
    qtbase qtdeclarative qtwayland qtshadertools
    kirigami kconfig kcolorscheme kstatusnotifieritem kwindowsystem qqc2-desktop-style plasma-integration
  ] ++ [ cmark-gfm ];
  doCheck = true;
  cmakeFlags = [ "-DQPDF_EXECUTABLE=${lib.getExe qpdf}" ] ++ lib.optional enableEvidenceRunner "-DZETTICK_INSTALL_TEST_RUNNER=ON";
  preCheck = ''
    export QML_IMPORT_PATH="$NIXPKGS_QT6_QML_IMPORT_PATH"
  '';
  meta = {
    description = "Native Markdown sticky notes for KDE Plasma";
    license = lib.licenses.gpl3Plus;
    mainProgram = "zettick";
    platforms = [ "x86_64-linux" ];
  };
}
