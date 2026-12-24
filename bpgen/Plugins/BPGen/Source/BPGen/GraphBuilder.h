// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
#pragma once
#include "CoreMinimal.h"
#include "EdGraph/EdGraphPin.h"
class UBlueprint; class UEdGraph; class UEdGraphNode; class UK2Node;

DECLARE_LOG_CATEGORY_EXTERN(LogBPGen, Log, All);

struct FArg
{
	FName Name; UEdGraphPin* Pin = nullptr; UObject* Obj = nullptr; FString Lit;
	FArg(const TCHAR* N, UEdGraphPin* P) : Name(N), Pin(P) {}
	FArg(const TCHAR* N, UObject* O) : Name(N), Obj(O) {}
	FArg(const TCHAR* N, const TCHAR* L) : Name(N), Lit(L) {}
	FArg(const TCHAR* N, const FString& L) : Name(N), Lit(L) {}
};

struct FParam { const TCHAR* Name; FEdGraphPinType Type; };

FEdGraphPinType TFloat(); FEdGraphPinType TBool(); FEdGraphPinType TInt(); FEdGraphPinType TStr(); FEdGraphPinType TText();
FEdGraphPinType TObj(UClass* C); FEdGraphPinType TClass(UClass* C); FEdGraphPinType TStruct(UScriptStruct* S); FEdGraphPinType TArr(FEdGraphPinType T); FEdGraphPinType TMapOf(FEdGraphPinType K, FEdGraphPinType V);

/** Writes nodes in execution order: nodes with an exec pin are chained onto Exec. */
struct FGraphBuilder
{
	static int32 Errors;
	UBlueprint* BP; UEdGraph* Graph; TArray<UEdGraphPin*> Exec; UK2Node* Entry = nullptr; UK2Node* Result = nullptr; int32 X = 0;

	static UBlueprint* NewBlueprint(const TCHAR* Path, UClass* Parent, bool bLibrary);
	static bool CompileAndSave(UBlueprint* BP);
	/** Creates the signature. Bodies are written after every signature exists, so functions can call each other. */
	static FGraphBuilder Function(UBlueprint* BP, const TCHAR* Name, TArray<FParam> In, TArray<FParam> Out);

	UEdGraphPin* In(const TCHAR* Name);
	UEdGraphPin* Pin(UEdGraphNode* N, const TCHAR* Name, bool bOutput);
	void Link(UEdGraphPin* A, UEdGraphPin* B);
	void SetPin(UEdGraphNode* N, const FArg& A);
	/** Path "/Script/Engine.KismetStringLibrary:Len", or a bare name for a function of this blueprint. */
	UEdGraphNode* CallNode(const TCHAR* Path, TArray<FArg> Args = {});
	UEdGraphPin* Call(const TCHAR* Path, TArray<FArg> Args = {}, const TCHAR* Out = TEXT("ReturnValue"));
	void Return(TArray<FArg> Args = {});
	/** Both sides continue after the If unless they returned. */
	void If(UEdGraphPin* Cond, TFunctionRef<void()> Then, TFunctionRef<void()> Else);
	void If(UEdGraphPin* Cond, TFunctionRef<void()> Then) { If(Cond, Then, []{}); }
	void ForEach(UEdGraphPin* Array, TFunctionRef<void(UEdGraphPin* Item, UEdGraphPin* Index)> Body);
	void Local(const TCHAR* Name, const FEdGraphPinType& Type);
	static void Member(UBlueprint* BP, const TCHAR* Name, const FEdGraphPinType& Type);
	/** Local first, then a member of this blueprint. */
	UEdGraphPin* Get(const TCHAR* Name);
	UEdGraphPin* GetOf(UClass* Owner, const TCHAR* Name, UEdGraphPin* Target);
	void Set(const TCHAR* Name, UEdGraphPin* Value);
	void Set(const TCHAR* Name, const TCHAR* Literal);
	/** Continues only when the cast succeeds; the failed path runs Else. */
	UEdGraphPin* CastTo(UClass* C, UEdGraphPin* Object);
	UEdGraphPin* Struct(UScriptStruct* S, TArray<FArg> Fields);
	/** One field of a struct value. */
	UEdGraphPin* Field(UScriptStruct* S, UEdGraphPin* Value, const TCHAR* Name);
	/** Changes some fields of a struct variable and keeps the others. */
	void SetFields(UScriptStruct* S, UEdGraphPin* Variable, TArray<FArg> Fields);
	UEdGraphPin* Self();
	void ClearDelegate(UClass* Owner, const TCHAR* Prop, UEdGraphPin* Target);
	/** Handler: a function named Func on HandlerObject (null = self). */
	void BindDelegate(UClass* Owner, const TCHAR* Prop, UEdGraphPin* Target, const TCHAR* Func, UEdGraphPin* HandlerObject = nullptr);
	static FGraphBuilder FromSignature(UBlueprint* BP, const TCHAR* Name, UFunction* Signature);
	static FGraphBuilder Event(UBlueprint* BP, const TCHAR* Name, UClass* Owner);
	TSet<FName> Locals;
	void SetVarNode(const TCHAR* Name, const FArg& Value);
	void Advance(UEdGraphNode* N);
	template<class T> T* Add() { T* N = NewObject<T>(Graph); Place(N); return N; }
	void Place(UEdGraphNode* N);
	void Finish(UEdGraphNode* N);
	void Fail(const FString& Why);
};
