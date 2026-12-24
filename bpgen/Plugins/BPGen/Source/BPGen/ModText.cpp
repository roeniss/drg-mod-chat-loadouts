// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
#include "Mod.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Engine/Blueprint.h"

/** CB_Text: pure text handling, no game access. */
void BuildText()
{
	UBlueprint* BP = FGraphBuilder::NewBlueprint(T_("/Game/_ChatLoadouts/CB_Text"), UBlueprintFunctionLibrary::StaticClass(), true);
	typedef FGraphBuilder G;
	G Cmd = G::Function(BP, T_("IsCommand"), { { T_("Text"), TStr() } }, { { T_("Yes"), TBool() } });
	G Norm = G::Function(BP, T_("Normalize"), { { T_("Text"), TStr() } }, { { T_("Out"), TStr() } });
	G Lower = G::Function(BP, T_("Lower"), { { T_("Text"), TStr() } }, { { T_("Out"), TStr() } });
	G Karl = G::Function(BP, T_("ParseKarl"), { { T_("Text"), TStr() } }, { { T_("Parts"), TArr(TStr()) }, { T_("ForClass"), TStr() } });
	G Rank = G::Function(BP, T_("Rank"), { { T_("Name"), TStr() }, { T_("Query"), TStr() } }, { { T_("Kind"), TInt() } });
	G Space = G::Function(BP, T_("Spaced"), { { T_("Text"), TStr() } }, { { T_("Out"), TStr() } });
	G Init = G::Function(BP, T_("Initials"), { { T_("Text"), TStr() } }, { { T_("Out"), TStr() } });
	G Code = G::Function(BP, T_("CodeOf"), { { T_("Word"), TStr() } }, { { T_("Code"), TStr() } });
	G Parse = G::Function(BP, T_("ParsePart"), { { T_("Text"), TStr() } },
		{ { T_("Ok"), TBool() }, { T_("Weapon"), TStr() }, { T_("Code"), TStr() }, { T_("OC"), TStr() }, { T_("Error"), TStr() } });
	G Find = G::Function(BP, T_("FindName"), { { T_("Names"), TArr(TStr()) }, { T_("Locals"), TArr(TStr()) }, { T_("Query"), TStr() } }, { { T_("Index"), TInt() }, { T_("Hits"), TArr(TInt()) } });
	G JoinN = G::Function(BP, T_("JoinNames"), { { T_("Names"), TArr(TStr()) }, { T_("Hits"), TArr(TInt()) } }, { { T_("Out"), TStr() } });

	{
		G& g = JoinN;
		g.Local(T_("List"), TArr(TStr()));
		g.ForEach(g.In(T_("Hits")), [&](UEdGraphPin* Hit, UEdGraphPin*)
		{
			UEdGraphPin* E = g.Call(T_(KARR "Array_Get"), { { T_("TargetArray"), g.In(T_("Names")) }, { T_("Index"), Hit } }, T_("Item"));
			g.CallNode(T_(KARR "Array_Add"), { { T_("TargetArray"), g.Get(T_("List")) }, { T_("NewItem"), g.Call(T_(KSTR "Concat_StrStr"), { { T_("A"), T_("\n- ") }, { T_("B"), E } }) } });
		});
		g.Return({ { T_("Out"), g.Call(T_(KSTR "JoinStringArray"), { { T_("SourceArray"), g.Get(T_("List")) }, { T_("Separator"), T_("") } }) } });
	}
	{
		// Keyboards for Asian languages type a wide space: such a command must not end up in the public chat.
		G& g = Cmd;
		UEdGraphPin* Txt = g.In(T_("Text"));
		for (const TCHAR* W : { T_("\u3000"), T_("\u00A0") }) { Txt = g.Call(T_(KSTR "Replace"), { { T_("SourceString"), Txt }, { T_("From"), W }, { T_("To"), T_(" ") } }); }
		UEdGraphPin* Trim = g.Call(T_(KSTR "TrimTrailing"), { { T_("SourceString"), Txt } });
		UEdGraphPin* Bare = g.Call(T_(KSTR "EqualEqual_StriStri"), { { T_("A"), Trim }, { T_("B"), T_("/b") } });
		UEdGraphPin* Args = g.Call(T_(KSTR "StartsWith"), { { T_("SourceString"), Txt }, { T_("InPrefix"), T_("/b ") }, { T_("SearchCase"), T_("IgnoreCase") } });
		g.Return({ { T_("Yes"), g.Call(T_(KML "BooleanOR"), { { T_("A"), Bare }, { T_("B"), Args } }) } });
	}
	{
		// ToLower only handles English letters; TextToLower handles the rest. English goes first: Turkish rules would change its "I".
		G& g = Lower;
		UEdGraphPin* En = g.Call(T_(KSTR "ToLower"), { { T_("SourceString"), g.In(T_("Text")) } });
		UEdGraphPin* All = g.Call(T_(KTXT "TextToLower"), { { T_("InText"), g.Call(T_(KTXT "Conv_StringToText"), { { T_("InString"), En } }) } });
		g.Return({ { T_("Out"), g.Call(T_(KTXT "Conv_TextToString"), { { T_("InText"), All } }) } });
	}
	{
		// Only letters and digits: "\"Warthog\" Auto 210" gives "warthogauto210".
		G& g = Norm;
		g.Return({ { T_("Out"), g.Call(T_(KSTR "Replace"), { { T_("SourceString"), g.Call(T_("Spaced"), { { T_("Text"), g.In(T_("Text")) } }, T_("Out")) }, { T_("From"), T_(" ") }, { T_("To"), T_("") } }) } });
	}
	{
		// "21222" or "BABBB" gives "21222", anything else "".
		G& g = Code;
		UEdGraphPin* S = g.In(T_("Word"));
		const TCHAR* Letters[] = { T_("A"), T_("B"), T_("C") };
		const TCHAR* Digits[] = { T_("1"), T_("2"), T_("3") };
		for (int32 i = 0; i < 3; ++i)
		{
			S = g.Call(T_(KSTR "Replace"), { { T_("SourceString"), S }, { T_("From"), Letters[i] }, { T_("To"), Digits[i] } });
		}
		UEdGraphPin* Left = S;
		for (const TCHAR* D : { T_("0"), T_("1"), T_("2"), T_("3") })
		{
			Left = g.Call(T_(KSTR "Replace"), { { T_("SourceString"), Left }, { T_("From"), D }, { T_("To"), T_("") } });
		}
		UEdGraphPin* Only = g.Call(T_(KSTR "EqualEqual_StrStr"), { { T_("A"), Left }, { T_("B"), T_("") } });
		UEdGraphPin* Five = g.Call(T_(KML "EqualEqual_IntInt"), { { T_("A"), g.Call(T_(KSTR "Len"), { { T_("S"), S } }) }, { T_("B"), T_("5") } });
		UEdGraphPin* Is = g.Call(T_(KML "BooleanAND"), { { T_("A"), Only }, { T_("B"), Five } });
		g.Return({ { T_("Code"), g.Call(T_(KML "SelectString"), { { T_("A"), S }, { T_("B"), T_("") }, { T_("bPickA"), Is } }) } });
	}
	{
		G& g = Parse;
		g.Local(T_("W"), TStr()); g.Local(T_("C"), TStr()); g.Local(T_("O"), TStr()); g.Local(T_("Ws"), TArr(TStr()));
		auto Join = [&](const TCHAR* Var, UEdGraphPin* Word)
		{
			UEdGraphPin* A = g.Call(T_(KSTR "Concat_StrStr"), { { T_("A"), g.Get(Var) }, { T_("B"), T_(" ") } });
			UEdGraphPin* B = g.Call(T_(KSTR "Concat_StrStr"), { { T_("A"), A }, { T_("B"), Word } });
			g.Set(Var, g.Call(T_(KSTR "Trim"), { { T_("SourceString"), B } }));
		};
		auto Empty = [&](const TCHAR* Var) { return g.Call(T_(KSTR "EqualEqual_StrStr"), { { T_("A"), g.Get(Var) }, { T_("B"), T_("") } }); };
		// Kept in a variable: a loop asks for its list again at every step.
		g.Set(T_("Ws"), g.Call(T_(KSTR "ParseIntoArray"), { { T_("SourceString"), g.In(T_("Text")) }, { T_("Delimiter"), T_(" ") }, { T_("CullEmptyStrings"), T_("true") } }));
		g.ForEach(g.Get(T_("Ws")), [&](UEdGraphPin* Word, UEdGraphPin*)
		{
			g.If(Empty(T_("C")), [&]
			{
				g.Set(T_("C"), g.Call(T_("CodeOf"), { { T_("Word"), Word } }, T_("Code")));
				g.If(Empty(T_("C")), [&] { Join(T_("W"), Word); });
			}, [&] { Join(T_("O"), Word); });
		});
		g.If(Empty(T_("C")), [&] { g.Return({ { T_("Ok"), T_("false") }, { T_("Weapon"), g.Get(T_("W")) }, { T_("Error"), T_("code") } }); });
		g.If(Empty(T_("W")), [&] { g.Return({ { T_("Ok"), T_("false") }, { T_("Code"), g.Get(T_("C")) }, { T_("Error"), T_("weapon") } }); });
		g.Return({ { T_("Ok"), T_("true") }, { T_("Weapon"), g.Get(T_("W")) }, { T_("Code"), g.Get(T_("C")) }, { T_("OC"), g.Get(T_("O")) }, { T_("Error"), T_("") } });
	}
	{
		// Lower case words with single separators kept as spaces: "Light-Weight Magazines" gives "light weight magazines".
		G& g = Space;
		UEdGraphPin* S = g.Call(T_("Lower"), { { T_("Text"), g.In(T_("Text")) } }, T_("Out"));
		auto Swap = [&](const TCHAR* From, const TCHAR* To) { S = g.Call(T_(KSTR "Replace"), { { T_("SourceString"), S }, { T_("From"), From }, { T_("To"), To } }); };
		for (const TCHAR* C : { T_("\""), T_("'"), T_("."), T_("!"), T_("\u2018"), T_("\u2019"), T_("\u201C"), T_("\u201D"), T_("\u201E"), T_("\u00AB"), T_("\u00BB"), T_("\u300C"), T_("\u300D") }) { Swap(C, T_("")); }
		for (const TCHAR* C : { T_("-"), T_(","), T_("("), T_(")"), T_("/"), T_("&"), T_(":"), T_("_"), T_("\u00A0"), T_("\u3000"), T_("\u2010"), T_("\u2011"), T_("\u2013"), T_("\u2014"), T_("\u00B7"), T_("\u30FB") }) { Swap(C, T_(" ")); }
		g.Return({ { T_("Out"), S } });
	}
	auto Words = [](G& g, UEdGraphPin* Text)
	{ return g.Call(T_(KSTR "ParseIntoArray"), { { T_("SourceString"), Text }, { T_("Delimiter"), T_(" ") }, { T_("CullEmptyStrings"), T_("true") } }); };
	{
		G& g = Init;
		g.Local(T_("I"), TStr()); g.Local(T_("Sp"), TStr());
		g.Set(T_("Sp"), g.Call(T_("Spaced"), { { T_("Text"), g.In(T_("Text")) } }, T_("Out")));
		g.ForEach(Words(g, g.Get(T_("Sp"))), [&](UEdGraphPin* W, UEdGraphPin*)
		{
			UEdGraphPin* First = g.Call(T_(KSTR "GetSubstring"), { { T_("SourceString"), W }, { T_("StartIndex"), T_("0") }, { T_("Length"), T_("1") } });
			g.Set(T_("I"), g.Call(T_(KSTR "Concat_StrStr"), { { T_("A"), g.Get(T_("I")) }, { T_("B"), First } }));
		});
		g.Return({ { T_("Out"), g.Get(T_("I")) } });
	}
	{
		// How well a name fits: 0 whole name, 1 start of the name, 2 initials, 3 start of a word, 4 any part, 5 every query word somewhere, 6 not at all.
		G& g = Rank;
		g.Local(T_("Q"), TStr()); g.Local(T_("QS"), TStr()); g.Local(T_("N"), TStr()); g.Local(T_("NS"), TStr());
		auto Text = [&](const TCHAR* Func, UEdGraphPin* S) { return g.Call(Func, { { T_("Text"), S } }, T_("Out")); };
		auto Same = [&](UEdGraphPin* A, UEdGraphPin* B) { return g.Call(T_(KSTR "EqualEqual_StrStr"), { { T_("A"), A }, { T_("B"), B } }); };
		auto Has = [&](UEdGraphPin* In, UEdGraphPin* What) { return g.Call(T_(KSTR "Contains"), { { T_("SearchIn"), In }, { T_("Substring"), What } }); };
		auto Pad = [&](UEdGraphPin* S) { return g.Call(T_(KSTR "Concat_StrStr"), { { T_("A"), T_(" ") }, { T_("B"), S } }); };
		auto Is = [&](UEdGraphPin* Cond, const TCHAR* Kind) { g.If(Cond, [&] { g.Return({ { T_("Kind"), Kind } }); }); };
		auto Empty = [&](const TCHAR* Var) { return g.Call(T_(KSTR "EqualEqual_StrStr"), { { T_("A"), g.Get(Var) }, { T_("B"), T_("") } }); };
		g.Set(T_("Q"), Text(T_("Normalize"), g.In(T_("Query"))));
		g.Set(T_("N"), Text(T_("Normalize"), g.In(T_("Name"))));
		Is(g.Call(T_(KML "BooleanOR"), { { T_("A"), Empty(T_("Q")) }, { T_("B"), Empty(T_("N")) } }), T_("6"));
		Is(Same(g.Get(T_("N")), g.Get(T_("Q"))), T_("0"));
		Is(g.Call(T_(KSTR "StartsWith"), { { T_("SourceString"), g.Get(T_("N")) }, { T_("InPrefix"), g.Get(T_("Q")) } }), T_("1"));
		Is(Same(Text(T_("Initials"), g.In(T_("Name"))), g.Get(T_("Q"))), T_("2"));
		g.Set(T_("QS"), Text(T_("Spaced"), g.In(T_("Query"))));
		g.Set(T_("NS"), Text(T_("Spaced"), g.In(T_("Name"))));
		Is(Has(Pad(g.Get(T_("NS"))), Pad(g.Get(T_("QS")))), T_("3"));
		Is(Has(g.Get(T_("N")), g.Get(T_("Q"))), T_("4"));
		g.ForEach(Words(g, g.Get(T_("QS"))), [&](UEdGraphPin* W, UEdGraphPin*) { g.If(Has(g.Get(T_("N")), W), []{}, [&] { g.Return({ { T_("Kind"), T_("6") } }); }); });
		g.Return({ { T_("Kind"), T_("5") } });
	}
	{
		// Names are English, Locals the same items in the game's language. The best kind of match wins; Index is set only when it has one hit.
		G& g = Find;
		g.Local(T_("Best"), TInt()); g.Local(T_("K"), TInt()); g.Local(T_("Found"), TArr(TInt()));
		auto Count = [&](UEdGraphPin* A) { return g.Call(T_(KARR "Array_Length"), { { T_("TargetArray"), A } }); };
		auto RankOf = [&](UEdGraphPin* Name) { return g.Call(T_("Rank"), { { T_("Name"), Name }, { T_("Query"), g.In(T_("Query")) } }, T_("Kind")); };
		g.Set(T_("Best"), T_("5"));
		g.ForEach(g.In(T_("Names")), [&](UEdGraphPin* Name, UEdGraphPin* Index)
		{
			g.Set(T_("K"), RankOf(Name));
			g.If(g.Call(T_(KML "Less_IntInt"), { { T_("A"), Index }, { T_("B"), Count(g.In(T_("Locals"))) } }), [&]
			{
				UEdGraphPin* Local = g.Call(T_(KARR "Array_Get"), { { T_("TargetArray"), g.In(T_("Locals")) }, { T_("Index"), Index } }, T_("Item"));
				g.Set(T_("K"), g.Call(T_(KML "Min"), { { T_("A"), g.Get(T_("K")) }, { T_("B"), RankOf(Local) } }));
			});
			g.If(g.Call(T_(KML "Less_IntInt"), { { T_("A"), g.Get(T_("K")) }, { T_("B"), g.Get(T_("Best")) } }), [&]
			{
				g.Set(T_("Best"), g.Get(T_("K")));
				g.CallNode(T_(KARR "Array_Clear"), { { T_("TargetArray"), g.Get(T_("Found")) } });
			});
			g.If(g.Call(T_(KML "EqualEqual_IntInt"), { { T_("A"), g.Get(T_("K")) }, { T_("B"), g.Get(T_("Best")) } }), [&]
			{ g.CallNode(T_(KARR "Array_Add"), { { T_("TargetArray"), g.Get(T_("Found")) }, { T_("NewItem"), Index } }); });
		});
		g.If(g.Call(T_(KML "EqualEqual_IntInt"), { { T_("A"), Count(g.Get(T_("Found"))) }, { T_("B"), T_("1") } }), [&]
		{
			UEdGraphPin* First = g.Call(T_(KARR "Array_Get"), { { T_("TargetArray"), g.Get(T_("Found")) }, { T_("Index"), T_("0") } }, T_("Item"));
			g.Return({ { T_("Index"), First }, { T_("Hits"), g.Get(T_("Found")) } });
		});
		g.Return({ { T_("Index"), T_("-1") }, { T_("Hits"), g.Get(T_("Found")) } });
	}
	{
		// Text copied from a karl.gg build page. Only the weapon cards count:
		//   "Primary · Assault Rifle", then the name; "Upgrade code:11312" (a dash is an open tier); "OC", then its name
		//   (the page's compact view says "Clean overclock" instead of "OC").
		// Equipment and everything below it is ignored: guides and comments mention other weapons and codes.
		G& g = Karl;
		g.Local(T_("Lns"), TArr(TStr())); g.Local(T_("Out"), TArr(TStr())); g.Local(T_("L"), TStr()); g.Local(T_("Next"), TStr());
		g.Local(T_("W"), TStr()); g.Local(T_("C"), TStr()); g.Local(T_("O"), TStr()); g.Local(T_("Cl"), TStr());
		auto Is = [&](UEdGraphPin* A, const TCHAR* B) { return g.Call(T_(KSTR "EqualEqual_StriStri"), { { T_("A"), A }, { T_("B"), B } }); };
		auto Starts = [&](const TCHAR* B) { return g.Call(T_(KSTR "StartsWith"), { { T_("SourceString"), g.Get(T_("L")) }, { T_("InPrefix"), B } }); };
		auto Or = [&](UEdGraphPin* A, UEdGraphPin* B) { return g.Call(T_(KML "BooleanOR"), { { T_("A"), A }, { T_("B"), B } }); };
		auto Rep = [&](UEdGraphPin* S, const TCHAR* From, const TCHAR* To) { return g.Call(T_(KSTR "Replace"), { { T_("SourceString"), S }, { T_("From"), From }, { T_("To"), To } }); };
		auto Trimmed = [&](UEdGraphPin* S) { return g.Call(T_(KSTR "TrimTrailing"), { { T_("SourceString"), g.Call(T_(KSTR "Trim"), { { T_("SourceString"), S } }) } }); };
		auto Glue = [&](UEdGraphPin* A, UEdGraphPin* B)
		{ return g.Call(T_(KSTR "Concat_StrStr"), { { T_("A"), g.Call(T_(KSTR "Concat_StrStr"), { { T_("A"), A }, { T_("B"), T_(" ") } }) }, { T_("B"), B } }); };
		auto SetCode = [&](UEdGraphPin* S) { g.Set(T_("C"), Trimmed(Rep(Rep(S, T_("\u2013"), T_("0")), T_("-"), T_("0")))); };
		auto Flush = [&]   // the weapon read so far is complete
		{
			g.If(Or(Is(g.Get(T_("W")), T_("")), Is(g.Get(T_("C")), T_(""))), []{}, [&]
			{ g.CallNode(T_(KARR "Array_Add"), { { T_("TargetArray"), g.Get(T_("Out")) }, { T_("NewItem"), Glue(Glue(g.Get(T_("W")), g.Get(T_("C"))), g.Get(T_("O"))) } }); });
			g.Set(T_("W"), T_("")); g.Set(T_("C"), T_("")); g.Set(T_("O"), T_("")); g.Set(T_("Next"), T_(""));
		};
		auto Finish = [&] { Flush(); g.Return({ { T_("Parts"), g.Get(T_("Out")) }, { T_("ForClass"), g.Get(T_("Cl")) } }); };
		// The cards are near the top; a huge clipboard must not stall the game.
		UEdGraphPin* Head = g.Call(T_(KSTR "GetSubstring"), { { T_("SourceString"), g.In(T_("Text")) }, { T_("StartIndex"), T_("0") }, { T_("Length"), T_("20000") } });
		g.Set(T_("Lns"), g.Call(T_(KSTR "ParseIntoArray"), { { T_("SourceString"), Rep(Head, T_("\r"), T_("\n")) }, { T_("Delimiter"), T_("\n") }, { T_("CullEmptyStrings"), T_("true") } }));
		g.ForEach(g.Get(T_("Lns")), [&](UEdGraphPin* Line, UEdGraphPin*)
		{
			g.Set(T_("L"), Trimmed(Line));
			g.If(Is(g.Get(T_("L")), T_("")), []{}, [&] {
			g.If(Or(Or(Is(g.Get(T_("L")), T_("Primary")), Starts(T_("Primary \u00B7"))), Or(Is(g.Get(T_("L")), T_("Secondary")), Starts(T_("Secondary \u00B7")))), [&] { Flush(); g.Set(T_("Next"), T_("weapon")); }, [&] {
			g.If(Is(g.Get(T_("Next")), T_("weapon")), [&] { g.Set(T_("W"), g.Get(T_("L"))); g.Set(T_("Next"), T_("")); }, [&] {
			g.If(Is(g.Get(T_("Next")), T_("oc")), [&] { g.Set(T_("O"), g.Get(T_("L"))); g.Set(T_("Next"), T_("")); }, [&] {
			g.If(Is(g.Get(T_("Next")), T_("code")), [&] { SetCode(g.Get(T_("L"))); g.Set(T_("Next"), T_("")); }, [&] {
			g.If(Starts(T_("Upgrade code:")), [&]
			{
				SetCode(g.Call(T_(KSTR "RightChop"), { { T_("SourceString"), g.Get(T_("L")) }, { T_("Count"), T_("13") } }));
				g.If(Is(g.Get(T_("C")), T_("")), [&] { g.Set(T_("Next"), T_("code")); });
			}, [&] {
			g.If(Or(Or(Is(g.Get(T_("L")), T_("OC")), Is(g.Get(T_("L")), T_("Clean overclock"))), Or(Is(g.Get(T_("L")), T_("Balanced overclock")), Is(g.Get(T_("L")), T_("Unstable overclock")))), [&] { g.Set(T_("Next"), T_("oc")); }, [&] {
			g.If(Or(Or(Is(g.Get(T_("L")), T_("Equipment")), Is(g.Get(T_("L")), T_("Throwable"))), Or(Is(g.Get(T_("L")), T_("Perks")), Or(Is(g.Get(T_("L")), T_("Loadout guide")), Is(g.Get(T_("L")), T_("Comments"))))), [&] { Finish(); }, [&]
			{
				UEdGraphNode* S = g.CallNode(T_(KSTR "Split"), { { T_("SourceString"), g.Get(T_("L")) }, { T_("InStr"), T_(" loadout \u00B7") } });
				g.If(g.Call(T_(KML "BooleanAND"), { { T_("A"), g.Pin(S, T_("ReturnValue"), true) }, { T_("B"), Is(g.Get(T_("Cl")), T_("")) } }), [&] { g.Set(T_("Cl"), g.Pin(S, T_("LeftS"), true)); });
			}); }); }); }); }); }); }); });
		});
		Finish();
	}
	G::CompileAndSave(BP);
}
