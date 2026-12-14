# Tehreer Core

**A portable text engine in plain C89.** It loads fonts, shapes text in any script, breaks it into lines and frames, and renders the glyphs, all behind a small, reference-counted API. It is built to run the same way on every major operating system.

<p align="center">
  <img src="Demo/Screenshot.png" width="720" alt="The SDL demo showing a paragraph of Urdu in Nastaliq with colored links, outlined glyphs and Latin text mixed in">
</p>

## Highlights

- **Plain C89, tiny surface.** The public headers need only `stdint.h`. The library itself needs only the standard headers `assert.h`, `limits.h`, `math.h`, `stddef.h`, `stdint.h`, `stdlib.h` and `string.h`, so it is easy to bind from any language. Threading and atomics use the platform's own facilities where available: `stdatomic.h` (C11 atomics), `threads.h` (C11 threads), `pthread.h` (POSIX threads), and `windows.h` with `intrin.h` (Windows).
- **Real-world fonts.** TrueType and OpenType files, variable fonts (axes and named styles), color palettes and bitmap strikes, with a typeface manager for registering and matching families.
- **Every script, both directions.** OpenType shaping, the Unicode Bidirectional Algorithm and Unicode line breaking, so Arabic, Urdu Nastaliq, Hebrew and Latin can share a paragraph.
- **Attributed text and layout.** A typesetter takes UTF-8, UTF-16 or UTF-32 text with per-range attributes: typeface, size, colors, underline, font features, alignment, indents and spacing. A frame resolver fits it into a box with alignment, justification, line limits and truncation.
- **Rendering you plug in.** A renderer with a shared glyph cache produces glyph images, strokes, shadows and outlines, and hands them to your own draw callbacks, so any canvas or GPU can draw them.
- **Standing on proven libraries.** [FreeType](https://freetype.org) for fonts, [HarfBuzz](https://harfbuzz.github.io) for shaping, [SheenBidi](https://github.com/Tehreer/SheenBidi) for the Unicode Bidirectional Algorithm and [libunibreak](https://github.com/adah1972/libunibreak) for line breaking. CMake fetches and builds them for you.
- **Built to be trusted.** Thread-safe internals, with the test suite run under AddressSanitizer, UBSanitizer and ThreadSanitizer.

> **Status:** early development. The API may still change between releases.

## A quick look

```c
#include <string.h>
#include <Tehreer/Tehreer.h>

void DrawLabel(const TRDrawCallbacks *callbacks, void *canvas)
{
    const char *string = "Hello, دنیا!";
    TRFontFileRef fontFile = TRFontFileCreateFromPath("NotoNaskhArabic.ttf");
    TRFrameResolverRef resolver = TRFrameResolverCreate();
    TRRendererRef renderer = TRRendererCreate();
    TRMutableTypesetterRef typesetter;
    TRComposedFrameRef frame;
    TRAttribute defaults[2];
    TRAttribute color;
    TRSize size = { 320.0f, 480.0f };
    TRPoint origin = { 0.0f, 0.0f };

    /* Typeface and size for the whole text */
    defaults[0].type = TRAttributeTypeface;
    defaults[0].value.typeface = TRFontFileGetTypeface(fontFile, 0);
    defaults[1].type = TRAttributeTypeSize;
    defaults[1].value.typeSize = 24.0f;

    typesetter = TRTypesetterCreateMutable(TRStringEncodingUTF8, defaults, 2);
    TRTypesetterAppendCodeUnits(typesetter, string, strlen(string));

    /* Paint "Hello" blue */
    color.type = TRAttributeForegroundColor;
    color.value.foregroundColor = TRColorMake(0xFF, 0x1E, 0x40, 0xAF);
    TRTypesetterSetAttribute(typesetter, 0, 5, &color);

    /* Break the text into lines that fit the frame */
    TRFrameResolverSetTypesetter(resolver, typesetter);
    TRFrameResolverSetFrameSize(resolver, size);
    frame = TRFrameResolverCreateFrame(resolver, 0, TRTypesetterGetLength(typesetter));

    /* Draw the lines through your own callbacks */
    TRRendererSetDrawCallbacks(renderer, callbacks, canvas);
    TRComposedFrameDraw(frame, renderer, origin);

    TRComposedFrameRelease(frame);
    TRTypesetterRelease(typesetter);
    TRRendererRelease(renderer);
    TRFrameResolverRelease(resolver);
    TRFontFileRelease(fontFile);
}
```

## Build and test

You need CMake 3.16+, a C compiler, a C++14 compiler for the tests, and Git for fetching dependencies.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DTR_CONFIG_UNITY=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

The default `TR_CONFIG_UNITY=ON` builds the library as a single translation unit; tests are only built with it off. Use `-DENABLE_ASAN=ON` and `-DENABLE_UBSAN=ON` for sanitizer builds.

## Demo

The SDL demo in [`Demo/`](Demo) lays out a paragraph of Urdu in Nastaliq with a `TRFrameResolver` and draws it with a `TRRenderer`. The paragraph mixes in Latin text and numbers, and has outlined glyphs and colored links you can click. You can scroll by dragging, with the wheel or with the keyboard. CMake fetches SDL 3 for it.

```sh
cmake -S . -B build-demo -DTR_BUILD_DEMO=ON
cmake --build build-demo --target TehreerDemo
./build-demo/Demo/TehreerDemo
```

## Use it in your project

```sh
cmake --install build --prefix /path/to/prefix
```

```cmake
find_package(Tehreer REQUIRED)
target_link_libraries(app PRIVATE Tehreer::Tehreer)
```

A `tehreer.pc` file is installed for pkg-config users.

## License

Licensed under the [Apache License 2.0](LICENSE). Third-party components are listed in [NOTICE](NOTICE).
