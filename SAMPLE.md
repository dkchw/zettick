# Zettick local sample

Zettick is a local Markdown checklist window for KDE Plasma Wayland. The [redesign contract](docs/REDESIGN.md) covers the current milestone. The [original guide](Guide.md) covers the broader product. The [0.1 handoff](ZETTICK-DESIGN.md) describes the previous sample.

For installation in your own flake, see the [flake and Home Manager guide](docs/INSTALL.md). For development, see the [agent handoff](docs/AGENT-HANDOFF.md).

## Build and start

```sh
./build-local
./run-local
```

The build uses the pinned `flake.lock`, tests the package, and links `result/bin/zettick`. It stages only build inputs so local notes, settings and credentials stay out of the Nix store source snapshot. The local launcher uses this checkout’s `.local/` for mutable state. It reads the desktop’s KDE settings for colors and fonts, including the host configuration when Distrobox uses a separate home. Running the installed executable instead uses standard XDG locations.

**Read** renders the checklist, **Edit** edits its Markdown, and **Split** shows both for the same document. Ctrl+E switches between Read and Edit. The note button beside Settings shows or hides the separate companion note in any mode. The three mode buttons share the available toolbar width and switch to a menu when space is tight. The clipboard icon opens actions for original Markdown, selected text, and unfinished tasks. The gear opens a separate settings window, including when the note is at its minimum size. Source and companion wrapping can be configured separately in Settings. Read prose wraps automatically.

The tray can keep the window resident when closed. `./run-local --background` starts in the tray when a host is available, `--show` restores the note, and `--quit` requests a safe exit. A second launch in the same session and profile targets the existing process. `--diagnostics` reports the backend, tray and window state. When no tray host is available, a silent startup shows the note so it remains reachable. An explicit login toggle is available from the installed app’s settings. The isolated launcher leaves desktop autostart to the installed app or Home Manager.

Use the KDE title-bar menu’s **More Actions → Keep Above Others**, or create a KWin window rule matching `org.zettick.Zettick`. Zettick uses compositor window decorations and restores normal size where the available screen permits.

## PDF outlines and splitting

Drop one local PDF onto the note or open **More actions → PDF tools…**. The **Outline** tab shows embedded bookmarks as a nested Markdown list. Tick **Include page numbers** to append the physical PDF page to each bookmark that points to a page in the document. The clipboard button copies the displayed Markdown. You can also select part of the outline.

In **Split PDF → Individual sections**, check the sections you want. Selecting one writes a PDF directly to the output folder. Selecting several writes one PDF per checked section into a new batch folder. If you check both a chapter and one of its subsections, each gets a file with its displayed page range. **Entire file** writes all previewed ranges to a new folder, in page order. For an eight-page PDF, the cut methods work as follows.

| Cut method | Example | Output pages |
| --- | --- | --- |
| Last page of the first file | Enter `3, 5` | 1–3, 4–5, 6–8 |
| First page of the second file | Enter `3, 5` | 1–2, 3–4, 5–8 |
| PDF bookmarks | Bookmarks start on 2, 3 and 5 | Entire file exports 1, 2, 3–4 and 5–8 |

Page 1 is the first physical page, including any cover. Manual cuts accept a comma-separated list in any order. In individual bookmark mode, selecting a parent includes its subsections up to the next bookmark at the same or a shallower level on a later page. Pages before the first bookmark appear as **Front matter**. In entire-file mode, bookmarks sharing a page create one cut.

For a nested outline, choose **Entire file → PDF bookmarks → Split at bookmark level**. **All levels** keeps every cut. Choose a shallower level to keep deeper headings inside their parent’s PDF. For example, if level 1 holds chapters, level 2 holds sections and level 3 holds subchapters, **Through level 1** exports chapters and **Through level 2** splits at chapters and sections. The selector shows a bookmark title from the document beside each level. A grouping heading without its own destination starts at its first linked subsection. Every page appears exactly once in an entire-file export.

The output folder defaults to Desktop. **Open PDF…** and **Change…** use the desktop’s standard file and folder choosers. In Distrobox, the local launcher asks Plasma to open the host chooser through the desktop portal. Export uses the PDF as it was when opened, leaves the source intact, and adds a numbered suffix if an output name already exists. The pinned flake supplies qpdf. All processing runs locally.

Outline extraction reads embedded bookmarks. Documents with only a printed table of contents can still be split manually. Passwords cannot be entered in this version. Exported sections are new, unencrypted PDFs containing the selected pages. The original bookmark tree stays in the source PDF.

## Storage

Both Markdown documents live in `notes/` beneath the library directory. The default filenames are `note.md` and `additional.md`. The gear sets the library for the next launch, and existing files stay in their original directory. The application keeps private recovery drafts with document identity under each library’s XDG state directory. Legacy drafts are preserved at their original paths and surfaced for manual recovery.

## Home Manager

Import the flake’s `homeManagerModules.default` alongside your Home Manager configuration.

```nix
{
  imports = [ inputs.zettick.homeManagerModules.default ];

  programs.zettick = {
    enable = true;
    autostart = true;
    settings = {
      general.startupAction = "tray";
      appearance.wrapCompanion = true;
      window.defaultWidth = 360;
    };
  };
}
```

The module generates one read-only `zettickrc` and, when enabled, one XDG Autostart entry that invokes the installed binary. Notes and session state remain writable in the normal XDG directories. The module packages against the consumer’s `pkgs` by default and accepts a package override. The GUI treats the managed settings as read-only.

See [verification and native Wayland screenshots](docs/VERIFICATION.md) for the tested behavior and open acceptance gates.
