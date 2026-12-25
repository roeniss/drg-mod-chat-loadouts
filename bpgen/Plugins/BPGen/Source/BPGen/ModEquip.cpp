// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
#include "Mod.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Engine/Blueprint.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/BlueprintFunctionLibrary.h"

typedef FGraphBuilder G;
#define FSD_ "/Script/FSD."
#define GEAR FSD_ "UpgradableGearComponent:"
#define TXT "/Game/_ChatLoadouts/CB_Text.CB_Text_C:"
static UClass* Cls(const TCHAR* Name) { UClass* C = FindObject<UClass>(ANY_PACKAGE, Name); check(C); return C; }

/** CB_Equip: finds the weapon and upgrades a command names, and equips them. Owned items only; it never buys anything. */
void BuildEquip()
{
	UClass* Item = Cls(T_("ItemID")); UClass* Upgrade = Cls(T_("ItemUpgrade")); UClass* Klass = Cls(T_("PlayerCharacterID"));
	UClass* PcC = Cls(T_("FSDPlayerController")); UClass* PsC = Cls(T_("FSDPlayerState"));
	UClass* GearC = Cls(T_("UpgradableGearComponent")); UClass* Base = APlayerController::StaticClass();
	UScriptStruct* Tier = FindObject<UScriptStruct>(ANY_PACKAGE, T_("UpgradeTier"));
	UBlueprint* BP = G::NewBlueprint(T_("/Game/_ChatLoadouts/CB_Equip"), UBlueprintFunctionLibrary::StaticClass(), true);

	G Weapons = G::Function(BP, T_("Weapons"), { { T_("PC"), TObj(Base) } },
		{ { T_("Ok"), TBool() }, { T_("Items"), TArr(TObj(Item)) }, { T_("Names"), TArr(TStr()) }, { T_("Locals"), TArr(TStr()) }, { T_("Mine"), TInt() }, { T_("Prims"), TArr(TBool()) }, { T_("Classes"), TArr(TObj(Klass)) }, { T_("PS"), TObj(PsC) } });
	G UpName = G::Function(BP, T_("UpgradeName"), { { T_("Upgrade"), TObj(Upgrade) } }, { { T_("Out"), TStr() }, { T_("Local"), TStr() } });
	G AllOcs = G::Function(BP, T_("Overclocks"), { { T_("PC"), TObj(Base) }, { T_("ItemClass"), TClass(AActor::StaticClass()) }, { T_("Class"), TObj(Klass) } }, { { T_("Ups"), TArr(TObj(Upgrade)) }, { T_("Names"), TArr(TStr()) }, { T_("Locals"), TArr(TStr()) } });
	G Resolve = G::Function(BP, T_("Resolve"), { { T_("PC"), TObj(Base) }, { T_("Text"), TStr() } },
		{ { T_("Ok"), TBool() }, { T_("Error"), TStr() }, { T_("Item"), TObj(Item) }, { T_("Primary"), TBool() }, { T_("Name"), TStr() }, { T_("OcName"), TStr() }, { T_("ItemClass"), TClass(AActor::StaticClass()) },
		  { T_("Ups"), TArr(TObj(Upgrade)) }, { T_("Notes"), TArr(TStr()) }, { T_("Class"), TObj(Klass) }, { T_("Mine"), TBool() }, { T_("PS"), TObj(PsC) } });
	G Apply = G::Function(BP, T_("Apply"), { { T_("PC"), TObj(Base) }, { T_("Item"), TObj(Item) }, { T_("Primary"), TBool() }, { T_("ItemClass"), TClass(AActor::StaticClass()) },
		{ T_("Ups"), TArr(TObj(Upgrade)) }, { T_("Class"), TObj(Klass) }, { T_("Mine"), TBool() }, { T_("PS"), TObj(PsC) } }, { { T_("Done"), TInt() }, { T_("WeaponOk"), TBool() } });
	G Other = G::Function(BP, T_("ApplyOther"), { { T_("PC"), TObj(Base) }, { T_("Item"), TObj(Item) }, { T_("Primary"), TBool() }, { T_("ItemClass"), TClass(AActor::StaticClass()) },
		{ T_("Ups"), TArr(TObj(Upgrade)) }, { T_("Class"), TObj(Klass) } }, { { T_("Done"), TInt() }, { T_("WeaponOk"), TBool() } });
	G Mate = G::Function(BP, T_("Teammate"), { { T_("PC"), TObj(Base) }, { T_("Query"), TStr() } },
		{ { T_("Ok"), TBool() }, { T_("Error"), TStr() }, { T_("Who"), TStr() }, { T_("Parts"), TArr(TStr()) }, { T_("Notes"), TArr(TStr()) } });
	G RunCmd = G::Function(BP, T_("RunCommand"), { { T_("PC"), TObj(Base) }, { T_("Text"), TStr() } }, { { T_("Lines"), TArr(TStr()) } });

	auto Valid = [](G& g, UEdGraphPin* O) { return g.Call(T_(KSL "IsValid"), { { T_("Object"), O } }); };
	auto Eq = [](G& g, UEdGraphPin* A, const TCHAR* B) { return g.Call(T_(KSTR "EqualEqual_StriStri"), { { T_("A"), A }, { T_("B"), B } }); };
	auto Cat = [](G& g, TArray<FArg> Parts)
	{
		UEdGraphPin* Out = nullptr;
		for (FArg& P : Parts)
		{
			P.Name = T_("B");
			FArg A(T_("A"), T_("")); if (Out) { A = FArg(T_("A"), Out); }
			Out = g.Call(T_(KSTR "Concat_StrStr"), { A, P });
		}
		return Out;
	};
	auto S = [](const TCHAR* L) { return FArg(T_("B"), L); };
	auto V = [](UEdGraphPin* P) { return FArg(T_("B"), P); };
	auto AddTo = [](G& g, const TCHAR* Var, UEdGraphPin* What) { g.CallNode(T_(KARR "Array_Add"), { { T_("TargetArray"), g.Get(Var) }, { T_("NewItem"), What } }); };
	auto Count = [](G& g, UEdGraphPin* A) { return g.Call(T_(KARR "Array_Length"), { { T_("TargetArray"), A } }); };
	auto At = [](G& g, UEdGraphPin* A, UEdGraphPin* I) { return g.Call(T_(KARR "Array_Get"), { { T_("TargetArray"), A }, { T_("Index"), I } }, T_("Item")); };
	auto Str = [](G& g, UEdGraphPin* I) { return g.Call(T_(KSTR "Conv_IntToString"), { { T_("InInt"), I } }); };
	auto Status = [](G& g, UEdGraphPin* PC, UEdGraphPin* C, UEdGraphPin* U, UEdGraphPin* K)
	{ return g.Call(T_(GEAR "GetItemUpgradeStatus"), { { T_("WorldContextObject"), PC }, { T_("itemClass"), C }, { T_("ItemUpgrade"), U }, { T_("characterID"), K } }); };

	{
		// Weapons of every class: the current class first (the first Mine entries), primaries before secondaries.
		// Any missing piece of the current class ends here with Ok = false.
		G& g = Weapons;
		g.Local(T_("I"), TArr(TObj(Item))); g.Local(T_("N"), TArr(TStr())); g.Local(T_("M"), TInt()); g.Local(T_("Pr"), TArr(TBool())); g.Local(T_("Cs"), TArr(TObj(Klass))); g.Local(T_("Ks"), TArr(TObj(Klass))); g.Local(T_("List"), TObj(Cls(T_("InventoryList")))); g.Local(T_("Loc"), TStr()); g.Local(T_("En"), TStr()); g.Local(T_("Ls"), TArr(TStr()));
		g.If(Valid(g, g.In(T_("PC"))), []{}, [&] { g.Return({ { T_("Ok"), T_("false") } }); });
		UEdGraphPin* PS = g.CastTo(PsC, g.GetOf(Base, T_("PlayerState"), g.In(T_("PC"))));
		UEdGraphPin* K = g.Call(T_(FSD_ "FSDPlayerState:GetSelectedCharacterID"), { { T_("self"), PS } });
		UEdGraphPin* Inv = g.Call(T_(FSD_ "ActorFunctionLibrary:GetHeroInventoryList"), { { T_("characterID"), K } });
		g.If(g.Call(T_(KML "BooleanAND"), { { T_("A"), Valid(g, K) }, { T_("B"), Valid(g, Inv) } }), []{}, [&] { g.Return({ { T_("Ok"), T_("false") } }); });
		AddTo(g, T_("Ks"), K);
		UEdGraphPin* Game = g.Call(T_(FSD_ "GameFunctionLibrary:GetFSDGameData"));
		g.If(Valid(g, Game), [&]
		{
			UEdGraphPin* Set = g.GetOf(Cls(T_("GameData")), T_("CharacterSettings"), Game);
			g.If(Valid(g, Set), [&]
			{
				g.ForEach(g.GetOf(Cls(T_("CharacterSettings")), T_("PlayerCharacterIDs"), Set), [&](UEdGraphPin* C, UEdGraphPin*)
				{ g.If(Valid(g, C), [&] { g.CallNode(T_(KARR "Array_AddUnique"), { { T_("TargetArray"), g.Get(T_("Ks")) }, { T_("NewItem"), C } }); }); });
			});
		});
		g.ForEach(g.Get(T_("Ks")), [&](UEdGraphPin* K2, UEdGraphPin* Nr)
		{
			auto First = [&] { return g.Call(T_(KML "EqualEqual_IntInt"), { { T_("A"), Nr }, { T_("B"), T_("0") } }); };
			g.Set(T_("List"), g.Call(T_(FSD_ "ActorFunctionLibrary:GetHeroInventoryList"), { { T_("characterID"), K2 } }));
			g.If(Valid(g, g.Get(T_("List"))), [&]
			{
				for (const TCHAR* Kind : { T_("PrimaryWeapon"), T_("SecondaryWeapon") })
				{
					g.ForEach(g.Call(T_(FSD_ "InventoryList:GetItemList"), { { T_("self"), g.Get(T_("List")) }, { T_("Category"), Kind } }), [&](UEdGraphPin* It, UEdGraphPin*)
					{
						g.If(Valid(g, It), [&]
						{
							g.Set(T_("En"), g.Call(T_(GEAR "GetGearSourceName"), { { T_("ItemID"), It } }));
							g.Set(T_("Loc"), T_(""));
							UEdGraphPin* Data = g.Call(T_(FSD_ "ItemID:GetItemData"), { { T_("self"), It } });
							g.If(Valid(g, Data), [&] { g.Set(T_("Loc"), g.Call(T_(KTXT "Conv_TextToString"), { { T_("InText"), g.GetOf(Cls(T_("ItemData")), T_("Name"), Data) } })); });
							g.If(Eq(g, g.Get(T_("Loc")), T_("")), [&]
							{
								UEdGraphPin* Comp = g.Call(T_(FSD_ "ActorFunctionLibrary:GetComponentFromClass"), { { T_("Actor"), g.Call(T_(FSD_ "ItemID:GetActorClass"), { { T_("self"), It } }) }, { T_("ComponentClass"), (UObject*)GearC } });
								g.If(Valid(g, Comp), [&]
								{ g.Set(T_("Loc"), g.Call(T_(KTXT "Conv_TextToString"), { { T_("InText"), g.Call(T_(GEAR "GetGearName"), { { T_("self"), g.CastTo(GearC, Comp) } }) } })); });
							});
							AddTo(g, T_("I"), It);
							AddTo(g, T_("Cs"), K2);
							g.CallNode(T_(KARR "Array_Add"), { { T_("TargetArray"), g.Get(T_("Pr")) }, { T_("NewItem"), FCString::Strcmp(Kind, T_("PrimaryWeapon")) == 0 ? T_("true") : T_("false") } });
							AddTo(g, T_("Ls"), g.Get(T_("Loc")));
							g.If(Eq(g, g.Get(T_("En")), T_("")), [&] { g.Set(T_("En"), g.Get(T_("Loc"))); });   // no English name
							AddTo(g, T_("N"), g.Get(T_("En")));
						});
					});
				}
			});
			g.If(First(), [&] { g.Set(T_("M"), Count(g, g.Get(T_("I")))); });
		});
		g.Return({ { T_("Ok"), T_("true") }, { T_("Items"), g.Get(T_("I")) }, { T_("Names"), g.Get(T_("N")) }, { T_("Locals"), g.Get(T_("Ls")) }, { T_("Mine"), g.Get(T_("M")) }, { T_("Prims"), g.Get(T_("Pr")) }, { T_("Classes"), g.Get(T_("Cs")) }, { T_("PS"), PS } });
	}
	{
		G& g = UpName;
		g.Local(T_("Src"), TStr());
		g.Set(T_("Src"), g.Call(T_(FSD_ "ItemUpgrade:GetSourceName"), { { T_("self"), g.In(T_("Upgrade")) } }));
		UEdGraphPin* Name = g.Call(T_(KTXT "Conv_TextToString"), { { T_("InText"), g.Call(T_(FSD_ "ItemUpgrade:GetUpgradeName"), { { T_("Upgrade"), g.In(T_("Upgrade")) } }) } });
		g.If(Eq(g, g.Get(T_("Src")), T_("")), [&] { g.Return({ { T_("Out"), Name }, { T_("Local"), Name } }); });   // no English name
		g.Return({ { T_("Out"), g.Get(T_("Src")) }, { T_("Local"), Name } });
	}
	{
		// Owned overclocks first, then every other one from the weapon's overclock bank, so a missing one can be reported by name.
		G& g = AllOcs;
		g.Local(T_("U"), TArr(TObj(Upgrade))); g.Local(T_("N"), TArr(TStr())); g.Local(T_("Ls"), TArr(TStr())); g.Local(T_("Keys"), TArr(TObj(Cls(T_("OverclockUpgrade")))));
		UEdGraphPin* Owned = g.Call(T_(GEAR "GetEquippableOverclocks"), { { T_("WorldContextObject"), g.In(T_("PC")) }, { T_("itemClass"), g.In(T_("ItemClass")) }, { T_("characterID"), g.In(T_("Class")) } });
		g.ForEach(Owned, [&](UEdGraphPin* U, UEdGraphPin*) { g.If(Valid(g, U), [&] { AddTo(g, T_("U"), U); }); });
		UEdGraphPin* Comp = g.Call(T_(FSD_ "ActorFunctionLibrary:GetComponentFromClass"), { { T_("Actor"), g.In(T_("ItemClass")) }, { T_("ComponentClass"), (UObject*)GearC } });
		g.If(Valid(g, Comp), [&]
		{
			UEdGraphPin* Bank = g.GetOf(GearC, T_("OverclockBank"), g.CastTo(GearC, Comp));
			g.If(Valid(g, Bank), [&]
			{
				g.Set(T_("Keys"), g.Call(T_("/Script/Engine.BlueprintMapLibrary:Map_Keys"), { { T_("TargetMap"), g.GetOf(Cls(T_("OverclockBank")), T_("Overclocks"), Bank) } }, T_("Keys")));
			});
		});
		g.ForEach(g.Get(T_("Keys")), [&](UEdGraphPin* U, UEdGraphPin*)
		{ g.If(Valid(g, U), [&] { g.CallNode(T_(KARR "Array_AddUnique"), { { T_("TargetArray"), g.Get(T_("U")) }, { T_("NewItem"), U } }); }); });
		g.ForEach(g.Get(T_("U")), [&](UEdGraphPin* U, UEdGraphPin*)
		{
			UEdGraphNode* Nm = g.CallNode(T_("UpgradeName"), { { T_("Upgrade"), U } });
			AddTo(g, T_("N"), g.Pin(Nm, T_("Out"), true));
			AddTo(g, T_("Ls"), g.Pin(Nm, T_("Local"), true));
		});
		g.Return({ { T_("Ups"), g.Get(T_("U")) }, { T_("Names"), g.Get(T_("N")) }, { T_("Locals"), g.Get(T_("Ls")) } });
	}
	{
		// Reads only. Ok = false means the whole command must change nothing.
		G& g = Resolve;
		g.Local(T_("Picked"), TArr(TObj(Upgrade))); g.Local(T_("Ns"), TArr(TStr())); g.Local(T_("D"), TInt()); g.Local(T_("Nm"), TStr()); g.Local(T_("Opts"), TArr(TObj(Upgrade)));
		g.Local(T_("Ix"), TInt()); g.Local(T_("Wx"), TInt()); g.Local(T_("Own"), TArr(TInt())); g.Local(T_("UpN"), TStr()); g.Local(T_("Oc"), TStr());
		auto Fail = [&](UEdGraphPin* Why) { g.Return({ { T_("Ok"), T_("false") }, { T_("Error"), Why } }); };
		UEdGraphNode* P = g.CallNode(T_(TXT "ParsePart"), { { T_("Text"), g.In(T_("Text")) } });
		UEdGraphPin* W = g.Pin(P, T_("Weapon"), true); UEdGraphPin* Code = g.Pin(P, T_("Code"), true); UEdGraphPin* OC = g.Pin(P, T_("OC"), true);
		g.If(g.Pin(P, T_("Ok"), true), []{}, [&]
		{
			g.If(Eq(g, g.Pin(P, T_("Error"), true), T_("code")), [&]
			{ Fail(Cat(g, { S(T_("'")), V(W), S(T_("': needs 5 upgrade digits (0-3)\nExample: /b warthog 21222 light")) })); });
			Fail(Cat(g, { S(T_("Weapon name missing\nExample: /b warthog 21222 light")) }));
		});
		UEdGraphNode* L = g.CallNode(T_("Weapons"), { { T_("PC"), g.In(T_("PC")) } });
		g.If(g.Pin(L, T_("Ok"), true), []{}, [&] { Fail(Cat(g, { S(T_("Not ready yet. Try again in a moment.")) })); });
		UEdGraphPin* Names = g.Pin(L, T_("Names"), true);
		UEdGraphNode* F = g.CallNode(T_(TXT "FindName"), { { T_("Names"), Names }, { T_("Locals"), g.Pin(L, T_("Locals"), true) }, { T_("Query"), W } });
		g.Set(T_("Wx"), g.Pin(F, T_("Index"), true));
		auto Less0 = [&](const TCHAR* Var) { return g.Call(T_(KML "Less_IntInt"), { { T_("A"), g.Get(Var) }, { T_("B"), T_("0") } }); };
		auto Hits = [&](UEdGraphNode* N) { return g.Call(T_(KML "Greater_IntInt"), { { T_("A"), Count(g, g.Pin(N, T_("Hits"), true)) }, { T_("B"), T_("0") } }); };
		auto JoinHits = [&](UEdGraphPin* All, UEdGraphNode* N) { return V(g.Call(T_(TXT "JoinNames"), { { T_("Names"), All }, { T_("Hits"), g.Pin(N, T_("Hits"), true) } }, T_("Out"))); };
		// Equally good names of several classes: the current class wins.
		g.If(Less0(T_("Wx")), [&]
		{
			g.ForEach(g.Pin(F, T_("Hits"), true), [&](UEdGraphPin* H, UEdGraphPin*)
			{ g.If(g.Call(T_(KML "Less_IntInt"), { { T_("A"), H }, { T_("B"), g.Pin(L, T_("Mine"), true) } }), [&] { AddTo(g, T_("Own"), H); g.Set(T_("Wx"), H); }); });
			auto Owned = [&](const TCHAR* Op, const TCHAR* N) { return g.Call(Op, { { T_("A"), Count(g, g.Get(T_("Own"))) }, { T_("B"), N } }); };
			g.If(Owned(T_(KML "Greater_IntInt"), T_("1")), [&]
			{ Fail(Cat(g, { S(T_("'")), V(W), S(T_("' matches several:")), V(g.Call(T_(TXT "JoinNames"), { { T_("Names"), Names }, { T_("Hits"), g.Get(T_("Own")) } }, T_("Out"))) })); });
			g.If(Less0(T_("Wx")), [&]
			{
				g.If(Hits(F), [&] { Fail(Cat(g, { S(T_("'")), V(W), S(T_("' matches several:")), JoinHits(Names, F) })); });
				Fail(Cat(g, { S(T_("'")), V(W), S(T_("': no such weapon\nSee /b list")) }));
			});
		});
		UEdGraphPin* It = At(g, g.Pin(L, T_("Items"), true), g.Get(T_("Wx")));
		UEdGraphPin* K = At(g, g.Pin(L, T_("Classes"), true), g.Get(T_("Wx")));
		UEdGraphPin* IsMine = g.Call(T_(KML "Less_IntInt"), { { T_("A"), g.Get(T_("Wx")) }, { T_("B"), g.Pin(L, T_("Mine"), true) } });
		g.Set(T_("Nm"), At(g, Names, g.Get(T_("Wx"))));
		// "ScoutID" -> "Scout"; shown only when it is not the class being played.
		g.If(IsMine, []{}, [&]
		{
			UEdGraphPin* Who = g.Call(T_(KSTR "Replace"), { { T_("SourceString"), g.Call(T_(KSL "GetObjectName"), { { T_("Object"), K } }) }, { T_("From"), T_("ID") }, { T_("To"), T_("") } });
			g.Set(T_("Nm"), Cat(g, { V(g.Get(T_("Nm"))), S(T_(" (")), V(Who), S(T_(")")) }));
		});
		UEdGraphPin* C = g.Call(T_(FSD_ "ItemID:GetActorClass"), { { T_("self"), It } });
		g.If(g.Call(T_(GEAR "IsItemOwned"), { { T_("WorldContextObject"), g.In(T_("PC")) }, { T_("Item"), It } }), []{},
			[&] { Fail(Cat(g, { V(g.Get(T_("Nm"))), S(T_(": you do not own this weapon.")) })); });
		g.If(g.Call(T_(KSL "IsValidClass"), { { T_("Class"), C } }), []{}, [&] { Fail(Cat(g, { V(g.Get(T_("Nm"))), S(T_(": could not read this weapon.")) })); });
		g.ForEach(g.Call(T_(GEAR "GetItemUpgradeTiers"), { { T_("itemClass"), C } }), [&](UEdGraphPin* T, UEdGraphPin* I)
		{
			g.Set(T_("D"), g.Call(T_(KSTR "Conv_StringToInt"), { { T_("InString"), g.Call(T_(KSTR "GetSubstring"), { { T_("SourceString"), Code }, { T_("StartIndex"), I }, { T_("Length"), T_("1") } }) } }));
			g.Set(T_("Opts"), g.Field(Tier, T, T_("Upgrades")));
			auto TierNo = [&] { return V(Str(g, g.Call(T_(KML "Add_IntInt"), { { T_("A"), I }, { T_("B"), T_("1") } }))); };
			g.If(g.Call(T_(KML "Greater_IntInt"), { { T_("A"), g.Get(T_("D")) }, { T_("B"), T_("0") } }), [&]
			{
				g.If(g.Call(T_(KML "Greater_IntInt"), { { T_("A"), g.Get(T_("D")) }, { T_("B"), Count(g, g.Get(T_("Opts"))) } }), [&]
				{ AddTo(g, T_("Ns"), Cat(g, { S(T_("T")), TierNo(), S(T_(": no option ")), V(Str(g, g.Get(T_("D")))) })); }, [&]
				{
					UEdGraphPin* U = At(g, g.Get(T_("Opts")), g.Call(T_(KML "Subtract_IntInt"), { { T_("A"), g.Get(T_("D")) }, { T_("B"), T_("1") } }));
					g.If(g.Call(T_(KML "GreaterEqual_ByteByte"), { { T_("A"), Status(g, g.In(T_("PC")), C, U, K) }, { T_("B"), T_("3") } }), [&]
					{
						g.If(g.Call(T_(GEAR "IsTierUnLocked"), { { T_("WorldContextObject"), g.In(T_("PC")) }, { T_("itemClass"), C }, { T_("tierIndex"), I }, { T_("characterID"), K } }), [&] { AddTo(g, T_("Picked"), U); },
							[&] { AddTo(g, T_("Ns"), Cat(g, { S(T_("T")), TierNo(), S(T_(" is still locked")) })); });
					}, [&]
					{
						g.Set(T_("UpN"), g.Call(T_("UpgradeName"), { { T_("Upgrade"), U } }, T_("Out")));
						AddTo(g, T_("Ns"), Cat(g, { S(T_("T")), TierNo(), S(T_(" not owned: ")), V(g.Get(T_("UpN"))) }));
					});
				});
			});
		});
		g.If(Eq(g, OC, T_("")), []{}, [&]
		{
			UEdGraphNode* O = g.CallNode(T_("Overclocks"), { { T_("PC"), g.In(T_("PC")) }, { T_("ItemClass"), C }, { T_("Class"), K } });
			UEdGraphPin* All = g.Pin(O, T_("Names"), true);
			UEdGraphNode* X = g.CallNode(T_(TXT "FindName"), { { T_("Names"), All }, { T_("Locals"), g.Pin(O, T_("Locals"), true) }, { T_("Query"), OC } });
			g.Set(T_("Ix"), g.Pin(X, T_("Index"), true));
			g.If(Less0(T_("Ix")), [&]
			{
				g.If(Hits(X), [&] { Fail(Cat(g, { S(T_("OC '")), V(OC), S(T_("' matches several:")), JoinHits(All, X) })); });
				Fail(Cat(g, { S(T_("OC '")), V(OC), S(T_("' not found. Overclocks:\n- ")), V(g.Call(T_(KSTR "JoinStringArray"), { { T_("SourceArray"), All }, { T_("Separator"), T_("\n- ") } })) }));
			});
			UEdGraphPin* U = At(g, g.Pin(O, T_("Ups"), true), g.Get(T_("Ix")));
			UEdGraphPin* May = g.Call(T_(KML "BooleanAND"), { { T_("A"), g.Call(T_(GEAR "CanItemOverclock"), { { T_("WorldContextObject"), g.In(T_("PC")) }, { T_("itemClass"), C } }) },
				{ T_("B"), g.Call(T_(GEAR "IsOverclockingEnabled"), { { T_("WorldContextObject"), g.In(T_("PC")) }, { T_("characterID"), K }, { T_("itemClass"), C } }) } });
			g.If(g.Call(T_(KML "GreaterEqual_ByteByte"), { { T_("A"), Status(g, g.In(T_("PC")), C, U, K) }, { T_("B"), T_("3") } }), [&]
			{
				g.If(May, [&] { AddTo(g, T_("Picked"), U); g.Set(T_("Oc"), At(g, All, g.Get(T_("Ix")))); }, [&] { AddTo(g, T_("Ns"), Cat(g, { S(T_("overclocks are still locked for this weapon")) })); });
			}, [&] { AddTo(g, T_("Ns"), Cat(g, { S(T_("OC not owned: ")), V(At(g, All, g.Get(T_("Ix")))) })); });
		});
		UEdGraphPin* Prim = At(g, g.Pin(L, T_("Prims"), true), g.Get(T_("Wx")));
		g.Return({ { T_("Ok"), T_("true") }, { T_("Item"), It }, { T_("Primary"), Prim }, { T_("Name"), g.Get(T_("Nm")) }, { T_("OcName"), g.Get(T_("Oc")) }, { T_("ItemClass"), C },
			{ T_("Ups"), g.Get(T_("Picked")) }, { T_("Notes"), g.Get(T_("Ns")) }, { T_("Class"), K }, { T_("Mine"), IsMine }, { T_("PS"), g.Pin(L, T_("PS"), true) } });
	}
	{
		G& g = Apply;
		g.Local(T_("N"), TInt());
		g.If(g.In(T_("Mine")), []{}, [&]
		{
			UEdGraphNode* A = g.CallNode(T_("ApplyOther"), { { T_("PC"), g.In(T_("PC")) }, { T_("Item"), g.In(T_("Item")) }, { T_("Primary"), g.In(T_("Primary")) }, { T_("ItemClass"), g.In(T_("ItemClass")) }, { T_("Ups"), g.In(T_("Ups")) }, { T_("Class"), g.In(T_("Class")) } });
			g.Return({ { T_("Done"), g.Pin(A, T_("Done"), true) }, { T_("WeaponOk"), g.Pin(A, T_("WeaponOk"), true) } });
		});
		UEdGraphPin* Save = g.Call(T_(FSD_ "GameFunctionLibrary:GetFSDSaveGame"), { { T_("WorldContextObject"), g.In(T_("PC")) } });
		g.If(Valid(g, Save), []{}, [&] { g.Return({ { T_("Done"), T_("0") } }); });
		g.CallNode(T_(FSD_ "FSDSaveGame:SetIgnoreRandomLoadout"), { { T_("self"), Save }, { T_("inIgnoreRandomLoadout"), T_("true") } });
		auto SetItem = [&](const TCHAR* Kind) { g.CallNode(T_(FSD_ "FSDSaveGame:SetEquippedItemID"), { { T_("self"), Save }, { T_("Category"), Kind }, { T_("PlayerId"), g.In(T_("Class")) }, { T_("Item"), g.In(T_("Item")) } }); };
		g.If(g.In(T_("Primary")), [&] { SetItem(T_("PrimaryWeapon")); }, [&] { SetItem(T_("SecondaryWeapon")); });
		g.ForEach(g.In(T_("Ups")), [&](UEdGraphPin* U, UEdGraphPin*) { g.CallNode(T_(FSD_ "ItemUpgrade:EquipUpgrade"), { { T_("self"), U }, { T_("itemClass"), g.In(T_("ItemClass")) }, { T_("PlayerState"), g.In(T_("PS")) } }); });
		UEdGraphPin* Comp = g.GetOf(PsC, T_("SaveGameStateComponent"), g.In(T_("PS")));
		g.If(Valid(g, Comp), [&] { g.CallNode(T_(FSD_ "SaveGameStateComponent:RefreshLoadoutFromSave"), { { T_("self"), Comp }, { T_("characterID"), g.In(T_("Class")) } }); });
		g.CallNode(T_(FSD_ "FSDSaveGame:SaveToDisk"), { { T_("self"), Save } });
		g.CallNode(T_(FSD_ "FSDSaveGame:SetIgnoreRandomLoadout"), { { T_("self"), Save }, { T_("inIgnoreRandomLoadout"), T_("false") } });
		// Count what the game says is equipped now, not what was asked for.
		g.ForEach(g.In(T_("Ups")), [&](UEdGraphPin* U, UEdGraphPin*)
		{
			g.If(g.Call(T_(KML "EqualEqual_ByteByte"), { { T_("A"), Status(g, g.In(T_("PC")), g.In(T_("ItemClass")), U, g.In(T_("Class"))) }, { T_("B"), T_("4") } }),
				[&] { g.Set(T_("N"), g.Call(T_(KML "Add_IntInt"), { { T_("A"), g.Get(T_("N")) }, { T_("B"), T_("1") } })); });
		});
		g.Return({ { T_("Done"), g.Get(T_("N")) }, { T_("WeaponOk"), g.Call(T_(GEAR "IsItemEquipped"), { { T_("WorldContextObject"), g.In(T_("PC")) }, { T_("ItemID"), g.In(T_("Item")) } }) } });
	}
	{
		// A class that is not being played: ItemUpgrade.EquipUpgrade works through the player state, so the class's saved
		// loadout is read, changed and written back instead. Everything that was not asked for keeps its value.
		G& g = Other;
		UScriptStruct* Copy = FindObject<UScriptStruct>(ANY_PACKAGE, T_("LoadoutCopy")); UScriptStruct* Items = FindObject<UScriptStruct>(ANY_PACKAGE, T_("ItemLoadout")); UScriptStruct* UpLo = FindObject<UScriptStruct>(ANY_PACKAGE, T_("UpgradeLoadout")); UScriptStruct* Sel = FindObject<UScriptStruct>(ANY_PACKAGE, T_("ItemUpgradeSelection"));
		UScriptStruct* Guid = TBaseStructure<FGuid>::Get(); UClass* Asset = Cls(T_("SavableDataAsset")); UClass* OcC = Cls(T_("OverclockUpgrade"));
		g.Local(T_("N"), TInt()); g.Local(T_("L"), TStruct(Copy)); g.Local(T_("It"), TStruct(Items)); g.Local(T_("Ul"), TStruct(UpLo)); g.Local(T_("M"), TMapOf(TStruct(Guid), TStruct(Sel)));
		g.Local(T_("Se"), TStruct(Sel)); g.Local(T_("Us"), TArr(TStruct(Guid))); g.Local(T_("Oc"), TStruct(Guid)); g.Local(T_("Id"), TStruct(Guid));
		g.Local(T_("Fresh"), TArr(TStruct(Guid))); g.Local(T_("Pick"), TStruct(Guid)); g.Local(T_("Zero"), TStruct(Guid)); g.Local(T_("New"), TBool());
		auto IdOf = [&](UEdGraphPin* A) { return g.GetOf(Asset, T_("SavegameID"), A); };
		UEdGraphPin* K = g.In(T_("Class"));
		UEdGraphPin* Save = g.Call(T_(FSD_ "GameFunctionLibrary:GetFSDSaveGame"), { { T_("WorldContextObject"), g.In(T_("PC")) } });
		g.If(Valid(g, Save), []{}, [&] { g.Return({ { T_("Done"), T_("0") } }); });
		g.CallNode(T_(FSD_ "FSDSaveGame:SetIgnoreRandomLoadout"), { { T_("self"), Save }, { T_("inIgnoreRandomLoadout"), T_("true") } });
		g.Set(T_("L"), g.Call(T_(FSD_ "LoadoutFunctionLibrary:GetCurrentLoadout"), { { T_("WorldContextObject"), g.In(T_("PC")) }, { T_("PlayerId"), K } }));
		g.Set(T_("It"), g.Field(Copy, g.Get(T_("L")), T_("ItemLoadout")));
		g.Set(T_("Ul"), g.Field(Copy, g.Get(T_("L")), T_("UpgradeLoadout")));
		g.Set(T_("M"), g.Field(UpLo, g.Get(T_("Ul")), T_("Loadout")));
		g.Set(T_("Id"), IdOf(g.In(T_("Item"))));
		g.If(g.In(T_("Primary")), [&] { g.SetFields(Items, g.Get(T_("It")), { { T_("PrimaryWeapon"), g.Get(T_("Id")) } }); }, [&] { g.SetFields(Items, g.Get(T_("It")), { { T_("SecondaryWeapon"), g.Get(T_("Id")) } }); });
		UEdGraphNode* Old = g.CallNode(T_("/Script/Engine.BlueprintMapLibrary:Map_Find"), { { T_("TargetMap"), g.Get(T_("M")) }, { T_("Key"), g.Get(T_("Id")) } });
		g.If(g.Pin(Old, T_("ReturnValue"), true), [&] { g.Set(T_("Se"), g.Pin(Old, T_("Value"), true)); }, [&] { g.SetFields(Sel, g.Get(T_("Se")), { { T_("WeaponID"), g.Get(T_("Id")) } }); });
		g.Set(T_("Us"), g.Field(Sel, g.Get(T_("Se")), T_("EquippedUpgrades")));
		g.Set(T_("Oc"), g.Field(Sel, g.Get(T_("Se")), T_("EquippedOverclock")));
		// Place N of the list is tier N, an empty tier is an empty id: the list is written anew in tier order, each tier
		// with the chosen upgrade, else the one it had.
		g.ForEach(g.Call(T_(GEAR "GetItemUpgradeTiers"), { { T_("itemClass"), g.In(T_("ItemClass")) } }), [&](UEdGraphPin* T, UEdGraphPin*)
		{
			g.Set(T_("Pick"), g.Get(T_("Zero"))); g.Set(T_("New"), T_("false"));
			g.ForEach(g.Field(Tier, T, T_("Upgrades")), [&](UEdGraphPin* U, UEdGraphPin*)
			{
				g.If(Valid(g, U), [&]
				{
					g.If(g.Call(T_(KARR "Array_Contains"), { { T_("TargetArray"), g.In(T_("Ups")) }, { T_("ItemToFind"), U } }), [&] { g.Set(T_("Pick"), IdOf(U)); g.Set(T_("New"), T_("true")); }, [&]
					{
						UEdGraphPin* Had = g.Call(T_(KARR "Array_Contains"), { { T_("TargetArray"), g.Get(T_("Us")) }, { T_("ItemToFind"), IdOf(U) } });
						g.If(g.Call(T_(KML "BooleanAND"), { { T_("A"), Had }, { T_("B"), g.Call(T_(KML "Not_PreBool"), { { T_("A"), g.Get(T_("New")) } }) } }), [&] { g.Set(T_("Pick"), IdOf(U)); });
					});
				});
			});
			AddTo(g, T_("Fresh"), g.Get(T_("Pick")));
		});
		g.ForEach(g.In(T_("Ups")), [&](UEdGraphPin* U, UEdGraphPin*)
		{
			UEdGraphPin* IsOc = g.Call(T_(KML "ClassIsChildOf"), { { T_("TestClass"), g.Call(T_("/Script/Engine.GameplayStatics:GetObjectClass"), { { T_("Object"), U } }) }, { T_("ParentClass"), (UObject*)OcC } });
			g.If(IsOc, [&] { g.Set(T_("Oc"), IdOf(U)); });
		});
		g.SetFields(Sel, g.Get(T_("Se")), { { T_("EquippedUpgrades"), g.Get(T_("Fresh")) }, { T_("EquippedOverclock"), g.Get(T_("Oc")) } });
		g.CallNode(T_("/Script/Engine.BlueprintMapLibrary:Map_Add"), { { T_("TargetMap"), g.Get(T_("M")) }, { T_("Key"), g.Get(T_("Id")) }, { T_("Value"), g.Get(T_("Se")) } });
		g.SetFields(UpLo, g.Get(T_("Ul")), { { T_("Loadout"), g.Get(T_("M")) } });
		g.SetFields(Copy, g.Get(T_("L")), { { T_("ItemLoadout"), g.Get(T_("It")) }, { T_("UpgradeLoadout"), g.Get(T_("Ul")) } });
		g.CallNode(T_(FSD_ "LoadoutFunctionLibrary:SetCurrLoadout"), { { T_("WorldContextObject"), g.In(T_("PC")) }, { T_("PlayerId"), K }, { T_("newLoadout"), g.Get(T_("L")) } });
		g.CallNode(T_(FSD_ "FSDSaveGame:SaveToDisk"), { { T_("self"), Save } });
		g.CallNode(T_(FSD_ "FSDSaveGame:SetIgnoreRandomLoadout"), { { T_("self"), Save }, { T_("inIgnoreRandomLoadout"), T_("false") } });
		g.ForEach(g.In(T_("Ups")), [&](UEdGraphPin* U, UEdGraphPin*)
		{
			g.If(g.Call(T_(KML "EqualEqual_ByteByte"), { { T_("A"), Status(g, g.In(T_("PC")), g.In(T_("ItemClass")), U, K) }, { T_("B"), T_("4") } }),
				[&] { g.Set(T_("N"), g.Call(T_(KML "Add_IntInt"), { { T_("A"), g.Get(T_("N")) }, { T_("B"), T_("1") } })); });
		});
		auto Now = [&](const TCHAR* Kind)
		{
			UEdGraphPin* Is = g.Call(T_(FSD_ "FSDSaveGame:GetEquippedItemID"), { { T_("self"), Save }, { T_("Category"), Kind }, { T_("PlayerId"), K } });
			g.Return({ { T_("Done"), g.Get(T_("N")) }, { T_("WeaponOk"), g.Call(T_(KML "EqualEqual_ObjectObject"), { { T_("A"), Is }, { T_("B"), g.In(T_("Item")) } }) } });
		};
		g.If(g.In(T_("Primary")), [&] { Now(T_("PrimaryWeapon")); }, [&] { Now(T_("SecondaryWeapon")); });
	}
	{
		// The weapons of another player as "weapon digits overclock" parts, from what the game already shares with everyone.
		G& g = Mate;
		UScriptStruct* Sel = FindObject<UScriptStruct>(ANY_PACKAGE, T_("ItemUpgradeSelection")); UScriptStruct* Guid = TBaseStructure<FGuid>::Get(); UClass* Asset = Cls(T_("SavableDataAsset"));
		g.Local(T_("Ps"), TArr(TObj(APlayerState::StaticClass()))); g.Local(T_("Ns"), TArr(TStr())); g.Local(T_("Menu"), TArr(TStr())); g.Local(T_("Ix"), TInt()); g.Local(T_("Nm"), TStr());
		g.Local(T_("Main"), TStr()); g.Local(T_("Side"), TStr()); g.Local(T_("Code"), TStr()); g.Local(T_("Digit"), TInt()); g.Local(T_("Oc"), TStr()); g.Local(T_("Out"), TArr(TStr())); g.Local(T_("Notes2"), TArr(TStr()));
		auto Fail = [&](UEdGraphPin* Why) { g.Return({ { T_("Ok"), T_("false") }, { T_("Error"), Why } }); };
		auto Cmp = [&](const TCHAR* Op, UEdGraphPin* A, const TCHAR* B) { return g.Call(Op, { { T_("A"), A }, { T_("B"), B } }); };
		auto Same = [&](UEdGraphPin* A, UEdGraphPin* B) { return g.Call(T_("/Script/Engine.KismetGuidLibrary:EqualEqual_GuidGuid"), { { T_("A"), A }, { T_("B"), B } }); };
		auto IdOf = [&](UEdGraphPin* A) { return g.GetOf(Asset, T_("SavegameID"), A); };
		UEdGraphPin* State = g.Call(T_("/Script/Engine.GameplayStatics:GetGameState"), { { T_("WorldContextObject"), g.In(T_("PC")) } });
		g.If(Valid(g, State), []{}, [&] { Fail(Cat(g, { S(T_("Not ready yet. Try again in a moment.")) })); });
		g.ForEach(g.GetOf(AGameStateBase::StaticClass(), T_("PlayerArray"), State), [&](UEdGraphPin* P, UEdGraphPin*)
		{
			g.If(Valid(g, P), [&]
			{
				UEdGraphPin* Me = g.Call(T_(KML "EqualEqual_ObjectObject"), { { T_("A"), P }, { T_("B"), g.GetOf(Base, T_("PlayerState"), g.In(T_("PC"))) } });
				g.If(Me, []{}, [&]
				{
					AddTo(g, T_("Ps"), P);
					AddTo(g, T_("Ns"), g.Call(T_("/Script/Engine.PlayerState:GetPlayerName"), { { T_("self"), P } }));
					AddTo(g, T_("Menu"), Cat(g, { S(T_("\n- ")), V(Str(g, Count(g, g.Get(T_("Ps"))))), S(T_(": ")), V(g.Call(T_("/Script/Engine.PlayerState:GetPlayerName"), { { T_("self"), P } })) }));
				});
			});
		});
		g.If(Cmp(T_(KML "EqualEqual_IntInt"), Count(g, g.Get(T_("Ps"))), T_("0")), [&] { Fail(Cat(g, { S(T_("No other player here")) })); });
		auto Menu = [&](const TCHAR* First)
		{ Fail(Cat(g, { S(First), S(T_("\nType /b copy and a name or number:")), V(g.Call(T_(KSTR "JoinStringArray"), { { T_("SourceArray"), g.Get(T_("Menu")) }, { T_("Separator"), T_("") } })) })); };
		g.If(Eq(g, g.In(T_("Query")), T_("")), [&]
		{
			// Alone with one teammate there is nothing to choose.
			g.If(Cmp(T_(KML "Greater_IntInt"), Count(g, g.Get(T_("Ps"))), T_("1")), [&] { Menu(T_("Copy from whom?")); });
		}, [&]
		{
			UEdGraphNode* F = g.CallNode(T_(TXT "FindName"), { { T_("Names"), g.Get(T_("Ns")) }, { T_("Locals"), g.Get(T_("Ns")) }, { T_("Query"), g.In(T_("Query")) } });
			g.Set(T_("Ix"), g.Pin(F, T_("Index"), true));
			g.If(g.Call(T_(KSTR "IsNumeric"), { { T_("SourceString"), g.In(T_("Query")) } }), [&]
			{
				g.Set(T_("Digit"), g.Call(T_(KSTR "Conv_StringToInt"), { { T_("InString"), g.In(T_("Query")) } }));
				UEdGraphPin* InList = g.Call(T_(KML "BooleanAND"), { { T_("A"), Cmp(T_(KML "Greater_IntInt"), g.Get(T_("Digit")), T_("0")) }, { T_("B"), g.Call(T_(KML "LessEqual_IntInt"), { { T_("A"), g.Get(T_("Digit")) }, { T_("B"), Count(g, g.Get(T_("Ps"))) } }) } });
				g.If(InList, [&] { g.Set(T_("Ix"), g.Call(T_(KML "Subtract_IntInt"), { { T_("A"), g.Get(T_("Digit")) }, { T_("B"), T_("1") } })); });
			});
			g.If(Cmp(T_(KML "Less_IntInt"), g.Get(T_("Ix")), T_("0")), [&] { Menu(T_("No single player matches")); });
		});
		g.Set(T_("Nm"), At(g, g.Get(T_("Ns")), g.Get(T_("Ix"))));
		UEdGraphPin* Them = g.CastTo(PsC, At(g, g.Get(T_("Ps")), g.Get(T_("Ix"))));
		UEdGraphPin* K = g.Call(T_(FSD_ "FSDPlayerState:GetSelectedCharacterID"), { { T_("self"), Them } });
		UEdGraphPin* Comp = g.GetOf(PsC, T_("SaveGameStateComponent"), Them);
		g.If(g.Call(T_(KML "BooleanAND"), { { T_("A"), Valid(g, K) }, { T_("B"), Valid(g, Comp) } }), []{}, [&] { Fail(Cat(g, { V(g.Get(T_("Nm"))), S(T_(": no class picked yet")) })); });
		UEdGraphNode* L = g.CallNode(T_("Weapons"), { { T_("PC"), g.In(T_("PC")) } });
		g.If(g.Pin(L, T_("Ok"), true), []{}, [&] { Fail(Cat(g, { S(T_("Not ready yet. Try again in a moment.")) })); });
		g.ForEach(g.GetOf(Cls(T_("SaveGameStateComponent")), T_("ItemUpgradeSelections"), Comp), [&](UEdGraphPin* One, UEdGraphPin*)
		{
			g.ForEach(g.Pin(L, T_("Items"), true), [&](UEdGraphPin* It, UEdGraphPin* I)
			{
				// The first entry of each slot is the weapon in use.
				auto Free = [&](const TCHAR* Var) { return Eq(g, g.Get(Var), T_("")); };
				UEdGraphPin* Prim = At(g, g.Pin(L, T_("Prims"), true), I);
				UEdGraphPin* Open = g.Call(T_(KML "SelectInt"), { { T_("A"), g.Call(T_(KML "Conv_BoolToInt"), { { T_("InBool"), Free(T_("Main")) } }) }, { T_("B"), g.Call(T_(KML "Conv_BoolToInt"), { { T_("InBool"), Free(T_("Side")) } }) }, { T_("bPickA"), Prim } });
				UEdGraphPin* Theirs = g.Call(T_(KML "EqualEqual_ObjectObject"), { { T_("A"), At(g, g.Pin(L, T_("Classes"), true), I) }, { T_("B"), K } });
				UEdGraphPin* Hit = g.Call(T_(KML "BooleanAND"), { { T_("A"), Same(IdOf(It), g.Field(Sel, One, T_("WeaponID"))) }, { T_("B"), g.Call(T_(KML "BooleanAND"), { { T_("A"), Theirs }, { T_("B"), Cmp(T_(KML "Greater_IntInt"), Open, T_("0")) } }) } });
				g.If(Hit, [&]
				{
					UEdGraphPin* C = g.Call(T_(FSD_ "ItemID:GetActorClass"), { { T_("self"), It } });
					UEdGraphPin* Name = At(g, g.Pin(L, T_("Names"), true), I);
					g.Set(T_("Code"), T_("")); g.Set(T_("Oc"), T_(""));
					g.ForEach(g.Call(T_(GEAR "GetItemUpgradeTiers"), { { T_("itemClass"), C } }), [&](UEdGraphPin* T, UEdGraphPin* Nr)
					{
						g.Set(T_("Digit"), T_("0"));
						g.ForEach(g.Field(Tier, T, T_("Upgrades")), [&](UEdGraphPin* U, UEdGraphPin* O)
						{
							g.If(Valid(g, U), [&]
							{
								g.If(g.Call(T_(KARR "Array_Contains"), { { T_("TargetArray"), g.Field(Sel, One, T_("EquippedUpgrades")) }, { T_("ItemToFind"), IdOf(U) } }), [&]
								{ g.Set(T_("Digit"), g.Call(T_(KML "Add_IntInt"), { { T_("A"), O }, { T_("B"), T_("1") } })); });
							});
						});
						g.Set(T_("Code"), Cat(g, { V(g.Get(T_("Code"))), V(Str(g, g.Get(T_("Digit")))) }));
						g.If(Cmp(T_(KML "EqualEqual_IntInt"), g.Get(T_("Digit")), T_("0")), [&]
						{ AddTo(g, T_("Notes2"), Cat(g, { S(T_("- ")), V(Name), S(T_(": their T")), V(Str(g, g.Call(T_(KML "Add_IntInt"), { { T_("A"), Nr }, { T_("B"), T_("1") } }))), S(T_(" is empty, yours kept")) })); });
					});
					UEdGraphNode* Ocs = g.CallNode(T_("Overclocks"), { { T_("PC"), g.In(T_("PC")) }, { T_("ItemClass"), C }, { T_("Class"), K } });
					g.ForEach(g.Pin(Ocs, T_("Ups"), true), [&](UEdGraphPin* U, UEdGraphPin* O)
					{ g.If(Same(IdOf(U), g.Field(Sel, One, T_("EquippedOverclock"))), [&] { g.Set(T_("Oc"), At(g, g.Pin(Ocs, T_("Names"), true), O)); }); });
					g.If(Eq(g, g.Get(T_("Oc")), T_("")), [&] { AddTo(g, T_("Notes2"), Cat(g, { S(T_("- ")), V(Name), S(T_(": they use no OC, yours kept")) })); });
					auto Part = [&] { return Cat(g, { V(Name), S(T_(" ")), V(g.Get(T_("Code"))), S(T_(" ")), V(g.Get(T_("Oc"))) }); };
					g.If(Prim, [&] { g.Set(T_("Main"), Part()); }, [&] { g.Set(T_("Side"), Part()); });
				});
			});
		});
		for (const TCHAR* Var : { T_("Main"), T_("Side") }) { g.If(Eq(g, g.Get(Var), T_("")), []{}, [&] { AddTo(g, T_("Out"), g.Get(Var)); }); }
		g.If(Cmp(T_(KML "EqualEqual_IntInt"), Count(g, g.Get(T_("Out"))), T_("0")), [&] { Fail(Cat(g, { V(g.Get(T_("Nm"))), S(T_(": build not received yet. Try again in a moment.")) })); });
		g.Return({ { T_("Ok"), T_("true") }, { T_("Who"), g.Get(T_("Nm")) }, { T_("Parts"), g.Get(T_("Out")) }, { T_("Notes"), g.Get(T_("Notes2")) } });
	}
	{
		G& g = RunCmd;
		g.Local(T_("Out"), TArr(TStr())); g.Local(T_("Args"), TStr()); g.Local(T_("Bad"), TBool()); g.Local(T_("Parts"), TArr(TStr())); g.Local(T_("Line"), TStr()); g.Local(T_("Clip"), TStr()); g.Local(T_("Who"), TStr()); g.Local(T_("Extra"), TArr(TStr())); g.Local(T_("Slots"), TArr(TStr()));
		g.Local(T_("Pri"), TArr(TInt())); g.Local(T_("Sec"), TArr(TInt()));
		auto Say = [&](TArray<FArg> Parts) { AddTo(g, T_("Out"), Cat(g, Parts)); };
		// A message may hold several lines; each becomes its own chat line.
		auto Done = [&]
		{
			UEdGraphPin* All = g.Call(T_(KSTR "JoinStringArray"), { { T_("SourceArray"), g.Get(T_("Out")) }, { T_("Separator"), T_("\n") } });
			g.Return({ { T_("Lines"), g.Call(T_(KSTR "ParseIntoArray"), { { T_("SourceString"), All }, { T_("Delimiter"), T_("\n") }, { T_("CullEmptyStrings"), T_("true") } }) } });
		};
		auto TrimAll = [&](UEdGraphPin* X) { return g.Call(T_(KSTR "TrimTrailing"), { { T_("SourceString"), g.Call(T_(KSTR "Trim"), { { T_("SourceString"), X } }) } }); };
		auto Chop = [&](UEdGraphPin* X, const TCHAR* N) { return TrimAll(g.Call(T_(KSTR "RightChop"), { { T_("SourceString"), X }, { T_("Count"), N } })); };
		g.Set(T_("Args"), Chop(g.In(T_("Text")), T_("2")));
		const TCHAR* Wide[][2] = { { T_("\uFF0C"), T_(",") }, { T_("\u3001"), T_(",") }, { T_("\u3000"), T_(" ") }, { T_("\u00A0"), T_(" ") } };   // commas and space of Asian keyboards
		for (auto& Pair : Wide) { g.Set(T_("Args"), g.Call(T_(KSTR "Replace"), { { T_("SourceString"), g.Get(T_("Args")) }, { T_("From"), Pair[0] }, { T_("To"), Pair[1] } })); }
		g.If(g.Call(T_(KML "BooleanOR"), { { T_("A"), Eq(g, g.Get(T_("Args")), T_("")) }, { T_("B"), Eq(g, g.Get(T_("Args")), T_("help")) } }), [&]
		{
			Say({ S(T_("== Chat Loadouts ==\n/b weapon digits overclock\n- One: /b warthog 21222 light\n- Two: /b warthog 21222 light, breach 21222 inferno\n- No overclock typed: current one stays\n- Digit 0 means no change\n- Weapon names: /b list\n- Weapons of other classes work too\n- karl.gg: copy a karl.gg/preview page (Ctrl+A, Ctrl+C), then /b karl\n- Copy a teammate's weapons: /b copy name")) });
			Done();
		});
		g.If(Eq(g, g.Get(T_("Args")), T_("list")), [&]
		{
			UEdGraphNode* L = g.CallNode(T_("Weapons"), { { T_("PC"), g.In(T_("PC")) } });
			g.If(g.Pin(L, T_("Ok"), true), [&]
			{
				g.ForEach(g.Pin(L, T_("Names"), true), [&](UEdGraphPin*, UEdGraphPin* I)
				{
					g.If(g.Call(T_(KML "Less_IntInt"), { { T_("A"), I }, { T_("B"), g.Pin(L, T_("Mine"), true) } }), [&]
					{ g.If(At(g, g.Pin(L, T_("Prims"), true), I), [&] { AddTo(g, T_("Pri"), I); }, [&] { AddTo(g, T_("Sec"), I); }); });
				});
				auto J = [&](const TCHAR* Var) { return V(g.Call(T_(TXT "JoinNames"), { { T_("Names"), g.Pin(L, T_("Names"), true) }, { T_("Hits"), g.Get(Var) } }, T_("Out"))); };
				Say({ S(T_("== Primary ==")), J(T_("Pri")) });
				Say({ S(T_("== Secondary ==")), J(T_("Sec")) });
			}, [&] { Say({ S(T_("Not ready yet. Try again in a moment.")) }); });
			Done();
		});
		auto Begins = [&](const TCHAR* P) { return g.Call(T_(KSTR "StartsWith"), { { T_("SourceString"), g.Get(T_("Args")) }, { T_("InPrefix"), P } }); };
		auto Or = [&](UEdGraphPin* A, UEdGraphPin* B) { return g.Call(T_(KML "BooleanOR"), { { T_("A"), A }, { T_("B"), B } }); };
		UEdGraphPin* IsKarl = Or(Or(Eq(g, g.Get(T_("Args")), T_("karl")), Begins(T_("karl "))), Or(Begins(T_("karl.gg")), Or(Begins(T_("https://karl.gg")), Begins(T_("http://karl.gg")))));
		g.If(IsKarl, [&]
		{
			// The clipboard is read here only, when asked for, and stays on this computer.
			g.Set(T_("Clip"), g.Call(T_(FSD_ "FrontendBlueprintLibrary:GetStringFromClipboard"), {}, T_("fromClipboard")));
			UEdGraphNode* K = g.CallNode(T_(TXT "ParseKarl"), { { T_("Text"), g.Get(T_("Clip")) } });
			g.Set(T_("Parts"), g.Pin(K, T_("Parts"), true));
			g.If(g.Call(T_(KML "EqualEqual_IntInt"), { { T_("A"), Count(g, g.Get(T_("Parts"))) }, { T_("B"), T_("0") } }), [&]
			{
				Say({ S(T_("No karl.gg build in the clipboard\n- Open karl.gg/preview/... (not /build/...)\n- Press Ctrl+A, then Ctrl+C\n- Type /b karl here")) });
				Done();
			});
		}, [&] {
			UEdGraphPin* IsCopy = g.Call(T_(KML "BooleanOR"), { { T_("A"), Eq(g, g.Get(T_("Args")), T_("copy")) }, { T_("B"), g.Call(T_(KSTR "StartsWith"), { { T_("SourceString"), g.Get(T_("Args")) }, { T_("InPrefix"), T_("copy ") } }) } });
			g.If(IsCopy, [&]
			{
				UEdGraphNode* M = g.CallNode(T_("Teammate"), { { T_("PC"), g.In(T_("PC")) }, { T_("Query"), Chop(g.Get(T_("Args")), T_("4")) } });
				g.If(g.Pin(M, T_("Ok"), true), []{}, [&] { AddTo(g, T_("Out"), g.Pin(M, T_("Error"), true)); Done(); });
				g.Set(T_("Parts"), g.Pin(M, T_("Parts"), true)); g.Set(T_("Who"), g.Pin(M, T_("Who"), true)); g.Set(T_("Extra"), g.Pin(M, T_("Notes"), true));
			}, [&]
			{
			g.Set(T_("Parts"), g.Call(T_(KSTR "ParseIntoArray"), { { T_("SourceString"), g.Get(T_("Args")) }, { T_("Delimiter"), T_(",") }, { T_("CullEmptyStrings"), T_("true") } }));
			});
		});
		// No real command is this long; a clipboard could be, and would stall the game.
		g.If(g.Call(T_(KML "Greater_IntInt"), { { T_("A"), Count(g, g.Get(T_("Parts"))) }, { T_("B"), T_("8") } }), [&] { Say({ S(T_("Too many weapons (8 at most)")) }); Done(); });
		g.ForEach(g.Get(T_("Parts")), [&](UEdGraphPin* Part, UEdGraphPin*)
		{ g.If(g.Call(T_(KML "Greater_IntInt"), { { T_("A"), g.Call(T_(KSTR "Len"), { { T_("S"), Part } }) }, { T_("B"), T_("150") } }), [&] { Say({ S(T_("Text too long")) }); Done(); }); });
		// First pass only reads: one bad part means nothing changes.
		g.ForEach(g.Get(T_("Parts")), [&](UEdGraphPin* Part, UEdGraphPin*)
		{
			UEdGraphNode* R = g.CallNode(T_("Resolve"), { { T_("PC"), g.In(T_("PC")) }, { T_("Text"), Part } });
			g.If(g.Pin(R, T_("Ok"), true), [&]
			{
				UEdGraphPin* Slot = Cat(g, { V(g.Call(T_(KSL "GetObjectName"), { { T_("Object"), g.Pin(R, T_("Class"), true) } })), V(g.Call(T_(KSTR "Conv_BoolToString"), { { T_("InBool"), g.Pin(R, T_("Primary"), true) } })) });
				g.If(g.Call(T_(KARR "Array_Contains"), { { T_("TargetArray"), g.Get(T_("Slots")) }, { T_("ItemToFind"), Slot } }), [&]
				{ g.Set(T_("Bad"), T_("true")); Say({ V(g.Pin(R, T_("Name"), true)), S(T_(": slot used twice")) }); }, [&] { AddTo(g, T_("Slots"), Slot); });
			}, [&] { g.Set(T_("Bad"), T_("true")); AddTo(g, T_("Out"), g.Pin(R, T_("Error"), true)); });
		});
		g.If(g.Get(T_("Bad")), [&]
		{
			Done();
		});
		UEdGraphPin* Rig = g.GetOf(PcC, T_("IsOnSpaceRig"), g.CastTo(PcC, g.In(T_("PC"))));
		g.If(Rig, []{}, [&] { Say({ S(T_("Only works on the Space Rig.")) }); Done(); });
		g.If(Eq(g, g.Get(T_("Who")), T_("")), []{}, [&] { Say({ S(T_("Copied from ")), V(g.Get(T_("Who"))) }); });
		g.ForEach(g.Get(T_("Parts")), [&](UEdGraphPin* Part, UEdGraphPin*)
		{
			UEdGraphNode* R = g.CallNode(T_("Resolve"), { { T_("PC"), g.In(T_("PC")) }, { T_("Text"), Part } });
			auto O = [&](const TCHAR* N) { return g.Pin(R, N, true); };
			UEdGraphNode* A = g.CallNode(T_("Apply"), { { T_("PC"), g.In(T_("PC")) }, { T_("Item"), O(T_("Item")) }, { T_("Primary"), O(T_("Primary")) }, { T_("ItemClass"), O(T_("ItemClass")) }, { T_("Ups"), O(T_("Ups")) }, { T_("Class"), O(T_("Class")) }, { T_("Mine"), O(T_("Mine")) }, { T_("PS"), O(T_("PS")) } });
			g.If(g.Pin(A, T_("WeaponOk"), true), [&]
			{ g.Set(T_("Line"), Cat(g, { S(T_("== ")), V(O(T_("Name"))), S(T_(" ==\n- Equipped")) }));
				g.If(Eq(g, O(T_("OcName")), T_("")), []{}, [&] { g.Set(T_("Line"), Cat(g, { V(g.Get(T_("Line"))), S(T_("\n- OC: ")), V(O(T_("OcName"))) })); });
				// Owned, yet the game does not report it as equipped.
				UEdGraphPin* Missing = g.Call(T_(KML "Subtract_IntInt"), { { T_("A"), Count(g, O(T_("Ups"))) }, { T_("B"), g.Pin(A, T_("Done"), true) } });
				g.If(g.Call(T_(KML "Greater_IntInt"), { { T_("A"), Missing }, { T_("B"), T_("0") } }), [&]
				{ g.Set(T_("Line"), Cat(g, { V(g.Get(T_("Line"))), S(T_("\n- FAILED: ")), V(Str(g, Missing)), S(T_(" upgrade(s) not equipped")) })); });
			},
			[&] { g.Set(T_("Line"), Cat(g, { S(T_("== ")), V(O(T_("Name"))), S(T_(" ==\n- FAILED: the weapon was not equipped")) })); });
			AddTo(g, T_("Out"), g.Get(T_("Line")));
			g.If(g.Call(T_(KML "Greater_IntInt"), { { T_("A"), Count(g, O(T_("Notes"))) }, { T_("B"), T_("0") } }), [&]
			{ Say({ S(T_("- Skipped: ")), V(g.Call(T_(KSTR "JoinStringArray"), { { T_("SourceArray"), O(T_("Notes")) }, { T_("Separator"), T_("\n- Skipped: ") } })) }); });
		});
		g.ForEach(g.Get(T_("Extra")), [&](UEdGraphPin* E, UEdGraphPin*) { AddTo(g, T_("Out"), E); });
		Done();
	}
	G::CompileAndSave(BP);
}
