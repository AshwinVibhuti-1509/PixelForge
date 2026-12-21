# Third-Party Libraries

The optional desktop executable dynamically links Qt Core, Gui and Widgets. The GUI regression executable also links Qt Test. The source archive includes project code, test data and project screenshots. Install Qt separately using the matching development kit. [Desktop dependencies and distribution boundaries](docs/LIMITATIONS.md)

## stb_image.h and stb_image_write.h

PixelForge uses these lightweight public-header libraries for PNG/JPEG decoding
and PNG/JPEG encoding:

- `third_party/stb/stb_image.h`
- `third_party/stb/stb_image_write.h`
- Project: https://github.com/nothings/stb
- Authors: Sean Barrett and stb contributors
- Version downloaded: stb_image v2.34, stb_image_write v1.19

Both headers state a public-domain license. Their license text also provides
an MIT license alternative. The full license terms are included in the
downloaded header files, especially near the end of each file.

The alternative MIT terms are:

```text
Copyright (c) 2017 Sean Barrett

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

PixelForge implements its filters, geometric transformations, presets and
pipeline in C++. stb provides compressed image input/output.

## Website typeface

Inter Latin Variable, Copyright 2016 The Inter Project Authors, from @fontsource-variable/inter 5.3.2. The unmodified weight-axis Latin font is supplied under the [SIL Open Font License 1.1](website/media/Inter-OFL.txt). It is served locally by the website and is independent of the desktop application.
