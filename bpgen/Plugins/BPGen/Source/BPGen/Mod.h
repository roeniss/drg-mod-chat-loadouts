// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
#pragma once
#include "GraphBuilder.h"
#define KSTR "/Script/Engine.KismetStringLibrary:"
#define KML "/Script/Engine.KismetMathLibrary:"
#define KSL "/Script/Engine.KismetSystemLibrary:"
#define KARR "/Script/Engine.KismetArrayLibrary:"
#define KTXT "/Script/Engine.KismetTextLibrary:"
#define GPS "/Script/Engine.GameplayStatics:"
#define T_(x) TEXT(x)
/** The game's own commit handler of the chat box. */
#define CHAT_COMMIT "BndEvt__NewChatEdit_K2Node_ComponentBoundEvent_19_OnEditableTextBoxCommittedEvent__DelegateSignature"
void BuildStubs();
void BuildText();
void BuildEquip();
void BuildChat();
