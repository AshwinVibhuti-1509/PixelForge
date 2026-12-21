# Student learning curriculum — from pixels to a product

Use the existing detailed [Learning Guide](LEARNING_GUIDE.md) first, then follow this sequence. Each exercise should be written independently and tested with a small synthetic image.

| Unit | Read | Practice / verification |
|---|---|---|
| 1. Values, constructors, bounds | `Pixel.hpp`, `Pixel.cpp`, `Image.hpp`, `Image.cpp` | Build a 2×2 image; verify clamping and out-of-range exceptions. |
| 2. Inheritance and runtime polymorphism | `Filter.hpp`, `FilterPipeline.cpp`, `GrayscaleFilter.cpp`, `InvertFilter.cpp`, `BrightnessFilter.cpp` | Implement a local experimental channel swap through the abstract interface; test it without changing the accepted filters. |
| 3. Colour arithmetic | `ColorFilter.cpp`, [filter mathematics](FILTERS.md) | Calculate grayscale average, contrast pivot, luma threshold, saturation and sepia by hand. Compare tiny P3 outputs. |
| 4. Neighbourhoods and optimization | `SpatialFilter.cpp`, `SpatialOperator.hpp`, `BoxBlurFilter.cpp`, `PixelAnalysis.cpp` | Compute sharpen/edge values at center and corner; compare `inspect`; implement a naive box mean test oracle to compare running sums. |
| 5. Coordinates and complexity | `RotateFilter.cpp`, `FlipFilter.cpp`, `GeometryFilter.cpp` | Map a 3×2 labelled image through all rotations, flips, nearest-neighbour resize, fit and crop. Show why 180° rotation invalidates a coordinate overlay. |
| 6. STL, ownership, RAII and exceptions | `Image.cpp`, `Output.cpp`, `FilterPipeline.hpp`, `EditingSession.cpp` | Trace vector allocation, unique_ptr ownership, moves and no-replace staging. Inject a preparation exception; verify undo, dirty flag and pixels. |
| 7. Data-only persistence and queue | `RecipeDocument.cpp`, `Recipe.cpp`, `BatchQueue.cpp`, `Batch.cpp` | Save/reorder a recipe, reject an unknown version, cancel after first publication, check existing files remain unchanged. |
| 8. Native Qt and threading | `gui/Studio.cpp`, `gui/Editor.cpp`, `gui/Canvas.cpp` | Draw a sequence diagram of debounce, serial worker, release/acquire completion and GUI-thread update. Explain stale results; check the sequence against the Qt lifecycle tests. |
| 9. Regression, benchmarks, CMake/linking | `CMakeLists.txt`, `tests/filter_matrix.py`, `tests/transactions.cpp`, `tests/forge_core.cpp`, `tests/forge_r1.cpp`, `benchmarks/benchmark.cpp` | Run ctest, separate an arithmetic oracle from the implementation, compare actual medians with identical workloads. |
| 10. Release engineering | `CMakeLists.txt`, `BUILD.md`, `docs/VERIFICATION.md` | Compare suite inventory with test results. Explain which checks need a display and why the candidate still has platform limitations. |

Pointwise operations take O(W×H) time and constant extra pixel storage; geometry may allocate destination-sized storage. The running-sum blur uses O(W×H) time plus O(W) sums and a result image. Pixelation visits each source and result pixel, including clipped boundary blocks. Sharpen and edges use constant-size neighbourhoods but allocate result images. A recipe's total processing time is the sum over its steps, whose dimensions may change. Exact pixel inspection and the nine-sample trace take constant work independent of full image size. For image decoding/encoding, codec memory and runtime also depend on compressed content.

## Practical exercises

1. Open the [Lab exercise](LAB-R1.md) and verify the red channel by hand. Move to (0,0). Identify the neighbour positions that reuse the centre coordinate because of clamping.
2. Invert an image and calculate the signed RGB differences in Inspect. Rotate 180 degrees and explain why equal dimensions alone cannot justify comparing coordinates.
3. Create, disable and reorder steps in Forge Recipes. Save twice under distinct names and compare the bytes. Apply once and undo once.
4. Compare Release and instrumented memory observations against the queue limits. Separate the working set, allocator reservations and sanitizer overhead. State which evidence would be needed before claiming a leak.
5. Inspect the CTest registrations in CMakeLists.txt and gui/CMakeLists.txt. Explain how a registered suite differs from a passed suite and why setup, cleanup and a skipped display test do not establish coverage of an interaction.
