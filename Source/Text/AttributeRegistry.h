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

#ifndef _TEHREER_TEXT_ATTRIBUTE_REGISTRY_H
#define _TEHREER_TEXT_ATTRIBUTE_REGISTRY_H

#include <SheenBidi/SBAttributeInfo.h>
#include <SheenBidi/SBAttributeList.h>
#include <SheenBidi/SBAttributeRegistry.h>
#include <SheenBidi/SBTextConfig.h>

#include <API/TRBase.h>
#include <Tehreer/TRAttribute.h>

/*
 * The attributes that decide how text is shaped are in a group of their own, so that a change of
 * the other ones, such as the foreground color, does not split the runs that are shaped.
 */
#define AttributeGroupShaping   ((SBAttributeGroup)TRAttributeGroupShaping)

/*
 * The attributes that decide how shaped text is painted are in a group of their own too, so that a
 * change of the other ones, such as the typeface, does not split the spans that are painted alike.
 */
#define AttributeGroupPaint     ((SBAttributeGroup)TRAttributeGroupPaint)

typedef struct _AttributeRegistry {
    SBAttributeRegistryRef _registry;
} AttributeRegistry, *AttributeRegistryRef;

/**
 * Returns the SheenBidi attribute ID registered for the given Tehreer attribute type, creating the
 * process-wide attribute registry on first use. Returns `SBAttributeIDNone` for an unknown type.
 */
TR_INTERNAL SBAttributeID AttributeRegistryGetAttributeID(TRAttributeType type);

/**
 * Returns whether the attribute holds a value that can be kept, which only a `NULL` typeface,
 * replacement or set of font features does not. A `NULL` value of a registered attribute is one.
 */
TR_INTERNAL TRBoolean AttributeRegistryHasValue(const TRAttribute *attribute);

/**
 * An extension of `SBAttributeList` for the lists of texts that use the registry, whose values are
 * attributes of Core. Returns the attribute at the index, which MUST be less than the count.
 */
TR_INTERNAL const TRAttribute *SBAttributeListGetTRAttribute(SBAttributeListRef sbList,
    TRUInteger index);

/**
 * Retains the value of an attribute of the registry, as a text does for the one that it keeps.
 */
TR_INTERNAL void AttributeRegistryRetainValue(const TRAttribute *attribute);

/**
 * Releases what `AttributeRegistryRetainValue()` retained.
 */
TR_INTERNAL void AttributeRegistryReleaseValue(const TRAttribute *attribute);

/**
 * Returns whether the owner registered any attribute.
 */
TR_INTERNAL TRBoolean AttributeRegistryHasCustom(void);

/**
 * Returns whether the attribute is a registered one that has a single value over any glyph run,
 * which is one of a paragraph, or one of the shaping or the paint group as a change of it ends a
 * run. The type MUST be that of an attribute of the registry.
 */
TR_INTERNAL TRBoolean AttributeRegistryIsUniformInRun(const TRAttribute *attribute);

/**
 * Adds the attributes of the owner to the process-wide attribute registry, creating it with them.
 * The count MUST NOT be zero, and the descriptions MUST be valid. Returns `TRFalse` if the
 * registry already exists, or on failure, which leaves the registry to be created on first use. It
 * is not thread safe.
 */
TR_INTERNAL TRBoolean AttributeRegistryRegisterCustom(const TRCustomAttributeInfo *infos,
    TRUInteger count);

/**
 * Creates a text config that uses the process-wide attribute registry, creating the registry on
 * first use. The defaults of the config are the initial values of the built-in attributes, with
 * the given attributes over them: the last one of a type wins, a `NULL` typeface, replacement or
 * set of font features removes the default, a negative type size is zero, and an unknown type is
 * skipped. The attributes can be `NULL`. The caller sets the rest of the config and releases it,
 * since a text keeps what it needs. Returns `NULL` on failure.
 */
TR_INTERNAL SBTextConfigRef AttributeRegistryCreateConfig(const TRAttribute *defaultAttributes,
    TRUInteger defaultAttributeCount);

#endif
