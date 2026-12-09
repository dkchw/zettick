# Zettick design and engineering handoff

> Historical 0.1 handoff. For the current product contract see [docs/REDESIGN.md](docs/REDESIGN.md).
## Purpose and scope

Zettick is a small, local-first Markdown checklist for KDE Plasma on Wayland. Its primary workflow is to paste a study plan, keep it beside other work, tick tasks directly, and write supplementary notes without changing the original checklist. The key product requirements are predictable window behavior, quick access to the source, legible typography at different display densities, and Markdown files that remain usable in any editor.

This document describes the current 0.1 sample and calls out work that remains open. [Guide.md](Guide.md) contains the original product direction and longer-term acceptance criteria. [SAMPLE.md](SAMPLE.md) explains how to build and use this checkout. The sample has one checklist window and one companion note per configured library.

## Interaction and visual design

| Area | Current behavior |
| --- | --- |
| Toolbar | Settings gear on the left, Live/Markdown/Split controls in the center, clipboard on the right. Copy puts the checklist’s original Markdown on the clipboard. Icon glyphs use the interface font’s measured line height and text color. Their click targets keep independent padding. |
| Live | Default on first launch. Shows rendered Markdown and interactive checkboxes. Double-click the document or use Ctrl+E to reveal the source editor below the preview. It updates as you type. Escape closes the Live editor. This is a hybrid view with a temporary source pane. Inline editing by active line is a future design option. |
| Markdown | Shows the checklist’s editable source across the window. |
| Split | Shows the same checklist preview and a separate editable companion note. Panes are side by side at larger widths and stack vertically in narrow windows. Edits to the companion never become part of the checklist or its progress. |
| Text fit | The default wraps text to the available pane width, including long unbroken strings where Qt’s rich-text layout permits. In gear → appearance, turn off **Wrap text to the pane width** and apply to enable horizontal scrolling. The setting applies to all three document panes. Font size stays at the selected value when the window changes width. |
| Typography | Defaults are 13 pt for document text and 11 pt for interface text. Settings persist both values. Source uses a monospace family. The window uses Qt’s logical dimensions and Plasma’s display scaling. |
| Color | The note canvas, footer and settings use a common palette surface. Text comes from the KDE palette. Highlight-derived tints show selection and interaction. The launcher can read the desktop’s KDE color file, and a workspace-local KDE color file takes precedence. |
| Progress | The footer shows the completed count and a progress bar when tasks exist. Counts include nested tasks individually. Routine autosaves keep the layout stable. Errors, conflicts and recovery messages can expand the footer. |
| Window | Uses an ordinary Qt window and compositor decorations for moving and resizing. Remembers normal window dimensions and the selected mode per library. |

The user preference driving the latest iteration is a compact, consistent Tokyo Night/Stylix look, with a single checkbox per task and stable colors while typing or switching modes. Usability should hold for a narrow window on a 14-inch high-density laptop and on mixed-scale displays.

## Architecture and source map

| Component | Responsibility |
| --- | --- |
| [src/main.cpp](src/main.cpp) | Application identity, Qt style and palette, storage paths, library lock, KConfig-backed appearance and storage settings, QML startup, and window session persistence. |
| [src/storage/Note.h](src/storage/Note.h) and [src/storage/Note.cpp](src/storage/Note.cpp) | One Markdown document per instance. Owns canonical bytes, parsed preview, autosave timer, disk baseline, file watcher, recovery draft, and conflict state. Two instances back the checklist and companion note. |
| [src/markdown/MarkdownDocument.cpp](src/markdown/MarkdownDocument.cpp) | cmark-gfm parsing, source positions, task counts, safe HTML generation, and Qt text-document checkbox markup. |
| [qml/NoteWindow.qml](qml/NoteWindow.qml) | Window layout, Markdown preview, source and companion editors, hit testing, mode switching, settings, copy command, progress, and conflict affordances. |
| [CMakeLists.txt](CMakeLists.txt) | C++20 build, Qt resources, desktop installation, Qt Test and Qt Quick Test entry points. |
| [flake.nix](flake.nix), [flake.lock](flake.lock), [nix/package.nix](nix/package.nix) | Pinned x86_64 Linux build, wrapped Qt executable, dev shell, overlay, and checks. |
| [build-local](build-local) and [run-local](run-local) | Whitelisted source staging for Nix and a local launcher that redirects application data, config, state and cache into the checkout. |

Runtime dependencies are Qt 6, Qt Quick Controls, Kirigami, KDE Frameworks 6 KConfig and KColorScheme, and cmark-gfm. QML calls C++ properties and invokable operations. Markdown I/O, source mutation, recovery, and settings are owned by C++. The UI runs on the Qt event loop. Parsing and file writes currently happen synchronously.

```mermaid
flowchart TD
    UI["QML note window"] -->|source edits, task clicks| Note["C++ Note objects"]
    Note -->|UTF-8 bytes| Parse["cmark-gfm parser + source map"]
    Parse -->|HTML and task counts| UI
    Note -->|atomic writes| Files["Checklist and companion Markdown"]
    Note -->|drafts and recovery copies| Recovery["Local recovery"]
    Files -->|file and directory watcher| Note
    Settings["KConfig and session state"] --> UI
```

## Markdown and checkbox algorithm

1. Keep the canonical source as UTF-8 bytes. cmark-gfm parses with table, strikethrough, autolink and task-list extensions. The parser determines what is a task, which avoids treating fenced code as a checklist.
2. Build a table of line start byte offsets, handling LF, CRLF and lone CR. Visit parser task nodes in document order. Use each node’s line and column to locate the list marker. Match the marker prefix at that location, verify that its checked state agrees with the parser, and record the offset of the single byte inside the brackets. A failed match keeps the task visible but disables mutation for that task.
3. Generate safe HTML and replace cmark’s checkbox inputs with list item classes Qt understands. Qt uses the list marker slot for a native checked or unchecked box. Ordinary lists retain their bullets or numbers. The adapter preserves a paragraph boundary in loose lists and embeds a zero-width anchor containing a per-render token and task index.
4. Map a click in the marker gutter back to the Qt text block using the pointer position and caret geometry. The backend reads the block’s hidden anchor, verifies its per-render token and task index, and rejects stale actions and unmapped markers.
5. Change exactly one byte in the canonical buffer. A space becomes lowercase `x`. A checked marker becomes a space. Reparse, refresh counts and attempt an immediate atomic save. The rest of the byte buffer, including line endings and unrelated formatting, stays intact.

A normal text edit is a different path. The editor supplies a full Unicode string, which is encoded back to UTF-8. The editor normalizes CR/CRLF to LF when loading text, so subsequent text edits can normalize line endings. Checkbox-only edits preserve the original line endings. Every change currently reparses the whole document. There is no persistent task ID or separate completion database.

Rendering disables raw HTML through cmark’s safe mode. Images are replaced by alternative text so Markdown cannot load local or remote image resources. Explicitly clicked HTTP, HTTPS and mailto links can be handed to the environment. There is no embedded browser or remote service.

## Storage, autosave and conflicts

```text
.local/
  config/zettick/zettickrc
  data/zettick/
    .note.lock
    notes/note.md
    notes/additional.md
    notes/recovered-<uuid>.md
  state/zettick/
    note-draft.md
    <library-hash>/
      additional-draft.md
      window.ini
  cache/
```

The tree describes the workspace launcher. The executable uses XDG defaults when run directly. The library can be redirected to an absolute directory through the gear or KConfig. Changing it takes effect on restart. Existing Markdown stays in its original library. The window state and companion draft use a SHA-256 hash of the canonical library directory. The checklist draft currently uses a shared legacy location.

The primary workflow is as follows.

- Startup takes a `QLockFile` in the library and loads each Markdown file into memory. A recovery draft that differs from the disk baseline opens as a recoverable conflict.
- Typing updates the parsed preview and commits a recovery draft with `QSaveFile`. It resets the autosave timer, which defaults to 500 ms. Checkbox clicks flush immediately. Ctrl+S and window close request a flush of both documents.
- On flush, the code reads the target and compares its bytes and presence with the last known saved version. If they agree, `QSaveFile` commits the complete new version and the draft is removed.
- File and directory watches detect edits and atomic replacements. A clean note reloads from disk. If there are local changes, the app retains the draft and reports the conflict instead of overwriting the external version.
- Recovery writes the local changes to a sibling `recovered-<uuid>.md` and reloads the original from disk. Closing with a confirmed recovery draft retains it for the next launch.

The byte comparison is a preflight check. External tools can still modify the target between comparison and commit, so this is best-effort conflict detection. The library lock coordinates Zettick instances, while external editors have their own locking behavior. Writes and parsing are synchronous, so large files and slow filesystems need benchmarking.

## Configuration and session

```ini
[appearance]
fontSize=13
interfaceFontSize=11
wrapText=true

[storage]
directory=/absolute/path/to/a/library
autosaveIntervalMs=500

[window]
defaultWidth=380
defaultHeight=600
```

Omit `storage.directory` to use the XDG application data location. Appearance can be applied immediately. Window size settings are defaults when no session dimensions are stored. The session contains width, height and mode, saved after a debounced resize and on graceful exit. It does not record absolute position. The KDE compositor manages placement and interactive window geometry. The program reads a symlinked or immutable declarative config, and the settings UI protects it from writes.

## Build, verification and known gaps

Run `./build-local` to compile and run tests using the lockfile. It stages only build inputs, so notes, credentials and workspace app state stay out of the Nix source snapshot. The output appears at `result/bin/zettick`. Run `./run-local` in your Plasma session. Nix uses the shared store for dependencies and output. The core app does not need network access. The initial build may need access to fetch inputs and store paths.

Automated tests cover source marker positions, nested and numbered tasks, CRLF and Unicode, fenced-code exclusion, immediate task save, disk conflicts and recovery, QML mode switching, separate companion edits, and wrapping at a narrow window width. Offscreen tests check application and QML behavior. Native Wayland visuals, actual touchpad and pointer hit targets, keyboard and screen-reader accessibility of individual checkboxes, and mixed-monitor fractional scaling still need interactive verification.

Areas to discuss before extending the sample:

| Topic | Concrete question |
| --- | --- |
| Live editing | Should double-click editing evolve into an active-block Markdown editor? How would caret mapping, IME composition, text selection, undo, and checkbox clicks behave across rendering changes? |
| Preview robustness | How should tables, code, long URLs and bidirectional text behave in narrow panes? Which content should wrap and which should permit local horizontal scrolling? |
| Checklist interaction | Can Qt task markers be exposed as focusable checkbox controls with readable labels and consistent hit targets, while preserving CommonMark nesting and one-byte edits? |
| Data safety | Should the checklist and companion drafts both be scoped per library? What migration would recover existing legacy drafts safely? How should external-edit races be detected or surfaced? |
| Performance | What document sizes warrant incremental rendering or moving I/O and parsing off the GUI thread? What measurements should gate the change? |
| Window behavior | Which compositor capabilities can be used for pinning and session restoration without assuming global Wayland window placement? |
| Product growth | When should separate notes, tray, shortcuts, history, workspaces, and more complete packaging enter the roadmap? |

A useful review prompt is to ask ChatGPT to distinguish current behavior from proposals, identify the smallest changes that improve the narrow-window study workflow, and give acceptance criteria for each proposal. Include screenshots of Live and Split on the actual laptop if discussing visual details or Wayland-specific artifacts.
