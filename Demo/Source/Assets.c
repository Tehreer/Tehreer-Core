/*
 * Copyright (C) 2026 Muhammad Tayyab Akram
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <stdio.h>

#include "Assets.h"

#ifndef DEMO_FONTS_DIR
#define DEMO_FONTS_DIR "Fonts"
#endif

TRTypefaceRef AssetsLoadTypeface(const char *fileName)
{
    TRTypefaceRef typeface = NULL;
    char path[1024];

    snprintf(path, sizeof(path), "%s/%s", DEMO_FONTS_DIR, fileName);

    {
        TRFontFileRef fontFile = TRFontFileCreateFromPath(path);

        if (fontFile) {
            typeface = TRTypefaceRetain(TRFontFileGetTypeface(fontFile, 0));
            TRFontFileRelease(fontFile);
        } else {
            fprintf(stderr, "Could not load the font: %s\n", path);
        }
    }

    return typeface;
}
