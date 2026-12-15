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

#ifndef _TEHREER_VERSION_H
#define _TEHREER_VERSION_H

#include <Tehreer/TRBase.h>

TR_EXTERN_C_BEGIN

/** The major version number of the library. */
#define TEHREER_VERSION_MAJOR      0
/** The minor version number of the library. */
#define TEHREER_VERSION_MINOR      1
/** The patch version number of the library. */
#define TEHREER_VERSION_PATCH      0
/** The version of the library as a string in the form `"MAJOR.MINOR.PATCH"`. */
#define TEHREER_VERSION_STRING     "0.1.0"

/**
 * Returns the version of the linked library, in the form `"MAJOR.MINOR.PATCH"`. It can differ
 * from `TEHREER_VERSION_STRING` when the headers and the library come from different releases.
 *
 * @return
 *      A constant null-terminated string, e.g. `"0.1.0"`.
 */
TR_PUBLIC const char *TRVersionGetString(void);

TR_EXTERN_C_END

#endif
