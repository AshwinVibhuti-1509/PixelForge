# Forge development guide

These commands work with the tested CLI. Run from the source root; choose new output filenames.

```
pixelforge recipe-save custom.pfr vintage sharpen
pixelforge recipe-edit samples/test_card.ppm result.png docs/examples/vintage-detail.pfr
pixelforge recipe-batch samples/comparison exports docs/examples/vintage-detail.pfr
pixelforge queue exports ppm docs/examples/vintage-detail.pfr samples/test_card.ppm samples/test_card.ppm
pixelforge inspect samples/test_card.ppm 0 0
pixelforge inspect samples/test_card.ppm 0 0 sharpen
```

On Windows use the actual executable path, such as `./build-cli/pixelforge.exe`. `queue` accepts `png`, `jpg`, or `ppm`. Exit 2 means one or more entries failed or were cancelled; already-published outputs remain. Directory batch keeps its existing PNG behavior. Cancellation is exposed to native clients through `processQueue`, not the new CLI command; Ctrl+C may terminate the process rather than safely cancel between files. Duplicate inputs are separate jobs; collisions get distinct names. An invalid filesystem destination yields a failed status per attempted entry. The queue processes one image at a time, returns source/destination/error/status for each entry, and never replaces an existing output.

R2 explicit queue eligibility: before any job can publish, at most 10,000 listed paths are assessed for accessible regular-file status (following symbolic links). A missing, dangling-link, nonregular or inaccessible input at assessment is ineligible for that run, even if its name is created later. Duplicate eligible inputs and existing output-directory inputs remain separate jobs. An initially eligible path is checked again and read live, so an externally removed/nonregular path fails and an externally replaced regular file can be processed. There is no atomic directory or content snapshot; do not mutate source files or change the working directory during a queue. Cancellation observed during assessment or at a file boundary is latched for the rest of the run; no directory is created for pre-cancellation or an entirely ineligible queue. The CLI still returns 2 for any failed/cancelled entry.

## Recipe format version 1

ASCII header `PIXELFORGE-RECIPE 1`, followed by one step per line: `1 token` means enabled; `0 token` means disabled. LF and CRLF accepted, final newline optional; a single leading UTF-8 BOM is accepted on import and omitted on export. Maximum 128 steps, maximum token length 128 bytes; no blank lines, comments, arbitrary scripts or unknown versions. All tokens including disabled ones are validated by `makeRecipe`; an all-disabled document can be stored but cannot execute. Move lines to reorder; change parameters using existing filter ranges; presets expand when compiled. Crop bounds still depend on actual input at execution. A compiled recipe is one transaction if applied through EditingSession, distinct from committed history. `writeRecipeDocument` writes to a caller-owned stream. `saveRecipeDocument` and CLI `recipe-save` stage, close and publish a new file without replacement. Forge Recipes edits this same format.

## Exact inspection

`inspect` reads native full-resolution pixels, not display samples. `sharpen` and `edges` optionally show nine clamped samples, coefficients, integer accumulated channels and clamped outputs. Coordinates start at zero. Results are calculated at runtime. See the [Pixel Inspector guide](STUDIO_GUIDE.md) and [Lab worked example](LAB-R1.md).

## Desktop status

See the [platform and codec limitations](LIMITATIONS.md).
