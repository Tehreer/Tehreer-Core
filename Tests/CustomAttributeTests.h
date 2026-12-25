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

#ifndef _TEHREER__CUSTOM_ATTRIBUTE_TESTS_H
#define _TEHREER__CUSTOM_ATTRIBUTE_TESTS_H

namespace Tehreer {

class CustomAttributeTests {
public:
    CustomAttributeTests() = default;

    void run();

private:
    void testRegister();
    void testUnknownTypes();
    void testScopes();
    void testGroups();
    void testIndependentAttributes();
    void testEquality();
    void testNullValue();
    void testNeighbouringValues();
    void testDefaults();
    void testDefaultsOfLines();
    void testEditsAndCopies();
    void testGlyphRuns();
    void testTruncatedAndJustifiedLines();
    void testConcurrentLines();
    void testReplacements();
    void testParagraphEdits();
    void testManyAttributes();
};

}

#endif
