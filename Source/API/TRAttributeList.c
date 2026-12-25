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

#include <SheenBidi/SBAttributeList.h>

#include <Tehreer/TRAttributeList.h>

#include <API/TRBase.h>
#include <Core/Object.h>
#include <Text/AttributeRegistry.h>

#include "TRAttributeList.h"

static void FinalizeAttributeList(ObjectRef object)
{
    TRAttributeList *list = object;
    TRUInteger index;

    for (index = 0; index < list->count; index++) {
        AttributeRegistryReleaseValue(&list->items[index]);
    }
}

/* Adds the accepted attributes to the list, which MUST have room for all of them. */
static void AddAttributes(TRAttributeList *list, SBAttributeListRef sbList,
    TRBoolean (*isIncluded)(const TRAttribute *attribute))
{
    TRUInteger sbCount = SBAttributeListGetCount(sbList);
    TRUInteger index;

    for (index = 0; index < sbCount; index++) {
        const TRAttribute *attribute = SBAttributeListGetTRAttribute(sbList, index);

        if (!isIncluded || isIncluded(attribute)) {
            list->items[list->count] = *attribute;
            AttributeRegistryRetainValue(attribute);
            list->count += 1;
        }
    }
}

#define LIST    0
#define ITEMS   1
#define COUNT   2

TR_INTERNAL TRAttributeListRef TRAttributeListCreate(SBAttributeListRef sbList,
    TRBoolean (*isIncluded)(const TRAttribute *attribute))
{
    TRAttributeList *list = NULL;

    if (sbList) {
        TRUInteger sbCount = SBAttributeListGetCount(sbList);
        TRUInteger sizes[COUNT] = { 0 };
        void *pointers[COUNT] = { NULL };

        sizes[LIST] = sizeof(TRAttributeList);
        sizes[ITEMS] = sizeof(TRAttribute) * sbCount;

        list = ObjectCreate(sizes, COUNT, pointers, FinalizeAttributeList);

        if (list) {
            list->items = pointers[ITEMS];
            list->count = 0;

            AddAttributes(list, sbList, isIncluded);
        }
    }

    return list;
}

#undef LIST
#undef ITEMS
#undef COUNT

const TRAttribute *TRAttributeListGetItem(TRAttributeListRef list, TRUInteger index)
{
    const TRAttribute *attribute = NULL;

    if (index < list->count) {
        attribute = &list->items[index];
    }

    return attribute;
}

TRUInteger TRAttributeListGetCount(TRAttributeListRef list)
{
    return list->count;
}

TRAttributeListRef TRAttributeListRetain(TRAttributeListRef list)
{
    return ObjectRetain((ObjectRef)list);
}

void TRAttributeListRelease(TRAttributeListRef list)
{
    ObjectRelease((ObjectRef)list);
}
