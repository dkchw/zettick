# Zettick 0.2 — UI, lifecycle and reliability redesign

Status: proposed requirements for Codex, based on ZETTICK-DESIGN.md and AGENTS.md. This is not a source-code audit or a verified implementation. Preserve existing working behavior unless explicitly superseded below. The original Guide.md remains the broader product roadmap; this specification supersedes conflicting interaction decisions for this milestone.

> [!NOTE]
> **Updated contract (post-0.2.1):** By user request, the note view modes (`Read`, `Edit`, `Split`) and separate `Companion` pane/toggle were superseded by Obsidian-style modes: **Auto** (default, block-level Live Preview where inactive blocks render with interactive checkboxes and clicking a block edits its raw Markdown in place), **Read** (selectable rendered Markdown with interactive checkboxes), and **Edit** (raw Markdown source). `additional.md` is preserved intact as a separate note accessible from the **Note history** dialog, which also provides private, document-scoped timestamped revision snapshots (baseline before edit, throttled 60 s saves, manual checkpoints, and undoable restore). Existing `wrapCompanion` config keys remain accepted for compatibility.

## 1. Scope and order

1. Fix document modes, responsive note UI, theme consistency and checklist interaction.
2. Implement tray, login autostart, close-to-tray, single-instance activation, and KDE-managed window pinning.
3. Correct recovery isolation, save state, conflict handling and source/editor synchronization.
4. Add independent notes and migration only after the above pass. Defer workspaces, rich inline editing, advanced history and cloud sync.

## 2. UI contract

1. Use native KDE window decorations by default. One compact command bar, document viewport, fixed-height status bar. Optional annotation pane and note manager are hidden by default. Do not duplicate the title bar or show large cards in a sticky note.
2. Read = selectable rendered Markdown with interactive task controls. Edit = original Markdown source. Split = source plus preview of the SAME document. Companion notes are a separate toggle and separate Markdown file; they do not count toward checklist progress. Preserve companion content during migration.
3. Remove double-click-to-edit. Double-click selects a word, dragging selects text, Ctrl+E toggles Read/Edit, Escape dismisses transient UI without discarding edits. Buttons have tooltips and accessible names. Copy menu distinguishes original Markdown, selected text and unfinished tasks. Explicit paste/import/replace operations; never overwrite existing content on an accidental paste.
4. Responsive layout: initial 360x600 logical px, minimum target 240x180 (adapt to font/controls), compact toolbar 32–36 px, status 24–28 px, 8–12 px content padding. Use Kirigami units and adaptive minimum sizes, not rigid pixels. At narrow widths move secondary actions into overflow; use a mode menu rather than clipped three-way buttons. Split panes use a draggable splitter; stack or switch panes when insufficient width/height. Persist ratios. Never shrink document font to fit or reparse on resize. Ordinary text wraps, task labels use hanging indentation, tables/code may have local horizontal scrolling. Source wrapping and companion wrapping independent. Keep controls usable at large fonts.
5. Follow KDE/Stylix system colors and fonts by default; define semantic color roles once. Optional explicit theme override, no implicit checkout-local palette in production. Theme changes update controls, rendered text, selection, code, links, task states, dialogs and scrollbars consistently; do not reset caret or scroll. Use theme icons and Kirigami.Units, not font glyph height as icon sizing. Separate document font, monospace font and interface font. No forced Tokyo Night palette.
6. Exactly one checkbox per task; ordinary list markers remain. Checkbox target at least 28x28 logical px where practical, aligned to first line. Click checkbox toggles; click label selects text; keyboard focus + Space toggles. Focus visible and accessible role/name/state. Do not make a whole paragraph toggle or accidentally toggle links. Preserve scroll, selection, focus and cursor where valid after toggling. Failed/stale source mapping cannot mutate wrong task. Benchmark current marker hit testing; prototype explicit task controls if it fails. Avoid rewriting whole Markdown renderer without evidence.
7. Footer shows stable save status, completed/total, optional progress. Conflict/recovery/errors use non-modal actionable banner, not shifting footer. Search, next unfinished task, heading outline, collapse completed and section progress are follow-on features; filters never change Markdown.
8. Source editor must support undo/redo, selection, IME composition, Markdown list continuation, shortcuts, plain-text paste and accessible controls. A preview refresh must never overwrite the editor buffer, reset its selection or trigger a recursive edit. Task toggles while source editing update the one canonical document and undo history; reject stale preview actions. Do not implement active-block WYSIWYG in this milestone.

## 3. System tray and lifecycle

1. Implement KF6 KStatusNotifierItem (verify linked package and API in locked nixpkgs). Use central ApplicationLifecycle, TrayController, WindowController and single-instance IPC. If a Qt Widgets dependency is needed for a native tray menu, use QApplication while retaining QML UI. Do not introduce X11 dependencies for window control.
2. Configurable: tray enabled; autostart on login; startup action (tray, restore previous visible windows, manager, new note); last-window close action (hide to tray, quit, ask); minimize action (normal or tray); tray primary click (toggle last note, manager, toggle all, new note). Defaults: tray enabled, close-to-tray, normal minimize; login autostart opt-in; user can configure silent tray startup. Explicit launch shows/activates existing note; --background starts silently; --show restores; --quit really exits. Do not combine an explicit activation request with silent autostart.
3. Tray menu: New note, New from clipboard, Open notes, Show/Hide all, Settings, Quit. Until multi-note support exists, use Open note instead of fictitious library features. Register symbolic icon, no private titles in tooltip by default. Plasma owns icon visibility. No tray available => visible fallback, not unreachable process. Handle tray watcher restart.
4. Set quitOnLastWindowClosed(false) for resident lifecycle; explicitly exit on Quit or when configured nonresident last window closes. Route QML closing through controller; persist geometry and flush documents, preserve recoverable drafts on failure, show conflict UI. Distinguish window hide, close, minimize, app quit, session shutdown. During logout do not re-hide or block forever. Do not steal focus on silent start. Use compositor-supported activation and honor focus policy.
5. Single-instance D-Bus or equivalent per desktop session/profile, separate from per-library QLockFile. Secondary launch forwards commands and exits. Validate CLI args, prevent double login launch if Plasma restores session. Include --new, --clipboard, --show, --hide, --toggle, --manager when implemented, --quit, --background, --diagnostics. Clipboard acquisition must obey Wayland focus/activation rules; no global clipboard scraping.
6. Use one XDG autostart desktop entry with Exec pointing to the installed wrapped binary --background or --autostart, not nix run or a checkout. Home Manager owns entry when managed; GUI displays it read-only. In standalone mode explicit toggle creates/removes user autostart entry. Do not use both a user systemd service and XDG autostart simultaneously. Keep settings separate from mutable session state.

## 4. Wayland window behavior

1. Keep ordinary xdg-toplevel, native decorations, compositor-managed move/resize. Verify edges/corners at mixed fractional scaling. Remember normal size, not maximized dimensions; clamp to usable screen geometry. Avoid global position claims. Never place windows with X11 tools or private privileged protocols.
2. Leave Keep Above Others to the KDE title bar and user-defined compositor shortcuts. Keep a stable desktop ID and desktop file for KWin rule matching.
3. Compact mode hides secondary app controls, not native move/resize. Optional collapse later. Preserve independent state per note. Do not claim exact position restoration unless supported and tested. Test Alt+F4, tray hide, minimize, maximize/restore, screen unplug, session restore.

## 5. Data integrity and Markdown

1. Preserve canonical UTF-8 bytes, parser task/source mapping and one-byte toggling. Keep cmark-gfm and safe HTML handling. Test LF/CRLF/lone CR, Unicode/emoji before markers, tabs, blockquotes, nested/numbered/loose tasks, uppercase X, fenced code, escaped markers, repeated identical tasks, malformed text. Never use regex alone to classify tasks. Disable mutation if mapping is uncertain. Never convert preview back into canonical Markdown.
2. Scope BOTH document recovery drafts by canonical library identity and stable document ID. Include baseline hash/presence, document identity/path and revision. Migrate unscoped legacy note-draft.md non-destructively; if identity cannot be verified, present orphan recovery and let user export or associate it, never silently attach it to current library. Retain original legacy data until successful recovery. Protect drafts with restrictive permissions.
3. Retain QSaveFile atomic replacement; do not enable direct-write fallback if claiming atomic saves. Keep last known disk baseline; detect external changes and re-register file/directory watches after replacement. External check/commit is not an atomic compare-and-swap: document residual race, preserve revisions/recovery copies, do not claim zero risk. Use lock for cooperating instances; no forced stale-lock removal without verification.
4. Conflict options: compare disk/local, save local as recovered copy, explicitly reload disk after preserving local, explicit overwrite only with confirmation and backup, optional merge later. No silent last-writer-wins. Storage directory switch flushes both docs or retains recovery; validate destination, don't silently relocate existing data. Linked external files must handle symlinks, permissions, delete/rename and safe path handling. Never silently follow unexpected replaced targets.
5. Text edits: preserve original line-ending convention where feasible, define behavior for mixed endings and BOM, never silently promise byte-identical normal editing. Handle invalid UTF-8 non-destructively. Checkbox-only edits must change exactly one byte. No task-state database. Per-note metadata/session state separate.
6. Security: raw HTML disabled; only explicit allowed URL schemes; no network resources by default; alt text for images until safe local-image support designed; no arbitrary file URLs or script. No telemetry, accounts, root service. Logs exclude note contents. Recovery/trash/backups contain private data; not encrypted unless explicitly implemented.

## 6. Performance and synchronization

1. Measure before optimizing, but synchronous parse and draft write on every edit are known risk. Track revision numbers; debounce parsing and disk writes separately, coalesce newest draft; serialize writes for each document. Immediate checkbox persistence is an immediate save request, not a requirement to block UI thread. Show unsaved/saving/saved accurately. Do not mark saved until commit succeeds. Document bounded draft-loss interval if debounced; flush on controlled close/quit. Never discard failed drafts.
2. Worker parses immutable snapshots; result applied only if revision current. Task clicks referencing stale preview must not target a different task. Source text and undo stack owned by a single document/controller. No loops between preview and source signals. Preserve selection, IME and scroll. Benchmark 100, 1000, 10000 lines plus 1000 tasks, rapid clicks, slow storage, window resizing. Proposed targets: interactive response under 100ms, smooth resize, idle near zero CPU; report measurements, not assertions.

## 7. Architecture and configuration

1. Split monolithic NoteWindow.qml: NoteWindow, NoteToolbar, MarkdownPreview, MarkdownSourceEditor, SplitPane, CompanionPanel, NoteStatusBar, ConflictBanner, SettingsDialog. C++: ApplicationController/Lifecycle, TrayController, InstanceController, WindowController, NoteRepository, MarkdownDocument, ChecklistEngine, Storage/Recovery, Settings, Session. Refactor incrementally, no speculative mega-framework. Avoid placing all logic in main.cpp or QML.
2. For multiple notes, stable UUID, separate Markdown and metadata, optional companion linked by ID. Migrate note.md and additional.md preserving contents and backups. One active process can own multiple windows, individual state. Library manager small separate window. New/from clipboard/open/import distinct; explicit archive/delete later. Current two-file sample remains supported during migration.
3. Nix: retain pinned flake, packages.default/zettick, apps.default, dev shell, checks, overlay; add homeManagerModules.default with opt-in autostart and generated read-only KConfig settings. Follow consumer nixpkgs. Include proper Qt/QML wrapper, tray framework dependency, desktop file, icons, app metadata. Verify nix build, nix flake check, nix run github:OWNER/zettick; do not hardcode GitHub owner. Development launcher sandbox remains explicit, normal launch uses XDG. Ensure local state, secrets and notes never enter Nix store/source archive; track build inputs only; document clean Git vs development staging. Do not generate immutable mutable-state files. No duplicate config authorities.
4. Proposed Home Manager interface: programs.zettick.enable, .autostart, .settings.general.*, .settings.tray.*, .settings.appearance.*, .settings.window.*, .settings.storage.*. Managed settings and autostart shown read-only, runtime state writable. UI may show effective values and explain Nix changes required. Validate enum values and prevent tray startup with tray disabled.

## 8. Acceptance gates

1. Screenshot evidence at widths 240/360/600/900 logical px and 100/125/150/200% scaling, actual Plasma Wayland; light/dark/Stylix, large fonts. No clipped controls, duplicate checkbox, horizontal prose scrolling, palette flicker or layout jump.
2. Read/Edit/Split/Companion contract verified, selection/double-click/IME, independent split ratios, cursor/scroll preservation, clipboard actions and undo. Test headings/tables/links/bidi/long URLs and nested checklists. Keyboard and screen reader actual checkboxes tested, not only offscreen assertions.
3. Login autostart starts tray-only with zero visible windows; icon works, left/right click, close-to-tray, normal minimize, explicit Quit, second launch, tray service restart/unavailable fallback, shutdown and failed saves. Test real Wayland, no XWayland workarounds.
4. Document the compositor title-bar action for pinning. Restore normal dimensions across restart and monitor changes.
5. Byte-diff tests for toggles; concurrent external edit, deletion, atomic replacement, permissions, full disk, crash recovery, library A/B switch, legacy orphan draft migration. No silent data loss.
6. Benchmark parse/write and memory/CPU with large checklists; test rapid task toggles and typing while workers return stale results. All tests in nix flake check plus documented real-session manual checks.
7. At each milestone report actual changed files, tests executed and failures, screenshots where relevant, unsupported APIs, assumptions and known limitations. Do not claim implementation complete based only on generated documentation or offscreen tests.

## 9. References for implementation verification

- KDE KStatusNotifierItem: https://api.kde.org/kstatusnotifieritem.html
- Qt QGuiApplication: https://doc.qt.io/qt-6/qguiapplication.html
- Qt Quick Window: https://doc.qt.io/qt-6/qml-qtquick-window.html
- Qt Quick TextEdit: https://doc.qt.io/qt-6/qml-qtquick-textedit.html
- KDE KWindowSystem: https://api.kde.org/kwindowsystem.html
- XDG Autostart specification: https://specifications.freedesktop.org/autostart/latest/
- KDE layout guidelines: https://develop.kde.org/hig/layout_and_nav/
- KDE Kirigami themes: https://develop.kde.org/docs/getting-started/kirigami/style-colors/
- Qt QSaveFile: https://doc.qt.io/qt-6/qsavefile.html

## 10. Instruction to Codex

Inspect the actual repository before changing it. Reconcile this spec with Guide.md, docs/ROADMAP.md and AGENTS.md; document explicit supersessions. First implement mode semantics and compact responsive UI, tray/lifecycle, recovery isolation, and a working Nix package. Preserve the existing Markdown source mapping and tests. Do not implement all long-term features at once. Commit in small independently buildable changes. Report evidence, not just intentions. No extra UI decoration, hidden data conversion, forced theme or new dependencies without rationale.
