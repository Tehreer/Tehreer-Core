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

#ifndef _TEHREER_DEMO_LABEL_SCREEN_H
#define _TEHREER_DEMO_LABEL_SCREEN_H

#include "Screen.h"

/**
 * Creates the screen that shows an article of linked text in a `Label`, like the label screen of
 * Tehreer-Cocoa. It can be scrolled with the wheel, by dragging, and with the keyboard.
 *
 * @return
 *      New screen, or `NULL` if its fonts cannot be loaded.
 */
ScreenRef LabelScreenCreate(void);

#endif
