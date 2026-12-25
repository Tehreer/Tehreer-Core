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

#include <stddef.h>

#include <Tehreer/TRAttribute.h>
#include <Tehreer/TRAttributeList.h>
#include <Tehreer/TRTypeface.h>
#include <Tehreer/TRTypesetter.h>

#include <API/TRAssert.h>
#include <API/TRBase.h>
#include <API/TRComposedLine.h>
#include <API/TRTypesetter.h>
#include <Core/Allocator.h>
#include <Layout/LineResolver.h>
#include <Layout/TextRun.h>
#include <Layout/TextSource.h>

#include "TokenResolver.h"

/* The ellipsis character and the dots that stand in for it. */
#define EllipsisCodePoint   0x2026

/* The code units of a default token, which are aligned for every encoding. */
typedef union _TokenBuffer {
    TRUInt8 utf8[3];
    TRUInt16 utf16[3];
    TRUInt32 utf32[3];
} TokenBuffer;

static TRUInteger EncodeDots(TRStringEncoding encoding, TokenBuffer *buffer)
{
    TRUInteger length = 0;
    TRUInteger index;

    switch (encoding) {
    case TRStringEncodingUTF8:
        for (index = 0; index < 3; index++) {
            buffer->utf8[index] = '.';
        }
        length = 3;
        break;

    case TRStringEncodingUTF16:
        for (index = 0; index < 3; index++) {
            buffer->utf16[index] = '.';
        }
        length = 3;
        break;

    case TRStringEncodingUTF32:
        for (index = 0; index < 3; index++) {
            buffer->utf32[index] = '.';
        }
        length = 3;
        break;
    }

    return length;
}

static TRUInteger EncodeEllipsis(TRStringEncoding encoding, TokenBuffer *buffer)
{
    TRUInteger length = 0;

    switch (encoding) {
    case TRStringEncodingUTF8:
        buffer->utf8[0] = 0xE2;
        buffer->utf8[1] = 0x80;
        buffer->utf8[2] = 0xA6;
        length = 3;
        break;

    case TRStringEncodingUTF16:
        buffer->utf16[0] = EllipsisCodePoint;
        length = 1;
        break;

    case TRStringEncodingUTF32:
        buffer->utf32[0] = EllipsisCodePoint;
        length = 1;
        break;
    }

    return length;
}

/*
 * Creates the typesetter of a token, which is shaped with a typeface and size, and painted as the
 * defaults of the text say.
 */
static TRTypesetterRef CreateTokenTypesetter(TextSourceRef source, TRTypefaceRef typeface,
    TRFloat typeSize, const void *tokenString, TRUInteger tokenLength,
    TRStringEncoding tokenEncoding)
{
    TRTypesetterRef typesetter = NULL;
    TRAttributeListRef defaults = TextSourceCopyDefaultPaintAttributes(source);

    if (defaults) {
        TRUInteger defaultCount = TRAttributeListGetCount(defaults);
        TRUInteger attributeCount = defaultCount + 2;
        TRAttribute *attributes = AllocatorAllocateBlock(sizeof(TRAttribute) * attributeCount);

        if (attributes) {
            TRUInteger index;

            for (index = 0; index < defaultCount; index++) {
                attributes[index] = *TRAttributeListGetItem(defaults, index);
            }

            attributes[defaultCount].type = TRAttributeTypeface;
            attributes[defaultCount].value.typeface = typeface;
            attributes[defaultCount + 1].type = TRAttributeTypeSize;
            attributes[defaultCount + 1].value.typeSize = typeSize;

            typesetter = TRTypesetterCreate(tokenString, tokenLength, tokenEncoding, attributes,
                attributeCount);

            AllocatorDeallocateBlock(attributes);
        }

        /* The list holds the values until the typesetter has its own references. */
        TRAttributeListRelease(defaults);
    }

    return typesetter;
}

TR_INTERNAL TRComposedLine *TokenResolverCreateTokenLine(TextSourceRef source,
    TRUInteger start, TRUInteger end, TRTruncationPlace truncationPlace, const void *tokenString,
    TRUInteger tokenLength, TRStringEncoding tokenEncoding)
{
    TRComposedLine *tokenLine = NULL;
    TRUInteger truncationIndex;
    RunCursor suitableRun;

    /* The range MUST NOT be empty. */
    TRAssert(start < end);

    switch (truncationPlace) {
    case TRTruncationPlaceStart:
        truncationIndex = start;
        break;

    case TRTruncationPlaceMiddle:
        truncationIndex = start + ((end - start) / 2);
        break;

    default:
        truncationIndex = end - 1;
        break;
    }

    if (TextSourceFindRun(source, truncationIndex, &suitableRun)) {
        TRTypefaceRef typeface = suitableRun.textRun->typeface;
        TRFloat typeSize = suitableRun.textRun->typeSize;
        TRTypesetterRef tokenTypesetter;
        TokenBuffer defaultToken;

        if (!tokenString || tokenLength == 0) {
            /* The ellipsis character is used if the typeface has it, and three dots if not. */
            tokenEncoding = TextSourceGetEncoding(source);
            tokenString = &defaultToken;

            if (TRTypefaceGetGlyphID(typeface, EllipsisCodePoint) == 0) {
                tokenLength = EncodeDots(tokenEncoding, &defaultToken);
            } else {
                tokenLength = EncodeEllipsis(tokenEncoding, &defaultToken);
            }
        }

        tokenTypesetter = CreateTokenTypesetter(source, typeface, typeSize, tokenString,
            tokenLength, tokenEncoding);

        if (tokenTypesetter) {
            tokenLine = LineResolverCreateSimpleLine(&tokenTypesetter->source, 0, tokenLength,
                                                     0.0f);

            TRTypesetterRelease(tokenTypesetter);
        }
    }

    return tokenLine;
}
