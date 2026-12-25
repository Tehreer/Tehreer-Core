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
#include <string.h>

#include <SheenBidi/SheenBidi.h>
#include <Tehreer/TRAttribute.h>
#include <Tehreer/TRFontFeatures.h>
#include <Tehreer/TRReplacement.h>
#include <Tehreer/TRTypeface.h>

#include <API/TRAssert.h>
#include <API/TRBase.h>
#include <API/TRFontFeatures.h>
#include <Core/Allocator.h>
#include <Core/Array.h>
#include <Core/Once.h>

#include "AttributeRegistry.h"

#define CharacterAttributeCount     15
#define ParagraphAttributeCount     11
#define AttributeCount              (CharacterAttributeCount + ParagraphAttributeCount)

/* Enough for the name of an attribute of the owner, whatever its index is. */
#define CustomNameSize  32

/* Keeps the types within 32 bits, and the sizes of the arrays within the address space. */
#define CustomCountMax  (0xFFFFFFFF / 64)

/* The number of attributes that have a value before the owner gives any. */
#define InitialCount    6

/* Keeps the block of the defaults within the address space. */
#define DefaultCountMax                                                             \
    ((TRUInteger)(-1) / (sizeof(TRAttribute) + sizeof(SBDefaultAttribute)) - InitialCount)

typedef struct _AttributeDescription {
    const char *name;
    SBAttributeGroup group;
    SBAttributeScope scope;
} AttributeDescription;

/* An attribute of the owner. */
typedef struct _CustomAttribute {
    TRCustomAttributeInfo info;
    SBAttributeID attributeID;
} CustomAttribute;

/* The character attributes, followed by the paragraph ones, each in the order of their types. */
static const AttributeDescription AttributeDescriptions[AttributeCount] = {
    { "Typeface",               AttributeGroupShaping,  SBAttributeScopeCharacter },
    { "TypeSize",               AttributeGroupShaping,  SBAttributeScopeCharacter },
    { "ScaleX",                 AttributeGroupShaping,  SBAttributeScopeCharacter },
    { "ScaleY",                 AttributeGroupShaping,  SBAttributeScopeCharacter },
    { "BaselineOffset",         AttributeGroupShaping,  SBAttributeScopeCharacter },
    { "Obliqueness",            AttributeGroupShaping,  SBAttributeScopeCharacter },
    { "Replacement",            AttributeGroupShaping,  SBAttributeScopeCharacter },
    { "Language",               AttributeGroupShaping,  SBAttributeScopeCharacter },
    { "FontFeatures",           AttributeGroupShaping,  SBAttributeScopeCharacter },
    { "ForegroundColor",        AttributeGroupPaint,    SBAttributeScopeCharacter },
    { "UserData",               AttributeGroupPaint,    SBAttributeScopeCharacter },
    { "BackgroundColor",        AttributeGroupPaint,    SBAttributeScopeCharacter },
    { "Underline",              AttributeGroupPaint,    SBAttributeScopeCharacter },
    { "Strikethrough",          AttributeGroupPaint,    SBAttributeScopeCharacter },
    { "DecorationColor",        AttributeGroupPaint,    SBAttributeScopeCharacter },
    { "TextAlignment",          SBAttributeGroupNone,   SBAttributeScopeParagraph },
    { "FirstLineHeadIndent",    SBAttributeGroupNone,   SBAttributeScopeParagraph },
    { "HeadIndent",             SBAttributeGroupNone,   SBAttributeScopeParagraph },
    { "TailIndent",             SBAttributeGroupNone,   SBAttributeScopeParagraph },
    { "FirstIndentLineCount",   SBAttributeGroupNone,   SBAttributeScopeParagraph },
    { "ParagraphSpacingBefore", SBAttributeGroupNone,   SBAttributeScopeParagraph },
    { "ParagraphSpacing",       SBAttributeGroupNone,   SBAttributeScopeParagraph },
    { "LineHeightMultiple",     SBAttributeGroupNone,   SBAttributeScopeParagraph },
    { "MinimumLineHeight",      SBAttributeGroupNone,   SBAttributeScopeParagraph },
    { "MaximumLineHeight",      SBAttributeGroupNone,   SBAttributeScopeParagraph },
    { "LineSpacing",            SBAttributeGroupNone,   SBAttributeScopeParagraph }
};

static AttributeRegistry GlobalAttributeRegistry;
static SBAttributeID AttributeIDs[AttributeCount];

/* Kept for the life of the process, like the registry. */
static Array CustomAttributes;

/* ---------- Attribute Values ---------- */

/* Returns the description of an item of an attribute of the owner, which MUST be registered. */
static const TRCustomAttributeInfo *GetCustomInfo(const TRAttribute *item)
{
    const CustomAttribute *customAttribute = ArrayGetItem(&CustomAttributes,
        item->type - TRAttributeFirstCustom);

    return &customAttribute->info;
}

/*
 * Returns whether two items of the same attribute of the owner have equal values, where a `NULL`
 * value equals only `NULL`.
 */
static SBBoolean EqualCustomValues(const TRAttribute *firstItem, const TRAttribute *secondItem)
{
    const void *first = firstItem->value.custom;
    const void *second = secondItem->value.custom;
    SBBoolean isEqual = (first == second);

    if (!isEqual && first && second) {
        const TRCustomAttributeInfo *info = GetCustomInfo(firstItem);

        if (info->equal) {
            isEqual = (info->equal(first, second) != TRFalse);
        }
    }

    return isEqual;
}

/* A `NULL` typeface, replacement or set of font features is no value at all. */
static TRBoolean HasValue(const TRAttribute *attribute)
{
    TRBoolean hasValue = TRTrue;

    if (attribute->type == TRAttributeTypeface) {
        hasValue = (attribute->value.typeface != NULL);
    } else if (attribute->type == TRAttributeReplacement) {
        hasValue = (attribute->value.replacement != NULL);
    } else if (attribute->type == TRAttributeFontFeatures) {
        hasValue = (attribute->value.fontFeatures != NULL);
    }

    return hasValue;
}

static SBBoolean EqualAttributeItem(const void *firstPtr, const void *secondPtr)
{
    SBBoolean isEqual = SBFalse;
    const TRAttribute *firstItem = firstPtr;
    const TRAttribute *secondItem = secondPtr;

    if (firstItem == secondItem) {
        isEqual = SBTrue;
    } else if (firstItem->type == secondItem->type) {
        switch (firstItem->type) {
        case TRAttributeTypeface:
            isEqual = firstItem->value.typeface == secondItem->value.typeface;
            break;
        case TRAttributeTypeSize:
            isEqual = firstItem->value.typeSize == secondItem->value.typeSize;
            break;
        case TRAttributeScaleX:
            isEqual = firstItem->value.scaleX == secondItem->value.scaleX;
            break;
        case TRAttributeScaleY:
            isEqual = firstItem->value.scaleY == secondItem->value.scaleY;
            break;
        case TRAttributeBaselineOffset:
            isEqual = firstItem->value.baselineOffset == secondItem->value.baselineOffset;
            break;
        case TRAttributeObliqueness:
            isEqual = firstItem->value.obliqueness == secondItem->value.obliqueness;
            break;
        case TRAttributeReplacement:
            isEqual = firstItem->value.replacement == secondItem->value.replacement;
            break;
        case TRAttributeLanguage:
            isEqual = firstItem->value.language == secondItem->value.language;
            break;
        case TRAttributeFontFeatures:
            isEqual = TRFontFeaturesIsEqual(firstItem->value.fontFeatures,
                                            secondItem->value.fontFeatures);
            break;
        case TRAttributeForegroundColor:
            isEqual = firstItem->value.foregroundColor == secondItem->value.foregroundColor;
            break;
        case TRAttributeUserData:
            isEqual = firstItem->value.userData == secondItem->value.userData;
            break;
        case TRAttributeBackgroundColor:
            isEqual = firstItem->value.backgroundColor == secondItem->value.backgroundColor;
            break;
        case TRAttributeUnderline:
            isEqual = firstItem->value.underline == secondItem->value.underline;
            break;
        case TRAttributeStrikethrough:
            isEqual = firstItem->value.strikethrough == secondItem->value.strikethrough;
            break;
        case TRAttributeDecorationColor:
            isEqual = firstItem->value.decorationColor == secondItem->value.decorationColor;
            break;
        case TRAttributeTextAlignment:
            isEqual = firstItem->value.textAlignment == secondItem->value.textAlignment;
            break;
        case TRAttributeFirstLineHeadIndent:
            isEqual = firstItem->value.firstLineHeadIndent == secondItem->value.firstLineHeadIndent;
            break;
        case TRAttributeHeadIndent:
            isEqual = firstItem->value.headIndent == secondItem->value.headIndent;
            break;
        case TRAttributeTailIndent:
            isEqual = firstItem->value.tailIndent == secondItem->value.tailIndent;
            break;
        case TRAttributeFirstIndentLineCount:
            isEqual = (firstItem->value.firstIndentLineCount
                      == secondItem->value.firstIndentLineCount);
            break;
        case TRAttributeParagraphSpacingBefore:
            isEqual = (firstItem->value.paragraphSpacingBefore
                      == secondItem->value.paragraphSpacingBefore);
            break;
        case TRAttributeParagraphSpacing:
            isEqual = firstItem->value.paragraphSpacing == secondItem->value.paragraphSpacing;
            break;
        case TRAttributeLineHeightMultiple:
            isEqual = firstItem->value.lineHeightMultiple == secondItem->value.lineHeightMultiple;
            break;
        case TRAttributeMinimumLineHeight:
            isEqual = firstItem->value.minimumLineHeight == secondItem->value.minimumLineHeight;
            break;
        case TRAttributeMaximumLineHeight:
            isEqual = firstItem->value.maximumLineHeight == secondItem->value.maximumLineHeight;
            break;
        case TRAttributeLineSpacing:
            isEqual = firstItem->value.lineSpacing == secondItem->value.lineSpacing;
            break;
        default:
            isEqual = EqualCustomValues(firstItem, secondItem);
            break;
        }
    }

    return isEqual;
}

static const void *RetainAttributeItem(const void *pointer)
{
    const TRAttribute *item = pointer;

    if (item->type == TRAttributeTypeface) {
        TRTypefaceRetain(item->value.typeface);
    } else if (item->type == TRAttributeReplacement) {
        TRReplacementRetain(item->value.replacement);
    } else if (item->type == TRAttributeFontFeatures) {
        TRFontFeaturesRetain(item->value.fontFeatures);
    } else if (item->type >= TRAttributeFirstCustom && item->value.custom) {
        const TRCustomAttributeInfo *info = GetCustomInfo(item);

        if (info->retain) {
            info->retain(item->value.custom);
        }
    }

    return pointer;
}

static void ReleaseAttributeItem(const void *pointer)
{
    const TRAttribute *item = pointer;

    if (item->type == TRAttributeTypeface) {
        TRTypefaceRelease(item->value.typeface);
    } else if (item->type == TRAttributeReplacement) {
        TRReplacementRelease(item->value.replacement);
    } else if (item->type == TRAttributeFontFeatures) {
        TRFontFeaturesRelease(item->value.fontFeatures);
    } else if (item->type >= TRAttributeFirstCustom && item->value.custom) {
        const TRCustomAttributeInfo *info = GetCustomInfo(item);

        if (info->release) {
            info->release(item->value.custom);
        }
    }
}

static const SBAttributeValueProtocol AttributeItemProtocol = {
    EqualAttributeItem,
    RetainAttributeItem,
    ReleaseAttributeItem
};

/* ---------- Registry ---------- */

/* Writes a name that no other attribute has, as SheenBidi needs one for each of them. */
static void MakeCustomName(char *name, TRUInteger index)
{
    static const char Prefix[] = "Custom";
    TRUInteger length = sizeof(Prefix) - 1;

    memcpy(name, Prefix, length);

    /* The digits are in reverse order, which keeps the names apart all the same. */
    do {
        name[length] = (char)('0' + index % 10);
        length += 1;
        index /= 10;
    } while (index > 0);

    name[length] = '\0';
}

/* Describes the built-in attributes, followed by the ones of the owner. */
static void DescribeAttributes(SBAttributeInfo *attributeInfos, char *customNames)
{
    TRUInteger customCount = ArrayGetCount(&CustomAttributes);
    TRUInteger index;

    for (index = 0; index < AttributeCount; index++) {
        attributeInfos[index].name = AttributeDescriptions[index].name;
        attributeInfos[index].group = AttributeDescriptions[index].group;
        attributeInfos[index].scope = AttributeDescriptions[index].scope;
    }

    for (index = 0; index < customCount; index++) {
        const CustomAttribute *customAttribute = ArrayGetItem(&CustomAttributes, index);
        SBAttributeInfo *attributeInfo = &attributeInfos[AttributeCount + index];
        char *name = &customNames[CustomNameSize * index];

        MakeCustomName(name, index);

        attributeInfo->name = name;
        attributeInfo->group = (SBAttributeGroup)customAttribute->info.group;
        attributeInfo->scope = (customAttribute->info.scope == TRAttributeScopeParagraph
                                ? SBAttributeScopeParagraph : SBAttributeScopeCharacter);
    }
}

/*
 * Caches the IDs once so TRTypesetterSetAttribute/RemoveAttribute can route without a name lookup.
 */
static void CacheAttributeIDs(SBAttributeRegistryRef registry,
    const SBAttributeInfo *attributeInfos)
{
    TRUInteger customCount = ArrayGetCount(&CustomAttributes);
    TRUInteger index;

    for (index = 0; index < AttributeCount; index++) {
        AttributeIDs[index] = SBAttributeRegistryGetAttributeID(registry,
            attributeInfos[index].name);
    }

    for (index = 0; index < customCount; index++) {
        CustomAttribute *customAttribute = ArrayGetItem(&CustomAttributes, index);

        customAttribute->attributeID = SBAttributeRegistryGetAttributeID(registry,
            attributeInfos[AttributeCount + index].name);
    }
}

#define INFOS   0
#define NAMES   1
#define COUNT   2

/* Creates the registry, and does nothing if it already exists. */
static void InitializeAttributeRegistry(void)
{
    if (!GlobalAttributeRegistry._registry) {
        TRUInteger customCount = ArrayGetCount(&CustomAttributes);
        TRUInteger count = AttributeCount + customCount;
        void *chunks[COUNT] = { NULL };
        TRUInteger chunkSizes[COUNT];

        chunkSizes[INFOS] = sizeof(SBAttributeInfo) * count;
        chunkSizes[NAMES] = CustomNameSize * customCount;

        /* The registry copies what it needs, so the descriptions are only kept until it is made. */
        if (AllocatorAllocateChunks(chunkSizes, COUNT, chunks)) {
            SBAttributeInfo *attributeInfos = chunks[INFOS];
            SBAttributeRegistryRef internalRegistry;

            DescribeAttributes(attributeInfos, chunks[NAMES]);

            internalRegistry = SBAttributeRegistryCreate(attributeInfos, count,
                sizeof(TRAttribute), &AttributeItemProtocol);

            if (internalRegistry) {
                CacheAttributeIDs(internalRegistry, attributeInfos);
                GlobalAttributeRegistry._registry = internalRegistry;
            }

            AllocatorDeallocateBlock(chunks[INFOS]);
        }
    }
}

#undef INFOS
#undef NAMES
#undef COUNT

static void TryLazyInitializeAttributeRegistry(void)
{
    static Once once = OnceMake();

    OnceExecute(&once, InitializeAttributeRegistry);
}

/* Returns the index of a built-in attribute, or their count if the type is not of one. */
static TRUInteger GetBuiltInIndex(TRAttributeType type)
{
    TRUInteger index = AttributeCount;

    if (type >= TRAttributeTypeface && type <= CharacterAttributeCount) {
        index = type - TRAttributeTypeface;
    } else if (type >= TRAttributeTextAlignment
            && type - TRAttributeTextAlignment < ParagraphAttributeCount) {
        index = CharacterAttributeCount + (type - TRAttributeTextAlignment);
    }

    return index;
}

/* Returns the ID of the attribute of a type, which the registry MUST have been made before. */
static SBAttributeID FindAttributeID(TRAttributeType type)
{
    SBAttributeID attributeID = SBAttributeIDNone;
    TRUInteger index = GetBuiltInIndex(type);

    if (index < AttributeCount) {
        attributeID = AttributeIDs[index];
    } else if (type >= TRAttributeFirstCustom
            && type - TRAttributeFirstCustom < ArrayGetCount(&CustomAttributes)) {
        const CustomAttribute *customAttribute = ArrayGetItem(&CustomAttributes,
            type - TRAttributeFirstCustom);

        attributeID = customAttribute->attributeID;
    }

    return attributeID;
}

/* ---------- Default Attributes ---------- */

static void SetInitialAttributes(TRAttribute *items)
{
    memset(items, 0, sizeof(TRAttribute) * InitialCount);

    items[0].type = TRAttributeTypeSize;
    items[0].value.typeSize = 16.0f;
    items[1].type = TRAttributeScaleX;
    items[1].value.scaleX = 1.0f;
    items[2].type = TRAttributeScaleY;
    items[2].value.scaleY = 1.0f;
    items[3].type = TRAttributeBaselineOffset;
    items[3].value.baselineOffset = 0.0f;
    items[4].type = TRAttributeObliqueness;
    items[4].value.obliqueness = 0.0f;
    items[5].type = TRAttributeLanguage;
    items[5].value.language = 0;
}

/*
 * Sets the default of the type of an attribute among the items, or removes it if the attribute has
 * no value, and returns the new count.
 */
static TRUInteger PutDefault(TRAttribute *items, TRUInteger count, const TRAttribute *attribute)
{
    TRUInteger newCount = count;
    TRUInteger index;

    for (index = 0; index < count; index++) {
        if (items[index].type == attribute->type) {
            break;
        }
    }

    /* An object that is `NULL` stands for no default at all. */
    if (HasValue(attribute)) {
        items[index] = *attribute;

        if (attribute->type == TRAttributeTypeSize && attribute->value.typeSize < 0.0f) {
            items[index].value.typeSize = 0.0f;
        }
        if (index == count) {
            newCount += 1;
        }
    } else if (index < count) {
        newCount -= 1;
        items[index] = items[newCount];
    }

    return newCount;
}

/*
 * Fills the items with the initial values and the attributes of known types over them, one for each
 * type, and returns their count. There MUST be room for all of them.
 */
static TRUInteger CollectDefaults(TRAttribute *items, const TRAttribute *attributes,
    TRUInteger count)
{
    TRUInteger itemCount = InitialCount;
    TRUInteger index;

    SetInitialAttributes(items);

    for (index = 0; index < count; index++) {
        if (FindAttributeID(attributes[index].type) != SBAttributeIDNone) {
            itemCount = PutDefault(items, itemCount, &attributes[index]);
        }
    }

    return itemCount;
}

/* Sets the registry of a config, along with the defaults of its texts. */
static TRBoolean SetRegistry(SBTextConfigRef config, const TRAttribute *attributes,
    TRUInteger count)
{
    TRBoolean isSet = TRFalse;
    TRUInteger givenCount = (attributes ? count : 0);

    if (givenCount <= DefaultCountMax) {
        TRUInteger capacity = InitialCount + givenCount;
        TRUInteger size = (sizeof(TRAttribute) + sizeof(SBDefaultAttribute)) * capacity;
        TRAttribute *items = AllocatorAllocateBlock(size);

        if (items) {
            SBDefaultAttribute *defaults = (SBDefaultAttribute *)(items + capacity);
            TRUInteger itemCount = CollectDefaults(items, attributes, givenCount);
            TRUInteger index;

            for (index = 0; index < itemCount; index++) {
                defaults[index].attributeID = FindAttributeID(items[index].type);
                defaults[index].value = &items[index];
            }

            /* The values are borrowed here, as the config takes its own references. */
            isSet = (SBTextConfigSetAttributeRegistry(config, GlobalAttributeRegistry._registry,
                defaults, itemCount) != SBFalse);

            AllocatorDeallocateBlock(items);
        }
    }

    return isSet;
}

/* ---------- Internal Functions ---------- */

TR_INTERNAL SBAttributeID AttributeRegistryGetAttributeID(TRAttributeType type)
{
    TryLazyInitializeAttributeRegistry();

    return FindAttributeID(type);
}

TR_INTERNAL TRBoolean AttributeRegistryHasValue(const TRAttribute *attribute)
{
    return HasValue(attribute);
}

TR_INTERNAL const TRAttribute *SBAttributeListGetTRAttribute(SBAttributeListRef sbList,
    TRUInteger index)
{
    const SBAttributeItem *item;

    /* The index MUST be less than the count. */
    TRAssert(index < SBAttributeListGetCount(sbList));

    item = SBAttributeListGetItem(sbList, index);

    /* The value is stored immediately after the ID, sized as sizeof(TRAttribute). */
    return (const TRAttribute *)(&item->attributeID + 1);
}

TR_INTERNAL void AttributeRegistryRetainValue(const TRAttribute *attribute)
{
    RetainAttributeItem(attribute);
}

TR_INTERNAL void AttributeRegistryReleaseValue(const TRAttribute *attribute)
{
    ReleaseAttributeItem(attribute);
}

TR_INTERNAL TRBoolean AttributeRegistryHasCustom(void)
{
    return (ArrayGetCount(&CustomAttributes) > 0);
}

TR_INTERNAL TRBoolean AttributeRegistryIsUniformInRun(const TRAttribute *attribute)
{
    TRBoolean isUniform = TRFalse;

    if (attribute->type >= TRAttributeFirstCustom) {
        const TRCustomAttributeInfo *info = GetCustomInfo(attribute);

        isUniform = (info->scope == TRAttributeScopeParagraph
                     || info->group == TRAttributeGroupShaping
                     || info->group == TRAttributeGroupPaint);
    }

    return isUniform;
}

TR_INTERNAL TRBoolean AttributeRegistryRegisterCustom(const TRCustomAttributeInfo *infos,
    TRUInteger count)
{
    TRBoolean isRegistered = TRFalse;

    /* The count MUST NOT be zero. */
    TRAssert(count > 0);

    if (!GlobalAttributeRegistry._registry && count <= CustomCountMax) {
        ArrayInitialize(&CustomAttributes, sizeof(CustomAttribute));

        if (ArrayResize(&CustomAttributes, count)) {
            TRUInteger index;

            for (index = 0; index < count; index++) {
                CustomAttribute *customAttribute = ArrayGetItem(&CustomAttributes, index);

                customAttribute->info = infos[index];
                customAttribute->attributeID = SBAttributeIDNone;
            }

            /* Not through the once, which a failure would use up for the built-in attributes. */
            InitializeAttributeRegistry();
            isRegistered = (GlobalAttributeRegistry._registry != NULL);

            if (!isRegistered) {
                ArrayFinalize(&CustomAttributes);
            }
        }
    }

    return isRegistered;
}

TR_INTERNAL SBTextConfigRef AttributeRegistryCreateConfig(const TRAttribute *defaultAttributes,
    TRUInteger defaultAttributeCount)
{
    SBTextConfigRef config = NULL;

    TryLazyInitializeAttributeRegistry();

    if (GlobalAttributeRegistry._registry) {
        config = SBTextConfigCreate();

        if (config && !SetRegistry(config, defaultAttributes, defaultAttributeCount)) {
            SBTextConfigRelease(config);
            config = NULL;
        }
    }

    return config;
}
