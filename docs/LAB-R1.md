# Forge Lab · tracing a pixel

Open the bundled landscape and press Ctrl+L. Enter X 269 and Y 44, then choose **Study pixel**. The three thumbnails separate the display channels. The coordinate, swatch and neighbourhood come from the committed native image at full resolution. The grid uses RGB triples. The amber outline marks the selected pixel. Change the operator to recompute the display from the two native traces returned for that coordinate.

| Row | Sharpen | Edges |
|---|---|---|
| Above | 0, −1, 0 | 0, −1, 0 |
| Centre | −1, 5, −1 | −1, 4, −1 |
| Below | 0, −1, 0 | 0, −1, 0 |

For a channel, multiply the centre by 5 for sharpening or 4 for edges. Subtract the west, east, north and south neighbours. The diagonal weights are zero. Outside the image, clamp each coordinate to its nearest border pixel. On a constant region the edge result is zero and sharpening preserves the original colour.

For the landscape sample at (269,44), the red edge sum is 4 × 84 − 84 − 84 − 83 − 255 = −170. The edge operator takes the absolute value, so red becomes 170. Sharpening retains the sign before clamping. Each result is limited to 0…255. There is no fractional intermediate and no rounding step. The native edge result at this point is RGB (170,93,8). This example assumes the unedited bundled image.

A single trace requires O(1) time and space. The full spatial operation is O(width × height) and needs a destination image. Inspecting a different pixel queues two fixed-size traces against the current editor session. The viewer does not duplicate the full image. See src/PixelAnalysis.cpp and src/SpatialOperator.hpp. The regression in tests/refinement.cpp checks centre and border coordinates against the actual filters.
