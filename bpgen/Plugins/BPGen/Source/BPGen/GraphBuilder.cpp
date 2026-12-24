// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
#include "GraphBuilder.h"
#include "EdGraphSchema_K2.h"
#include "EdGraph/EdGraph.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CallArrayFunction.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_MacroInstance.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_MakeStruct.h"
#include "K2Node_BreakStruct.h"
#include "K2Node_SetFieldsInStruct.h"
#include "K2Node_Self.h"
#include "K2Node_Event.h"
#include "K2Node_AddDelegate.h"
#include "K2Node_ClearDelegate.h"
#include "K2Node_CreateDelegate.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_FunctionResult.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/CompilerResultsLog.h"
#include "AssetRegistryModule.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY(LogBPGen);
int32 FGraphBuilder::Errors = 0;

static FEdGraphPinType Ty(FName Cat, UObject* Sub = nullptr) { FEdGraphPinType T; T.PinCategory = Cat; T.PinSubCategoryObject = Sub; return T; }
FEdGraphPinType TFloat() { return Ty(UEdGraphSchema_K2::PC_Float); }
FEdGraphPinType TBool() { return Ty(UEdGraphSchema_K2::PC_Boolean); }
FEdGraphPinType TInt() { return Ty(UEdGraphSchema_K2::PC_Int); }
FEdGraphPinType TStr() { return Ty(UEdGraphSchema_K2::PC_String); }
FEdGraphPinType TText() { return Ty(UEdGraphSchema_K2::PC_Text); }
FEdGraphPinType TObj(UClass* C) { return Ty(UEdGraphSchema_K2::PC_Object, C); }
FEdGraphPinType TClass(UClass* C) { return Ty(UEdGraphSchema_K2::PC_Class, C); }
FEdGraphPinType TStruct(UScriptStruct* S) { return Ty(UEdGraphSchema_K2::PC_Struct, S); }
FEdGraphPinType TArr(FEdGraphPinType T) { T.ContainerType = EPinContainerType::Array; return T; }
FEdGraphPinType TMapOf(FEdGraphPinType K, FEdGraphPinType V) { K.ContainerType = EPinContainerType::Map; K.PinValueType = FEdGraphTerminalType::FromPinType(V); return K; }

void FGraphBuilder::Fail(const FString& Why)
{
	++Errors;
	UE_LOG(LogBPGen, Error, TEXT("BPGEN %s.%s: %s"), *BP->GetName(), *Graph->GetName(), *Why);
}

UBlueprint* FGraphBuilder::NewBlueprint(const TCHAR* Path, UClass* Parent, bool bLibrary)
{
	UPackage* Pkg = CreatePackage(Path);
	return FKismetEditorUtilities::CreateBlueprint(Parent, Pkg, FName(*FPackageName::GetShortName(Path)),
		bLibrary ? BPTYPE_FunctionLibrary : BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
}

bool FGraphBuilder::CompileAndSave(UBlueprint* BP)
{
	FCompilerResultsLog Log;
	FKismetEditorUtilities::CompileBlueprint(BP, EBlueprintCompileOptions::SkipGarbageCollection, &Log);
	for (const TSharedRef<FTokenizedMessage>& M : Log.Messages)
	{
		UE_LOG(LogBPGen, Display, TEXT("COMPILE %s: %s"), *BP->GetName(), *M->ToText().ToString());
	}
	if (Log.NumErrors > 0 || BP->Status == BS_Error) { Errors += FMath::Max(1, Log.NumErrors); return false; }
	UPackage* Pkg = BP->GetOutermost();
	FAssetRegistryModule::AssetCreated(BP);
	Pkg->MarkPackageDirty();
	const FString File = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
	if (!UPackage::SavePackage(Pkg, BP, RF_Public | RF_Standalone, *File)) { ++Errors; UE_LOG(LogBPGen, Error, TEXT("BPGEN cannot save %s"), *File); return false; }
	return true;
}

FGraphBuilder FGraphBuilder::Function(UBlueprint* BP, const TCHAR* Name, TArray<FParam> In, TArray<FParam> Out)
{
	FGraphBuilder G;
	G.BP = BP;
	G.Graph = FBlueprintEditorUtils::CreateNewGraph(BP, FName(Name), UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
	FBlueprintEditorUtils::AddFunctionGraph<UClass>(BP, G.Graph, true, nullptr);
	TArray<UK2Node_FunctionEntry*> Entries;
	G.Graph->GetNodesOfClass(Entries);
	G.Entry = Entries[0];
	for (const FParam& P : In) { Entries[0]->CreateUserDefinedPin(P.Name, P.Type, EGPD_Output); }
	if (Out.Num())
	{
		UK2Node_FunctionResult* R = FBlueprintEditorUtils::FindOrCreateFunctionResultNode(Entries[0]);
		for (const FParam& P : Out) { R->CreateUserDefinedPin(P.Name, P.Type, EGPD_Input); }
		G.Result = R;
	}
	UEdGraphPin* Start = Entries[0]->FindPin(UEdGraphSchema_K2::PN_Then);
	Start->BreakAllPinLinks();
	G.Exec = { Start };
	return G;
}

void FGraphBuilder::Place(UEdGraphNode* N) { X += 260; N->NodePosX = X; }

void FGraphBuilder::Finish(UEdGraphNode* N)
{
	Graph->AddNode(N, false, false);
	N->CreateNewGuid();
	N->PostPlacedNewNode();
	if (!N->Pins.Num()) { N->AllocateDefaultPins(); }   // extra result nodes already made theirs when placed
}

UEdGraphPin* FGraphBuilder::Pin(UEdGraphNode* N, const TCHAR* Name, bool bOutput)
{
	UEdGraphPin* P = N ? N->FindPin(FName(Name), bOutput ? EGPD_Output : EGPD_Input) : nullptr;
	if (!P && N)
	{
		FString Have;
		for (UEdGraphPin* Q : N->Pins) { Have += Q->PinName.ToString() + TEXT(" "); }
		Fail(FString::Printf(TEXT("no pin %s on %s (has: %s)"), Name, *N->GetNodeTitle(ENodeTitleType::ListView).ToString(), *Have));
	}
	return P;
}

UEdGraphPin* FGraphBuilder::In(const TCHAR* Name) { return Pin(Entry, Name, true); }

void FGraphBuilder::Link(UEdGraphPin* A, UEdGraphPin* B)
{
	if (!A || !B) { Fail(TEXT("link with a missing pin")); return; }
	if (!GetDefault<UEdGraphSchema_K2>()->TryCreateConnection(A, B))
	{
		Fail(FString::Printf(TEXT("cannot link %s to %s"), *A->PinName.ToString(), *B->PinName.ToString()));
	}
}

void FGraphBuilder::SetPin(UEdGraphNode* N, const FArg& A)
{
	UEdGraphPin* P = Pin(N, *A.Name.ToString(), false);
	if (!P) { return; }
	if (A.Pin) { Link(A.Pin, P); return; }
	const UEdGraphSchema_K2* K2 = GetDefault<UEdGraphSchema_K2>();
	if (A.Obj) { K2->TrySetDefaultObject(*P, A.Obj); }
	else if (P->PinType.PinCategory == UEdGraphSchema_K2::PC_Text) { K2->TrySetDefaultText(*P, FText::AsCultureInvariant(A.Lit)); }
	else { K2->TrySetDefaultValue(*P, A.Lit); }
}

void FGraphBuilder::Advance(UEdGraphNode* N)
{
	if (UEdGraphPin* E = N->FindPin(UEdGraphSchema_K2::PN_Execute, EGPD_Input))
	{
		if (!Exec.Num()) { Fail(TEXT("no execution to continue from: ") + N->GetName()); }
		for (UEdGraphPin* P : Exec) { Link(P, E); }
		Exec.Reset();
		if (UEdGraphPin* T = N->FindPin(UEdGraphSchema_K2::PN_Then, EGPD_Output)) { Exec.Add(T); }
	}
}

UEdGraphNode* FGraphBuilder::CallNode(const TCHAR* Path, TArray<FArg> Args)
{
	UK2Node_CallFunction* N = nullptr;
	FString ClassPath, Func;
	if (FString(Path).Split(TEXT(":"), &ClassPath, &Func))
	{
		UClass* C = LoadObject<UClass>(nullptr, *ClassPath);
		UFunction* F = C ? C->FindFunctionByName(*Func) : nullptr;
		if (!F) { Fail(FString(TEXT("no function ")) + Path); return nullptr; }
		N = F->HasMetaData(TEXT("ArrayParm")) ? Add<UK2Node_CallArrayFunction>() : Add<UK2Node_CallFunction>();
		N->SetFromFunction(F);
	}
	else { N = Add<UK2Node_CallFunction>(); N->FunctionReference.SetSelfMember(FName(Path)); }
	Finish(N);
	for (const FArg& A : Args) { SetPin(N, A); }
	Advance(N);
	return N;
}

UEdGraphPin* FGraphBuilder::Call(const TCHAR* Path, TArray<FArg> Args, const TCHAR* Out)
{
	UEdGraphNode* N = CallNode(Path, MoveTemp(Args));
	return N && Out ? Pin(N, Out, true) : nullptr;
}

void FGraphBuilder::Return(TArray<FArg> Args)
{
	if (!Result) { Exec.Reset(); return; }
	UK2Node_FunctionResult* N = Cast<UK2Node_FunctionResult>(Result);
	if (N->FindPin(UEdGraphSchema_K2::PN_Execute)->LinkedTo.Num() > 0)
	{
		UK2Node_FunctionResult* M = Add<UK2Node_FunctionResult>();
		Finish(M);   // copies the signature of the existing result node
		N = M;
	}
	for (const FArg& A : Args) { SetPin(N, A); }
	Advance(N);
	Exec.Reset();
}

void FGraphBuilder::If(UEdGraphPin* Cond, TFunctionRef<void()> Then, TFunctionRef<void()> Else)
{
	UK2Node_IfThenElse* N = Add<UK2Node_IfThenElse>();
	Finish(N);
	Link(Cond, N->GetConditionPin());
	Advance(N);
	Exec = { N->GetThenPin() };
	Then();
	TArray<UEdGraphPin*> After = Exec;
	Exec = { N->GetElsePin() };
	Else();
	Exec.Append(After);
}

void FGraphBuilder::ForEach(UEdGraphPin* Array, TFunctionRef<void(UEdGraphPin*, UEdGraphPin*)> Body)
{
	UBlueprint* Macros = LoadObject<UBlueprint>(nullptr, TEXT("/Engine/EditorBlueprintResources/StandardMacros.StandardMacros"));
	UEdGraph* Loop = nullptr;
	for (UEdGraph* M : Macros->MacroGraphs) { if (M->GetName() == TEXT("ForEachLoop")) { Loop = M; } }
	UK2Node_MacroInstance* N = Add<UK2Node_MacroInstance>();
	N->SetMacroGraph(Loop);
	Finish(N);
	Link(Array, Pin(N, TEXT("Array"), false));
	UEdGraphPin* Start = Pin(N, TEXT("Exec"), false);
	for (UEdGraphPin* P : Exec) { Link(P, Start); }
	Exec = { Pin(N, TEXT("LoopBody"), true) };
	Body(Pin(N, TEXT("Array Element"), true), Pin(N, TEXT("Array Index"), true));
	Exec = { Pin(N, TEXT("Completed"), true) };
}

void FGraphBuilder::Local(const TCHAR* Name, const FEdGraphPinType& Type)
{
	if (!FBlueprintEditorUtils::AddLocalVariable(BP, Graph, FName(Name), Type)) { Fail(FString(TEXT("cannot add local ")) + Name); }
	Locals.Add(FName(Name));
}

void FGraphBuilder::Member(UBlueprint* InBP, const TCHAR* Name, const FEdGraphPinType& Type)
{
	if (!FBlueprintEditorUtils::AddMemberVariable(InBP, FName(Name), Type)) { ++Errors; UE_LOG(LogBPGen, Error, TEXT("BPGEN cannot add member %s"), Name); }
}

UEdGraphPin* FGraphBuilder::Get(const TCHAR* Name)
{
	UK2Node_VariableGet* N = Add<UK2Node_VariableGet>();
	const FName V(Name);
	if (Locals.Contains(V)) { N->VariableReference.SetLocalMember(V, Graph->GetName(), FBlueprintEditorUtils::FindLocalVariableGuidByName(BP, Graph, V)); }
	else { N->VariableReference.SetSelfMember(V); }
	Finish(N);
	return Pin(N, Name, true);
}

UEdGraphPin* FGraphBuilder::GetOf(UClass* Owner, const TCHAR* Name, UEdGraphPin* Target)
{
	UK2Node_VariableGet* N = Add<UK2Node_VariableGet>();
	N->VariableReference.SetExternalMember(FName(Name), Owner);
	Finish(N);
	Link(Target, Pin(N, TEXT("self"), false));
	return Pin(N, Name, true);
}

void FGraphBuilder::SetVarNode(const TCHAR* Name, const FArg& Value)
{
	UK2Node_VariableSet* N = Add<UK2Node_VariableSet>();
	const FName V(Name);
	if (Locals.Contains(V)) { N->VariableReference.SetLocalMember(V, Graph->GetName(), FBlueprintEditorUtils::FindLocalVariableGuidByName(BP, Graph, V)); }
	else { N->VariableReference.SetSelfMember(V); }
	Finish(N);
	SetPin(N, Value);
	Advance(N);
}
void FGraphBuilder::Set(const TCHAR* Name, UEdGraphPin* Value) { SetVarNode(Name, FArg(Name, Value)); }
void FGraphBuilder::Set(const TCHAR* Name, const TCHAR* Literal) { SetVarNode(Name, FArg(Name, Literal)); }

UEdGraphPin* FGraphBuilder::CastTo(UClass* C, UEdGraphPin* Object)
{
	UK2Node_DynamicCast* N = Add<UK2Node_DynamicCast>();
	N->TargetType = C;
	Finish(N);
	Link(Object, N->GetCastSourcePin());
	Advance(N);
	Exec = { N->GetValidCastPin() };
	return N->GetCastResultPin();
}

UEdGraphPin* FGraphBuilder::Struct(UScriptStruct* S, TArray<FArg> Fields)
{
	UK2Node_MakeStruct* N = Add<UK2Node_MakeStruct>();
	N->StructType = S;
	Finish(N);
	for (const FArg& A : Fields) { SetPin(N, A); }
	return Pin(N, *S->GetName(), true);
}

UEdGraphPin* FGraphBuilder::Field(UScriptStruct* S, UEdGraphPin* Value, const TCHAR* Name)
{
	UK2Node_BreakStruct* N = Add<UK2Node_BreakStruct>();
	N->StructType = S;
	Finish(N);
	Link(Value, Pin(N, *S->GetName(), false));
	return Pin(N, Name, true);
}

void FGraphBuilder::SetFields(UScriptStruct* S, UEdGraphPin* Variable, TArray<FArg> Fields)
{
	UK2Node_SetFieldsInStruct* N = Add<UK2Node_SetFieldsInStruct>();
	N->StructType = S;
	Finish(N);
	for (FOptionalPinFromProperty& P : N->ShowPinForProperties)
	{ P.bShowPin = Fields.ContainsByPredicate([&](const FArg& A) { return A.Name == P.PropertyName; }); }
	N->ReconstructNode();
	Link(Variable, Pin(N, TEXT("StructRef"), false));
	for (const FArg& A : Fields) { SetPin(N, A); }
	Advance(N);
}

UEdGraphPin* FGraphBuilder::Self()
{
	UK2Node_Self* N = Add<UK2Node_Self>();
	Finish(N);
	return Pin(N, TEXT("self"), true);
}

void FGraphBuilder::ClearDelegate(UClass* Owner, const TCHAR* Prop, UEdGraphPin* Target)
{
	UK2Node_ClearDelegate* N = Add<UK2Node_ClearDelegate>();
	N->SetFromProperty(FindFProperty<FMulticastDelegateProperty>(Owner, Prop), false, Owner);
	Finish(N);
	Link(Target, Pin(N, TEXT("self"), false));
	Advance(N);
}

void FGraphBuilder::BindDelegate(UClass* Owner, const TCHAR* Prop, UEdGraphPin* Target, const TCHAR* Func, UEdGraphPin* HandlerObject)
{
	UK2Node_AddDelegate* N = Add<UK2Node_AddDelegate>();
	N->SetFromProperty(FindFProperty<FMulticastDelegateProperty>(Owner, Prop), false, Owner);
	Finish(N);
	Link(Target, Pin(N, TEXT("self"), false));
	UK2Node_CreateDelegate* D = Add<UK2Node_CreateDelegate>();
	Finish(D);
	Link(D->GetDelegateOutPin(), N->GetDelegatePin());
	if (HandlerObject) { Link(HandlerObject, D->GetObjectInPin()); }
	D->SetFunction(FName(Func));
	D->HandleAnyChangeWithoutNotifying();
	if (D->GetFunctionName() != FName(Func)) { Fail(FString(TEXT("handler rejected: ")) + Func); }
	Advance(N);
}

FGraphBuilder FGraphBuilder::FromSignature(UBlueprint* InBP, const TCHAR* Name, UFunction* Signature)
{
	FGraphBuilder G;
	G.BP = InBP;
	G.Graph = FBlueprintEditorUtils::CreateNewGraph(InBP, FName(Name), UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
	FBlueprintEditorUtils::AddFunctionGraph<UFunction>(InBP, G.Graph, true, Signature);
	TArray<UK2Node_FunctionEntry*> Entries;
	G.Graph->GetNodesOfClass(Entries);
	G.Entry = Entries[0];
	UEdGraphPin* Start = Entries[0]->FindPin(UEdGraphSchema_K2::PN_Then);
	Start->BreakAllPinLinks();
	G.Exec = { Start };
	return G;
}

FGraphBuilder FGraphBuilder::Event(UBlueprint* InBP, const TCHAR* Name, UClass* Owner)
{
	FGraphBuilder G;
	G.BP = InBP;
	G.Graph = FBlueprintEditorUtils::FindEventGraph(InBP);
	int32 Y = G.Graph->Nodes.Num() * 300;
	UK2Node_Event* E = FKismetEditorUtilities::AddDefaultEventNode(InBP, G.Graph, FName(Name), Owner, Y);
	if (!E) { E = FBlueprintEditorUtils::FindOverrideForFunction(InBP, Owner, FName(Name)); }
	E->SetEnabledState(ENodeEnabledState::Enabled);
	G.Entry = E;
	G.Exec = { E->FindPin(UEdGraphSchema_K2::PN_Then) };
	return G;
}
