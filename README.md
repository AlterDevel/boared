![Six geometric prints arranged by Boared](share/screenshot.png)

# Boared

Boared is a local moodboard for Omarchy. Drop image files on the canvas, paste a copied image, or use **Add images**. Turn on **Lookbook** to arrange images and text in rows. Drag an item toward its intended position and release. Nearby items settle into a new arrangement in 190 ms. Turning Lookbook off leaves the arranged layout in place. Undo steps back through layout changes. The manual layout remains available for export while Lookbook is on. Try [Forms](share/Forms.boared) for a six-image example.

Drag an image to move it. In manual layout, **Snap** shows guides and aligns edges and centers within seven screen pixels. Press S to toggle it. Shift-click to extend a selection or drag a rectangle from empty space. Drag a selected image's lower-right handle to resize it proportionally. Double-click to focus. Pan with two fingers, the middle or right mouse button, or Space and a drag. Pinch or turn the wheel to zoom around the pointer.

Choose a numbered ink and draw with a mouse or pen. A stroke that begins on an image follows it when moved or resized and is deleted with the image. Other strokes stay on the canvas. Click an eye to toggle one ink or **Annotations** to toggle all. Drawing turns the chosen ink back on. The eraser removes whole visible strokes. Inks follow the current Omarchy palette, so their appearance changes with the theme.

Open recent at the top left lists up to eight boards opened or saved since upgrading. Ctrl+R opens the list. Clear history removes the list without deleting files.

**Save and recovery.** Save a new board with Ctrl+S to give it a location. With Autosave enabled, edits write a separate recovery file after about two seconds of inactivity. For example, `Studio.boared` has a sibling named `Studio.autosave.boared`. Keep using Ctrl+S for manual checkpoints. When reopening the original with a newer recovery file, choose Recover to inspect those edits. Save to make them permanent or undo to return to the last manual checkpoint. The Autosave toggle in the footer persists across sessions.

 Each local `.boared` file embeds the decoded images as PNGs and retains the original bytes of new file imports. It stores their positions, sizes, stacking order, strokes, layer visibility and current view. Save again to remember a new viewpoint. Pan and zoom alone do not trigger a close warning. Files can be large with high-resolution images. Original image files stay untouched.

## Annotations and exports

Press T, drag a rectangle and type directly on the board. Click outside, press Ctrl+Enter or use the checkmark to finish. Escape cancels. Double-click text to revise it. The floating toolbar changes ink, line width, type size, bold weight and the optional border. Choose Futura, Futura BdCn BT, Georgia or Kalameh. Highlight words before choosing the typeface to change only that range. The editor shows Markdown source. Use H1–H3, Body, bullets, numbering, bold and italic, or type the Markdown directly. Finishing the edit renders the formatted text in the board and exports. Existing labels retain their saved font until changed.

Use V and drag from blank space to select images, strokes and text together. Alt-drag isolates annotations, including those on an image. Shift-click toggles individual items. Drag the lower-right corner to scale the selection. Toolbar alignment moves attached marks with their parent image. The stacking buttons reorder within the image and annotation layers. Mirror keeps labels readable and leaves the original source file untouched.

Select one or more images and press P for up to six sampled colors. Each image receives equal weight regardless of resolution. Transparent samples are ignored and partially opaque ones weighted by alpha. Boared clusters in OKLab, favors distinct accents and picks sampled colors close to the cluster centers. Percentages estimate the relative coverage of each cluster. Click a swatch to copy its hex value, use Copy all, or choose Insert palette to add a movable image strip with hex codes and percentages. Press I and click an image to sample a specific pixel.

Select one image and press C to edit its caption. Apply a blank caption to remove it.

Ctrl+E opens Export. Choose the manual layout or Lookbook independently of the current view, and choose whether captions appear along the lower edge of each image. Visible annotation layers are included. PNG and standalone HTML use a 4096-pixel long edge. HTML embeds the rendered PNG. PDF fits the full composition on one A4 page with automatic orientation.

Choose Source images to copy individual files into a folder without annotations. Existing filenames are preserved by adding a numeric prefix to new copies. Pasted images, unsupported filename extensions and boards saved before version 0.2 use full-resolution PNG copies. Older boards open directly. Saving writes the new format, so use Save As to keep a copy for older installations.

## Controls

| Key | Action |
| --- | --- |
| ? | Toggle the guide |
| Ctrl+N / Ctrl+O | New board / open board |
| Ctrl+R / S | Open recent / toggle snapping |
| Ctrl+I / Ctrl+V | Import local images / paste |
| Ctrl+S / Ctrl+Shift+S | Save / save as |
| V / H / Space-drag | Select / pan / temporarily pan |
| Ctrl+A / Delete | Select all images and visible marks / delete selection |
| D / E | Draw / erase a stroke |
| T / Return | Draw text box / edit selected text |
| Ctrl+Enter / Esc | Finish typing / cancel typing |
| Alt-drag | Select annotations only |
| Ctrl+D | Duplicate selection |
| Ctrl+] / Ctrl+[ | Bring to front / send to back |
| M | Mirror selected images horizontally |
| I / P | Sample a pixel / extract image palette |
| C / Ctrl+E | Edit image caption / export |
| 1–8 / A | Select ink and draw / toggle annotations |
| L or Ctrl+P | Toggle Lookbook |
| F / Ctrl+F | Focus selection / fit board |
| + or = / − / 0 | Zoom in / out / reset to 100% |
| Ctrl+Z / Ctrl+Shift+Z | Undo / redo |
| Esc / Q | Dismiss or return to selection / quit |

## Build and install

Use a C++17 compiler, CMake, Make, Qt 6 Base, Declarative, SVG and Wayland. File dialogs use the desktop portal. Run these commands in the repository.

```sh
bin/test
cmake --install build --prefix ~/.local
update-desktop-database ~/.local/share/applications
update-mime-database ~/.local/share/mime
```

Search for Boared with Super+Space. The UI follows the desktop language with English, Danish and Arabic catalogs. Other languages fall back to English.

## Command line

```sh
boared open share/Forms.boared
boared create prints.boared first.png second.jpg --json
boared check prints.boared --json
boared export prints.boared spread.pdf --lookbook --captions --json
boared export prints.boared originals --sources --json
boared skill install --json
```

Create and check run without a display. Create requires a new output filename. The optional skill installs under ~/.agents/skills/boared.

The desktop scaffold and adapted file picker come from Omarchy and [Omacut](https://github.com/omacom/omacut) under the MIT license.
