# Architecture and transaction boundaries

```
CLI / optional Qt Widgets (Studio + Canvas + Editor)
                |
       RecipeDocument -> makeRecipe -> FilterPipeline
                                      | virtual apply(Image&)
       EditingSession -> candidate revision -> prepare frame -> commit
                                      |
                  Image (row-major RGB vector) -> Output (no replace)
                  PixelAnalysis (borrowed exact image, no full copy)
                  BatchQueue (one decoded file at a time, independent results)
```

`RecipeDocument` holds editable data independent of `EditingSession::history()`. The parser reads bounded lines, and the serializer validates every step before writing. `compile()` expands presets through the original recipe parser, so the execution order and existing filter algorithms are preserved. No dynamic code execution or new codec is introduced. R1 imports one optional UTF-8 BOM, serializes LF without BOM, and shares the image staging/no-replace publication primitive for recipe files; the stream is closed and checked before publication.

`processQueue` reuses the directory batch's collision-safe save helper. It initializes result slots before processing, moves published native paths into slots, and calls the progress observer outside the per-file processing catch. Notification failures cannot change a Published result. R2 performs a bounded initial regular-file metadata assessment with one eligibility bit per entry before any publication; missing paths cannot become eligible when an earlier job writes their name. The scan is sequential, not atomic, and does not pin file identity/content. Eligible paths are rechecked before decode; external changes can affect execution. Observed cancellation is latched during assessment and at file boundaries; one in-flight file can finish. Progress is synchronous on the calling thread. The observer must not retain borrowed entry references; the GUI polls an atomic counter and consumes the report after joining its worker. No full-resolution queue of decoded images exists. Directory creation is lazy and filesystem destination failures stay within the per-entry exception boundary. Invalid arguments (empty queue, unsupported format) still reject the entire request before work.

`inspectPixel` borrows an exact Image and reads one pixel. `traceSpatial` visits nine clamped samples, accumulating the four-neighbour Laplacian or sharpen kernel using the shared `SpatialOperator.hpp` (production reads just five pixels, the trace nine). `preservesCoordinates` is conservative: known photometric/neighbourhood steps preserve the coordinate grid; unknown and geometry operations do not. This avoids claiming equal dimensions imply spatial alignment.

## Native desktop boundary

Studio sends commands to a single Editor worker. A generation number invalidates superseded previews. Prepare constructs display buffers, histogram, history, dirty state and correspondence before the session swaps revisions. The GUI polls completion with acquire ordering and installs the committed frame before projecting it. It never replays a committed operation to recover a failed notification. Undo is one revision.

Pixel Inspector and Forge Lab borrow full-resolution pixels only on this serial worker. The original lookup is requested only when the prepared revision is aligned. A Lab navigation response is guarded by QPointer when its dialog closes. The two fixed-size traces and the chosen pixel cross the worker boundary. Read [the calculations](LAB-R1.md).

Folder import runs on an independent worker, without decoding image data. An import over the remaining capacity is rejected as a unit. Batch Studio freezes configuration for each run, polls the worker and joins before reading its report. Cancellation is latched between entries. A successful publication survives failed progress delivery. All widgets and thumbnail pixmaps stay on the GUI thread. See [limits](LIMITATIONS.md) for the codec and resource boundaries.
