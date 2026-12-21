# Learn PixelForge by tracing a pixel

Start with the first pixel of `samples/test_card.ppm`. Its RGB values are (0,255,0). Applying `gray` makes it (85,85,85). Applying `invert` next makes it (170,170,170). You can trace those six numbers through the application without knowing how PNG compression works.

## 1. A pixel is a value

Read `src/Pixel.hpp` and `src/Pixel.cpp`. A **class** defines the data and operations for a type. An **object** is one instance. A constructor establishes the object's initial state. The default constructor gives black. The three-argument constructor and setters clamp each incoming integer before storing it in an unsigned byte.

```cpp
Pixel leaf(0, 255, 0);
Pixel copy = leaf;
copy.setRed(300);                  // copy becomes (255,255,0)
int originalRed = leaf.getRed();   // 0
```

The getters return integers so that arithmetic happens at a wider range than one byte. If you added 20 directly in an unsigned byte holding 250, it could wrap. Computing in an integer and clamping before storage gives 255.

## 2. An image owns its pixels

Read `src/Image.hpp`. The empty constructor creates the initially unloaded state. The dimensional constructor validates limits before allocating a `std::vector<Pixel>`. A vector owns a sequence and releases its storage when it goes out of scope. Each row follows the previous row in memory. In a 3×2 image, (2,1) has index 1×3+2=5. The final valid index is 5.

```cpp
Image original(3, 2);
original.setPixel(2, 1, Pixel(12, 34, 56));
Image edited = original;                 // independent vector storage
Pixel& livePixel = edited.getPixel(2, 1);
livePixel.setBlue(220);                  // changes edited
const Pixel& observed = original.getPixel(2, 1);  // read-only access
```

A reference aliases an existing object. Passing an `Image&` lets a filter modify the caller's image. A `const Image&` avoids copying while allowing only read operations. Coordinates outside the image throw `std::out_of_range`. A reference into the pixel vector is valid only while the same storage is alive. A rotation can replace that storage.

## 3. Follow a virtual call

Read `Filter.hpp`, `InvertFilter.cpp` and `FilterPipeline.cpp`. A **pure virtual** `apply` declares what every derived filter must do. Inheritance gives each concrete filter this common interface. An `override` lets the compiler check the method signature. A virtual destructor allows correct destruction through a base pointer.

```cpp
FilterPipeline pipeline;
pipeline.add(std::make_unique<GrayscaleFilter>());
pipeline.add(std::make_unique<InvertFilter>());
pipeline.apply(edited);
```

The pipeline owns a vector of `std::unique_ptr<Filter>`. Each pointer has one owner. Moving a pointer into the vector transfers ownership. At runtime, `filter->apply(image)` dispatches to the actual concrete class. This is polymorphism. The engine can execute any ordered mixture of filters through the same loop. A filter's `apply` method is `const` because its settings stay fixed while the image changes.

## 4. Choose the right pixel-reading strategy

| Class | What to trace |
|---|---|
| `GrayscaleFilter` | Sum the three int channels and divide by three. Green (0,255,0) becomes (85,85,85). |
| `InvertFilter`, `BrightnessFilter` | Complement each channel with 255−C, or add a signed offset. All three results stay within bounds through the pixel setters. |
| `ColorFilter` | An enum selects a calculation. Contrast scales distance from 128. Saturation scales distance from weighted luma. Sepia combines three matrix products. Threshold compares luma with a cutoff. |
| `BoxBlurFilter` | Read from the source and write a new image. For a row [0,100,200] and radius 1 the result is [50,100,150]. At x=0 only two pixels are valid. Running sums subtract pixels leaving the window and add pixels entering it. |
| `SpatialFilter` | Sharpen and edges share a four-neighbor Laplacian. A zero Laplacian leaves a flat field unchanged under sharpen and black under edges. Pixelate computes a mean for each block. |
| `RotateFilter`, `FlipFilter` | Follow one coordinate to its destination. The top-left pixel of a 3×2 image lands at (1,0) after a clockwise quarter turn. |
| `GeometryFilter` | Resize and fit walk the destination and find a source sample for each pixel. Crop adds the rectangle's origin to each destination coordinate. |

A point operation can safely replace the current pixel once it has read the old channels. A convolution must read the original neighborhood for every destination. Try computing [0,100,200] from left to right using the first blurred value as an input to the second calculation. You will see why the separate result image matters. The filter reference gives the full matrices, rounding and border rules for every filter. [Filter mathematics](FILTERS.md)

## 5. Parse, decode, and publish

Read `Image.cpp`, `StbImplementation.cpp` and `Output.cpp`. The P3 parser reads small ASCII tokens, skips comments, checks dimensions, then reads exactly three channels per pixel. It constructs a local image and moves that into the caller's object after validation. A failed load leaves the caller's image intact.

PNG and JPEG contain compressed bytes. PixelForge asks stb to inspect the header, checks the image size, and requests three decoded RGB channels. A `unique_ptr` with the `stbi_image_free` deleter releases stb's buffer on every return path. This is **RAII**, tying resource lifetime to object lifetime. The two implementation macros are defined in one translation unit so the linker sees one implementation of each codec.

A save stages the encoded output in a newly created directory on the same filesystem. The encoder checks stream completion. The publishing code checks size and file type, then commits the completed file using a no-replace operation. Its RAII staging object removes temporary data at scope exit. Batch can retry a filename collision without reusing the occupied name.

**Standard C++** supplies vectors, algorithms such as `std::sort` and `std::clamp`, file streams, smart pointers, exceptions, clocks and filesystem paths. **stb** supplies PNG/JPEG codecs. Windows uses the OS call `MoveFileExW` for the final no-replace rename. Other platforms use a filesystem hard link. Python is used in test and sample scripts.

## 6. Trace the application

1. `main` chooses the interactive menu, CLI edit or CLI batch. The menu reads complete lines. A path with spaces stays a single input.
2. `makeRecipe` validates filter tokens and expands a preset into ordered steps. A `Recipe` holds those step names and a `FilterPipeline`. A C++ `struct` defaults to public members. A `class` defaults to private members.
3. Interactive editing keeps an original image and a `Revision` containing current pixels and history. It applies a requested pipeline to a candidate copy. If the final crop fails, the working image and history still match the last successful edit.
4. On success the editor moves the old revision into `std::optional<Revision>` for one undo. This saves a deep copy when transferring already-owned storage. Reset is also undoable.
5. Batch discovers supported files, sorts paths, loads one image at a time, and uses the same recipe for each. `BatchResult` holds success and failure counts. Per-file exceptions let later files continue.
6. The low-level load/save API reports a bool and an error string. Operations such as an invalid crop throw an exception. The console catches errors near the menu that can recover. The CLI reports a nonzero exit status for scripts.

Start with `gray brightness=30` on the test card. Draw three columns on paper for original, current and undo. Update the columns after apply, reset and undo. Compare your drawing to the console history and saved P3 text.

## 7. Add a filter independently

For an exercise, implement a red-channel extractor that maps (R,G,B) to (R,0,0). Put the declaration in a new header and include it in the implementation.

```cpp
class RedOnlyFilter : public Filter {
public:
    void apply(Image& image) const override;
};

void RedOnlyFilter::apply(Image& image) const {
    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            Pixel& p = image.getPixel(x, y);
            p = Pixel(p.getRed(), 0, 0);
        }
    }
}
```

Include `Filter.hpp` in the header. Register the implementation file in `pixelforge_core` in CMakeLists.txt. In Recipe.cpp, map a zero-argument token such as `red-only` to `std::make_unique<RedOnlyFilter>()` and list the token in `recipeHelp()`. Write a test that (40,50,60) becomes (40,0,0) and another that a red-only result can feed `invert`. Rebuild and run CTest, then use the interactive custom pipeline and CLI on the same fixture and compare your P3 outputs.

## Progressive exercises

For the desktop application, follow one brightness adjustment from `Studio::changed` through the debounce timer, `Editor::preview` and the canvas. Then follow **Apply** into `EditingSession::apply`. The first path draws temporary pixels. The second creates the undo revision and history entry. Compare these two paths using the assertions in `tests/studio.cpp`.

For the histogram, inspect `src/Histogram.cpp`. Predict the three channel totals for a 3-by-2 image with five black pixels and one coloured pixel. Compare each bin with `tests/histogram.cpp`. [Desktop architecture](FORGE_ARCHITECTURE.md)

1. Predict the exact result of `invert brightness=50` on (0,255,0). Verify by saving P3 and reading its three integers.
2. Use `tests/engine.cpp` to compare the optimized blur with a direct average on a 5×4 image. Explain what changes at each corner when radius grows from 1 to 2.
3. Crop the rightmost column of a 3×2 image, rotate it clockwise, and write down both output coordinates. Test one rectangle that ends exactly at the edge and another that exceeds it by one.
4. Build the red-only exercise, then add a recipe using it. Check that a failed second operation preserves the editor's history and undo state.
5. Run the benchmark twice. Explain which measurements include allocating destination pixels and why thumbnail timings depend on the output size.
