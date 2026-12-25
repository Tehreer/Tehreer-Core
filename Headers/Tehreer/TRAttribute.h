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

#ifndef _TEHREER_ATTRIBUTE_H
#define _TEHREER_ATTRIBUTE_H

#include <Tehreer/TRBase.h>
#include <Tehreer/TRFontFeatures.h>
#include <Tehreer/TRReplacement.h>
#include <Tehreer/TRTypeface.h>

TR_EXTERN_C_BEGIN

/**
 * The type of an attribute. The character attributes apply to the exact range they are set on,
 * while the paragraph attributes apply to every paragraph that the range touches. The numbers after
 * the character and the paragraph attributes are left for the attributes of later versions.
 */
enum {
    /* Character attributes that the text is shaped by */
    TRAttributeTypeface = 1,                  /**< The typeface of the text. */
    TRAttributeTypeSize = 2,                  /**< The size of the em square. */
    TRAttributeScaleX = 3,                    /**< Horizontal glyph scale; 1.0 by default. */
    TRAttributeScaleY = 4,                    /**< Vertical glyph scale; 1.0 by default. */
    TRAttributeBaselineOffset = 5,            /**< Distance to raise the text above its baseline. */
    TRAttributeObliqueness = 6,               /**< Rightward slant per height; 0 by default. */
    TRAttributeReplacement = 7,               /**< Content that replaces the text of the range. */
    TRAttributeLanguage = 8,                  /**< OpenType language tag of the text; see below. */
    TRAttributeFontFeatures = 9,              /**< OpenType feature settings; see below. */

    /* Character attributes that the text is painted with */
    TRAttributeForegroundColor = 10,          /**< The color that the text is painted with. */
    TRAttributeBackgroundColor = 11,          /**< The color that is filled behind the text. */
    TRAttributeUnderline = 12,                /**< Whether a line is drawn below the text. */
    TRAttributeStrikethrough = 13,            /**< Whether a line is drawn through the text. */
    TRAttributeDecorationColor = 14,          /**< The color of the underline and strikethrough. */

    /* Paragraph attributes */
    TRAttributeTextAlignment = 0x80,          /**< The alignment of the lines. */
    TRAttributeFirstLineHeadIndent = 0x81,    /**< Indent of the lines before the head indent. */
    TRAttributeHeadIndent = 0x82,             /**< Indent of the other lines at the leading edge. */
    TRAttributeTailIndent = 0x83,             /**< Indent at the trailing edge; see below. */
    TRAttributeFirstIndentLineCount = 0x84,   /**< Lines that use the first line head indent. */
    TRAttributeParagraphSpacingBefore = 0x85, /**< Space before the paragraph. */
    TRAttributeParagraphSpacing = 0x86,       /**< Space after the paragraph. */
    TRAttributeLineHeightMultiple = 0x87,     /**< Factor that scales the height of the lines. */
    TRAttributeMinimumLineHeight = 0x88,      /**< Least height of a line. */
    TRAttributeMaximumLineHeight = 0x89,      /**< Greatest height of a line. */
    TRAttributeLineSpacing = 0x8A,            /**< Extra space added below each line. */

    /* Attributes of the owner */
    TRAttributeFirstCustom = 0x100            /**< First type of `TRAttributeRegisterCustom()`. */
};
/**
 * A type to represent the type of an attribute, which is one of the `TRAttribute*` constants above,
 * or the type of a registered attribute, and decides the member of `TRAttributeValue` to use.
 */
typedef TRUInt32 TRAttributeType;

/**
 * The range that an attribute applies to. Setting a paragraph attribute applies it to every
 * paragraph that the range touches, while removing it only affects the paragraphs that lie wholly
 * within the range.
 */
enum {
    TRAttributeScopeCharacter = 0, /**< The exact range that the attribute is set on. */
    TRAttributeScopeParagraph = 1  /**< Whole paragraphs. */
};
/**
 * A type to represent the scope of an attribute, which is one of the `TRAttributeScope*` constants
 * above.
 */
typedef TRUInt8 TRAttributeScope;

/**
 * What an attribute is about. The owner of registered attributes can use any other number for a
 * group of its own, which tells them apart in the queries of SheenBidi on the text.
 *
 * The range of a replacement is the exception to both groups below: it is a single run, which is
 * shaped and painted as its first code unit says, as `TRAttributeValue` describes.
 */
enum {
    TRAttributeGroupNone = 0,    /**< No group; the runs of lines do not depend on it. */
    TRAttributeGroupShaping = 1, /**< Text with different values is never shaped together. */
    TRAttributeGroupPaint = 2    /**< Glyph runs never span a change of the value. */
};
/**
 * A type to represent the group of an attribute, which is one of the `TRAttributeGroup*` constants
 * above, or a number of the owner.
 */
typedef TRUInt8 TRAttributeGroup;

/**
 * The alignment of the lines of a paragraph. Leading and trailing follow the base direction of the
 * paragraph, while left and right are absolute.
 */
enum {
    TRTextAlignmentLeft = 0,       /**< Lines are aligned to the left edge. */
    TRTextAlignmentCenter = 1,     /**< Lines are centered. */
    TRTextAlignmentRight = 2,      /**< Lines are aligned to the right edge. */
    TRTextAlignmentLeading = 3,    /**< Lines are aligned to the edge where the paragraph starts. */
    TRTextAlignmentTrailing = 4    /**< Lines are aligned to the edge where the paragraph ends. */
};
/**
 * A type to represent the alignment of the lines of a paragraph, which is one of the
 * `TRTextAlignment*` constants above.
 */
typedef TRUInt32 TRTextAlignment;

/**
 * The value of an attribute. The member to use depends on the type of the attribute.
 *
 * The foreground color, the background color, the underline, the strikethrough and the decoration
 * color do not change how text is laid out, but lines never have a glyph run that spans a change
 * of them, so a wrapper can paint each run with one set of attributes. The decoration color is that
 * of the underline and the strikethrough, and it is the foreground color of the run if it is not
 * set.
 *
 * A replacement stands for the whole contiguous range that has it, within a paragraph and one
 * bidirectional level: the range makes a single glyph run, whatever else changes inside of it,
 * the script included. The run takes its typeface and type size from the first code unit of the
 * range, and it is painted, and gives the values of registered attributes, as its own first code
 * unit says.
 *
 * The language and the font features change how the text is shaped, so a glyph run never spans a
 * change of them, other than that of a replacement. The language is the OpenType tag of a
 * language, which makes the font pick the forms of it, as for the Han characters of Japanese or
 * Chinese, or the dotted and dotless i of Turkish; `TRShapingEngineGetLanguageTagForName()` makes
 * it from a name in the form of BCP 47, and it is the default language if it is not set. The font
 * features are the settings that are applied on top of the defaults of the font, e.g. `smcp` for
 * small capitals or `tnum` for tabular figures.
 *
 * The indents of a paragraph are measured from the leading edge, except the tail indent: if it is
 * positive, it is the distance from the leading edge to the trailing margin, and if it is zero or
 * negative, its absolute value is the distance from the trailing edge. The first indent line count
 * is the number of lines that use the first line head indent; it is 1 by default.
 *
 * The heights of the lines of a paragraph are resolved in the order of the line height multiple,
 * the minimum line height, the maximum line height and the line spacing. Each of the first three is
 * ignored if it is not positive, and changes the ascent of the line so that its height becomes the
 * wanted one. The line spacing is added to the leading of the line.
 */
typedef union _TRAttributeValue {
    TRTypefaceRef typeface;             /**< Value of `TRAttributeTypeface`. */
    TRFloat typeSize;                   /**< Value of `TRAttributeTypeSize`. */
    TRFloat scaleX;                     /**< Value of `TRAttributeScaleX`. */
    TRFloat scaleY;                     /**< Value of `TRAttributeScaleY`. */
    TRFloat baselineOffset;             /**< Value of `TRAttributeBaselineOffset`. */
    TRFloat obliqueness;                /**< Value of `TRAttributeObliqueness`. */
    TRReplacementRef replacement;       /**< Value of `TRAttributeReplacement`. */
    TRTag language;                     /**< Value of `TRAttributeLanguage`. */
    TRFontFeaturesRef fontFeatures;     /**< Value of `TRAttributeFontFeatures`. */
    TRColor foregroundColor;            /**< Value of `TRAttributeForegroundColor`. */
    TRColor backgroundColor;            /**< Value of `TRAttributeBackgroundColor`. */
    TRBoolean underline;                /**< Value of `TRAttributeUnderline`. */
    TRBoolean strikethrough;            /**< Value of `TRAttributeStrikethrough`. */
    TRColor decorationColor;            /**< Value of `TRAttributeDecorationColor`. */
    TRTextAlignment textAlignment;      /**< Value of `TRAttributeTextAlignment`. */
    TRFloat firstLineHeadIndent;        /**< Value of `TRAttributeFirstLineHeadIndent`. */
    TRFloat headIndent;                 /**< Value of `TRAttributeHeadIndent`. */
    TRFloat tailIndent;                 /**< Value of `TRAttributeTailIndent`. */
    TRUInteger firstIndentLineCount;    /**< Value of `TRAttributeFirstIndentLineCount`. */
    TRFloat paragraphSpacingBefore;     /**< Value of `TRAttributeParagraphSpacingBefore`. */
    TRFloat paragraphSpacing;           /**< Value of `TRAttributeParagraphSpacing`. */
    TRFloat lineHeightMultiple;         /**< Value of `TRAttributeLineHeightMultiple`. */
    TRFloat minimumLineHeight;          /**< Value of `TRAttributeMinimumLineHeight`. */
    TRFloat maximumLineHeight;          /**< Value of `TRAttributeMaximumLineHeight`. */
    TRFloat lineSpacing;                /**< Value of `TRAttributeLineSpacing`. */
    const void *custom;                 /**< Value of a registered attribute. */
} TRAttributeValue;

/**
 * An attribute of a text: a type, and a value whose member depends on the type. For example, the
 * value of `TRAttributeTypeSize` is read from the `typeSize` member.
 */
typedef struct _TRAttribute {
    TRAttributeType type;           /**< The type of the attribute. */
    TRAttributeValue value;         /**< The value of the attribute. */
} TRAttribute;

/**
 * The description of a registered attribute. Zero the structure before assigning its members one by
 * one.
 *
 * The functions are optional, though `retain` and `release` come together: give both of them or
 * neither. None of them is given a `NULL` value, which is equal only to `NULL`. They may be called
 * from any thread, and must not use the typesetter, the line or the frame that they are called for.
 */
typedef struct _TRCustomAttributeInfo {
    TRAttributeScope scope;     /**< The range that the attribute applies to. */
    TRAttributeGroup group;     /**< What the attribute is about. */

    /**
     * Returns whether two different values are equal. It must be reflexive, symmetric and
     * transitive, and its answer for two values must not change while Core holds them. It may be
     * `NULL`, which makes a value equal only to itself.
     *
     * @param first
     *      The first value, which is not `NULL`.
     * @param second
     *      The second value, which is not `NULL`.
     * @return
     *      `TRTrue` if the values are equal, `TRFalse` otherwise.
     */
    TRBoolean (*equal)(const void *first, const void *second);

    /**
     * Called for each reference that Core takes to a value, which can be many for one attribute.
     * It may be `NULL`, if `release` is too.
     *
     * @param value
     *      The value, which is not `NULL`.
     */
    void (*retain)(const void *value);

    /**
     * Called once for each reference that was taken with `retain`, when Core drops it. It may be
     * `NULL`, if `retain` is too.
     *
     * @param value
     *      The value, which is not `NULL`.
     */
    void (*release)(const void *value);
} TRCustomAttributeInfo;

/**
 * Registers the attributes of the owner of the process, such as a wrapper, which can then be set
 * on, removed from and compared in a typesetter like any other attribute. Their types are
 * `TRAttributeFirstCustom` for the first one, and one more for each of the others. Their values are
 * pointers, in the `custom` member of `TRAttributeValue`.
 *
 * A registered attribute never changes the glyphs that are picked or the room that they take,
 * though one of `TRAttributeGroupShaping` keeps the text on its two sides from being shaped
 * together, unless both are in the range of one replacement. It can be a default attribute like any
 * other. Neighbouring text with equal values has one of them, which can be either one.
 *
 * All attributes are registered at once, and only before the first typesetter is created, so this
 * is done when the process is launched. This function is not thread safe.
 *
 * @param attributes
 *      The description of each attribute, in the order of their types. They are copied.
 * @param count
 *      The number of attributes.
 * @return
 *      `TRTrue` if the attributes were registered, `TRFalse` if `attributes` is `NULL`, `count` is
 *      zero, a scope is not valid, a description has only one of `retain` and `release`, a
 *      typesetter was created or attributes were registered before, or on failure. A call that
 *      fails registers nothing.
 */
TR_PUBLIC TRBoolean TRAttributeRegisterCustom(const TRCustomAttributeInfo *attributes,
    TRUInteger count);

TR_EXTERN_C_END

#endif
