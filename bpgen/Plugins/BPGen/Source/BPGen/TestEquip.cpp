// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
// Runs CB_Equip against fake game data: the template's game functions are empty, so their native code is swapped here.
#include "Mod.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "UObject/UnrealType.h"
#include "UObject/Package.h"
#include "Internationalization/Internationalization.h"
void Expect(const TCHAR* What, const FString& Got, const FString& Want);

struct FFakeTier { TArray<UObject*> Upgrades; int32 Level = 0; int32 Rank = 0; };
static struct FFake
{
	TMap<UObject*, FString> Names, Locals; TMap<UObject*, UObject*> Data; TMap<UObject*, int32> Status; TSet<UObject*> OwnedItems;
	TArray<UObject*> Primary, Secondary, OwnedOcs; TArray<FFakeTier> Tiers;
	UObject *Save = nullptr, *Klass = nullptr, *Inv = nullptr, *Gear = nullptr, *Equipped = nullptr;
	UObject *Hero = nullptr, *HeroInv = nullptr, *Mate = nullptr, *Game = nullptr; TArray<UObject*> HeroPrimary, HeroSecondary; void* Loadout = nullptr;
	bool bEquipWorks = true, bPicked = true, bTier3 = true, bOverclocking = true; FString Clip; TArray<FString> Log;
} Fake;
static UClass* FakeCls(const TCHAR* N) { return FindObject<UClass>(ANY_PACKAGE, N); }
#define THUNK(Name) static void Name(UObject* Context, FFrame& Stack, RESULT_DECL)
#define OUT_(T) (*(T*)RESULT_PARAM)
THUNK(SaveGame) { P_GET_OBJECT(UObject, C); P_FINISH; OUT_(UObject*) = Fake.Save; }
THUNK(Selected) { P_FINISH; OUT_(UObject*) = Context == Fake.Mate ? (Fake.bPicked ? Fake.Hero : nullptr) : Fake.Klass; }
THUNK(ItemList) { P_GET_PROPERTY(FByteProperty, Cat); P_FINISH; OUT_(TArray<UObject*>) = Context == Fake.HeroInv ? (Cat == 0 ? Fake.HeroPrimary : Fake.HeroSecondary) : Cat == 0 ? Fake.Primary : Fake.Secondary; }
THUNK(GearName) { P_GET_OBJECT(UObject, I); P_FINISH; OUT_(FString) = Fake.Names.FindRef(I); }
THUNK(ActorClass) { P_FINISH; OUT_(UClass*) = AActor::StaticClass(); }
THUNK(IsOwned) { P_GET_OBJECT(UObject, W); P_GET_OBJECT(UObject, I); P_FINISH; OUT_(bool) = Fake.OwnedItems.Contains(I); }
THUNK(IsEquipped) { P_GET_OBJECT(UObject, W); P_GET_OBJECT(UObject, I); P_FINISH; OUT_(bool) = Fake.Equipped == I; }
THUNK(Tiers) { P_GET_OBJECT(UClass, C); P_FINISH; OUT_(TArray<FFakeTier>) = Fake.Tiers; }
THUNK(StatusOf) { P_GET_OBJECT(UObject, W); P_GET_OBJECT(UClass, C); P_GET_OBJECT(UObject, U); P_GET_OBJECT(UObject, K); P_FINISH; OUT_(uint8) = (uint8)Fake.Status.FindRef(U); }
THUNK(Ocs) { P_GET_OBJECT(UObject, W); P_GET_OBJECT(UClass, C); P_GET_OBJECT(UObject, K); P_FINISH; OUT_(TArray<UObject*>) = Fake.OwnedOcs; }
THUNK(Component) { P_GET_OBJECT(UClass, A); P_GET_OBJECT(UClass, C); P_FINISH; OUT_(UObject*) = Fake.Gear; }
THUNK(SourceName) { P_FINISH; OUT_(FString) = Fake.Names.FindRef(Context); }
THUNK(UpName) { P_GET_OBJECT(UObject, U); P_FINISH; OUT_(FText) = FText::FromString(Fake.Locals.FindRef(U)); }
THUNK(DataOf) { P_FINISH; OUT_(UObject*) = Fake.Data.FindRef(Context); }
THUNK(Equip) { P_GET_OBJECT(UClass, C); P_GET_OBJECT(UObject, P); P_FINISH; Fake.Log.Add(TEXT("equip ") + Fake.Names.FindRef(Context)); if (Fake.bEquipWorks) { Fake.Status.Add(Context, 4); } }
THUNK(SetItem) { P_GET_PROPERTY(FByteProperty, Cat); P_GET_OBJECT(UObject, K); P_GET_OBJECT(UObject, I); P_FINISH; Fake.Log.Add(FString::Printf(TEXT("item%d %s"), Cat, *Fake.Names.FindRef(I))); Fake.Equipped = I; }
THUNK(Random) { P_GET_UBOOL(B); P_FINISH; Fake.Log.Add(B ? TEXT("ignore") : TEXT("unignore")); }
THUNK(Clipboard) { P_GET_PROPERTY_REF(FStrProperty, Out); P_FINISH; Out = Fake.Clip; Fake.Log.Add(TEXT("clipboard")); }
THUNK(ToDisk) { P_FINISH; Fake.Log.Add(TEXT("save")); }
THUNK(Refresh) { P_GET_OBJECT(UObject, K); P_FINISH; Fake.Log.Add(TEXT("refresh")); }

THUNK(HeroInventory) { P_GET_OBJECT(UObject, K); P_FINISH; OUT_(UObject*) = K == Fake.Hero ? Fake.HeroInv : K == Fake.Klass ? Fake.Inv : nullptr; }
THUNK(TierOpen) { P_GET_OBJECT(UObject, W); P_GET_OBJECT(UClass, C); P_GET_PROPERTY(FIntProperty, T); P_GET_OBJECT(UObject, K); P_FINISH; OUT_(bool) = T != 2 || Fake.bTier3; }
THUNK(CanOc) { P_GET_OBJECT(UObject, W); P_GET_OBJECT(UClass, C); P_FINISH; OUT_(bool) = true; }
THUNK(OcOpen) { P_GET_OBJECT(UObject, W); P_GET_OBJECT(UObject, K); P_GET_OBJECT(UClass, C); P_FINISH; OUT_(bool) = Fake.bOverclocking; }
THUNK(GameDataOf) { P_FINISH; OUT_(UObject*) = Fake.Game; }
static UScriptStruct* St(const TCHAR* N) { return FindObject<UScriptStruct>(ANY_PACKAGE, N); }
template<class T> static T* In_(UScriptStruct* S, void* Mem, const TCHAR* F) { return FindFProperty<FProperty>(S, F)->ContainerPtrToValuePtr<T>(Mem); }
static FGuid IdOf(UObject* O) { return *FindFProperty<FProperty>(O->GetClass(), TEXT("SavegameID"))->ContainerPtrToValuePtr<FGuid>(O); }
static UObject* ById(const FGuid& G) { for (auto& P : Fake.Names) { if (P.Key->IsA(FakeCls(TEXT("SavableDataAsset"))) && IdOf(P.Key) == G) { return P.Key; } } return nullptr; }
static FString NameById(const FGuid& G) { UObject* O = ById(G); return O ? Fake.Names[O] : TEXT("-"); }
THUNK(GetLoadout) { P_GET_OBJECT(UObject, W); P_GET_OBJECT(UObject, K); P_FINISH; Fake.Log.Add(TEXT("read ") + Fake.Names.FindRef(K)); St(TEXT("LoadoutCopy"))->CopyScriptStruct(RESULT_PARAM, Fake.Loadout); }
THUNK(PutLoadout)
{
	P_GET_OBJECT(UObject, W); P_GET_OBJECT(UObject, K);
	UScriptStruct* S = St(TEXT("LoadoutCopy"));
	void* New = FMemory::Malloc(S->GetStructureSize(), 16); S->InitializeStruct(New);
	Stack.StepCompiledIn<FStructProperty>(New);
	P_FINISH;
	S->CopyScriptStruct(Fake.Loadout, New); S->DestroyStruct(New); FMemory::Free(New);
	void* Items = In_<uint8>(S, Fake.Loadout, TEXT("ItemLoadout")); void* Ups = In_<uint8>(S, Fake.Loadout, TEXT("UpgradeLoadout"));
	FString Text = FString::Printf(TEXT("write %s [%s|%s|%s]"), *Fake.Names.FindRef(K), *NameById(*In_<FGuid>(St(TEXT("ItemLoadout")), Items, TEXT("PrimaryWeapon"))),
		*NameById(*In_<FGuid>(St(TEXT("ItemLoadout")), Items, TEXT("SecondaryWeapon"))), *NameById(*In_<FGuid>(St(TEXT("ItemLoadout")), Items, TEXT("Grenade"))));
	FMapProperty* MP = FindFProperty<FMapProperty>(St(TEXT("UpgradeLoadout")), TEXT("Loadout")); FScriptMapHelper H(MP, MP->ContainerPtrToValuePtr<void>(Ups));
	UScriptStruct* Sel = St(TEXT("ItemUpgradeSelection"));
	for (const FFakeTier& T : Fake.Tiers) { for (UObject* U : T.Upgrades) { if (Fake.Status.FindRef(U) == 4) { Fake.Status.Add(U, 3); } } }   // all weapons share these upgrades
	for (int32 i = 0; i < H.GetMaxIndex(); ++i)
	{
		if (!H.IsValidIndex(i)) { continue; }
		Text += TEXT(" {") + NameById(*(FGuid*)H.GetKeyPtr(i)) + TEXT("=") + NameById(*In_<FGuid>(Sel, H.GetValuePtr(i), TEXT("WeaponID"))) + TEXT(":");
		for (const FGuid& G : *In_<TArray<FGuid>>(Sel, H.GetValuePtr(i), TEXT("EquippedUpgrades"))) { Text += TEXT(" ") + NameById(G); }
		// Like the game: place N of the list is tier N, anything elsewhere does not count.
		const TArray<FGuid>& Places = *In_<TArray<FGuid>>(Sel, H.GetValuePtr(i), TEXT("EquippedUpgrades"));
		for (int32 T = 0; T < Fake.Tiers.Num(); ++T) { for (UObject* U : Fake.Tiers[T].Upgrades) { if (Fake.Status.FindRef(U) >= 3 && Places.IsValidIndex(T) && Places[T] == IdOf(U)) { Fake.Status.Add(U, 4); } } }
		const FGuid Oc = *In_<FGuid>(Sel, H.GetValuePtr(i), TEXT("EquippedOverclock"));
		Text += TEXT("; ") + NameById(Oc) + TEXT("}"); if (UObject* U = ById(Oc)) { Fake.Status.Add(U, 4); }
	}
	Fake.Log.Add(Text);
}
THUNK(EquippedOf) { P_GET_PROPERTY(FByteProperty, Cat); P_GET_OBJECT(UObject, K); P_FINISH; void* Items = In_<uint8>(St(TEXT("LoadoutCopy")), Fake.Loadout, TEXT("ItemLoadout")); OUT_(UObject*) = ById(*In_<FGuid>(St(TEXT("ItemLoadout")), Items, Cat == 0 ? TEXT("PrimaryWeapon") : TEXT("SecondaryWeapon"))); }

static void Swap(const TCHAR* C, const TCHAR* F, FNativeFuncPtr P)
{
	UFunction* Fn = FakeCls(C) ? FakeCls(C)->FindFunctionByName(F) : nullptr;
	Expect(*FString::Printf(TEXT("game function %s.%s exists"), C, F), Fn ? TEXT("yes") : TEXT("no"), TEXT("yes"));
	if (Fn) { Fn->SetNativeFunc(P); }
}
static UObject* New(const TCHAR* C, const TCHAR* Name, UObject* Outer = nullptr)
{
	UObject* O = NewObject<UObject>(Outer ? Outer : GetTransientPackage(), FakeCls(C));
	O->AddToRoot(); Fake.Names.Add(O, Name);
	if (O->IsA(FakeCls(TEXT("SavableDataAsset")))) { *FindFProperty<FProperty>(O->GetClass(), TEXT("SavegameID"))->ContainerPtrToValuePtr<FGuid>(O) = FGuid::NewGuid(); }
	return O;
}
static APlayerController* PC = nullptr;
static FString Cmd(const TCHAR* Text)
{
	UClass* L = LoadObject<UClass>(nullptr, TEXT("/Game/_ChatLoadouts/CB_Equip.CB_Equip_C"));
	UFunction* F = L->FindFunctionByName(TEXT("RunCommand"));
	uint8* Mem = (uint8*)FMemory::Malloc(F->ParmsSize, 16); FMemory::Memzero(Mem, F->ParmsSize);
	FindFProperty<FObjectProperty>(F, TEXT("PC"))->SetObjectPropertyValue_InContainer(Mem, PC);
	FindFProperty<FStrProperty>(F, TEXT("Text"))->SetPropertyValue_InContainer(Mem, Text);
	Fake.Log.Reset();
	L->GetDefaultObject()->ProcessEvent(F, Mem);
	FArrayProperty* Out = FindFProperty<FArrayProperty>(F, TEXT("Lines"));
	const FString R = FString::Join(*Out->ContainerPtrToValuePtr<TArray<FString>>(Mem), TEXT("\n"));
	for (TFieldIterator<FProperty> It(F); It && It->HasAnyPropertyFlags(CPF_Parm); ++It) { It->DestroyValue_InContainer(Mem); }
	FMemory::Free(Mem);
	return R;
}
static FString Done() { return FString::Join(Fake.Log, TEXT(",")); }
static FString CmdAndSteps(const TCHAR* Text) { const FString R = Cmd(Text); return R + Done(); }

void TestEquip()
{
	Expect(TEXT("help works without a player"), Cmd(TEXT("/b")).Left(19), TEXT("== Chat Loadouts =="));
	Expect(TEXT("no player"), Cmd(TEXT("/b warthog 21222")), TEXT("Not ready yet. Try again in a moment."));
	Swap(TEXT("GameFunctionLibrary"), TEXT("GetFSDSaveGame"), &SaveGame); Swap(TEXT("FSDPlayerState"), TEXT("GetSelectedCharacterID"), &Selected);
	Swap(TEXT("UpgradableGearComponent"), TEXT("IsTierUnLocked"), &TierOpen); Swap(TEXT("UpgradableGearComponent"), TEXT("CanItemOverclock"), &CanOc); Swap(TEXT("UpgradableGearComponent"), TEXT("IsOverclockingEnabled"), &OcOpen); Swap(TEXT("InventoryList"), TEXT("GetItemList"), &ItemList);
	Swap(TEXT("UpgradableGearComponent"), TEXT("GetGearSourceName"), &GearName); Swap(TEXT("ItemID"), TEXT("GetActorClass"), &ActorClass);
	Swap(TEXT("UpgradableGearComponent"), TEXT("IsItemOwned"), &IsOwned); Swap(TEXT("UpgradableGearComponent"), TEXT("IsItemEquipped"), &IsEquipped);
	Swap(TEXT("UpgradableGearComponent"), TEXT("GetItemUpgradeTiers"), &Tiers); Swap(TEXT("UpgradableGearComponent"), TEXT("GetItemUpgradeStatus"), &StatusOf);
	Swap(TEXT("UpgradableGearComponent"), TEXT("GetEquippableOverclocks"), &Ocs); Swap(TEXT("ActorFunctionLibrary"), TEXT("GetComponentFromClass"), &Component);
	Swap(TEXT("ItemUpgrade"), TEXT("GetSourceName"), &SourceName); Swap(TEXT("ItemUpgrade"), TEXT("GetUpgradeName"), &UpName); Swap(TEXT("ItemUpgrade"), TEXT("EquipUpgrade"), &Equip);
	Swap(TEXT("FSDSaveGame"), TEXT("SetEquippedItemID"), &SetItem); Swap(TEXT("FSDSaveGame"), TEXT("SetIgnoreRandomLoadout"), &Random); Swap(TEXT("FSDSaveGame"), TEXT("SaveToDisk"), &ToDisk);
	Swap(TEXT("FrontendBlueprintLibrary"), TEXT("GetStringFromClipboard"), &Clipboard);
	Swap(TEXT("ItemID"), TEXT("GetItemData"), &DataOf);
	Swap(TEXT("SaveGameStateComponent"), TEXT("RefreshLoadoutFromSave"), &Refresh);

	Swap(TEXT("ActorFunctionLibrary"), TEXT("GetHeroInventoryList"), &HeroInventory); Swap(TEXT("GameFunctionLibrary"), TEXT("GetFSDGameData"), &GameDataOf);
	Swap(TEXT("LoadoutFunctionLibrary"), TEXT("GetCurrentLoadout"), &GetLoadout); Swap(TEXT("LoadoutFunctionLibrary"), TEXT("SetCurrLoadout"), &PutLoadout); Swap(TEXT("FSDSaveGame"), TEXT("GetEquippedItemID"), &EquippedOf);

	Fake.Save = New(TEXT("FSDSaveGame"), TEXT("save")); Fake.Klass = New(TEXT("PlayerCharacterID"), TEXT("engineer")); Fake.Inv = New(TEXT("InventoryList"), TEXT("inv"));
	Fake.Primary = { New(TEXT("ItemID"), TEXT("\"Warthog\" Auto 210")), New(TEXT("ItemID"), TEXT("\"Stubby\" Voltaic SMG")), New(TEXT("ItemID"), TEXT("LOK-1 Smart Rifle")) };
	Fake.Secondary = { New(TEXT("ItemID"), TEXT("Deepcore 40mm PGL")), New(TEXT("ItemID"), TEXT("Breach Cutter")), New(TEXT("ItemID"), TEXT("Shard Diffractor")) };
	for (UObject* I : Fake.Primary) { Fake.OwnedItems.Add(I); }
	Fake.OwnedItems.Add(Fake.Secondary[0]); Fake.OwnedItems.Add(Fake.Secondary[1]);
	const int32 Options[] = { 2, 3, 2, 3, 2 };
	for (int32 T = 0; T < 5; ++T)
	{
		FFakeTier Tier;
		for (int32 O = 0; O < Options[T]; ++O) { UObject* U = New(TEXT("ItemUpgrade"), *FString::Printf(TEXT("t%d%d"), T + 1, O + 1)); Fake.Status.Add(U, 3); Tier.Upgrades.Add(U); }
		Fake.Tiers.Add(Tier);
	}
	UObject* Light = New(TEXT("OverclockUpgrade"), TEXT("Light-Weight Magazines")); UObject* Mini = New(TEXT("OverclockUpgrade"), TEXT("Mini Shells")); UObject* Mag = New(TEXT("OverclockUpgrade"), TEXT("Magnetic Pellet Alignment"));
	Fake.OwnedOcs = { Light, Mag }; Fake.Status.Add(Light, 3); Fake.Status.Add(Mag, 3);
	Fake.Locals.Add(Light, TEXT("경량 탄창")); Fake.Locals.Add(Mini, TEXT("소형 탄환"));
	UObject* Data = New(TEXT("ItemData"), TEXT("data"));
	FindFProperty<FTextProperty>(Data->GetClass(), TEXT("Name"))->SetPropertyValue_InContainer(Data, FText::FromString(TEXT("\"워소그\" 오토 210")));
	Fake.Data.Add(Fake.Primary[0], Data);
	UObject* Bank = New(TEXT("OverclockBank"), TEXT("bank"));
	FMapProperty* MapP = FindFProperty<FMapProperty>(Bank->GetClass(), TEXT("Overclocks"));
	FScriptMapHelper Map(MapP, MapP->ContainerPtrToValuePtr<void>(Bank));
	UObject* None = nullptr; for (UObject* O : { Light, Mini, Mag }) { Map.AddPair(&O, &None); }
	Fake.Gear = New(TEXT("UpgradableGearComponent"), TEXT("gear"));
	FindFProperty<FObjectProperty>(Fake.Gear->GetClass(), TEXT("OverclockBank"))->SetObjectPropertyValue_InContainer(Fake.Gear, Bank);

	UWorld* World = GEngine->GetWorldContexts().Last().World();
	FakeCls(TEXT("PlayerCharacter"))->ClassFlags &= ~CLASS_Abstract;
	PC = CastChecked<APlayerController>(New(TEXT("FSDPlayerController"), TEXT("pc"), World->PersistentLevel));
	PC->PlayerState = CastChecked<APlayerState>(New(TEXT("FSDPlayerState"), TEXT("ps"), World->PersistentLevel));
	FindFProperty<FObjectProperty>(AController::StaticClass(), TEXT("Pawn"))->SetObjectPropertyValue_InContainer(PC, New(TEXT("PlayerCharacter"), TEXT("pawn"), World->PersistentLevel));
	FBoolProperty* Rig = FindFProperty<FBoolProperty>(PC->GetClass(), TEXT("IsOnSpaceRig"));
	Rig->SetPropertyValue_InContainer(PC, true);

	const FString Full = TEXT("ignore,item0 \"Warthog\" Auto 210,equip t12,equip t21,equip t32,equip t42,equip t52,equip Light-Weight Magazines,refresh,save,unignore");
	Expect(TEXT("full build"), Cmd(TEXT("/b wart 21222 LWM")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped\n- OC: Light-Weight Magazines"));
	Expect(TEXT("full build steps"), Done(), Full);
	Expect(TEXT("0 keeps a tier, no OC keeps the OC"), CmdAndSteps(TEXT("/b warthog 02000")), TEXT("== \"Warthog\" Auto 210 ==\n- Equippedignore,item0 \"Warthog\" Auto 210,equip t22,refresh,save,unignore"));
	Expect(TEXT("secondary slot"), CmdAndSteps(TEXT("/b breach 10000")), TEXT("== Breach Cutter ==\n- Equippedignore,item1 Breach Cutter,equip t11,refresh,save,unignore"));
	Expect(TEXT("two weapons"), Cmd(TEXT("/b warthog 10000, 40mm 20000")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped\n== Deepcore 40mm PGL ==\n- Equipped"));
	Expect(TEXT("missing option"), Cmd(TEXT("/b warthog 31000")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped\n- Skipped: T1: no option 3"));
	Fake.Status.Add(Fake.Tiers[1].Upgrades[2], 2);
	Expect(TEXT("unowned tier"), Cmd(TEXT("/b warthog 13000")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped\n- Skipped: T2 not owned: t23"));
	Expect(TEXT("unowned tier is not equipped"), Done(), TEXT("ignore,item0 \"Warthog\" Auto 210,equip t11,refresh,save,unignore"));
	Expect(TEXT("unowned OC"), Cmd(TEXT("/b warthog 10000 mini shells")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped\n- Skipped: OC not owned: Mini Shells"));
	Expect(TEXT("each skipped item has its own line"), Cmd(TEXT("/b warthog 33000 mini")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped\n- Skipped: T1: no option 3\n- Skipped: T2 not owned: t23\n- Skipped: OC not owned: Mini Shells"));
	auto Refuses = [](const TCHAR* What, const TCHAR* Text, const TCHAR* Want) { Expect(What, Cmd(Text), Want); Expect(*(FString(What) + TEXT(" changes nothing")), Done(), TEXT("")); };
	Refuses(TEXT("ambiguous OC"), TEXT("/b warthog 21222 m"), TEXT("OC 'm' matches several:\n- Magnetic Pellet Alignment\n- Mini Shells"));
	Refuses(TEXT("unknown OC"), TEXT("/b warthog 21222 zzz"), TEXT("OC 'zzz' not found. Overclocks:\n- Light-Weight Magazines\n- Magnetic Pellet Alignment\n- Mini Shells"));
	Refuses(TEXT("unknown OC with an unowned tier lists only overclocks"), TEXT("/b warthog 13222 zzz"), TEXT("OC 'zzz' not found. Overclocks:\n- Light-Weight Magazines\n- Magnetic Pellet Alignment\n- Mini Shells"));
	Refuses(TEXT("unknown weapon"), TEXT("/b minigun 21222"), TEXT("'minigun': no such weapon\nSee /b list"));
	Refuses(TEXT("ambiguous weapon"), TEXT("/b s 21222"), TEXT("'s' matches several:\n- \"Stubby\" Voltaic SMG\n- Shard Diffractor"));
	Refuses(TEXT("unowned weapon"), TEXT("/b shard 21222"), TEXT("Shard Diffractor: you do not own this weapon."));
	Refuses(TEXT("good part with a bad part"), TEXT("/b warthog 21222 light, zzz 11111"), TEXT("'zzz': no such weapon\nSee /b list"));
	Expect(TEXT("list"), Cmd(TEXT("/b list")), TEXT("== Primary ==\n- \"Warthog\" Auto 210\n- \"Stubby\" Voltaic SMG\n- LOK-1 Smart Rifle\n== Secondary ==\n- Deepcore 40mm PGL\n- Breach Cutter\n- Shard Diffractor"));
	Fake.Clip = TEXT("Engineer loadout · Current Patch\r\nPrimary · Shotgun\r\n\"Warthog\" Auto 210\r\nUpgrade code:21222\r\nOC\r\nLight-Weight Magazines\r\nSecondary · Heavy\r\nBreach Cutter\r\nUpgrade code:1––––\r\nEquipment\r\n");
	Expect(TEXT("karl build"), Cmd(TEXT("/b karl")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped\n- OC: Light-Weight Magazines\n== Breach Cutter ==\n- Equipped"));
	Cmd(TEXT("/b warthog 10000")); Expect(TEXT("clipboard is read only for karl"), Done().Contains(TEXT("clipboard")) ? TEXT("read") : TEXT("no"), TEXT("no"));
	Fake.Clip = TEXT("https://karl.gg/preview/12345");
	Expect(TEXT("only the link was copied"), Cmd(TEXT("/b karl")).Left(33), TEXT("No karl.gg build in the clipboard"));
	Fake.Clip = TEXT("Step 01 of 06 · Scout\nPrimary weapon\n6 weapons\nDRAK-25 Plasma Carbine\nAssault Rifle\nGear modifications\nT1\nA\nHigh-Volume Plasma Feed\n");
	Expect(TEXT("the editor page was copied"), CmdAndSteps(TEXT("/b karl")), TEXT("No karl.gg build in the clipboard\n- Open karl.gg/preview/... (not /build/...)\n- Press Ctrl+A, then Ctrl+C\n- Type /b karl hereclipboard"));
	Fake.bTier3 = false; Fake.bOverclocking = false;
	Expect(TEXT("locked tier and locked overclocks"), CmdAndSteps(TEXT("/b warthog 01200 light")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped\n- Skipped: T3 is still locked\n- Skipped: overclocks are still locked for this weaponignore,item0 \"Warthog\" Auto 210,equip t21,refresh,save,unignore"));
	Fake.bTier3 = true; Fake.bOverclocking = true;
	Refuses(TEXT("two weapons for one slot"), TEXT("/b warthog 10000, stubby 10000"), TEXT("\"Stubby\" Voltaic SMG: slot used twice"));
	Refuses(TEXT("too many weapons"), TEXT("/b a,b,c,d,e,f,g,h,i"), TEXT("Too many weapons (8 at most)"));
	Refuses(TEXT("too long"), *(TEXT("/b ") + FString::ChrN(200, TEXT('x'))), TEXT("Text too long"));
	Refuses(TEXT("karl.gg elsewhere in the text does not read the clipboard"), TEXT("/b bob karl.gg"), TEXT("'bob karl.gg': needs 5 upgrade digits (0-3)\nExample: /b warthog 21222 light"));
	Expect(TEXT("a pasted karl.gg link reads the clipboard"), CmdAndSteps(TEXT("/b https://karl.gg/preview/1")).Contains(TEXT("clipboard")) ? TEXT("read") : TEXT("no"), TEXT("read"));
	Expect(TEXT("wide space"), Cmd(TEXT("/b\u3000warthog\u300010000")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped"));
	auto Slow = [](const TCHAR* What, const FString& Page)
	{
		Fake.Clip = Page; const double T0 = FPlatformTime::Seconds(); Cmd(TEXT("/b karl")); const double Ms = (FPlatformTime::Seconds() - T0) * 1000;
		UE_LOG(LogBPGen, Display, TEXT("TEST TIME %s: %.1f ms"), What, Ms); Expect(What, Ms < 1000 ? TEXT("fast") : TEXT("slow"), TEXT("fast"));
	};
	FString OneLine = TEXT("Primary\n"), ManyCards, ManyLines;
	for (int32 i = 0; i < 9500; ++i) { OneLine += TEXT("a "); ManyLines += TEXT("a\n"); if (i < 690) { ManyCards += TEXT("Primary\nx\nUpgrade code:00000\n"); } }
	Slow(TEXT("clipboard with one huge line"), OneLine + TEXT("\nUpgrade code:11111\n")); Slow(TEXT("clipboard with many cards"), ManyCards);
	Slow(TEXT("clipboard with many lines"), ManyLines); Slow(TEXT("clipboard of 5 MB"), FString::ChrN(5000000, TEXT('x')));
	// Another class.
	UObject* Settings = New(TEXT("CharacterSettings"), TEXT("settings")); Fake.Game = New(TEXT("GameData"), TEXT("game"));
	FindFProperty<FObjectProperty>(Fake.Game->GetClass(), TEXT("CharacterSettings"))->SetObjectPropertyValue_InContainer(Fake.Game, Settings);
	Fake.Hero = NewObject<UObject>(GetTransientPackage(), FakeCls(TEXT("PlayerCharacterID")), TEXT("ScoutID")); Fake.Hero->AddToRoot(); Fake.Names.Add(Fake.Hero, TEXT("scout"));
	*FindFProperty<FProperty>(Fake.Hero->GetClass(), TEXT("SavegameID"))->ContainerPtrToValuePtr<FGuid>(Fake.Hero) = FGuid::NewGuid();
	*FindFProperty<FArrayProperty>(Settings->GetClass(), TEXT("PlayerCharacterIDs"))->ContainerPtrToValuePtr<TArray<UObject*>>(Settings) = { Fake.Klass, Fake.Hero };
	Fake.HeroInv = New(TEXT("InventoryList"), TEXT("scout inv"));
	Fake.HeroPrimary = { New(TEXT("ItemID"), TEXT("Deepcore GK2")), New(TEXT("ItemID"), TEXT("M1000 Classic")) }; Fake.HeroSecondary = { New(TEXT("ItemID"), TEXT("Jury-Rigged Boomstick")), New(TEXT("ItemID"), TEXT("Zhukov NUK17")) };
	Fake.OwnedItems.Append(Fake.HeroPrimary); Fake.OwnedItems.Append(Fake.HeroSecondary);
	UScriptStruct* CopyS = St(TEXT("LoadoutCopy")); Fake.Loadout = FMemory::Malloc(CopyS->GetStructureSize(), 16); CopyS->InitializeStruct(Fake.Loadout);
	void* ItemsM = In_<uint8>(CopyS, Fake.Loadout, TEXT("ItemLoadout"));
	*In_<FGuid>(St(TEXT("ItemLoadout")), ItemsM, TEXT("PrimaryWeapon")) = IdOf(Fake.HeroPrimary[0]); *In_<FGuid>(St(TEXT("ItemLoadout")), ItemsM, TEXT("SecondaryWeapon")) = IdOf(Fake.HeroSecondary[0]);
	*In_<FGuid>(St(TEXT("ItemLoadout")), ItemsM, TEXT("Grenade")) = IdOf(New(TEXT("ItemID"), TEXT("grenade")));
	for (auto& P : Fake.Status) { if (P.Value == 4) { P.Value = 3; } }
	Expect(TEXT("weapon of another class"), Cmd(TEXT("/b m1000 21222 light")), TEXT("== M1000 Classic (Scout) ==\n- Equipped\n- OC: Light-Weight Magazines"));
	Expect(TEXT("another class: only its saved loadout is written"), Done(), TEXT("ignore,read scout,write scout [M1000 Classic|Jury-Rigged Boomstick|grenade] {M1000 Classic=M1000 Classic: t12 t21 t32 t42 t52; Light-Weight Magazines},save,unignore"));
	Expect(TEXT("another class: 0 and no OC keep the old choice"), CmdAndSteps(TEXT("/b m1000 10000")), TEXT("== M1000 Classic (Scout) ==\n- Equippedignore,read scout,write scout [M1000 Classic|Jury-Rigged Boomstick|grenade] {M1000 Classic=M1000 Classic: t11 t21 t32 t42 t52; Light-Weight Magazines},save,unignore"));
	Expect(TEXT("another class: secondary, other weapon kept"), CmdAndSteps(TEXT("/b zhukov 01000")), TEXT("== Zhukov NUK17 (Scout) ==\n- Equippedignore,read scout,write scout [M1000 Classic|Zhukov NUK17|grenade] {M1000 Classic=M1000 Classic: t11 t21 t32 t42 t52; Light-Weight Magazines} {Zhukov NUK17=Zhukov NUK17: - t21 - - -; -},save,unignore"));
	Expect(TEXT("same start in two classes: the played class wins"), Cmd(TEXT("/b deepcore 10000")), TEXT("== Deepcore 40mm PGL ==\n- Equipped"));
	Expect(TEXT("10 finds a weapon of the played class first"), Cmd(TEXT("/b 10 10000")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped"));
	Expect(TEXT("full name beats the played class"), Cmd(TEXT("/b deepcore gk2 10000")), TEXT("== Deepcore GK2 (Scout) ==\n- Equipped"));
	Expect(TEXT("two classes in one command"), Cmd(TEXT("/b warthog 10000, boomstick 20000")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped\n== Jury-Rigged Boomstick (Scout) ==\n- Equipped"));
	Expect(TEXT("list shows only the played class"), Cmd(TEXT("/b list")).Contains(TEXT("M1000")) ? TEXT("other") : TEXT("own"), TEXT("own"));
	Fake.Clip = TEXT("Scout loadout · Current Patch\nPrimary · Rifle\nM1000 Classic\nUpgrade code:21222\nSecondary · Heavy\nJury-Rigged Boomstick\nUpgrade code:11111\nEquipment\n");
	Expect(TEXT("karl build of another class"), Cmd(TEXT("/b karl")), TEXT("== M1000 Classic (Scout) ==\n- Equipped\n== Jury-Rigged Boomstick (Scout) ==\n- Equipped"));
	// A teammate's build.
	Expect(TEXT("copy without a game state"), CmdAndSteps(TEXT("/b copy")), TEXT("Not ready yet. Try again in a moment."));
	AGameStateBase* GS = World->SpawnActor<AGameStateBase>(); World->SetGameState(GS);
	auto Join = [&](const TCHAR* Name) { APlayerState* P = CastChecked<APlayerState>(New(TEXT("FSDPlayerState"), Name, World->PersistentLevel)); P->SetPlayerName(Name); GS->PlayerArray.AddUnique(P); return P; };
	GS->PlayerArray = { PC->PlayerState };
	Refuses(TEXT("copy when alone"), TEXT("/b copy"), TEXT("No other player here"));
	Fake.Mate = Join(TEXT("Karl_99"));
	Fake.bPicked = false; Refuses(TEXT("teammate still picking a class"), TEXT("/b copy"), TEXT("Karl_99: no class picked yet")); Fake.bPicked = true;
	UObject* Shared = New(TEXT("SaveGameStateComponent"), TEXT("shared"), Fake.Mate);
	FindFProperty<FObjectProperty>(Fake.Mate->GetClass(), TEXT("SaveGameStateComponent"))->SetObjectPropertyValue_InContainer(Fake.Mate, Shared);
	Refuses(TEXT("teammate's build not here yet"), TEXT("/b copy karl"), TEXT("Karl_99: build not received yet. Try again in a moment."));
	FArrayProperty* SelP = FindFProperty<FArrayProperty>(Shared->GetClass(), TEXT("ItemUpgradeSelections")); UScriptStruct* SelS = St(TEXT("ItemUpgradeSelection"));
	auto Share = [&](UObject* Weapon, TArray<UObject*> Ups, UObject* Oc)
	{
		FScriptArrayHelper H(SelP, SelP->ContainerPtrToValuePtr<void>(Shared)); void* M = H.GetRawPtr(H.AddValue());
		*In_<FGuid>(SelS, M, TEXT("WeaponID")) = IdOf(Weapon); for (UObject* U : Ups) { In_<TArray<FGuid>>(SelS, M, TEXT("EquippedUpgrades"))->Add(IdOf(U)); }
		if (Oc) { *In_<FGuid>(SelS, M, TEXT("EquippedOverclock")) = IdOf(Oc); }
	};
	auto Up = [&](int32 T, int32 O) { return Fake.Tiers[T - 1].Upgrades[O - 1]; };
	Share(Fake.HeroPrimary[1], { Up(1, 2), Up(2, 1), Up(3, 2), Up(4, 3), Up(5, 1) }, Mag);
	Share(Fake.HeroSecondary[0], { Up(1, 1), Up(2, 2), Up(3, 1), Up(5, 2) }, nullptr);
	Share(Fake.HeroSecondary[1], { Up(1, 1) }, Light);
	const FString Copied = TEXT("Copied from Karl_99\n== M1000 Classic (Scout) ==\n- Equipped\n- OC: Magnetic Pellet Alignment\n== Jury-Rigged Boomstick (Scout) ==\n- Equipped\n- Jury-Rigged Boomstick: their T4 is empty, yours kept\n- Jury-Rigged Boomstick: they use no OC, yours kept");
	Expect(TEXT("copy the only teammate"), Cmd(TEXT("/b copy")), Copied);
	Expect(TEXT("copied upgrades"), Done().Contains(TEXT("{M1000 Classic=M1000 Classic: t12 t21 t32 t43 t51; Magnetic Pellet Alignment}")) ? TEXT("yes") : Done(), TEXT("yes"));
	Join(TEXT("王小明")); Join(TEXT("Karla"));
	Refuses(TEXT("copy: which of several"), TEXT("/b copy"), TEXT("Copy from whom?\nType /b copy and a name or number:\n- 1: Karl_99\n- 2: 王小明\n- 3: Karla"));
	Refuses(TEXT("copy: name fits two"), TEXT("/b copy kar"), TEXT("No single player matches\nType /b copy and a name or number:\n- 1: Karl_99\n- 2: 王小明\n- 3: Karla"));
	Refuses(TEXT("copy: name typed in Chinese"), TEXT("/b copy 王"), TEXT("王小明: build not received yet. Try again in a moment."));
	Expect(TEXT("copy by part of a name"), Cmd(TEXT("/B COPY 99")), Copied);
	Expect(TEXT("copy by number"), Cmd(TEXT("/b copy 1")), Copied);
	Fake.OwnedItems.Remove(Fake.HeroPrimary[1]);
	Refuses(TEXT("copy: a weapon you do not own"), TEXT("/b copy 1"), TEXT("M1000 Classic (Scout): you do not own this weapon."));
	Fake.OwnedItems.Add(Fake.HeroPrimary[1]);
	auto Time = [](const TCHAR* What, const TCHAR* Text)
	{
		Cmd(Text);
		const double T0 = FPlatformTime::Seconds();
		for (int32 i = 0; i < 50; ++i) { Cmd(Text); }
		UE_LOG(LogBPGen, Display, TEXT("TEST TIME %s: %.2f ms"), What, (FPlatformTime::Seconds() - T0) * 1000 / 50);
	};
	Time(TEXT("one weapon with OC"), TEXT("/b warthog 21222 lwm"));
	Time(TEXT("two weapons"), TEXT("/b warthog 21222 lwm, breach 11111"));
	Time(TEXT("list"), TEXT("/b list"));
	Fake.Clip = TEXT("Scout loadout ·\nPrimary · Shotgun\n\"Warthog\" Auto 210\nUpgrade code:21222\nOC\nLight-Weight Magazines\nSecondary · Heavy\nBreach Cutter\nUpgrade code:11111\nEquipment\n") + FString::ChrN(19000, TEXT('x'));
	Time(TEXT("karl page"), TEXT("/b karl"));
	Fake.bEquipWorks = false; Fake.Status.Add(Fake.Tiers[0].Upgrades[0], 3);
	Expect(TEXT("reports what the game says"), Cmd(TEXT("/b warthog 10000")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped\n- FAILED: 1 upgrade(s) not equipped"));
	Fake.bEquipWorks = true;
	Rig->SetPropertyValue_InContainer(PC, false);
	Refuses(TEXT("outside the Space Rig"), TEXT("/b warthog 21222"), TEXT("Only works on the Space Rig."));
	Rig->SetPropertyValue_InContainer(PC, true);
	FInternationalization::Get().SetCurrentLanguage(TEXT("ko"));
	Expect(TEXT("English in a Korean game"), Cmd(TEXT("/b warthog 10000")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped"));
	Expect(TEXT("Korean input, English reply"), Cmd(TEXT("/b 워소그 21000 경량")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped\n- OC: Light-Weight Magazines"));
	Expect(TEXT("full-width comma"), Cmd(TEXT("/b 워소그 10000，breach 10000")), TEXT("== \"Warthog\" Auto 210 ==\n- Equipped\n== Breach Cutter ==\n- Equipped"));
	FInternationalization::Get().SetCurrentLanguage(TEXT("en"));
}
