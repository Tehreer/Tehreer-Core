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

#ifndef _TEHREER_LAYOUT_LINE_RESOLVER_H
#define _TEHREER_LAYOUT_LINE_RESOLVER_H

#include <SheenBidi/SBAttributeList.h>

#include <Tehreer/TRBase.h>
#include <Tehreer/TRTypesetter.h>

#include <API/TRBase.h>
#include <API/TRComposedLine.h>
#include <API/TRGlyphRun.h>
#include <Core/Array.h>
#include <Layout/TextSource.h>

/* A growable list of glyph runs, which owns the references that it holds. */
typedef struct _RunList {
    Array runs;
    SBAttributeListRef attributes;  /* Serves every paint query; NULL until the first one. */
    TRBoolean hasFailed;
} RunList;

TR_INTERNAL void RunListInitialize(RunList *list);

/* Releases the runs and the memory of the list. */
TR_INTERNAL void RunListFinalize(RunList *list);

/*
 * Inserts a run at an index that MUST NOT be greater than the count. The list takes the reference
 * of the run, or releases it and fails if there is no memory.
 */
TR_INTERNAL void RunListInsert(RunList *list, TRUInteger index, TRGlyphRun *glyphRun);

/*
 * Adds the glyph runs of a range that is within a visual run. The runs of a right-to-left text are
 * added before those that precede them, which keeps the order in which they are shown. The room of
 * the replacements is that of the layout width.
 */
TR_INTERNAL void LineResolverAppendVisualRuns(TextSourceRef source, TRUInteger start,
    TRUInteger end, RunList *list, TRFloat layoutWidth);

/*
 * Creates a line from a list of runs, whose references the line takes over. The list is left
 * empty. Returns NULL on failure.
 */
TR_INTERNAL TRComposedLine *LineResolverCreateLine(TextSourceRef source, TRUInteger start,
    TRUInteger end, RunList *list, TRUInt8 paragraphLevel);

/*
 * Creates a line that has all of the text of the range, in the order that it is shown. The range
 * MUST NOT be empty. The runs of the replacements of the line are sized for the layout width,
 * which is zero when there is no frame.
 */
TR_INTERNAL TRComposedLine *LineResolverCreateSimpleLine(TextSourceRef source,
    TRUInteger start, TRUInteger end, TRFloat layoutWidth);

/*
 * Creates a line of the range that fits in the extent by cutting out text and showing the token
 * line in its place. The suggested breaks decide what is cut out. If nothing has to be cut, the
 * line is a simple one. The range MUST NOT be empty. Returns NULL on failure.
 */
TR_INTERNAL TRComposedLine *LineResolverCreateTruncatedLine(TextSourceRef source,
    TRUInteger start, TRUInteger end, TRFloat extent, TRBreakMode breakMode,
    TRTruncationPlace truncationPlace, TRComposedLineRef tokenLine);

/*
 * Creates a line of the range whose inner spaces are widened or squeezed so that it takes the
 * justification extent, as far as the factor says. The range MUST NOT be empty. Returns NULL on
 * failure.
 */
TR_INTERNAL TRComposedLine *LineResolverCreateJustifiedLine(TextSourceRef source,
    TRUInteger start, TRUInteger end, TRFloat justificationFactor, TRFloat justificationExtent);

#endif
