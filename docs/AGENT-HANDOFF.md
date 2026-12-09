# Zettick agent handoff

Zettick is a C++20 and Qt 6 Markdown checklist and companion note for KDE Plasma Wayland. It also has a separate local PDF workspace. Start with the repository instructions and the redesign contract. The roadmap orders future milestones, and the verification report distinguishes implemented behavior from open acceptance work. [Repository instructions](../AGENTS.md) · [Redesign contract](REDESIGN.md) · [Roadmap](ROADMAP.md) · [Verification](VERIFICATION.md)

## Find the code

| When working on | Start here | Behavior to preserve |
| --- | --- | --- |
| Read, Edit, Split and the companion pane | [NoteWindow.qml](../qml/NoteWindow.qml), [NoteToolbar.qml](../qml/NoteToolbar.qml) | Read supports selection and checkboxes. Split shows source and preview of the same note. The companion has its own file and toggle. Entering Edit from the empty placeholder must focus the source editor. |
| Markdown tasks, save and recovery | [MarkdownDocument.cpp](../src/markdown/MarkdownDocument.cpp), [Note.cpp](../src/storage/Note.cpp), [MarkdownPreview.qml](../qml/MarkdownPreview.qml) | The parser maps tasks to offsets in the original UTF-8 bytes. `Note::activateTask` checks the render-specific token and offset before changing one marker byte. Preserve conflicts and document-scoped drafts. |
| Tray, IPC, settings and session state | [main.cpp](../src/main.cpp), [src/app](../src/app), [SettingsDialog.qml](../qml/SettingsDialog.qml) | Keep config, writable session state and note content separate. Close-to-tray depends on tray availability. Keep Above Others belongs to KDE. |
| PDF outline, split and export | [PdfTools.cpp](../src/pdf/PdfTools.cpp), [PdfWindow.qml](../qml/PdfWindow.qml), [PdfDropArea.qml](../qml/PdfDropArea.qml) | QML collects input and displays the plan. The C++ worker opens a private snapshot. Preview and export use the same snapshot and page calculation. |
| Build and install | [CMakeLists.txt](../CMakeLists.txt), [flake.nix](../flake.nix), [package.nix](../nix/package.nix), [home-manager.nix](../nix/home-manager.nix) | Include new QML components in the application resource list. Keep runtime qpdf in the package closure. The local launcher writes under the checkout’s `.local/`. |

## Continue the PDF work

`readBookmarks` records the title, depth, direct destination and the page where each section starts. A grouping bookmark without a direct destination can start at its earliest linked subsection. Markdown page annotations use the direct destination. Physical PDF pages start at 1, and internal outline depths start at 0.

`makePlan` supplies the UI preview and export ranges. Individual bookmark ranges extend to the next later destination at the same or a shallower depth. The UI tracks checked row indices for the current plan and clears them on a new document, cut method or manual boundary. An empty selection disables export. Checking both a chapter and its child intentionally produces overlapping PDFs.

For whole-file bookmark export, `maxLevel = 0` means **All levels**. A positive value is the deepest included level, starting with level 1. Eligible page starts are sorted and deduplicated, front matter gets its own range when needed, and the ranges cover every page once. The selector uses real bookmark titles as examples because PDFs assign their own hierarchy.

`exportPdf` validates the selection and captures the ranges before dispatching work. One individual selection produces a PDF in the chosen directory. Multiple selections and whole-file exports stage their PDFs together, then publish the batch folder without replacing an existing result. Distinct bookmarks can produce identical ranges and sanitized filenames. Both files must survive.

## Build and test from a checkout

Run these from the repository root. The flake publishes `x86_64-linux`. Nix needs the `nix-command` and `flakes` features. The local build stages the source allowlist, compiles the package, runs all three CTest suites and creates the `result` link.

```sh
./build-local
./run-local --show
./run-local --diagnostics
```

For a fast edit/build/test cycle, stage the dev-shell inputs once. This also works with untracked application source. CMake below builds the **live checkout**, so ordinary C++ and QML edits do not require another copy. Restage if the flake, lock or Nix dependencies change.

```sh
zettick_stage=$(mktemp -d)
cp -R flake.nix flake.lock CMakeLists.txt nix src qml data tests "$zettick_stage/"
nix flake check "path:$zettick_stage"
nix develop "path:$zettick_stage"
```

Build the checkout and run CTest inside the dev shell.

```sh
export QML_IMPORT_PATH="$NIXPKGS_QT6_QML_IMPORT_PATH"
cmake -S . -B build -G Ninja -DBUILD_TESTING=ON
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

CTest’s `note` suite checks Markdown and storage. `pdf` checks exported page identities, overlap, collisions and invalid selections. `note-window` runs the QML interactions offscreen. From a live Plasma Wayland session, run the same interaction suite against the compositor and save screenshots to the ignored build directory.

```sh
mkdir -p build/evidence
QT_QPA_PLATFORM=wayland QT_QUICK_CONTROLS_STYLE=org.kde.desktop \
  ZETTICK_TEST_SCREENSHOTS="$PWD/build/evidence" \
  ./build/zettick-qml-test -input tests/qml
```

For a focused PDF UI run, append `PdfWindow::test_openDropCopyAndExport`. For a packaged smoke test, copy `run-local` to a temporary directory, link that directory’s `result` to the built package and seed `.local/data/zettick/notes/note.md` there. Open that launcher, load the fixture through the KDE chooser, and check the PDF preview and export. Quit the temporary instance with its own `run-local --quit`. This exercises the desktop wrapper with a pre-existing note without using someone’s active note library.

## Verification baseline and gaps

- The pinned offline flake check passed all three CTest suites. The PDF suite reported 16 QtTest passes and the native Wayland UI suite reported 16, both including setup and cleanup. The packaged launcher opened an existing note, loaded an eight-page PDF through the host KDE portal and extracted numbered Markdown. [Verification report](VERIFICATION.md)
- The three-level fixture has an unlinked chapter and two aliases with colliding output names. Whole-file output at chapter level must be `1 | 2–6 | 7–8`; section level must be `1 | 2–4 | 5–6 | 7–8`. Read the `/TestPage` identifiers in exported PDFs when changing the planner. [Fixture](../tests/fixtures/chapters.pdf) · [PDF tests](../tests/PdfTest.cpp)
- The PDF UI fixture delivers Qt drag events. A physical Dolphin drag and a screen-reader pass remain open. PDF outline extraction requires embedded bookmarks. Manual page cuts also work with unbookmarked PDFs. [User guide](../SAMPLE.md)
- The current note library has one checklist and one companion. The roadmap still includes independent notes and library migration. The verification report records known Qt/KDE warnings and open login, monitor and compositor checks. [Architecture](ARCHITECTURE.md) · [Open scope](VERIFICATION.md#open-scope)

For declarative deployment, follow the installation guide. The configured Git remote is separate from the local working tree. Check `git status --short` and `git ls-files` before handing someone a Git-backed flake reference. At this handoff only `LICENSE` was tracked. Keep private notes, screenshots of real user content and recovery drafts out of any published source. [Flake installation guide](INSTALL.md)
