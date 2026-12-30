---
name: boared
description: Create and inspect local Boared moodboards from images.
---
Run `boared create OUTPUT.boared IMAGE... --json` with a new filename to embed images in a lookbook. Use `boared check FILE.boared --json` to validate it. Run `boared open FILE.boared` when the user asks to see the board.

Use `boared export FILE.boared OUTPUT.pdf --manual --captions --json` with a new PNG, HTML or PDF path. Use `--lookbook` for aligned rows. Use `boared export FILE.boared DIRECTORY --sources --json` to collect the image files.
