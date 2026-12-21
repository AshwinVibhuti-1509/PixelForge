# Using PixelForge Studio

1. Choose **Open image** or drop one local PNG, JPEG or P3 PPM onto the window. The left pane holds the original. The right pane starts with the same pixels.
2. Choose an operation under **Adjust**. Change a value to preview it. **Apply** commits one edit. **Cancel preview** returns the right pane to the last committed image. **Apply preset** commits one of the four existing recipes. A preset can add several entries to history and consumes one undo step.
3. Drag in the canvas to pan both panes. The mouse wheel and toolbar zoom both panes together. **Fit to window** restores the centered view. Drag the vertical divider to give the canvas or inspector more room.
4. Under **Inspect**, check the RGB histogram, original and current dimensions, pixel count, filename extension, last measured operation time and committed filter history. A pending preview leaves these measurements on the committed revision.
5. **Undo** restores the previous revision once. **Reset** returns to the source image. Undo also restores the saved state associated with that revision.
6. Choose **Save as**, select PNG, JPEG or PPM, then choose a new filename matching that format. The status bar shows the successful output location. JPEG encoding is lossy. A failed export preserves your edit and undo step.
7. When an edited image has unsaved changes, opening another image, closing the image or exiting offers **Save as**, **Discard** and **Cancel**. If you choose Save as and cancel the file picker, you return to the current session. While an edit or save is running, wait for the status bar before closing.

The [workspace tour](../website/index.html#workspaces) shows the Qt application running on Linux.

## Geometry

Crop uses zero-based left and top coordinates in the **current committed image**, followed by width and height. Adjust the crop size when moving its origin. Resize uses the requested dimensions. Fit preserves the aspect ratio and only reduces images exceeding the bounds. Rotate offers clockwise quarter turns. The dimension fields and validation enforce the engine's limits.

## Working with the Forge edition

Press Ctrl+1 and choose Colour, Detail, Geometry or Presets. Only the active family and relevant parameters are shown. A change supersedes the prior preview. Apply commits the preview settings. Cancel preview returns to the previous committed frame. Switching to Document or Inspect discards temporary pixels. Ctrl+K opens the Command Centre. Arrow keys move between matches. Enter selects a command.

**Compare.** Alt+1 through Alt+5 select side by side, original only, edited only, vertical or horizontal. Drag a divider or move it with arrow keys on the focused canvas. A narrow header can shorten a label. Horizontal comparison identifies top and bottom. The overlay falls back to side by side after any non-corresponding operation, even when dimensions match. Dragging pans normalized views together. Along each axis the pan limit retains the smallest of 32 pixels, one quarter of the fitted and zoomed span and one quarter of the viewport, subject to raster rounding. Both side-by-side panes constrain the motion. Press F to centre and fit. Draw crop and Pick on image switch to the edited view and use the same transformed rectangle. Escape ends selection.

**Inspect.** Ctrl+2 selects committed pixels. Type X and Y or pick a location. The 3 × 3 grid magnifies the neighbourhood. Copy HEX puts the edited value on the clipboard. The signed difference is edited minus original. Original comparison is unavailable after geometry. Ctrl+L opens [Forge Lab](LAB-R1.md). Adjust coordinates and choose Study pixel to navigate there directly.

**Document.** Ctrl+3 opens document controls. The preset restores neutral brightness, grayscale, 140% contrast, sharpening and threshold 160. The brightness offset, when nonzero, runs first. Preview renders a temporary recipe. Apply commits one revision. Crop, Rotate and Resize open the shared Geometry controls. Commit those changes separately before adjusting tone. Copy settings transfers the tone steps to Recipes and Batch.

**Recipes.** Ctrl+R opens structured steps. Choose an operation and set the values. Add appends and Update selected replaces. Space toggles the checked step. Alt+Up and Alt+Down reorder. Edit raw token exposes the native syntax. Validate checks enabled and disabled tokens. The image itself determines whether a crop fits. Save new never replaces a recipe. Keep for batch retains the pipeline for this window. A loaded draft replaces the current dialog list.

**Batch.** Ctrl+B opens the queue. Add folder reads regular PNG, JPEG, JPG and PPM files directly in the chosen folder, including mixed-case extensions. It omits links and subfolders and sorts by case-sensitive Qt string order. Adding the same input again creates another job. The 10,000-entry limit is checked before an import is appended. Select a distinct output folder. The same directory is checked on import and again at export. Explicit file selection remains available. Thumbnails cover at most the first 32 entries with limits of 8 MiB per file and 2 million decoded pixels. Progress counts completed entries, including failures and cancellations. Close during export requests cancellation after the active file. Successfully published files remain.
