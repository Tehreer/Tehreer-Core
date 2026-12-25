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

#include <Tehreer/TRAttribute.h>

#include <API/TRBase.h>
#include <Text/AttributeRegistry.h>

static TRBoolean HasValidDescriptions(const TRCustomAttributeInfo *attributes, TRUInteger count)
{
    TRBoolean isValid = TRTrue;
    TRUInteger index;

    for (index = 0; index < count; index++) {
        const TRCustomAttributeInfo *attribute = &attributes[index];
        TRAttributeScope scope = attribute->scope;
        TRBoolean isScopeValid = (scope == TRAttributeScopeCharacter
                                  || scope == TRAttributeScopeParagraph);
        /* A reference is dropped as it was taken, so the two functions come together. */
        TRBoolean isPaired = (!attribute->retain == !attribute->release);

        if (!isScopeValid || !isPaired) {
            isValid = TRFalse;
            break;
        }
    }

    return isValid;
}

TRBoolean TRAttributeRegisterCustom(const TRCustomAttributeInfo *attributes, TRUInteger count)
{
    TRBoolean isRegistered = TRFalse;

    if (attributes && count > 0 && HasValidDescriptions(attributes, count)) {
        isRegistered = AttributeRegistryRegisterCustom(attributes, count);
    }

    return isRegistered;
}
