# Filter mathematics


Coordinates start at the top left. Width is W and height is H. C denotes one RGB channel, and L = (299R + 587G + 114B) / 1000. Assignments clamp to 0–255. Fractional color-matrix results round to the nearest integer. Averages in gray, blur and pixelate use integer division.

| Filter | Computation |
|---|---|
| `gray`, `invert` | Set all channels to floor((R+G+B)/3), or replace each C with 255−C. |
| `brightness=n` | Add n to each C. Range −255 to 255. |
| `contrast=p`, `saturation=p` | Use f=p/100 in 0–3. Contrast uses 128+f(C−128). Saturation uses L+f(C−L). |
| `sepia` | Multiply (R,G,B) by matrix rows (393,769,189), (349,686,168), (272,534,131), then divide each result by 1000. |
| `threshold=t` | Set all channels to 255 if L ≥ t, otherwise 0. Range 0–255. |
| `blur=r` | Mean of the in-bounds pixels in a square of side 2r+1. Sliding column and row sums give linear work in image size. Radius 0–50 in the interface. |
| `sharpen`, `edges` | For each channel compute D=4C−left−right−up−down. Sharpen returns C+D, edges returns abs(D). Border samples repeat the closest pixel. |
| `pixelate=n` | Replace each n×n block with its mean. Partial blocks use their actual area. Range 1–256. |
| `rotate=a` | Source (x,y) maps clockwise to (H−1−y,x) at 90°, (W−1−x,H−1−y) at 180°, or (y,W−1−x) at 270°. Quarter turns swap dimensions. |
| `flip-h`, `flip-v` | Map (x,y) to (W−1−x,y) or (x,H−1−y). |
| `resize=w,h`, `fit=w,h` | Destination (x,y) samples (floor(xW/w),floor(yH/h)). Fit first scales both dimensions by min(1,w/W,h/H), rounds, and keeps each at least 1. Resize can stretch. |
| `crop=x,y,w,h` | Copy a w×h rectangle whose upper-left source coordinate is (x,y). The entire rectangle must be inside the current image. |
