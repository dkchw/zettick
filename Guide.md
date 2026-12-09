# **Zettick — Markdown Sticky Notes for KDE Plasma**

I would design this as a lightweight, native KDE desktop application, combining the simplicity of physical sticky notes with the functionality of an interactive Markdown document.

The primary purpose is to let you copy a study checklist from ChatGPT, place it beside your textbook, PDF or browser, and tick off each objective as you progress, without having to switch between applications.

## **1. Project identity**

| No. | Name        | Meaning                                   |
| --- | ----------- | ----------------------------------------- |
| 1   | **Zettick** | German *Zettel* (note) + tick (checkmark) |
| 2   | Zettel      | Simple German name for a note             |
| 3   | Kleb        | Derived from *kleben*, to stick           |
| 4   | Pinmark     | Pinned Markdown documents                 |
| 5   | Nota        | Short, internationally understandable     |
| 6   | ZettelMD    | Explicitly describes Markdown notes       |
| 7   | Klebezettel | German for sticky note                    |

My preferred name is **Zettick**. It is short, distinctive, and represents both of the application's primary functions.

| Property             | Specification                               |
| -------------------- | ------------------------------------------- |
| Application name     | Zettick                                     |
| Executable           | `zettick`                                   |
| GitHub repository    | `zettick`                                   |
| Description          | Native Markdown sticky notes for KDE Plasma |
| License              | GPL-3.0-or-later                            |
| Language             | C++20 and QML                               |
| Framework            | Qt 6 + KDE Frameworks 6                     |
| Display protocol     | Native Wayland                              |
| Build system         | CMake                                       |
| Distribution         | Nix Flake                                   |
| Storage              | Local Markdown files                        |
| Internet requirement | None                                        |

The design should follow a local-first, minimal-dependency philosophy, fitting your existing NixOS and KDE setup.

## **2. User interface design**

Zettick

## **Heart failure — study plan**

Study progress

3/9 · 33%

I. Pathophysiology

Understand the definition of heart failure

Classify HFrEF, HFmrEF and HFpEF

Understand cardiac remodelling

II. Diagnosis

Learn diagnostic criteria

Interpret BNP and NT-proBNP

Understand echocardiography

III. Management

Learn pharmacological management

Review acute heart failure

Complete clinical cases

Saved locally

Interactive interface concept — you can tick and untick the sample objectives to demonstrate the intended behavior.

### **2.1. Design principles**

1. Native KDE Breeze appearance.
2. Automatic light and dark theme synchronization.
3. Compatibility with custom Plasma and Stylix color schemes.
4. Compact interface with minimal window decorations.
5. Smooth, subtle animations, respecting reduced-motion preferences.
6. Support for fractional display scaling and HiDPI.
7. Optional traditional yellow sticky-note appearance.
8. No permanent editing toolbar unless requested.
9. All important functions accessible with one or two clicks.
10. Fully resizable, without fixed aspect ratios.

### **2.2. Color schemes**

Breeze Dark

Breeze Light

Classic Paper

Sage

Ocean

Lavender

Support system colors by default, with optional per-note customization rather than enforcing hard-coded application colors.

## **3. Window management and Wayland integration**

This is one of the most important components of the application. Zettick should behave like a genuine desktop sticky note rather than a conventional text editor.

### **3.1. Window functions**

| No. | Function           | Description                                              | Priority       |
| --- | ------------------ | -------------------------------------------------------- | -------------- |
| 1   | Resize             | Resize from all four edges and corners                   | Essential      |
| 2   | Move               | Drag using the title bar                                 | Essential      |
| 3   | Always on top      | Request that the note remain above normal windows        | Essential      |
| 4   | Normal window      | Return to ordinary window behavior                       | Essential      |
| 5   | Keep below         | Request placement below ordinary windows                 | Advanced       |
| 6   | All desktops       | Display the note across virtual desktops                 | Advanced       |
| 7   | Minimize           | Hide the note temporarily                                | Essential      |
| 8   | Collapse           | Reduce the note to a title bar                           | Essential      |
| 9   | Restore            | Restore the previous expanded size                       | Essential      |
| 10  | Maximize           | Expand to the available screen area                      | Essential      |
| 11  | Lock geometry      | Prevent accidental dragging or resizing                  | Recommended    |
| 12  | Transparency       | Adjust window or background opacity where supported      | Recommended    |
| 13  | Compact mode       | Hide unnecessary controls                                | Essential      |
| 14  | Borderless mode    | Remove standard title-bar decorations                    | Recommended    |
| 15  | Multi-monitor      | Move notes between monitors                              | Essential      |
| 16  | Remember size      | Restore note width and height after reopening            | Essential      |
| 17  | Remember position  | Restore position through compositor-supported mechanisms | Essential goal |
| 18  | Show all notes     | Restore hidden notes                                     | Essential      |
| 19  | Hide all notes     | Temporarily remove notes from view                       | Essential      |
| 20  | Skip taskbar       | Optionally hide individual notes from the task manager   | Advanced       |
| 21  | Skip task switcher | Optionally exclude notes from Alt+Tab                    | Advanced       |

### **3.2. Three window modes**

**Floating**

Above your PDF, browser or textbook.

**Side-by-side**

A narrow note tiled beside your work.

**Desktop**

Notes visible on the desktop, below working windows.

### **3.3. Important Wayland implementation requirements**

Unlike X11, ordinary Wayland applications cannot freely dictate their absolute screen position or stacking order.

The coding agent must:

1. Use `QWindow::startSystemMove()` for interactive dragging.
2. Use `QWindow::startSystemResize()` for interactive resizing.
3. Use normal `xdg-toplevel` windows as the primary window type.
4. Delegate window placement and stacking to KWin whenever required.
5. Use supported KDE session-management mechanisms to restore window state.
6. Provide optional KWin integration for functionality unavailable through standard Wayland APIs.
7. Detect unsupported capabilities and gracefully disable or explain them.
8. Never require XWayland, `xdotool`, `wmctrl` or X11-specific window manipulation.

Qt explicitly supports compositor-controlled movement and resizing, but ordinary absolute window positioning is unavailable on Wayland. Recent Plasma and Qt releases are introducing better session restoration, although the agent must verify its actual availability on the target system.&#x20;

[image](https://www.google.com/s2/favicons?domain=https://doc.qt.io\&sz=32)

Qt GUI 6.8.9+2



I would use native Qt windows first, rather than making every sticky note a layer-shell surface. Layer-shell or a KWin extension can be considered later for specialized desktop anchoring.

## **4. Markdown support**

### **4.1. Supported syntax**

Use CommonMark with GitHub Flavored Markdown (GFM) extensions.

| No. | Function               | Markdown syntax                           |
| --- | ---------------------- | ----------------------------------------- |
| 1   | Headings               | `#`, `##`, `###`                          |
| 2   | Bold                   | `**text**`                                |
| 3   | Italic                 | `*text*`                                  |
| 4   | Strikethrough          | `~~text~~`                                |
| 5   | Bullet lists           | `- Item`                                  |
| 6   | Numbered lists         | `1. Item`                                 |
| 7   | Unchecked task         | `- [ ] Task`                              |
| 8   | Checked task           | `- [x] Task`                              |
| 9   | Nested lists           | Indented list items                       |
| 10  | Nested checklists      | Indented task items                       |
| 11  | Hyperlinks             | `[Text](URL)`                             |
| 12  | Blockquotes            | `> Text`                                  |
| 13  | Inline code            | Backtick syntax                           |
| 14  | Code blocks            | Fenced code blocks                        |
| 15  | Tables                 | GFM tables                                |
| 16  | Horizontal lines       | `---`                                     |
| 17  | Images                 | `![Alt](path)`                            |
| 18  | Unicode                | Native UTF-8 support                      |
| 19  | Footnotes              | Optional extension                        |
| 20  | Mathematical equations | Optional LaTeX extension                  |
| 21  | Collapsible headings   | Application-specific presentation feature |

### **4.2. Three editing modes**

PreviewMarkdownSplit

# **Cardiology**

**1. Diagnosis**

History taking

Physical examination

ECG interpretation

**2. Treatment**

Pharmacological therapy

Surgical indications

| No. | Mode          | Purpose                                     |
| --- | ------------- | ------------------------------------------- |
| 1   | Rendered mode | Read Markdown and interact with checkboxes  |
| 2   | Source mode   | Edit raw Markdown directly                  |
| 3   | Split mode    | Edit Markdown while seeing the live preview |

Rendered mode should be the default. For a narrow window, split mode can automatically switch from side-by-side to vertically stacked panels.

Qt Quick already provides Markdown rendering through `TextEdit.MarkdownText`, including GFM task lists and interactively checkable checkboxes. This makes native implementation possible without embedding Chromium or Qt WebEngine.&#x20;

[image](https://www.google.com/s2/favicons?domain=https://doc.qt.io\&sz=32)

Qt 6.11.2+1



### **4.3. Markdown editor functions**

1. Undo and redo.
2. Copy, cut and paste.
3. Paste as plain text.
4. Paste Markdown directly from the clipboard.
5. Automatic list continuation when pressing Enter.
6. Automatic checklist continuation.
7. Exit list mode by pressing Enter on an empty item.
8. Indent and unindent list items.
9. Wrap selected text in Markdown syntax.
10. Search and replace.
11. Optional line numbers.
12. Syntax highlighting.
13. Adjustable editor font size.
14. Automatic word wrapping.
15. Monospaced source editor.
16. Unicode input, including Vietnamese, German, Japanese and mathematical symbols.
17. Import Markdown by dragging a file into a note.
18. Copy rendered content as plain text or HTML.
19. Copy the original Markdown source.
20. Open the document in an external editor.

## **5. Interactive checklist engine**

This should be treated as a major feature, not merely an additional Markdown formatting option.

### **5.1. Checklist functions**

| No. | Function                | Description                                                    |
| --- | ----------------------- | -------------------------------------------------------------- |
| 1   | Single-click toggle     | Tick or untick without entering edit mode                      |
| 2   | Automatic saving        | Save immediately after changing a task                         |
| 3   | Progress counter        | Display completed tasks out of total tasks                     |
| 4   | Progress bar            | Visual representation of completion                            |
| 5   | Percentage              | Display overall progress                                       |
| 6   | Nested tasks            | Support hierarchical study objectives                          |
| 7   | Section progress        | Calculate completion under individual headings                 |
| 8   | Collapse section        | Hide a section temporarily                                     |
| 9   | Collapse completed      | Hide completed items                                           |
| 10  | Show remaining          | Display only unfinished tasks                                  |
| 11  | Show completed          | Display only finished tasks                                    |
| 12  | Reset checklist         | Uncheck all items after confirmation                           |
| 13  | Reset section           | Uncheck only tasks belonging to one section                    |
| 14  | Complete section        | Check all tasks under a heading                                |
| 15  | Strikethrough           | Optionally strike out completed tasks                          |
| 16  | Dim completed           | Reduce the visual prominence of completed items                |
| 17  | Undo checkbox change    | Recover accidental changes                                     |
| 18  | Duplicate checklist     | Create a reusable copy                                         |
| 19  | Copy unfinished tasks   | Export remaining objectives as Markdown                        |
| 20  | Copy progress report    | Generate a textual study progress summary                      |
| 21  | Archive completed notes | Move finished study notes out of the active workspace          |
| 22  | Automatic completion    | Optionally mark a note as completed when all tasks are checked |

### **5.2. Source preservation**

This is a non-negotiable requirement.

Given the following Markdown:

```
# 1. Heart Failure

## 1.1. Diagnosis

- [ ] Understand diagnostic criteria
- [ ] Interpret BNP and NT-proBNP
- [ ] Understand echocardiography
```

Clicking the second checkbox must produce:

```
# 1. Heart Failure

## 1.1. Diagnosis

- [ ] Understand diagnostic criteria
- [x] Interpret BNP and NT-proBNP
- [ ] Understand echocardiography
```

**Only the corresponding task marker should change.**

The application must not regenerate the entire Markdown file when a checkbox is clicked. Otherwise, the Markdown rendering engine might normalize headings, tables, whitespace, numbering or other formatting.

Use a Markdown parser with reliable source-position information to map each rendered checkbox to its original source span. A parser such as `cmark-gfm` is a reasonable candidate, subject to testing its task-list source mapping.

The original Markdown file must remain the single source of truth for note content and task completion.

### **5.3. Study progress example**

Overall completion

# **43%**

26 of 60 objectives completed

1\. Pathophysiology

12/12

2\. Clinical presentation

8/10

3\. Diagnosis

6/12

4\. Pharmacological management

0/18

5\. Clinical cases

0/8

The summary should be calculated dynamically from the actual Markdown. The note should not maintain an independent database of checkbox completion states.

By default, nested checkboxes should count as separate tasks. Automatically completing a parent when every child is completed should be an optional setting rather than mandatory behavior.

## **6. Note management**

### **6.1. Individual note functions**

| No. | Function              | Description                                     |
| --- | --------------------- | ----------------------------------------------- |
| 1   | Create empty note     | Start with blank Markdown                       |
| 2   | Create from clipboard | Immediately turn copied text into a note        |
| 3   | Create from file      | Import an existing `.md` file                   |
| 4   | Open linked file      | Edit an external Markdown file directly         |
| 5   | Create from template  | Reuse predefined structures                     |
| 6   | Rename                | Change the displayed title                      |
| 7   | Duplicate             | Create an independent copy                      |
| 8   | Archive               | Remove from active notes without deleting       |
| 9   | Delete                | Move to application trash                       |
| 10  | Restore               | Recover archived or deleted notes               |
| 11  | Export                | Save as Markdown or plain text                  |
| 12  | Merge                 | Combine multiple notes                          |
| 13  | Split                 | Turn a section into a separate note             |
| 14  | Tag                   | Organize by topic                               |
| 15  | Favorite              | Mark important notes                            |
| 16  | Lock                  | Prevent accidental content modification         |
| 17  | Checklist-only lock   | Permit checking tasks but prohibit text editing |
| 18  | Set appearance        | Customize color, font and opacity               |
| 19  | Set note directory    | Select the underlying storage location          |
| 20  | View history          | Recover previous versions of a note             |

The checklist-only lock would be particularly useful for long study outlines: you can interact with every task without accidentally modifying the learning objectives.

### **6.2. Central note manager**

The note manager should be a separate window that opens from the system tray.

## **Zettick — Notes**

Search notes, content and tags...

Ctrl+F

LIBRARY

All notes

12

Pinned

3

Favorites

2

Checklists

8

Archived

4

Trash

0

COLLECTIONS

Medicine

German

Mathematics

Projects

Personal

Heart failure guideline

Medicine · 26/60 completed

German pronunciation

German · 32/40 completed

Mathematical proofs

Mathematics · 4/24 completed

Clinical examination

Medicine · 17/20 completed

The manager should support:

1. Full-text search across all notes.
2. Search by title, tag and collection.
3. Sorting by name, creation date, modification date or completion.
4. Active, hidden, pinned and archived note filters.
5. Multi-selection and batch operations.
6. List and grid views.
7. Preview without opening a new window.
8. Total checklist progress across a collection.
9. Open an entire collection at once.
10. Hide or close an entire collection.
11. Recent notes.
12. Favorite notes.
13. Automatic trash retention and manual recovery.

## **7. Study workspaces**

Instead of merely organizing notes into folders, Zettick should support named workspaces.

A workspace is a collection of notes that can be opened or hidden together.

| No. | Example workspace | Included notes                          |
| --- | ----------------- | --------------------------------------- |
| 1   | Internal Medicine | Heart failure, hypertension, CKD, COPD  |
| 2   | German A1–C1      | Grammar, pronunciation, irregular verbs |
| 3   | Mathematics       | Logic, proof techniques, topology       |
| 4   | Programming       | NixOS configuration, development tasks  |
| 5   | Daily             | Today's objectives and reminders        |

Switching from the Internal Medicine workspace to the German workspace would hide your medical notes and open your German study notes, preserving their contents, preferences and previous sizes.

Window placement restoration remains dependent on KWin's capabilities.

### **7.1. Templates**

Include several predefined Markdown templates and allow users to create their own.

For example:

```
# Study Session

## 1. Learning objectives

- [ ] Objective 1
- [ ] Objective 2
- [ ] Objective 3

## 2. Difficult concepts

-

## 3. Questions to ask

-

## 4. Review

- [ ] Review incorrect answers
- [ ] Summarize from memory
- [ ] Complete practice questions
```

Other built-in templates could include daily tasks, examination preparation, clinical guideline review, language learning and research reading.

## **8. System tray and shortcuts**

### **8.1. System tray**

**Zettick**

3 visible notes

New note

Meta+Shift+N

New note from clipboard

Meta+Shift+V

Open note manager

Show all notes

Hide all notes

Meta+Shift+H

Switch workspace

Settings

Quit Zettick

Use KDE's native system tray integration, preferably through `KStatusNotifierItem`.

The application may continue running in the system tray when all note windows are closed.

### **8.2. Default keyboard shortcuts**

| No. | Shortcut     | Function                               |
| --- | ------------ | -------------------------------------- |
| 1   | Meta+Shift+N | New sticky note globally               |
| 2   | Meta+Shift+V | New note from clipboard globally       |
| 3   | Meta+Shift+H | Toggle visibility of all notes         |
| 4   | Ctrl+N       | New note                               |
| 5   | Ctrl+O       | Open Markdown file                     |
| 6   | Ctrl+S       | Save immediately                       |
| 7   | Ctrl+E       | Toggle source/rendered mode            |
| 8   | Ctrl+Shift+E | Toggle split mode                      |
| 9   | Ctrl+Shift+P | Toggle always-on-top request           |
| 10  | Ctrl+Shift+C | Collapse or expand note                |
| 11  | Ctrl+Shift+L | Lock or unlock content                 |
| 12  | Ctrl+Shift+X | Insert or toggle task marker in editor |
| 13  | Ctrl+F       | Search note                            |
| 14  | Ctrl+H       | Find and replace                       |
| 15  | Ctrl+Z       | Undo                                   |
| 16  | Ctrl+Shift+Z | Redo                                   |
| 17  | Ctrl++       | Increase font size                     |
| 18  | Ctrl+-       | Decrease font size                     |
| 19  | Ctrl+0       | Reset font size                        |
| 20  | Ctrl+W       | Close current note                     |
| 21  | Ctrl+Q       | Quit application                       |

All shortcuts must be configurable. Global shortcuts should be registered through KDE's supported shortcut infrastructure rather than intercepting keyboard input.

## **9. Storage architecture**

I strongly recommend **plain Markdown files rather than a proprietary database** for the actual note content.

You should be able to uninstall Zettick completely and retain every note in a usable format.

### **9.1. Directory structure**

```
~/.local/share/zettick/
├── notes/
│   ├── heart-failure-a81f.md
│   ├── german-pronunciation-b927.md
│   └── mathematics-c312.md
├── metadata/
│   ├── a81f.json
│   ├── b927.json
│   └── c312.json
├── attachments/
├── workspaces/
├── templates/
├── history/
├── archive/
└── trash/

~/.config/zettick/
└── zettickrc

~/.local/state/zettick/
└── session.json

~/.cache/zettick/
├── search-index/
└── rendered-cache/
```

Respect `XDG_DATA_HOME`, `XDG_CONFIG_HOME`, `XDG_STATE_HOME` and `XDG_CACHE_HOME` rather than hard-coding these paths.

### **9.2. Note metadata**

The Markdown file stores the content. A separate JSON sidecar stores application-specific properties.

```
{
  "schemaVersion": 1,
  "id": "a81f",
  "title": "Heart Failure",
  "file": "notes/heart-failure-a81f.md",
  "workspace": "medicine",
  "tags": ["cardiology", "guideline"],
  "createdAt": "2026-12-07T09:00:00+07:00",
  "updatedAt": "2026-12-07T09:30:00+07:00",
  "appearance": {
    "theme": "system",
    "fontSize": 14,
    "opacity": 1.0,
    "compactMode": true
  },
  "window": {
    "width": 380,
    "height": 650,
    "placementMode": "floating",
    "keepAboveRequested": true,
    "collapsed": false,
    "visible": true
  },
  "editor": {
    "mode": "preview",
    "checklistOnlyLock": true,
    "scrollPosition": 0,
    "hideCompleted": false
  },
  "favorite": false,
  "archived": false
}
```

Use stable UUIDs in production. The shortened IDs above are only examples.

Do not store absolute window coordinates as if they could be restored reliably on every Wayland compositor. Store compositor session information separately when available.

### **9.3. Data integrity requirements**

1. Debounced automatic saving after text edits.
2. Immediate saving after checkbox modifications.
3. Atomic file writes using `QSaveFile`.
4. Recovery of unsaved changes after a crash.
5. Automatic snapshots of previous versions.
6. Configurable history retention.
7. Detection of external file changes.
8. Conflict detection when both Zettick and another editor modify the same file.
9. Stable note identifiers independent of filenames.
10. Versioned metadata schemas and migration support.
11. Full UTF-8 support.
12. User-configurable storage directory.
13. Backup and restore of the complete note library.
14. No silent overwriting of conflicting external changes.

### **9.4. Synchronization**

Do not implement a proprietary synchronization server initially.

Because the notes are ordinary files, users can synchronize them using Syncthing, Nextcloud, Git or other existing solutions.

The application should watch for external changes and handle synchronization conflicts safely. Synchronizing files must not imply that window geometry or screen configuration is transferable between different computers.

## **10. Technical architecture**

### **10.1. Technology stack**

| No. | Component                           | Technology                                    |
| --- | ----------------------------------- | --------------------------------------------- |
| 1   | Application backend                 | C++20                                         |
| 2   | User interface                      | Qt Quick / QML                                |
| 3   | Adaptive components                 | Kirigami                                      |
| 4   | Standard controls                   | Qt Quick Controls 2                           |
| 5   | Markdown rendering                  | Qt text document facilities                   |
| 6   | Markdown parsing and source mapping | cmark-gfm or equivalent                       |
| 7   | Settings                            | KConfig                                       |
| 8   | Icons                               | KDE system icon theme                         |
| 9   | System tray                         | KStatusNotifierItem                           |
| 10  | Global shortcuts                    | KGlobalAccel where supported                  |
| 11  | File handling                       | Qt Core                                       |
| 12  | Window management                   | Qt Wayland + optional KWin integration        |
| 13  | Single-instance operation           | Qt DBus or KDE DBus integration               |
| 14  | Search index                        | In-memory initially; SQLite FTS5 if necessary |
| 15  | Build system                        | CMake + Extra CMake Modules                   |
| 16  | Testing                             | Qt Test and QML Test                          |
| 17  | Packaging                           | Nix Flakes                                    |
| 18  | CI/CD                               | GitHub Actions                                |

Avoid Electron, Chromium, Qt WebEngine, Node.js and Python runtime dependencies.

### **10.2. Component relationship**

### **10.3. Backend classes**

| No. | Class                   | Responsibility                               |
| --- | ----------------------- | -------------------------------------------- |
| 1   | `ApplicationController` | Application lifecycle and coordination       |
| 2   | `Note`                  | Individual note data                         |
| 3   | `NoteModel`             | Expose note collections to QML               |
| 4   | `NoteRepository`        | Create, read, update and delete notes        |
| 5   | `MarkdownDocument`      | Hold canonical Markdown source               |
| 6   | `MarkdownParser`        | Parse Markdown and generate source mappings  |
| 7   | `MarkdownRenderer`      | Render parsed documents                      |
| 8   | `ChecklistEngine`       | Toggle tasks and calculate completion        |
| 9   | `SectionModel`          | Heading hierarchy and section statistics     |
| 10  | `WindowController`      | Move, resize and manage individual windows   |
| 11  | `WindowCapabilities`    | Detect supported compositor functions        |
| 12  | `WorkspaceManager`      | Organize and switch workspaces               |
| 13  | `SessionManager`        | Restore open notes and window state          |
| 14  | `StorageManager`        | Manage underlying files and atomic writes    |
| 15  | `FileWatcher`           | Monitor external file modifications          |
| 16  | `HistoryManager`        | Save and restore document versions           |
| 17  | `SearchEngine`          | Search note content and metadata             |
| 18  | `SettingsManager`       | Global and per-note preferences              |
| 19  | `TrayController`        | System tray integration                      |
| 20  | `ShortcutManager`       | Local and global keyboard shortcuts          |
| 21  | `ClipboardManager`      | Clipboard import and export                  |
| 22  | `TemplateManager`       | Manage reusable Markdown templates           |
| 23  | `ImportExportManager`   | File imports, exports and backups            |
| 24  | `SingleInstanceManager` | Handle commands sent by subsequent processes |

Use a clear separation between document content, application state and presentation. QML components should not directly manipulate storage files.

## **11. GitHub repository structure**

```
zettick/
├── flake.nix
├── flake.lock
├── CMakeLists.txt
├── README.md
├── LICENSE
├── CHANGELOG.md
├── AGENTS.md
│
├── docs/
│   ├── SPECIFICATION.md
│   ├── ARCHITECTURE.md
│   ├── WAYLAND.md
│   ├── MARKDOWN.md
│   ├── STORAGE.md
│   └── ROADMAP.md
│
├── src/
│   ├── main.cpp
│   ├── app/
│   ├── models/
│   ├── markdown/
│   ├── checklist/
│   ├── storage/
│   ├── workspace/
│   ├── windowing/
│   │   ├── WindowController.cpp
│   │   ├── WindowCapabilities.cpp
│   │   └── kde/
│   ├── integration/
│   └── utils/
│
├── qml/
│   ├── Main.qml
│   ├── NoteWindow.qml
│   ├── NoteManager.qml
│   ├── SettingsWindow.qml
│   ├── components/
│   │   ├── NoteTitleBar.qml
│   │   ├── MarkdownView.qml
│   │   ├── MarkdownEditor.qml
│   │   ├── ChecklistItem.qml
│   │   ├── ProgressBar.qml
│   │   ├── ResizeHandle.qml
│   │   ├── NoteFooter.qml
│   │   └── NoteCard.qml
│   └── dialogs/
│
├── data/
│   ├── icons/
│   ├── templates/
│   ├── org.zettick.Zettick.desktop
│   └── org.zettick.Zettick.metainfo.xml
│
├── nix/
│   ├── package.nix
│   ├── home-manager.nix
│   ├── devshell.nix
│   └── checks.nix
│
├── integrations/
│   └── kwin/
│
├── tests/
│   ├── unit/
│   ├── integration/
│   ├── qml/
│   └── fixtures/
│
└── .github/
    └── workflows/
        ├── build.yml
        └── release.yml
```

The `AGENTS.md` file should contain permanent instructions for any AI coding agent working on this repository, including architecture rules, coding conventions, test requirements and forbidden implementation shortcuts.

## **12. Nix Flake integration**

Since you use NixOS and Home Manager, Zettick should be designed as a flake-native application from its first commit.

### **12.1. Required flake outputs**

| No. | Output                       | Purpose                        |
| --- | ---------------------------- | ------------------------------ |
| 1   | `packages.<system>.default`  | Default application package    |
| 2   | `packages.<system>.zettick`  | Named application package      |
| 3   | `apps.<system>.default`      | Direct execution               |
| 4   | `devShells.<system>.default` | Development environment        |
| 5   | `checks.<system>`            | Automated testing              |
| 6   | `overlays.default`           | Integrate into nixpkgs         |
| 7   | `homeManagerModules.default` | Declarative user configuration |
| 8   | `formatter.<system>`         | Nix code formatter             |

Support `x86_64-linux` initially and `aarch64-linux` when build compatibility has been verified.

### **12.2. Run directly from GitHub**

```
nix run github:YOUR-USERNAME/zettick
```

Build without installing:

```
nix build github:YOUR-USERNAME/zettick
```

Enter the development environment:

```
nix develop github:YOUR-USERNAME/zettick
```

No manual installation of Qt, CMake or KDE libraries should be necessary.

### **12.3. Add to your existing NixOS flake**

```
inputs.zettick = {
  url = "github:YOUR-USERNAME/zettick";
  inputs.nixpkgs.follows = "nixpkgs";
};
```

Then install through your existing Home Manager configuration:

```
home.packages = [
  inputs.zettick.packages.${pkgs.stdenv.hostPlatform.system}.default
];
```

This should also ensure that Zettick uses dependencies from your chosen nixpkgs input rather than unnecessarily maintaining an independent Qt dependency tree.

The package derivation must correctly wrap the executable with the appropriate Qt application hook and include required QML modules and platform plugins. Nixpkgs uses its Qt wrapper infrastructure to make these dependencies discoverable at runtime.&#x20;

[image](https://www.google.com/s2/favicons?domain=https://github.com\&sz=32)

GitHub+1



### **12.4. Declarative Home Manager module**

The following is the proposed interface that the coding agent should implement:

```
{
  imports = [
    inputs.zettick.homeManagerModules.default
  ];

  programs.zettick = {
    enable = true;

    autostart = true;

    settings = {
      general = {
        startMinimized = true;
        restoreSession = true;
        closeToTray = true;
      };

      appearance = {
        theme = "system";
        fontSize = 14;
        opacity = 1.0;
        compactMode = true;
      };

      window = {
        defaultWidth = 380;
        defaultHeight = 600;
        keepAbove = true;
        rememberSize = true;
      };

      markdown = {
        defaultMode = "preview";
        githubFlavored = true;
        enableRemoteImages = false;
      };

      checklist = {
        showProgress = true;
        showSectionProgress = true;
        strikeCompleted = true;
        dimCompleted = true;
        autoCompleteParent = false;
      };

      storage = {
        directory =
          "${config.xdg.dataHome}/zettick";

        autosave = true;
        autosaveIntervalMs = 500;
        historyRetentionDays = 30;
      };

      shortcuts = {
        newNote = "Meta+Shift+N";
        fromClipboard = "Meta+Shift+V";
        toggleVisibility = "Meta+Shift+H";
      };
    };
  };
}
```

### **12.5. Single source of truth**

This should follow the same philosophy as your NixOS configuration:

| No. | Data category               | Authority                                |
| --- | --------------------------- | ---------------------------------------- |
| 1   | Application installation    | Nix flake                                |
| 2   | Global settings             | Home Manager, when declaratively managed |
| 3   | Note content                | Markdown files                           |
| 4   | Per-note settings           | JSON metadata                            |
| 5   | Task completion             | Markdown task markers                    |
| 6   | Temporary application state | XDG state directory                      |
| 7   | Cached data                 | XDG cache directory                      |

When a setting is managed by Home Manager, the application should display it as declaratively managed and not attempt to overwrite the generated Nix configuration.

No backup-file prompts, conflicting mutable configurations or silent configuration overrides.

## **13. Command-line interface**

A CLI would make Zettick considerably more useful when integrating it with scripts, launchers and other AI agents.

| No. | Command                        | Function                        |
| --- | ------------------------------ | ------------------------------- |
| 1   | `zettick`                      | Launch application              |
| 2   | `zettick --new`                | Create new note                 |
| 3   | `zettick --clipboard`          | Create note from clipboard      |
| 4   | `zettick --open FILE.md`       | Open Markdown file directly     |
| 5   | `zettick --import FILE.md`     | Import independent copy         |
| 6   | `zettick --stdin`              | Create note from standard input |
| 7   | `zettick --manager`            | Open note manager               |
| 8   | `zettick --show-all`           | Show all notes                  |
| 9   | `zettick --hide-all`           | Hide all notes                  |
| 10  | `zettick --toggle`             | Toggle note visibility          |
| 11  | `zettick --workspace medicine` | Switch workspace                |
| 12  | `zettick --list`               | List available notes            |
| 13  | `zettick --list --json`        | Machine-readable note list      |
| 14  | `zettick --progress ID`        | Report task completion          |
| 15  | `zettick --export-all PATH`    | Export library                  |
| 16  | `zettick --quit`               | Gracefully exit                 |
| 17  | `zettick --diagnostics`        | Report integration capabilities |
| 18  | `zettick --version`            | Display application version     |

For example:

```
zettick --open heart-failure.md
```

Or:

```
cat study-outline.md | zettick --stdin
```

Your most common command would probably be:

```
zettick --clipboard
```

You could copy an entire learning checklist from ChatGPT and press Meta+Shift+V to turn it into a sticky note immediately.

All commands should communicate with the existing application instance through D-Bus or equivalent single-instance IPC.

## **14. Performance and security requirements**

### **14.1. Performance targets**

These should be treated as engineering targets to benchmark, not guaranteed measurements.

| No. | Metric                             | Target                                    |
| --- | ---------------------------------- | ----------------------------------------- |
| 1   | Cold startup                       | Under 1 second on typical modern hardware |
| 2   | New note in running application    | Under 150 ms                              |
| 3   | Checkbox interaction               | Immediate visual feedback                 |
| 4   | Idle CPU usage                     | Approximately 0%                          |
| 5   | Memory with several ordinary notes | Preferably under 150 MB PSS               |
| 6   | Long document                      | Responsive with 10,000 lines              |
| 7   | Checklist size                     | Support at least 1,000 tasks per note     |
| 8   | Note library                       | Support at least 1,000 notes              |
| 9   | Resizing                           | Smooth on typical hardware                |
| 10  | Offline functionality              | 100% of core features                     |

Measure aggregate memory use rather than simply adding process RSS, which may double-count shared Qt libraries.

This should run comfortably on your current 16 GB laptop without competing unnecessarily with your PDF viewer, browser or local development tools.

### **14.2. Security and privacy**

1. No telemetry.
2. No account requirement.
3. No advertisements.
4. No network requests by default.
5. Remote images disabled by default.
6. No JavaScript execution from Markdown.
7. Raw HTML disabled or strictly sanitized.
8. No automatic execution of shell commands or code blocks.
9. External URLs opened only through explicit user interaction.
10. Validate attachment paths and prevent directory traversal.
11. No secret or sensitive content in diagnostic logs.
12. Operate without root privileges.
13. No privileged daemon.
14. Do not claim encryption unless encryption is actually implemented.
15. Treat note archives, history files and backups as potentially sensitive data.

### **14.3. Accessibility**

1. Complete keyboard navigation.
2. Proper accessibility roles for checkboxes.
3. Screen-reader-accessible task labels.
4. Visible keyboard focus indicators.
5. Adjustable font size.
6. High-contrast color scheme compatibility.
7. Reduced-motion support.
8. Completion indicators that do not rely exclusively on color.

## **15. Settings organization**

The settings window should contain the following sections:

| No. | Section     | Contents                                        |
| --- | ----------- | ----------------------------------------------- |
| 1   | General     | Startup, language, tray behavior                |
| 2   | Appearance  | Theme, colors, font, spacing                    |
| 3   | Windows     | Resizing, stacking, geometry, compact mode      |
| 4   | Markdown    | Rendering, editor and syntax options            |
| 5   | Checklists  | Progress, filtering and completed tasks         |
| 6   | Workspaces  | Collections and switching behavior              |
| 7   | Storage     | Paths, autosave, file conflicts                 |
| 8   | Backups     | History and retention                           |
| 9   | Shortcuts   | Global and local shortcuts                      |
| 10  | Integration | KDE, KWin, Wayland capabilities                 |
| 11  | Advanced    | Cache, diagnostic logging, experimental options |
| 12  | About       | Version, license, source repository             |

## **16. Development roadmap**

I would deliberately avoid asking an AI agent to implement every feature simultaneously. The project should have finite milestones with testable acceptance criteria.

0.1

**Core application**

One resizable Wayland window, Markdown editor, clickable tasks, local storage.

Foundation

0.2

**Sticky-note behavior**

Multiple notes, pinning, compact mode, system tray and size restoration.

Usable daily

0.3

**Study checklist engine**

Progress, nested tasks, heading statistics, filters and checklist-only lock.

Study-ready

0.4

**Note management**

Search, tags, collections, workspaces, history and templates.

Complete workflow

0.5

**KDE and Nix integration**

Global shortcuts, compositor capabilities, declarative configuration and packaging refinement.

Integration

1.0

**Stable release**

Testing, data recovery, performance, accessibility and documentation.

Stable

The initial Nix flake must exist at version 0.1. Version 0.5 is for refining integration, not introducing packaging for the first time.

## **17. Acceptance tests**

The coding agent must verify these before declaring version 1.0 complete.

### **Release acceptance checklist**

0/24

1\. Builds successfully with nix build.

2\. Launches directly from GitHub using nix run.

3\. Runs natively on Wayland without XWayland.

4\. Resizes correctly from every edge and corner.

5\. Supports KDE fractional display scaling.

6\. Renders pasted ChatGPT Markdown correctly.

7\. Supports nested and numbered task lists.

8\. Clicking a checkbox modifies only its original Markdown marker.

9\. Checkbox-like text inside code blocks is never treated as a task.

10\. Progress counters remain accurate after editing, checking and deleting tasks.

11\. Note contents survive application restart and system reboot.

12\. Window dimensions are restored.

13\. Unsupported Wayland capabilities fail gracefully.

14\. Multiple notes work independently without content conflicts.

15\. Undo and redo work across text and checkbox changes.

16\. Atomic saving prevents partially written notes.

17\. External file changes are detected without silent data loss.

18\. Global shortcuts work through KDE-supported mechanisms.

19\. Light, dark and custom system themes work.

20\. Home Manager settings are respected.

21\. Notes can be recovered without installing Zettick.

22\. No internet access is required.

23\. Keyboard and screen-reader navigation work.

24\. Performance targets are benchmarked and documented.

&#x20;Copy Markdown checklist

Reset

## **18. Master instruction for the AI coding agent**

Give the coding agent the above specification together with the following instruction.

# Project: Zettick

Implement Zettick, a native, lightweight, local-first Markdown sticky-note application for modern KDE Plasma on Wayland.

Use the accompanying project specification as the authoritative requirements document.

## 1. Mandatory technical requirements

- Use C++20, Qt 6, QML, Kirigami, KDE Frameworks 6 and CMake.
- Target modern NixOS with KDE Plasma 6 on native Wayland.
- Provide a working Nix flake from the first implementation milestone.
- Do not use Electron, Qt WebEngine, Chromium, XWayland-dependent workarounds or unnecessary runtime dependencies.
- Follow KDE Breeze styling, system icons and system color schemes.
- Keep the architecture modular and maintainable.

## 2. Core design requirements

- Every sticky note must be an independently resizable and movable window.
- Use compositor-supported movement and resizing APIs.
- Implement always-on-top functionality through supported KDE/Wayland mechanisms.
- Support multiple notes, system tray integration and persistent note state.
- Provide rendered, Markdown source and split-view editing modes.
- Support CommonMark and GitHub Flavored Markdown.
- Provide directly clickable Markdown checkboxes.
- Treat checklist functionality as a primary application feature.

## 3. Data integrity requirements

- Store note content as ordinary UTF-8 Markdown files.
- Store application-specific metadata separately.
- Markdown must be the single source of truth for task completion.
- Toggling a checkbox must modify only its corresponding Markdown marker.
- Do not regenerate the entire Markdown document when changing a checkbox.
- Implement atomic saving, crash recovery, file-change monitoring and conflict handling.
- Never silently discard or overwrite user content.

## 4. Wayland requirements

- Do not assume ordinary Wayland clients can freely control absolute window positioning.
- Use QWindow::startSystemMove() and QWindow::startSystemResize().
- Verify actual compositor capabilities before implementing optional window-management functions.
- Keep optional KWin integration separate from the core application.
- Clearly document unsupported functions and graceful fallbacks.

## 5. Nix requirements

- Provide packages, apps, development shells, checks, an overlay and a Home Manager module.
- Ensure the application can be launched directly using nix run github:YOUR-USERNAME/zettick.
- Use the consumer's nixpkgs input when configured through follows.
- Correctly package Qt platform plugins and QML dependencies.
- Respect declaratively managed settings.
- Do not introduce conflicting mutable configuration files.

## 6. Implementation process

1. Create AGENTS.md with permanent repository instructions.
2. Create SPECIFICATION.md, ARCHITECTURE.md and ROADMAP.md.
3. Establish the flake and development environment.
4. Implement the minimum viable application.
5. Verify that Markdown checkboxes preserve the original source.
6. Implement native Wayland window interaction.
7. Add features in the specified milestone order.
8. Write unit, integration and QML tests alongside implementation.
9. Run all available checks before completing each milestone.
10. Document limitations, unresolved issues and implementation decisions.

Do not introduce unrequested cloud services, telemetry, accounts, AI APIs or synchronization servers.

Prioritize reliability, simplicity, responsiveness, data portability and native KDE behavior over unnecessary visual complexity.

The accompanying acceptance checklist defines the conditions for a stable release.

## **19. Features deliberately excluded**

To prevent Zettick from gradually becoming another bloated productivity platform, I would exclude the following from version 1.0.

| No. | Excluded feature                  | Reason                                   |
| --- | --------------------------------- | ---------------------------------------- |
| 1   | Built-in AI assistant             | You already use external AI applications |
| 2   | Proprietary cloud synchronization | Ordinary files are sufficient            |
| 3   | Collaborative editing             | Unnecessary for personal sticky notes    |
| 4   | Obsidian-style knowledge graph    | Outside the primary purpose              |
| 5   | Full office document editing      | Unnecessary complexity                   |
| 6   | Calendar and email integration    | Better handled by separate applications  |
| 7   | Full spaced-repetition system     | Better handled by dedicated software     |
| 8   | Plugin marketplace                | Premature architectural complexity       |
| 9   | Mobile companion application      | Not part of the KDE desktop objective    |
| 10  | Rich drawing canvas               | Different application category           |

Optional LaTeX rendering, footnotes and advanced desktop-layer integration can be considered after the core application is stable.

**The essential idea is to make Markdown itself interactive without sacrificing its portability.** Zettick should not try to replace Obsidian, KWrite, a task manager or a conventional notes application. It should occupy the small but useful space between them: a persistent, resizable, interactive Markdown document that remains beside whatever you are currently studying.

The name, license, architecture, default shortcuts and storage format are my proposed design decisions. The GitHub username remains a placeholder, the name has not been checked for existing trademark or repository conflicts, and the Nix configuration examples describe the intended interface rather than an already implemented and tested package. The main technical uncertainty is advanced Wayland window placement and stacking; those features must be verified on your actual Plasma installation.
