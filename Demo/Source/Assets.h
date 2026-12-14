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

#ifndef _TEHREER_DEMO_ASSETS_H
#define _TEHREER_DEMO_ASSETS_H

#include <Tehreer/Tehreer.h>

/**
 * Loads the first face of a font file from the `Fonts` directory of the demo. The caller releases
 * the typeface. The result is `NULL` if the file cannot be loaded.
 */
TRTypefaceRef AssetsLoadTypeface(const char *fileName);

#endif
