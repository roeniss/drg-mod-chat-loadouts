// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
#include "BPGenCommandlet.h"
#include "Mod.h"
#include "Modules/ModuleManager.h"
#include "UObject/UnrealType.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Blueprint/UserWidget.h"
#include "Components/EditableTextBox.h"
#include "Components/PanelWidget.h"
#include "EngineUtils.h"
void TestEquip();
IMPLEMENT_MODULE(FDefaultModuleImpl, BPGen);

int32 UBPGenCommandlet::Main(const FString& Params)
{
	BuildStubs();
	BuildText();
	if (!FGraphBuilder::Errors) { BuildEquip(); }
	if (!FGraphBuilder::Errors) { BuildChat(); }
	UE_LOG(LogBPGen, Display, TEXT("BPGEN done, %d error(s)"), FGraphBuilder::Errors);
	if (FGraphBuilder::Errors) { return 1; }
	return GetMutableDefault<UBPGenTestCommandlet>()->Main(Params);
}

typedef TMap<FString, FString> FVals;
static int32 Passed = 0, Failed = 0;

/** Runs a static blueprint function with text parameters and compares the outputs as text. */
static void Check(const TCHAR* Class, const TCHAR* Func, const FVals& In, const FVals& Want)
{
	const FString Path = FString::Printf(TEXT("/Game/_ChatLoadouts/%s.%s_C"), Class, Class);
	UClass* C = LoadObject<UClass>(nullptr, *Path);
	UFunction* F = C ? C->FindFunctionByName(Func) : nullptr;
	if (!F) { ++Failed; UE_LOG(LogBPGen, Error, TEXT("TEST FAIL %s.%s: function not found"), Class, Func); return; }
	uint8* Mem = (uint8*)FMemory::Malloc(FMath::Max<int32>(F->ParmsSize, 1), 16);
	FMemory::Memzero(Mem, F->ParmsSize);
	for (TFieldIterator<FProperty> It(F); It && It->HasAnyPropertyFlags(CPF_Parm); ++It) { It->InitializeValue_InContainer(Mem); }
	FString Label;
	for (const auto& P : In)
	{
		Label += P.Key + TEXT("=") + P.Value + TEXT(" ");
		FProperty* Prop = F->FindPropertyByName(*P.Key);
		if (!Prop) { ++Failed; UE_LOG(LogBPGen, Error, TEXT("TEST FAIL %s: no input %s"), Func, *P.Key); continue; }
		if (FStrProperty* S = CastField<FStrProperty>(Prop)) { S->SetPropertyValue_InContainer(Mem, P.Value); }
		else { Prop->ImportText(*P.Value, Prop->ContainerPtrToValuePtr<void>(Mem), 0, nullptr); }
	}
	C->GetDefaultObject()->ProcessEvent(F, Mem);
	for (const auto& P : Want)
	{
		FProperty* Prop = F->FindPropertyByName(*P.Key);
		FString Got = TEXT("<no such output>");
		if (Prop) { Got.Reset(); Prop->ExportTextItem(Got, Prop->ContainerPtrToValuePtr<void>(Mem), nullptr, nullptr, 0); }
		const bool bOk = Got == P.Value;
		bOk ? ++Passed : ++Failed;
		if (!bOk) { UE_LOG(LogBPGen, Error, TEXT("TEST FAIL %s(%s) %s: got '%s', want '%s'"), Func, *Label, *P.Key, *Got, *P.Value); }
	}
	for (TFieldIterator<FProperty> It(F); It && It->HasAnyPropertyFlags(CPF_Parm); ++It) { It->DestroyValue_InContainer(Mem); }
	FMemory::Free(Mem);
}

void Expect(const TCHAR* What, const FString& Got, const FString& Want)
{
	const bool bOk = Got == Want;
	bOk ? ++Passed : ++Failed;
	if (!bOk) { UE_LOG(LogBPGen, Error, TEXT("TEST FAIL %s: got '%s', want '%s'"), What, *Got, *Want); }
}
static FString Prop(UObject* O, const TCHAR* Name)
{
	FString S;
	FProperty* P = O ? O->GetClass()->FindPropertyByName(Name) : nullptr;
	if (P) { P->ExportTextItem(S, P->ContainerPtrToValuePtr<void>(O), nullptr, nullptr, 0); }
	return P ? S : TEXT("<missing>");
}
static void Run(UObject* O, const TCHAR* Func) { if (UFunction* F = O->FindFunction(Func)) { TArray<uint8> Mem; Mem.SetNumZeroed(FMath::Max<int32>(F->ParmsSize, 1)); O->ProcessEvent(F, Mem.GetData()); } }

static void TestText()
{
	const TCHAR* L = TEXT("CB_Text");
	const TCHAR* Yes = TEXT("True"); const TCHAR* No = TEXT("False");
	for (const TCHAR* S : { TEXT("/b"), TEXT("/B list"), TEXT("/b warthog 21222"), TEXT("/b "), TEXT("/b\u3000warthog 21222"), TEXT("/b\u3000") }) { Check(L, TEXT("IsCommand"), { { TEXT("Text"), S } }, { { TEXT("Yes"), Yes } }); }
	for (const TCHAR* S : { TEXT("/boom"), TEXT("hello /b x"), TEXT("\uC548\uB155"), TEXT("") }) { Check(L, TEXT("IsCommand"), { { TEXT("Text"), S } }, { { TEXT("Yes"), No } }); }
	auto P = [&](const TCHAR* In, const TCHAR* Ok, const TCHAR* W, const TCHAR* C, const TCHAR* O, const TCHAR* E)
	{ Check(L, TEXT("ParsePart"), { { TEXT("Text"), In } }, { { TEXT("Ok"), Ok }, { TEXT("Weapon"), W }, { TEXT("Code"), C }, { TEXT("OC"), O }, { TEXT("Error"), E } }); };
	P(TEXT("warthog 21222 light"), Yes, TEXT("warthog"), TEXT("21222"), TEXT("light"), TEXT(""));
	P(TEXT("  deepcore  40mm 21322 fat boy "), Yes, TEXT("deepcore 40mm"), TEXT("21322"), TEXT("fat boy"), TEXT(""));
	P(TEXT("warthog BABBB"), Yes, TEXT("warthog"), TEXT("21222"), TEXT(""), TEXT(""));
	P(TEXT("warthog 02000"), Yes, TEXT("warthog"), TEXT("02000"), TEXT(""), TEXT(""));
	P(TEXT("warthog"), No, TEXT("warthog"), TEXT(""), TEXT(""), TEXT("code"));
	P(TEXT("warthog 21422"), No, TEXT("warthog 21422"), TEXT(""), TEXT(""), TEXT("code"));
	P(TEXT("21222"), No, TEXT(""), TEXT("21222"), TEXT(""), TEXT("weapon"));
	Check(L, TEXT("Normalize"), { { TEXT("Text"), TEXT("\"Warthog\" Auto 210") } }, { { TEXT("Out"), TEXT("warthogauto210") } });
	auto F = [&](const TCHAR* Names, const TCHAR* Q, const TCHAR* I, const TCHAR* H) { Check(L, TEXT("FindName"), { { TEXT("Names"), Names }, { TEXT("Query"), Q } }, { { TEXT("Index"), I }, { TEXT("Hits"), H } }); };
	F(TEXT("(\"Light-Weight Magazines\",\"Light\")"), TEXT("light"), TEXT("1"), TEXT("(1)"));
	F(TEXT("(\"Fat Boy\",\"Fat Man\")"), TEXT("fat"), TEXT("-1"), TEXT("(0,1)"));
	// Text copied from a real karl.gg page, shortened.
	const FString Page = TEXT(R"(Karl: Born Ready
Dashboard
Loadouts

Scout loadout · Current Patch

Scout Haz 5 Solo
Use this build

Share
Weapons & gear
Detailed
Compact
Primary · Assault Rifle
DRAK-25 Plasma Carbine
Upgrade code:11312


T1 · A
High-Volume Plasma Feed
+4 Rate of Fire
T5 · B
Thermal Feedback Loop
OC
Aggressive Venting
Clean · Upon Overheating, deal 6 Fire-element Area Damage, 60 Heat, and 5.0 Fear to enemies within 5m of you.
Secondary · Shotgun
Jury-Rigged Boomstick
Upgrade code:11213


T1 · A
Expanded Ammo Bags
OC
Jumbo Shells
Unstable · +8 Damage per Pellet, -10 Max Ammo, +0.5 Reload Time
Equipment
Grappling Hook
T1 · B
Longer Cable
Loadout guide
DRAK-25 11312 + Aggressive Venting: overheat it and everything within 5 m burns and panics.
Eliminations and Dreadnoughts: M1000 Classic 23121 with Active Stability System instead of the DRAK.
Comments
)");
	auto Karl = [&](const FString& Text, const TCHAR* Parts, const TCHAR* For) { Check(L, TEXT("ParseKarl"), { { TEXT("Text"), Text } }, { { TEXT("Parts"), Parts }, { TEXT("ForClass"), For } }); };
	const TCHAR* Both = TEXT("(\"DRAK-25 Plasma Carbine 11312 Aggressive Venting\",\"Jury-Rigged Boomstick 11213 Jumbo Shells\")");
	Karl(Page, Both, TEXT("Scout"));
	Karl(Page.Replace(TEXT("\n"), TEXT("\r\n")), Both, TEXT("Scout"));                         // Windows line ends
	Karl(Page.Replace(TEXT("code:"), TEXT("code:\n")), Both, TEXT("Scout"));                    // code on its own line
	Karl(Page + FString::ChrN(200000, TEXT('x')), Both, TEXT("Scout"));
	Karl(TEXT("Primary · Rifle\nM1000 Classic\nUpgrade code:21–3–\nThrowable\n"), TEXT("(\"M1000 Classic 21030 \")"), TEXT(""));   // open tiers, no OC
	const FString Compact = TEXT(R"(Scout loadout · Current Patch
Weapons & gear
Detailed
Compact
Primary
DRAK-25 Plasma Carbine
Upgrade code:11312


Clean overclock
Aggressive Venting

Secondary
Jury-Rigged Boomstick
Upgrade code:11213


Unstable overclock
Jumbo Shells

Equipment
Grappling Hook
Loadout guide
Eliminations and Dreadnoughts: M1000 Classic 23121 with Active Stability System instead of the DRAK.
)");
	Karl(Compact, Both, TEXT("Scout"));
	Karl(Compact.Replace(TEXT("Clean over"), TEXT("Balanced over")), Both, TEXT("Scout"));
	Karl(TEXT("https://karl.gg/preview/12345"), TEXT(""), TEXT(""));
	Karl(TEXT(""), TEXT(""), TEXT(""));
	const TCHAR* Ocs = TEXT("(\"Light-Weight Magazines\",\"Magnetic Pellet Alignment\",\"Cycle Overload\",\"Mini Shells\",\"Stunner\")");
	auto FL = [&](const TCHAR* Q, const TCHAR* I, const TCHAR* H)
	{
		Check(L, TEXT("FindName"), { { TEXT("Names"), TEXT("(\"Light-Weight Magazines\",\"Fat Boy\",\"Mini Shells\",\"Stunner\")") },
			{ TEXT("Locals"), TEXT("(\"경량 탄창\",\"뚱보\",\"Мини-снаряды\",\"\")") }, { TEXT("Query"), Q } }, { { TEXT("Index"), I }, { TEXT("Hits"), H } });
	};
	FL(TEXT("경량"), TEXT("0"), TEXT("(0)"));          // first word
	FL(TEXT("경탄"), TEXT("0"), TEXT("(0)"));          // initials
	FL(TEXT("탄창"), TEXT("0"), TEXT("(0)"));          // later word
	FL(TEXT("경량탄창"), TEXT("0"), TEXT("(0)"));      // no space
	FL(TEXT("lwm"), TEXT("0"), TEXT("(0)"));           // English still works
	FL(TEXT("МИНИ"), TEXT("2"), TEXT("(2)"));          // any case in other alphabets
	FL(TEXT("снаряд"), TEXT("2"), TEXT("(2)"));
	FL(TEXT("stun"), TEXT("3"), TEXT("(3)"));          // no localized name
	FL(TEXT("없음"), TEXT("-1"), TEXT(""));
	F(Ocs, TEXT("lwm"), TEXT("0"), TEXT("(0)"));             // initials
	F(Ocs, TEXT("LWM"), TEXT("0"), TEXT("(0)"));             // any case
	F(Ocs, TEXT("LiGhT"), TEXT("0"), TEXT("(0)"));           // first word
	F(Ocs, TEXT("lightweight"), TEXT("0"), TEXT("(0)"));     // no separator
	F(Ocs, TEXT("mag"), TEXT("1"), TEXT("(1)"));             // name start beats a later word
	F(Ocs, TEXT("over"), TEXT("2"), TEXT("(2)"));            // later word
	F(Ocs, TEXT("lignmen"), TEXT("1"), TEXT("(1)"));         // inside a word
	F(Ocs, TEXT("align mag"), TEXT("1"), TEXT("(1)"));       // words in any order
	F(Ocs, TEXT("m"), TEXT("-1"), TEXT("(1,3)"));            // several
	F(Ocs, TEXT("align zzz"), TEXT("-1"), TEXT(""));
	F(TEXT("(\"Fat Boy\")"), TEXT("zzz"), TEXT("-1"), TEXT(""));
	F(TEXT("(\"Fat Boy\")"), TEXT(" "), TEXT("-1"), TEXT(""));
}

static UUserWidget* NewChat(UWorld* World, UClass* C)
{
	UUserWidget* W = CreateWidget<UUserWidget>(World, C);
	FindFProperty<FFloatProperty>(C, TEXT("FadeTime"))->SetPropertyValue_InContainer(W, 0.5f);
	FScriptDelegate Original;
	Original.BindUFunction(W, TEXT(CHAT_COMMIT));
	CastChecked<UEditableTextBox>(W->GetWidgetFromName(TEXT("NewChatEdit")))->OnTextCommitted.Add(Original);
	return W;
}
static void Type(UUserWidget* W, const TCHAR* Text, ETextCommit::Type How)
{ CastChecked<UEditableTextBox>(W->GetWidgetFromName(TEXT("NewChatEdit")))->OnTextCommitted.Broadcast(FText::FromString(Text), How); }

static void TestChat()
{
	UClass* HudC = LoadObject<UClass>(nullptr, TEXT("/Game/UI/Chat/HUD_Chat.HUD_Chat_C"));
	UClass* InitC = LoadObject<UClass>(nullptr, TEXT("/Game/_ChatLoadouts/InitSpacerig.InitSpacerig_C"));
	UClass* ChatC = LoadObject<UClass>(nullptr, TEXT("/Game/_ChatLoadouts/CB_Chat.CB_Chat_C"));
	if (!HudC || !InitC || !ChatC) { ++Failed; UE_LOG(LogBPGen, Error, TEXT("TEST FAIL chat: blueprints missing")); return; }
	UGameInstance* Game = NewObject<UGameInstance>(GEngine);
	Game->AddToRoot();
	Game->InitializeStandalone();
	UWorld* World = Game->GetWorld();
	World->InitializeActorsForPlay(FURL());   // actors ignore script calls before this
	AActor* Init = World->SpawnActor<AActor>(InitC);
	UUserWidget* A = NewChat(World, HudC);
	Run(Init, TEXT("Poll")); Run(Init, TEXT("Poll"));
	TArray<AActor*> Hooks;
	for (TActorIterator<AActor> It(World, ChatC); It; ++It) { Hooks.Add(*It); }
	Expect(TEXT("one hook after two polls"), FString::FromInt(Hooks.Num()), TEXT("1"));
	if (Hooks.Num() != 1) { return; }
	Type(A, TEXT("\uC548\uB155"), ETextCommit::OnEnter);
	Type(A, TEXT("/boom"), ETextCommit::OnEnter);
	Expect(TEXT("normal chat reaches the game"), Prop(A, TEXT("Received")), TEXT("(\"\uC548\uB155\",\"/boom\")"));
	Expect(TEXT("normal chat is no command"), Prop(Hooks[0], TEXT("Commands")), TEXT("0"));
	Type(A, TEXT("/b x"), ETextCommit::OnEnter);
	Expect(TEXT("command text is not sent"), Prop(A, TEXT("Received")), TEXT("(\"\uC548\uB155\",\"/boom\",\"\")"));
	Expect(TEXT("command ran once"), Prop(Hooks[0], TEXT("Commands")), TEXT("1"));
	Expect(TEXT("command text"), Prop(Hooks[0], TEXT("LastCommand")), TEXT("/b x"));
	Expect(TEXT("one local reply"), Prop(A, TEXT("Replies")), TEXT("(\"\\'x\\': needs 5 upgrade digits (0-3)\",\"Example: /b warthog 21222 light\")"));
	UPanelWidget* Shown = CastChecked<UPanelWidget>(A->GetWidgetFromName(TEXT("ChatMessages")));
	Expect(TEXT("reply line stays visible"), Prop(Shown->GetChildAt(0), TEXT("FadeOut")), TEXT("-1.000000"));
	Expect(TEXT("the game's fade time is restored"), Prop(A, TEXT("FadeTime")), TEXT("0.500000"));
	Run(Hooks[0], TEXT("Expire"));
	Expect(TEXT("expired reply can fade"), Prop(Shown->GetChildAt(0), TEXT("FadeOut")), TEXT("0.500000"));
	Type(A, TEXT("/b x"), ETextCommit::OnCleared);
	Type(A, TEXT("/b x"), ETextCommit::OnUserMovedFocus);
	Expect(TEXT("Esc and focus loss do not run it"), Prop(Hooks[0], TEXT("Commands")), TEXT("1"));
	UUserWidget* B = NewChat(World, HudC);
	Run(Init, TEXT("Poll"));
	Type(B, TEXT("/b y"), ETextCommit::OnEnter);
	Type(B, TEXT("hi"), ETextCommit::OnEnter);
	Expect(TEXT("rebuilt widget works"), Prop(B, TEXT("Received")), TEXT("(\"\",\"hi\")"));
	Expect(TEXT("rebuilt widget replies"), Prop(B, TEXT("Replies")).Left(8), TEXT("(\"\\'y\\':"));
	Run(Hooks[0], TEXT("Unhook"));
	Type(A, TEXT("after"), ETextCommit::OnEnter);
	Expect(TEXT("unhook restores the game's handler"), Prop(A, TEXT("Received")).Right(8), TEXT("\"after\")"));
	Expect(TEXT("unhooked runs nothing"), Prop(Hooks[0], TEXT("Commands")), TEXT("1"));
}

int32 UBPGenTestCommandlet::Main(const FString& Params)
{
	TestText();
	FInternationalization::Get().SetCurrentLanguage(TEXT("en"));
	TestChat();
	TestEquip();
	UE_LOG(LogBPGen, Display, TEXT("TEST RESULT passed=%d failed=%d"), Passed, Failed);
	return Failed ? 1 : 0;
}
