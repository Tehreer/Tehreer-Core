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

#ifndef _TEHREER_API_ATTRIBUTE_LIST_H
#define _TEHREER_API_ATTRIBUTE_LIST_H

#include <SheenBidi/SBAttributeList.h>

#include <Tehreer/TRAttributeList.h>

#include <API/TRBase.h>
#include <Core/Object.h>

/* A list has its own copies of the attributes, whose values it retains. */
typedef struct _TRAttributeList {
    ObjectBase _base;
    TRAttribute *items;
    TRUInteger count;
} TRAttributeList;

/*
 * Creates a list of the attributes of a SheenBidi list that `isIncluded` accepts, or of all of them
 * if it is NULL. The list does not depend on the SheenBidi list after. Returns NULL on failure, or
 * if the SheenBidi list is NULL.
 */
TR_INTERNAL TRAttributeListRef TRAttributeListCreate(SBAttributeListRef sbList,
    TRBoolean (*isIncluded)(const TRAttribute *attribute));

#endif
