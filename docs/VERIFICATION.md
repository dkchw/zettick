# Zettick 0.2 redesign verification

The checkout initially contained the revised contract as ZETTICK-REDESIGN-SPEC.md. It was copied verbatim to [REDESIGN.md](REDESIGN.md), the requested canonical path. The [0.1 handoff](../ZETTICK-DESIGN.md) is historical. The original [Guide.md](../Guide.md) retains the broader product scope.

## Home Manager application launcher

A disposable Home Manager profile built with only `programs.zettick.enable = true;` contained the packaged desktop entry, executable and hicolor icon. The entry passed `desktop-file-validate`. With that profile on the XDG search path, KDE Frameworks 6 listed exactly one visible **Applications → Utilities → Zettick** entry using Plasma’s application-menu definition. Its command and icon both resolved through the profile. The check used a private menu cache and D-Bus session. It did not activate a user generation.

## Multiple selections and bookmark levels

The C++ PDF suite reported **16 passed, 0 failed**, including setup and cleanup. It reopened the exported PDFs and compared their physical page identifiers with the preview. The three-level fixture includes an unlinked chapter heading, differently nested branches, and two same-page bookmarks whose titles sanitize to the same filename. All selected files survived, including overlapping parent and child ranges. Empty and invalid selections produced no files. [Three-level test PDF](../tests/fixtures/chapters.pdf)

| Entire-file choice | Verified ranges in the three-level fixture |
| --- | --- |
| Through level 1 | 1, 2–6, 7–8 |
| Through level 2 | 1, 2–4, 5–6, 7–8 |
| All levels | 1, 2, 3–4, 5–6, 7–8 |

The Plasma Wayland QML run reported **16 passed, 0 failed**. It checked and unchecked section rows, exported one and then two selected sections, switched the whole-file preview to top-level bookmarks, and exported again. Changing manual boundaries or loading another PDF cleared the old selections. Screenshots were captured at 640×650 logical pixels and 100% scaling. [Individual selection](evidence/pdf-multiple.png) · [Chapter-level preview](evidence/pdf-chapters.png)

## Empty-note editor focus and startup warnings

Clicking **Write a note** previously switched to Edit and raised a QML exception. The action’s `source` argument shadowed the Markdown editor. A regression test reproduced both reported messages, then verified that clicking the same button focuses the editor and immediately typing a space updates the note. The native Plasma Wayland run reported **16 passed, 0 failed** including setup and cleanup.

Clean-profile launches on the host and in Distrobox did not reproduce the repeated `qmlRegisterType` messages. The reported menu height binding is in KDE’s desktop Menu.qml. Compact-mode and More actions menu interaction passed on Wayland. The accessibility subscription message comes from Qt’s AT-SPI bridge. A packaged run with an existing note opened and read a PDF through the host portal. Desktop app-ID discovery by a host without an installed Zettick desktop entry remains a limitation of checkout-only use.

## PDF tools and KDE window controls

The native Qt Quick suite on Plasma Wayland reported **15 passed, 0 failed**, including setup and cleanup. At 150% scaling it opened the note’s More actions menu, verified PDF tools was its sole entry, opened the PDF window, delivered a local file URL to both drop targets, enabled page numbers, and exported a selected bookmark. The drop tests used Qt drag-and-drop events. A physical drag from Dolphin remains unverified. The clipboard content check ran in the isolated offscreen suite. [Outline screenshot](evidence/pdf-outline.png) · [Split PDF screenshot](evidence/pdf-split.png)

The pinned offline flake check and build passed all three CTest suites. The note suite took 0.08 s, PDF took 1.80 s and the offscreen window suite took 6.24 s. The installed binary references the pinned qpdf 12.4.2 executable in its Nix runtime closure.

The eight-page fixture has a cover, a parent bookmark, a child bookmark and a second top-level bookmark. The C++ PDF suite reported **9 passed, 0 failed**, including setup and cleanup. For all six combinations of mode and cut method, it reopened the exports and compared the page identifiers in order. It also exercised repeat exports, externally replaced input, invalid cut pages, unreadable PDF content and manual splitting of a document without bookmarks. [Bookmarked test PDF](../tests/fixtures/field-guide.pdf)

A packaged run with an existing checklist opened the host KDE file chooser from Distrobox. The test identified the chooser by the KDE portal process on the accessibility bus, entered the fixture’s full path, and checked the resulting Markdown for `Reference (p. 5)`. The test also opened the host KDE export-folder chooser, cancelled it, and confirmed the destination still showed Desktop. The app exited normally. An earlier in-process KDE chooser crashed inside KDirModel while resolving a typed path. The isolated launcher now delegates that dialog to the host through Plasma’s portal integration.

Keep Above Others belongs to KDE’s title bar and compositor shortcuts. The in-app action and its help dialog have been removed.

## Companion toolbar and application icon

A direct toggle beside Settings opens and closes the companion pane. On Plasma Wayland, activating the real packaged button through AT-SPI changed its checked state and kept the checklist in Read. The QML suite also clicked the companion button in Split and at the 240 px minimum width. At 360, 600 and 900 logical px, the tests measured three equal-width tabs and verified that their widths increased at each size. [Packaged window with the companion open](evidence/companion-toolbar.png) · [900 px Split layout in the QML fixture](evidence/wide-toolbar.png)

The packaged desktop entry names the supplied checklist artwork. The package installs seven hicolor PNG sizes and embeds a fallback icon. The live Plasma StatusNotifier item exported seven icon pixmaps. A sampled pixel from the 32 px tray image matched the installed artwork, and tray activation still showed and hid the window.

The pinned flake check and build passed, including both CTest suites. The native Wayland QML run reported 12 passes including setup and cleanup. The separate source-wrap test emitted one content-width binding warning. The earlier KDE cursor warning also remains observable.

## Earlier visual recheck

The original screenshots showed a gray window, a wide mode selector and tiny crossed boxes. The isolated launcher hid the active desktop configuration. A real launch with an existing note also exposed a nested checkbox drawn at the end of the preceding line. The fixture that filled a window after creating it had missed that case.

The launcher now preserves the KDE theme search path while opening the checkout’s own settings by absolute path. The toolbar switches between tabs and a mode menu. The preview draws each mapped task with one Qt Quick checkbox and measures its target after text layout. The new saved-note test compares the target with the actual text rectangle and clicks it. A separate test selects a task label by double-click and verifies that the text contains only the selected word.

Settings opens as a native transient window. At 240×180 the previous in-note dialog left only 25 logical pixels for its entire form. The new test opens Settings from that size and checks its independent usable height.

## Native Plasma Wayland

The packaged application was exercised against the existing Plasma session and real StatusNotifier host using disposable XDG directories. The Wayland trace showed an ordinary xdg-toplevel, app ID `org.zettick.Zettick`, and decoration mode 2, meaning server-side decoration.

| Check | Observed result |
| --- | --- |
| Silent startup | Both `--background` and `--autostart` started with zero visible windows and no toplevel request before activation. |
| Tray activation | Plasma registered the Zettick StatusNotifier item. Calling its real activation endpoint showed and hid the fixture window. |
| Single instance | A second plain launch showed the existing window. Forwarded hide, toggle, and quit worked. Diagnostics confirmed the process had exited. |
| Tray-disabled fallback | Background launch with the tray disabled showed a window. |
| Session | A seeded session opened in Split at 600×480 logical px through tray activation. |
| Native QML fixture | Qt Quick Test on Wayland with the KDE desktop style reported eleven passes, including setup and cleanup. Synthetic fixture inputs checked pointer toggling, a synthetic Space key routed through the focused window, accessible name and checked state, undo, editor/companion separation, and wrapping. A physical keyboard and screen reader were outside this test. |
| Desktop accessibility bus | AT-SPI exposed both named task controls as checkboxes, with the correct initial states. Invoking Toggle on the unchecked task updated its accessible state and changed exactly one byte in the fixture file. |
| Qt warning | Some selection changes emit `QTextCursor::setPosition: Position '-1' out of range`. A debugger backtrace reached the KDE desktop TextArea’s mobile selection-handle binding calling `positionToRectangle`. Word selection, toggle and undo passed. |

The host reported two 1× external displays and a 1.5× built-in panel. The packaged checkout launcher on Plasma reported a 360×600 Wayland window with view color `#1b1b23`, matching the desktop’s configured KDE View background. The study notes in these captures are synthetic.

- [Packaged application with KWin decorations](evidence/packaged-read.png)
- [Settings client area](evidence/settings.png)

The following Qt client-area captures use the KDE Controls style on Wayland. The column widths are logical pixels. The linked dimensions are measured image pixels. The additional scale runs used Qt’s process-level scale factor without changing the user’s monitor settings. KWin reduced the available logical height in the 200% run.

| Desktop colors and scale | Read at 240 | Read at 360 | Split at 600 | Split at 900 |
| --- | --- | --- | --- | --- |
| Stylix 100% | [240×600](evidence/read-240.png) | [360×600](evidence/read-360.png) | [600×600](evidence/split-600.png) | [900×600](evidence/split-900.png) |
| Breeze Light 125% | [300×750](evidence/light-125-read-240.png) | [450×750](evidence/light-125.png) | [750×750](evidence/light-125-split-600.png) | [1125×750](evidence/light-125-split-900.png) |
| Stylix 150% | [360×900](evidence/desktop-150-read-240.png) | [540×900](evidence/desktop-150.png) | [900×900](evidence/desktop-150-split-600.png) | [1350×900](evidence/desktop-150-split-900.png) |
| Breeze Light 200% | [480×1052](evidence/light-200-read-240.png) | [720×1052](evidence/light-200-read-360.png) | [1200×1052](evidence/light-200.png) | [1800×1052](evidence/light-200-split-900.png) |

Live Stylix changes, physical Alt+F4, edge and corner resize, minimize/restore, screen unplug, compositor logout, real login, and watcher restart remain unverified. KWin’s Keep Above menu or a Window Rule is the supported pin fallback. The app exposes no confirmed pin state.

## Packaging and data

The staged `nix flake check` and `nix build` passed. CTest passed both suites, with 0.15 s for Note and 5.82 s for the offscreen QML run. The C++ run reported nine passes including setup and cleanup. Regression cases cover truncated multibyte UTF-8 at EOF and nested image alternative text in addition to the original storage and source-mapping cases.

- The Qt C++ and QML suites exercise the original task source positions, exact byte diffs, stale action rejection, CRLF, invalid UTF-8, external-write conflict recovery, private drafts and document ownership, mode switching, and narrow source wrapping.
- The Home Manager module evaluated against the pinned package set and an available Home Manager module tree. It generated the KConfig file and a single desktop entry pointing to the wrapped binary with `--autostart`. The local Home Manager snapshot warned about the mismatch between its release and locked nixpkgs. The user’s home configuration was never activated.
- The package uses KDE StatusNotifierItem, KWindowSystem, and Plasma’s Qt integration. A published GitHub reference was unavailable for this checkout. [KDE StatusNotifierItem](https://api.kde.org/kstatusnotifieritem.html), [KDE KWindowSystem](https://api.kde.org/kwindowsystem.html), [XDG Desktop Autostart](https://specifications.freedesktop.org/autostart/latest/).

## Performance spot check

These earlier measurements predate the visual recheck. Median wall times came from seven revisions per fixture size in the development build. Editing includes parsing and writing the recovery draft. Commit includes baseline comparison and atomic replacement. Rendering, memory, idle CPU, and slower storage were outside this measurement.

| Source lines | Tasks | Edit and draft | Markdown commit |
| ---: | ---: | ---: | ---: |
| 100 | 10 | 4 ms | 3 ms |
| 1,000 | 100 | 7 ms | 4 ms |
| 10,000 | 1,000 | 35 ms | 4 ms |

## Open scope

- The sample still has one checklist and one companion file per library. Separate note creation, clipboard-to-new-note, the manager, and a UUID-based library follow the acceptance gates.
- Private drafts are scoped to the canonical library and document. Unassigned older drafts are preserved and surfaced by path for manual recovery. Conflict comparison and saving a recovered copy are available. In-place overwrite with backup, automatic draft association, and linked external documents remain open. Non-cooperating editors can still race the external comparison and atomic commit.
- Dedicated scrolling for wide tables and code, richer import/paste commands, expanded parser edge cases, IME validation, and screen-reader testing remain open.
- Parsing and draft writes are synchronous. Worker revisions and full performance acceptance remain open. A failed save leaves the window reachable or asks before quitting with a preserved draft.
