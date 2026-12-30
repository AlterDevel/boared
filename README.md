![Six geometric prints arranged by Boared](share/screenshot.png)

# Boared

Boared is a local moodboard for Omarchy. Drop image files on the canvas, paste a copied image, or use **Add images**. Click **Lookbook** to arrange the whole board in spreads with an uncropped lead image and aligned rows. Undo restores the previous arrangement. Try [Forms](share/Forms.boared) for a six-image example.

Drag an image to move it. Shift-click to extend a selection or drag a rectangle from empty space. Drag a selected image's lower-right handle to resize it proportionally. Double-click to focus. Pan with two fingers, the middle or right mouse button, or Space and a drag. Pinch or turn the wheel to zoom around the pointer.

Choose a numbered ink and draw with a mouse or pen. A stroke that begins on an image follows it when moved or resized and is deleted with the image. Other strokes stay on the canvas. Click an eye to toggle one ink or **Annotations** to toggle all. Drawing turns the chosen ink back on. The eraser removes whole visible strokes. Inks follow the current Omarchy palette, so their appearance changes with the theme.

Save with Ctrl+S. Each local `.boared` file embeds the decoded images as PNGs and stores their positions, sizes, stacking order, strokes, layer visibility and current view. Save again to remember a new viewpoint. Pan and zoom alone do not trigger a close warning. Files can be large with high-resolution images. Original image files stay untouched.

## Controls

| Key | Action |
| --- | --- |
| ? | Toggle the guide |
| Ctrl+N / Ctrl+O | New board / open board |
| Ctrl+I / Ctrl+V | Import local images / paste |
| Ctrl+S / Ctrl+Shift+S | Save / save as |
| V / H / Space-drag | Select / pan / temporarily pan |
| Ctrl+A / Delete | Select all images / delete selected images |
| D / E | Draw / erase a stroke |
| 1–4 / A | Select ink and draw / toggle annotations |
| L or Ctrl+P | Arrange all images |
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
boared skill install --json
```

Create and check run without a display. Create requires a new output filename. The optional skill installs under ~/.agents/skills/boared.

The desktop scaffold and adapted file picker come from Omarchy and [Omacut](https://github.com/omacom/omacut) under the MIT license.
