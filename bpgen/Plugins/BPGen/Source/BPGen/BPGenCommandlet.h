// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
#pragma once
#include "Commandlets/Commandlet.h"
#include "BPGenCommandlet.generated.h"

UCLASS()
class UBPGenCommandlet : public UCommandlet { GENERATED_BODY() public: virtual int32 Main(const FString& Params) override; };

UCLASS()
class UBPGenTestCommandlet : public UCommandlet { GENERATED_BODY() public: virtual int32 Main(const FString& Params) override; };
