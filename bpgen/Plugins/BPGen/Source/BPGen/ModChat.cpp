// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
#include "Mod.h"
#include "Engine/Blueprint.h"
#include "GameFramework/Actor.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "WidgetBlueprint.h"
#include "Components/EditableTextBox.h"
#include "Components/VerticalBox.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"

typedef FGraphBuilder G;
static UClass* Edit() { return UEditableTextBox::StaticClass(); }
static UFunction* CommitSignature() { return FindFProperty<FMulticastDelegateProperty>(Edit(), T_("OnTextCommitted"))->SignatureFunction; }
static UScriptStruct* MessageStruct() { return FindObject<UScriptStruct>(ANY_PACKAGE, T_("FSDChatMessage")); }

/** A stand-in for the game's chat widget, with the same path and names. Records what it gets. Never packaged. */
void BuildStubs()
{
	UPackage* LinePkg = CreatePackage(T_("/Game/UI/Chat/HUD_ChatLine"));
	UWidgetBlueprint* LineBP = CastChecked<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(UUserWidget::StaticClass(), LinePkg, T_("HUD_ChatLine"),
		BPTYPE_Normal, UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
	G::Member(LineBP, T_("FadeOut"), TFloat());
	G::CompileAndSave(LineBP);
	UPackage* Pkg = CreatePackage(T_("/Game/UI/Chat/HUD_Chat"));
	UWidgetBlueprint* BP = CastChecked<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(UUserWidget::StaticClass(), Pkg, T_("HUD_Chat"),
		BPTYPE_Normal, UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
	UEditableTextBox* Box = BP->WidgetTree->ConstructWidget<UEditableTextBox>(Edit(), T_("NewChatEdit"));
	Box->bIsVariable = true;
	UVerticalBox* List = BP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), T_("ChatMessages"));
	List->bIsVariable = true;
	UVerticalBox* Root = BP->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), T_("Root"));
	Root->AddChild(Box); Root->AddChild(List);
	BP->WidgetTree->RootWidget = Root;
	G::Member(BP, T_("FadeTime"), TFloat());
	G::Member(BP, T_("Received"), TArr(TStr()));
	G::Member(BP, T_("Replies"), TArr(TStr()));
	G Commit = G::FromSignature(BP, T_(CHAT_COMMIT), CommitSignature());
	Commit.CallNode(T_(KARR "Array_Add"), { { T_("TargetArray"), Commit.Get(T_("Received")) },
		{ T_("NewItem"), Commit.Call(T_(KTXT "Conv_TextToString"), { { T_("InText"), Commit.In(T_("Text")) } }) } });
	G Line = G::Function(BP, T_("Add Chat Message"), { { T_("Msg"), TStruct(MessageStruct()) } }, {});
	Line.CallNode(T_(KARR "Array_Add"), { { T_("TargetArray"), Line.Get(T_("Replies")) }, { T_("NewItem"), Line.Field(MessageStruct(), Line.In(T_("Msg")), T_("Msg")) } });
	// As in the game: a new line takes FadeTime as its FadeOut, then joins ChatMessages.
	UEdGraphPin* W = Line.Call(T_("/Script/UMG.WidgetBlueprintLibrary:Create"), { { T_("WidgetType"), (UObject*)LineBP->GeneratedClass } });
	Line.CallNode(T_(KSL "SetFloatPropertyByName"), { { T_("Object"), W }, { T_("PropertyName"), T_("FadeOut") }, { T_("Value"), Line.Get(T_("FadeTime")) } });
	Line.CallNode(T_("/Script/UMG.PanelWidget:AddChild"), { { T_("self"), Line.Get(T_("ChatMessages")) }, { T_("Content"), W } });
	G::CompileAndSave(BP);
}

/** CB_Chat: one per chat widget. Takes over Enter, handles "/b", passes everything else to the game. InitSpacerig: finds the widgets. */
void BuildChat()
{
	UClass* Hud = LoadObject<UClass>(nullptr, T_("/Game/UI/Chat/HUD_Chat.HUD_Chat_C"));
	UBlueprint* BP = G::NewBlueprint(T_("/Game/_ChatLoadouts/CB_Chat"), AActor::StaticClass(), false);
	G::Member(BP, T_("Chat"), TObj(Hud));
	G::Member(BP, T_("LastCommand"), TStr());
	G::Member(BP, T_("Commands"), TInt());
	G::Member(BP, T_("Lines"), TArr(TObj(UWidget::StaticClass())));
	G Expire = G::Function(BP, T_("Expire"), {}, {});
	G Reply = G::Function(BP, T_("Reply"), { { T_("Text"), TStr() } }, {});
	G OnCommand = G::Function(BP, T_("OnCommand"), { { T_("Text"), TStr() } }, {});
	G OnCommit = G::FromSignature(BP, T_("OnCommit"), CommitSignature());
	G Hook = G::Function(BP, T_("Hook"), { { T_("InChat"), TObj(Hud) } }, {});
	G Unhook = G::Function(BP, T_("Unhook"), {}, {});
	FKismetEditorUtilities::GenerateBlueprintSkeleton(BP, true);
	const FString HudFunc = Hud->GetPathName() + T_(":");
	auto Valid = [](G& g, UEdGraphPin* O) { return g.Call(T_(KSL "IsValid"), { { T_("Object"), O } }); };
	{
		// A chat line hides itself when (show time - message age) / FadeOut <= 0. Only the game can stamp a message with its time, so ours
		// counts as very old. A negative FadeOut keeps the line visible; Expire makes it positive again and the game removes the line.
		G& g = Reply;
		g.If(Valid(g, g.Get(T_("Chat"))), [&]
		{
			g.Local(T_("Fade"), TFloat());
			auto SetFade = [&](const FArg& V) { g.CallNode(T_(KSL "SetFloatPropertyByName"), { { T_("Object"), g.Get(T_("Chat")) }, { T_("PropertyName"), T_("FadeTime") }, V }); };
			g.Set(T_("Fade"), g.GetOf(Hud, T_("FadeTime"), g.Get(T_("Chat"))));
			UEdGraphPin* Msg = g.Struct(MessageStruct(), { { T_("MsgType"), T_("ES_Game") }, { T_("Sender"), T_("Chat Loadouts") }, { T_("Msg"), g.In(T_("Text")) } });
			SetFade(FArg(T_("Value"), T_("-1.0")));
			g.CallNode(*(HudFunc + T_("Add Chat Message")), { { T_("self"), g.Get(T_("Chat")) }, { T_("Msg"), Msg } });
			SetFade(FArg(T_("Value"), g.Get(T_("Fade"))));
			UEdGraphPin* List = g.GetOf(Hud, T_("ChatMessages"), g.Get(T_("Chat")));
			UEdGraphPin* Last = g.Call(T_(KML "Subtract_IntInt"), { { T_("A"), g.Call(T_("/Script/UMG.PanelWidget:GetChildrenCount"), { { T_("self"), List } }) }, { T_("B"), T_("1") } });
			g.CallNode(T_(KARR "Array_Add"), { { T_("TargetArray"), g.Get(T_("Lines")) }, { T_("NewItem"), g.Call(T_("/Script/UMG.PanelWidget:GetChildAt"), { { T_("self"), List }, { T_("Index"), Last } }) } });
			g.CallNode(T_(KSL "K2_SetTimer"), { { T_("Object"), g.Self() }, { T_("FunctionName"), T_("Expire") }, { T_("Time"), T_("20.0") }, { T_("bLooping"), T_("false") } });
		});
	}
	{
		G& g = Expire;
		g.ForEach(g.Get(T_("Lines")), [&](UEdGraphPin* Line, UEdGraphPin*)
		{
			g.If(Valid(g, Line), [&] { g.CallNode(T_(KSL "SetFloatPropertyByName"), { { T_("Object"), Line }, { T_("PropertyName"), T_("FadeOut") }, { T_("Value"), T_("0.5") } }); });
		});
		g.CallNode(T_(KARR "Array_Clear"), { { T_("TargetArray"), g.Get(T_("Lines")) } });
	}
	{
		G& g = OnCommand;
		g.Set(T_("LastCommand"), g.In(T_("Text")));
		g.Set(T_("Commands"), g.Call(T_(KML "Add_IntInt"), { { T_("A"), g.Get(T_("Commands")) }, { T_("B"), T_("1") } }));
		g.Local(T_("Out"), TArr(TStr()));
		UEdGraphPin* PC = g.Call(T_("/Script/UMG.UserWidget:GetOwningPlayer"), { { T_("self"), g.Get(T_("Chat")) } });
		g.Set(T_("Out"), g.Call(T_("/Game/_ChatLoadouts/CB_Equip.CB_Equip_C:RunCommand"), { { T_("PC"), PC }, { T_("Text"), g.In(T_("Text")) } }, T_("Lines")));
		g.ForEach(g.Get(T_("Out")), [&](UEdGraphPin* Line, UEdGraphPin*) { g.CallNode(T_("Reply"), { { T_("Text"), Line } }); });
	}
	{
		// Leaving the box or Esc also commits: only Enter (1) runs a command. The game gets an empty text for a command:
		// it closes the box and sends nothing.
		G& g = OnCommit;
		UEdGraphPin* Str = g.Call(T_(KTXT "Conv_TextToString"), { { T_("InText"), g.In(T_("Text")) } });
		UEdGraphPin* Enter = g.Call(T_(KML "EqualEqual_ByteByte"), { { T_("A"), g.In(T_("CommitMethod")) }, { T_("B"), T_("1") } });
		UEdGraphPin* Is = g.Call(T_("/Game/_ChatLoadouts/CB_Text.CB_Text_C:IsCommand"), { { T_("Text"), Str } }, T_("Yes"));
		auto Pass = [&](UEdGraphPin* Text)
		{
			TArray<FArg> Args = { { T_("self"), g.Get(T_("Chat")) }, { T_("CommitMethod"), g.In(T_("CommitMethod")) } };
			Args.Add(FArg(T_("Text"), Text));
			g.CallNode(*(HudFunc + T_(CHAT_COMMIT)), Args);
		};
		g.If(g.Call(T_(KML "BooleanAND"), { { T_("A"), Is }, { T_("B"), Enter } }), [&]
		{
			UEdGraphPin* None = g.Call(T_(KTXT "Conv_StringToText"), { { T_("InString"), T_("") } });
			g.CallNode(T_("OnCommand"), { { T_("Text"), Str } });
			g.CallNode(T_("/Script/UMG.EditableTextBox:SetText"), { { T_("self"), g.GetOf(Hud, T_("NewChatEdit"), g.Get(T_("Chat"))) }, { T_("InText"), None } });
			Pass(None);
		}, [&] { Pass(g.In(T_("Text"))); });
	}
	{
		G& g = Hook;
		g.Set(T_("Chat"), g.In(T_("InChat")));
		UEdGraphPin* Box = g.GetOf(Hud, T_("NewChatEdit"), g.Get(T_("Chat")));
		// All handlers go, not only the game's: a handler of another mod that also passes text on would send every message twice.
		g.ClearDelegate(Edit(), T_("OnTextCommitted"), Box);
		g.BindDelegate(Edit(), T_("OnTextCommitted"), Box, T_("OnCommit"));
	}
	{
		G& g = Unhook;
		g.If(Valid(g, g.Get(T_("Chat"))), [&]
		{
			UEdGraphPin* Box = g.GetOf(Hud, T_("NewChatEdit"), g.Get(T_("Chat")));
			g.ClearDelegate(Edit(), T_("OnTextCommitted"), Box);
			g.BindDelegate(Edit(), T_("OnTextCommitted"), Box, T_(CHAT_COMMIT), g.Get(T_("Chat")));
		});
	}
	{ G g = G::Event(BP, T_("ReceiveEndPlay"), AActor::StaticClass()); g.CallNode(T_("Expire")); g.CallNode(T_("Unhook")); }
	if (!G::CompileAndSave(BP)) { return; }

	UClass* ChatC = BP->GeneratedClass;
	UBlueprint* Init = G::NewBlueprint(T_("/Game/_ChatLoadouts/InitSpacerig"), AActor::StaticClass(), false);
	G::Member(Init, T_("Hooked"), TArr(TObj(Hud)));
	G Poll = G::Function(Init, T_("Poll"), {}, {});
	FKismetEditorUtilities::GenerateBlueprintSkeleton(Init, true);
	{
		G& g = Poll;
		UEdGraphPin* Found = g.Call(T_("/Script/UMG.WidgetBlueprintLibrary:GetAllWidgetsOfClass"), { { T_("WidgetClass"), (UObject*)Hud }, { T_("TopLevelOnly"), T_("false") } }, T_("FoundWidgets"));
		g.ForEach(Found, [&](UEdGraphPin* W, UEdGraphPin*)
		{
			UEdGraphPin* Chat = g.CastTo(Hud, W);
			UEdGraphPin* Known = g.Call(T_(KARR "Array_Contains"), { { T_("TargetArray"), g.Get(T_("Hooked")) }, { T_("ItemToFind"), Chat } });
			g.If(Known, []{}, [&]
			{
				g.CallNode(T_(KARR "Array_Add"), { { T_("TargetArray"), g.Get(T_("Hooked")) }, { T_("NewItem"), Chat } });
				UEdGraphPin* At = g.Call(T_(KML "MakeTransform"));
				UEdGraphPin* A = g.Call(T_(GPS "BeginDeferredActorSpawnFromClass"), { { T_("ActorClass"), (UObject*)ChatC }, { T_("SpawnTransform"), At }, { T_("CollisionHandlingOverride"), T_("AlwaysSpawn") }, { T_("Owner"), g.Self() } });
				g.CallNode(T_(GPS "FinishSpawningActor"), { { T_("Actor"), A }, { T_("SpawnTransform"), At } });
				UEdGraphPin* Mine = g.CastTo(ChatC, A);
				g.CallNode(*(ChatC->GetPathName() + T_(":Hook")), { { T_("self"), Mine }, { T_("InChat"), Chat } });
			});
		});
	}
	{
		// The game may build the chat widget late or again (class change), so keep looking.
		G g = G::Event(Init, T_("ReceiveBeginPlay"), AActor::StaticClass());
		g.CallNode(T_(KSL "K2_SetTimer"), { { T_("Object"), g.Self() }, { T_("FunctionName"), T_("Poll") }, { T_("Time"), T_("0.5") }, { T_("bLooping"), T_("true") } });
	}
	G::CompileAndSave(Init);
}
