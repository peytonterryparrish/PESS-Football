#include "PFEditor.h"
#include "PFEdit.h"
#include "PFFlow.h"
#include "PFGame.h"
#include "PFCore.h"
#include "PFNation.h"
#include "Engine/Canvas.h"
#include "Misc/Paths.h"

UPFEditor* UPFEditor::Get(const UObject* Ctx) { const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr; UGameInstance* GI = W ? W->GetGameInstance() : nullptr; return GI ? GI->GetSubsystem<UPFEditor>() : nullptr; }
UPFFlow* UPFEditor::F() const { return UPFFlow::Get(this); }
FString UPFEditor::NId() const { const TArray<FPFClub>& N = PFWorld::Nations(); return N.IsValidIndex(Nation) ? N[Nation].Id : FString(TEXT("france")); }
FString UPFEditor::NPath() const { return TEXT("nations/") + NId(); }
FString UPFEditor::PPath() const { return FString::Printf(TEXT("nations/%s/players/%d"), *NId(), Player + 1); }
FString UPFEditor::SPath() const { return FString::Printf(TEXT("stickers/%s_%d"), *NId(), Player + 1); }

void UPFEditor::Enter() { Screen = EPFEdScreen::Home; Sel = 0; PFEdit::Save(); }
bool UPFEditor::Twice(const FString& What) { if (Sure == What && SureT > 0.f) { Sure.Reset(); return true; } Sure = What; SureT = 4.f; return false; }

// 48 colours to step through: greys, then twelve hues in three strengths
static const TArray<FString>& Swatches()
{
	static TArray<FString> S;
	if (S.Num()) return S;
	for (int32 g : { 244, 200, 150, 100, 60, 20 }) S.Add(FString::Printf(TEXT("%02X%02X%02X"), g, g, g));
	for (int32 h = 0; h < 14; ++h) for (int32 k = 0; k < 3; ++k) { const FColor C = FLinearColor::MakeFromHSV8(uint8(h * 255 / 14), k == 2 ? 130 : 225, k == 0 ? 225 : k == 1 ? 120 : 245).ToFColor(false); S.Add(FString::Printf(TEXT("%02X%02X%02X"), C.R, C.G, C.B)); }
	return S;
}
static FString HexOf(const FLinearColor& C) { return FString::Printf(TEXT("%02X%02X%02X"), FMath::Clamp(FMath::RoundToInt(C.R * 255), 0, 255), FMath::Clamp(FMath::RoundToInt(C.G * 255), 0, 255), FMath::Clamp(FMath::RoundToInt(C.B * 255), 0, 255)); }
static FString NextColour(const FString& Now, int32 D)
{
	const TArray<FString>& S = Swatches(); int32 i = S.IndexOfByKey(Now);
	if (i < 0) { const FLinearColor A = PFWorld::Hex(Now); float B = 9.f; for (int32 k = 0; k < S.Num(); ++k) { const FLinearColor Q = PFWorld::Hex(S[k]); const float Dd = FMath::Abs(A.R - Q.R) + FMath::Abs(A.G - Q.G) + FMath::Abs(A.B - Q.B); if (Dd < B) { B = Dd; i = k; } } }
	return S[(i + D + S.Num()) % S.Num()];
}

void UPFEditor::Cycle(const FString& Path, const TCHAR* Key, const FString& Now, int32 D)
{
	TArray<FString> P = PFEdit::Pictures(); P.Insert(FString(), 0);      // "" = the shipped one
	const int32 i = FMath::Max(0, P.IndexOfByKey(FPaths::GetCleanFilename(Now)));
	if (P.Num() < 2) { Say(TEXT("NO PICTURES YET"), TEXT("Put .png or .jpg files (32 to 2048 pixels) in the Images folder: EDITOR, OPEN THE FOLDER."), Screen); return; }
	PFEdit::Set(Path, Key, P[(i + D + P.Num()) % P.Num()]);
}

// ------------------------------------------------------------------------------------------------ every screen is a list
TArray<FPFMenuItem> UPFEditor::Items()
{
	TArray<FPFMenuItem> I; UPFFlow* Fl = F();
	auto Add = [&I](const FString& L, TFunction<FString()> V, TFunction<void(int32)> Ch, TFunction<void()> Se) -> FPFMenuItem& { FPFMenuItem M; M.Label = L; M.Value = V; M.OnChange = Ch; M.OnSelect = Se; I.Add(M); return I.Last(); };
	const TArray<FPFClub>& Ns = PFWorld::Nations(); if (!Ns.IsValidIndex(Nation)) return I;
	const FPFClub& N = Ns[Nation];
	auto Text = [this, Fl](const FString& Path, const TCHAR* Key, const FString& Title, const FString& Now, int32 Max, int32 Min = 1) { return [this, Fl, Path, Key, Title, Now, Max, Min]() { Fl->AskText(Title, Now, Max, [Path, Key, Min, Now](const FString& T) { if (T.Len() >= Min && !T.Equals(Now)) { PFEdit::Set(Path, Key, T); PFEdit::Save(); } }); }; };
	auto Colour = [&](const FString& L, const FString& Path, const TCHAR* Key, const FLinearColor& Cc)
	{
		const FString H = HexOf(Cc);
		Add(L, [H]() { return TEXT("#") + H; }, [Path, Key, H](int32 D) { PFEdit::Set(Path, Key, TEXT("#") + NextColour(H, D)); }, [this, Fl, Path, Key, H]() { Fl->AskText(TEXT("COLOUR (6 HEX DIGITS)"), H, 7, [Path, Key, H](const FString& T) { FLinearColor Q; if (PFWorld::ParseHex(T, Q) && T != H) { PFEdit::Set(Path, Key, T.StartsWith(TEXT("#")) ? T : TEXT("#") + T); PFEdit::Save(); } }); }).Icon = TEXT("#") + H;
	};
	auto ResetRow = [&](const FString& L, const FString& Path) { const bool bSure = Sure == Path && SureT > 0.f; Add(bSure ? FString(TEXT("PRESS AGAIN TO RESET")) : L, nullptr, nullptr, [this, Path]() { if (!Twice(Path)) return; PFEdit::Reset(Path); PFEdit::Save(); if (UPFFlow* Fw = F()) Fw->DropPictures(); }).bEnabled = PFEdit::Has(Path); };
	switch (Screen)
	{
	case EPFEdScreen::Home:
		Add(TEXT("NATIONS, PLAYERS, STICKERS"), nullptr, nullptr, [this]() { Screen = EPFEdScreen::Nations; Sel = Nation; });
		Add(TEXT("EXPORT MY CHANGES"), nullptr, nullptr, [this]() { FString Why; const FString X = PFEdit::Export(Why); if (X.IsEmpty()) Say(TEXT("NOT EXPORTED"), Why, EPFEdScreen::Home); else Say(TEXT("EXPORTED"), X + TEXT(" is in the Shared folder: send that one file to a friend."), EPFEdScreen::Home); });
		Add(TEXT("IMPORT A MOD FILE"), nullptr, nullptr, [this]() { Screen = EPFEdScreen::Import; Sel = 0; });
		Add(TEXT("OPEN THE FOLDER"), nullptr, nullptr, [this]() { PFEdit::OpenFolder(); });
		{ const bool bSure = Sure == TEXT("ALL") && SureT > 0.f; Add(bSure ? TEXT("PRESS AGAIN: ALL CHANGES GO") : TEXT("RESET EVERYTHING"), nullptr, nullptr, [this]() { if (!Twice(TEXT("ALL"))) return; PFEdit::ResetAll(); if (UPFFlow* Fw = F()) Fw->DropPictures(); Say(TEXT("ALL AS SHIPPED"), TEXT("Your old changes are kept in edits_before.json."), EPFEdScreen::Home); }).bEnabled = PFEdit::Count() > 0; }
		break;
	case EPFEdScreen::Nation:
	{
		const FString P = NPath(); static const TCHAR* Pt[4] = { TEXT("PLAIN"), TEXT("STRIPES"), TEXT("HOOPS"), TEXT("HALVES") }; static const TCHAR* Pk[4] = { TEXT("solid"), TEXT("vertical"), TEXT("hoops"), TEXT("halves") };
		Add(TEXT("PLAYERS AND STICKERS"), nullptr, nullptr, [this]() { Screen = EPFEdScreen::Squad; Sel = Player; });
		Add(TEXT("NAME"), [N]() { return N.Name; }, nullptr, Text(P, TEXT("name"), TEXT("NATION'S NAME"), N.Name, 24));
		Add(TEXT("CODE"), [N]() { return N.Short; }, nullptr, Text(P, TEXT("short"), TEXT("CODE (2 TO 4 LETTERS)"), N.Short, 4, 2));
		FPFSquadFile Sq; PFWorld::LoadNationSquad(N.Id, Sq); const FString Fm = Sq.Formation;
		Add(TEXT("FORMATION"), [Fm]() { return Fm; }, [P, Fm](int32 D) { static const TCHAR* F3[3] = { TEXT("4-4-2"), TEXT("4-3-3"), TEXT("5-3-2") }; int32 k = 0; for (int32 i = 0; i < 3; ++i) if (Fm == F3[i]) k = i; PFEdit::Set(P, TEXT("formation"), FString(F3[(k + D + 3) % 3])); }, nullptr);
		Add(TEXT("FLAG PICTURE"), [N]() { return FPaths::GetCleanFilename(N.Badge); }, [this, P, N](int32 D) { Cycle(P, TEXT("flag"), N.Badge, D); }, nullptr).Icon = N.Badge;
		Add(TEXT("CREST PICTURE"), [N]() { return N.Crest.IsEmpty() ? FString(TEXT("NONE")) : FPaths::GetCleanFilename(N.Crest); }, [this, P, N](int32 D) { Cycle(P, TEXT("crest"), N.Crest, D); }, nullptr);
		for (int32 k = 0; k < 2; ++k)
		{
			const FPFKit& Kt = k ? N.Kits.Away : N.Kits.Home; const FString Kp = P + (k ? TEXT("/kits/away") : TEXT("/kits/home")), L = k ? TEXT("SECOND ") : TEXT("FIRST "); const int32 Pa = FMath::Clamp(Kt.Pattern, 0, 3);
			Colour(L + TEXT("SHIRT"), Kp, TEXT("shirt"), Kt.Shirt); Colour(L + TEXT("TRIM"), Kp, TEXT("trim"), Kt.Trim); Colour(L + TEXT("SHORTS"), Kp, TEXT("shorts"), Kt.Shorts); Colour(L + TEXT("SOCKS"), Kp, TEXT("socks"), Kt.Socks);
			Add(L + TEXT("PATTERN"), [Pa]() { return FString(Pt[Pa]); }, [Kp, Pa](int32 D) { PFEdit::Set(Kp, TEXT("pattern"), FString(Pk[(Pa + D + 4) % 4])); }, nullptr);
		}
		ResetRow(TEXT("RESET THIS NATION AND ITS PLAYERS"), P);
		break;
	}
	case EPFEdScreen::Player:
	{
		FPFSquadFile Sq; PFWorld::LoadNationSquad(N.Id, Sq); if (!Sq.Players.IsValidIndex(Player)) break;
		const FPFSquadPlayer Pl = Sq.Players[Player]; const FString P = PPath(); static const TCHAR* Rn[4] = { TEXT("GOALKEEPER"), TEXT("DEFENDER"), TEXT("MIDFIELDER"), TEXT("FORWARD") }; static const TCHAR* Rk[4] = { TEXT("GK"), TEXT("DEF"), TEXT("MID"), TEXT("FWD") };
		Add(TEXT("HIS STICKER"), nullptr, nullptr, [this]() { Screen = EPFEdScreen::Sticker; Sel = 0; });
		Add(TEXT("NAME"), [Pl]() { return Pl.Name; }, nullptr, Text(P, TEXT("name"), TEXT("PLAYER'S NAME"), Pl.Name, 24));
		Add(TEXT("NAME ON THE SHIRT"), [Pl]() { return PFWorld::ShirtName(Pl.Name, Pl.Shirt); }, nullptr, Text(P, TEXT("shirt"), TEXT("NAME ON THE SHIRT"), PFWorld::ShirtName(Pl.Name, Pl.Shirt), 14, 0));
		Add(TEXT("NUMBER"), [Pl]() { return FString::FromInt(Pl.Number); }, [P, Pl](int32 D) { PFEdit::Set(P, TEXT("number"), (Pl.Number - 1 + D + 99) % 99 + 1); }, nullptr);
		Add(TEXT("POSITION"), [Pl]() { return FString(Rn[int32(Pl.Role)]); }, [P, Pl](int32 D) { PFEdit::Set(P, TEXT("position"), FString(Rk[(int32(Pl.Role) + D + 4) % 4])); }, nullptr);
		Add(TEXT("AGE"), [Pl]() { return FString::FromInt(Pl.Age); }, [P, Pl](int32 D) { PFEdit::Set(P, TEXT("age"), FMath::Clamp(Pl.Age + D, 15, 45)); }, nullptr);
		const FString Own = PFEdit::Portrait(N.Id, Player + 1);
		Add(TEXT("PORTRAIT"), [Own]() { return Own.IsEmpty() ? FString(TEXT("SHIPPED")) : FPaths::GetCleanFilename(Own); }, [this, P, Own](int32 D) { Cycle(P, TEXT("portrait"), Own, D); }, nullptr);
		for (int32 k = 0; k < PFWorld::NumStats; ++k)
		{
			FPFStats St = Pl.Stats; const int32 V = PFWorld::StatRef(St, k); const FString Key = PFWorld::StatName(k);
			Add(Key.ToUpper(), [V]() { return FString::FromInt(V); }, [P, V, k](int32 D) { PFEdit::Set(P + TEXT("/stats"), PFWorld::StatName(k), FMath::Clamp(V + D, 1, 99)); }, nullptr).Slider = V / 99.f;
		}
		ResetRow(TEXT("RESET THIS PLAYER"), P);
		break;
	}
	case EPFEdScreen::Sticker:
	{
		const PFEdit::FSticker S = PFEdit::Sticker(N.Id, Player + 1); const FString P = SPath();
		FPFSquadFile Sq; PFWorld::LoadNationSquad(N.Id, Sq); const FString Def = Sq.Players.IsValidIndex(Player) ? PFWorld::ShirtName(Sq.Players[Player].Name, FString()) : FString();
		Add(TEXT("PICTURE"), [S]() { return S.Picture.IsEmpty() ? FString(TEXT("HIS PORTRAIT")) : FPaths::GetCleanFilename(S.Picture); }, [this, P, S](int32 D) { Cycle(P, TEXT("picture"), S.Picture, D); }, nullptr);
		Add(TEXT("TEXT"), [S, Def]() { return S.Caption.IsEmpty() ? Def : S.Caption; }, nullptr, Text(P, TEXT("caption"), TEXT("TEXT ON THE STICKER"), S.Caption.IsEmpty() ? Def : S.Caption, 24, 0));
		Add(TEXT("PRINT"), [S]() { return S.Frame < 0 ? FString(TEXT("EACH VERSION'S OWN")) : FString(UPFNation::TierName(S.Frame)); }, [P, S](int32 D) { PFEdit::Set(P, TEXT("frame"), (S.Frame + 1 + D + 9) % 9 - 1); }, nullptr);
		Colour(TEXT("BACKGROUND"), P, TEXT("back"), S.Back.IsEmpty() ? UPFNation::GroundOf(N) : PFWorld::Hex(S.Back.StartsWith(TEXT("#")) ? S.Back.Mid(1) : S.Back));
		ResetRow(TEXT("RESET THIS STICKER"), P);
		break;
	}
	case EPFEdScreen::Import:
		for (const FString& X : PFEdit::Shared()) Add(X, nullptr, nullptr, [this, X]() { if (PFEdit::Count() > 0 && !Twice(X)) return; FString Why; const bool b = PFEdit::Import(X, Why); if (UPFFlow* Fw = F()) Fw->DropPictures(); Say(b ? TEXT("IMPORTED") : TEXT("NOT IMPORTED"), b ? (Why.IsEmpty() ? FString(TEXT("It has replaced your changes; the old ones are in edits_before.json.")) : Why) : X + TEXT(": ") + Why, EPFEdScreen::Home); });
		break;
	default: break;
	}
	return I;
}

void UPFEditor::Tick(float Dt, const FPFPadState& Pad)
{
	UPFFlow* Fl = F(); if (!Fl) return;
	SureT = FMath::Max(0.f, SureT - Dt); if (SureT <= 0.f) Sure.Reset();
	if (PFWorld::Nations().Num() < 32) { if (Pad.pB) Fl->Go(EPFScreen::Main); return; }
	auto Move = [Fl]() { Fl->PlaySfx(TEXT("ui_move"), 0.5f); }; auto Pick = [Fl]() { Fl->PlaySfx(TEXT("ui_select"), 0.6f); };
	if (Screen == EPFEdScreen::Message) { if (Pad.pA || Pad.pB) { Pick(); Screen = MsgNext; Sel = 0; } return; }
	if (Screen == EPFEdScreen::Nations)
	{
		Fl->CGridMove(Sel, Pad); Nation = FMath::Clamp(Sel, 0, 31);
		if (Pad.pA) { Pick(); Screen = EPFEdScreen::Nation; Sel = 0; } else if (Pad.pB) { Screen = EPFEdScreen::Home; Sel = 0; }
		return;
	}
	if (Screen == EPFEdScreen::Squad)
	{
		const int32 Was = Sel; if (Pad.pRight && Sel < 21) Sel++; if (Pad.pLeft && Sel > 0) Sel--; if (Pad.pDown && Sel + 8 < 22) Sel += 8; if (Pad.pUp && Sel >= 8) Sel -= 8;
		Sel = FMath::Clamp(Sel, 0, 21); if (Sel != Was) Move(); Player = Sel;
		if (Pad.pLB || Pad.pRB) { Nation = (Nation + (Pad.pRB ? 1 : 31)) % 32; Move(); }
		if (Pad.pA) { Pick(); Screen = EPFEdScreen::Player; Sel = 0; } else if (Pad.pX) { Pick(); Screen = EPFEdScreen::Sticker; Sel = 0; } else if (Pad.pB) { Screen = EPFEdScreen::Nation; Sel = 0; }
		return;
	}
	if ((Screen == EPFEdScreen::Player || Screen == EPFEdScreen::Sticker) && (Pad.pLB || Pad.pRB)) { Player = (Player + (Pad.pRB ? 1 : 21)) % 22; Move(); }
	TArray<FPFMenuItem> I = Items(); const EPFEdScreen Was = Screen; const int32 V = PFEdit::Version();
	if (I.Num() && Fl->MenuInput(I, Sel, Pad)) { if (Screen != Was) return; }
	if (PFEdit::Version() != V) PFEdit::Save();          // every step is kept at once
	if (Pad.pB)
	{
		switch (Screen)
		{
		case EPFEdScreen::Home: Fl->Go(EPFScreen::Main); Fl->Sel = 4; break;
		case EPFEdScreen::Nation: Screen = EPFEdScreen::Nations; Sel = Nation; break;
		case EPFEdScreen::Player: Screen = EPFEdScreen::Squad; Sel = Player; break;
		case EPFEdScreen::Sticker: Screen = EPFEdScreen::Squad; Sel = Player; break;
		default: Screen = EPFEdScreen::Home; Sel = 0; break;
		}
	}
}

void UPFEditor::Draw(UCanvas* C)
{
	UPFFlow* Fl = F(); UPFNation* Na = UPFNation::Get(this); const TArray<FPFClub>& Ns = PFWorld::Nations(); if (!Fl || !Na || Ns.Num() < 32) return;
	const FPFClub& N = Ns[FMath::Clamp(Nation, 0, 31)]; const FLinearColor Soft = PFHex(0xA9B0D0), Gold = PFHex(0xFFD23C), Wt = FLinearColor::White;
	Fl->CBg(C, FString()); TArray<FPFMenuItem> I = Items();
	const FString Chg = FString::Printf(TEXT("%d CHANGES"), PFEdit::Count()); const int32 Person = Nation * 22 + Player;
	auto Dot = [&](float X, float Y) { Fl->DBox(C, X, Y, 18, 18, PFHex(0x050A1E)); Fl->DBox(C, X + 3, Y + 3, 12, 12, PFHex(0xF6B91C)); };
	switch (Screen)
	{
	case EPFEdScreen::Home:
		Fl->CHead(C, TEXT("EDITOR"), TEXT("THE WORKSHOP"), Chg, TEXT("SAVED AS YOU GO"));
		Fl->CWin(C, 120, 270, 860, 560, TEXT("EDITOR"), true); Fl->CList(C, I, &Sel, 160, 320, 780, 80, 14, 5);
		Fl->CWin(C, 1040, 270, 760, 560, TEXT("YOUR FOLDER"));
		Fl->CWrap(C, TEXT("Your changes are kept outside the game's own files, so a new version of the game doesn't touch them. Put your pictures in the Images folder in there (.png or .jpg, 32 to 2048 pixels); files to swap with friends go in Shared."), 1080, 330, 690, 30, Wt);
		Fl->CWrap(C, PFEdit::Dir().Replace(TEXT("/"), TEXT(" / ")), 1080, 620, 690, 24, Soft);
		Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("A:SELECT"), TEXT("B:MAIN MENU") });
		break;
	case EPFEdScreen::Nations:
		Fl->CHead(C, TEXT("CHOOSE A NATION"), TEXT("THE WORKSHOP"), Chg);
		Fl->CWin(C, 40, 146, 1350, 848); Fl->CNationGrid(C, Sel, -1, -1, 60, 170, 164, 200, [](int32) { return -1.f; });
		for (int32 i = 0; i < 32; ++i) if (PFEdit::Has(TEXT("nations/") + Ns[i].Id)) Dot(60 + (i / 4) * 164 + 138, 170 + 56 + (i % 4) * 200);
		Fl->CTeamCard(C, N, TEXT("NATION"), 1420, 146, 440, 848, true, false);
		Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:EDIT"), TEXT("B:BACK") });
		break;
	case EPFEdScreen::Nation:
	{
		Fl->CHead(C, N.Name, TEXT("NATION, KITS, FLAG"), Chg, PFEdit::Has(NPath()) ? TEXT("CHANGED") : TEXT("AS SHIPPED"));
		Fl->CWin(C, 48, 146, 900, 850, TEXT("NATION")); Fl->CList(C, I, &Sel, 80, 190, 830, 56, 6, 12);
		Fl->CWin(C, 990, 146, 870, 850, N.Short, true);
		Fl->CFlag(C, N.Id, 1030, 200, 330, 220, true); if (!N.Crest.IsEmpty()) { const FVector2D P = Fl->DP(1650, 200); Fl->BadgeFit(C, N.Crest, P.X, P.Y, 170 * Fl->MU, 170 * Fl->MU); }
		FPFSquadFile Sq; PFWorld::LoadNationSquad(N.Id, Sq); const FString Sn = Sq.Players.Num() > 9 ? PFWorld::ShirtName(Sq.Players[9].Name, Sq.Players[9].Shirt) : FString();
		Fl->CShirtBack(C, N.Kits.Home, Sn, Sq.Players.Num() > 9 ? Sq.Players[9].Number : 10, 1390, 210, 240);
		// v0.18 kitcards: the owner's kits until a colour is changed (an edited kit is drawn in its colours, as before)
		if (Fl->KitCards()) { Fl->CKitArt(C, N.Id, N.Kits.Home, 1040, 470, 420); Fl->CKitArt(C, N.Id, N.Kits.Away, 1450, 470, 420); }
		else { Fl->CKitPic(C, N.Kits.Home, 1040, 470, 420); Fl->CKitPic(C, N.Kits.Away, 1450, 470, 420); }
		Fl->CTxV(C, TEXT("FIRST KIT"), 1200, 910, 40, 30, Soft, EPFAlign::Center); Fl->CTxV(C, TEXT("SECOND KIT"), 1610, 910, 40, 30, Soft, EPFAlign::Center);
		Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("LR:CHANGE"), TEXT("A:TYPE / OPEN"), TEXT("B:BACK") });
		break;
	}
	case EPFEdScreen::Squad:
		Fl->CHead(C, N.Name, TEXT("PLAYERS AND STICKERS"), Chg);
		for (int32 i = 0; i < 22; ++i)
		{
			const float W = 198, X = 66 + (i % 8) * 226, Y = 134 + (i / 8) * 290; Fl->Hot(X, Y, W, W * 4 / 3, &Sel, i);
			if (i == Sel) Fl->DBox(C, X - 8, Y - 8, W + 16, W * 4 / 3 + 16, PFHex(0xF6B91C));
			Na->DrawSticker(C, Nation * 22 + i, 0, X, Y, W, 1.f, 1.f, true);
			if (PFEdit::Has(FString::Printf(TEXT("%s/players/%d"), *NPath(), i + 1)) || PFEdit::Has(FString::Printf(TEXT("stickers/%s_%d"), *N.Id, i + 1))) Dot(X + W - 20, Y + 4);
		}
		Fl->CFlag(C, N.Id, 1440, 750, 360, 236, true);
		Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("A:EDIT THE PLAYER"), TEXT("X:EDIT THE STICKER"), TEXT("LB:PREVIOUS"), TEXT("RB:NEXT NATION"), TEXT("B:BACK") });
		break;
	case EPFEdScreen::Player: case EPFEdScreen::Sticker:
	{
		const bool bSt = Screen == EPFEdScreen::Sticker; FPFSquadFile Sq; PFWorld::LoadNationSquad(N.Id, Sq); if (!Sq.Players.IsValidIndex(Player)) break; const FPFSquadPlayer& Pl = Sq.Players[Player];
		Fl->CHead(C, Pl.Name, N.Name.ToUpper() + (bSt ? TEXT("  -  HIS STICKER") : TEXT("  -  THE PLAYER")), FString::Printf(TEXT("%d / 22"), Player + 1), PFEdit::Has(bSt ? SPath() : PPath()) ? TEXT("CHANGED") : TEXT("AS SHIPPED"));
		Fl->CWin(C, 48, 146, 960, 850, bSt ? TEXT("STICKER") : TEXT("PLAYER")); Fl->CList(C, I, &Sel, 80, 190, 890, bSt ? 72 : 56, bSt ? 12 : 6, 12);
		Na->DrawSticker(C, Person, bSt ? (int32(Fl->Time / 1.6f) % 8) : 0, 1060, 160, bSt ? 560 : 400, 1.f, 1.f, !bSt);
		if (bSt) { Fl->CTxV(C, TEXT("ALL EIGHT VERSIONS IN TURN"), 1340, 930, 40, 28, Soft, EPFAlign::Center); }
		else
		{
			Fl->CShirtBack(C, N.Kits.Home, PFWorld::ShirtName(Pl.Name, Pl.Shirt), Pl.Number, 1500, 190, 370);
			Fl->CWin(C, 1060, 740, 800, 256, TEXT("IN THE MATCH")); Fl->CTxV(C, FString::Printf(TEXT("%d  %s"), Pl.Number, *PFWorld::ShirtName(Pl.Name, Pl.Shirt)), 1100, 800, 60, 48, Gold, EPFAlign::Left, true, 720);
			Fl->CTag(C, int32(Pl.Role), 1100, 880, 44); Fl->CTxV(C, FString::Printf(TEXT("OVERALL %d"), Pl.Stats.Overall(Pl.Role == EPFRole::GK)), 1190, 880, 44, 38, Wt);
		}
		Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("LR:CHANGE"), TEXT("A:TYPE / OPEN"), TEXT("LB:PREVIOUS"), TEXT("RB:NEXT PLAYER"), TEXT("B:BACK") });
		break;
	}
	case EPFEdScreen::Import:
		Fl->CHead(C, TEXT("IMPORT A MOD FILE"), TEXT("FILES IN THE SHARED FOLDER"), Chg);
		Fl->CWin(C, 360, 200, 1200, 700, TEXT("SHARED"), true);
		if (I.Num()) Fl->CList(C, I, &Sel, 400, 260, 1120, 70, 10, 7); else Fl->CWrap(C, TEXT("No files yet. Put a friend's coupe98_mod file in the Shared folder (EDITOR, OPEN THE FOLDER) and come back."), 420, 300, 1080, 36, Wt);
		Fl->CTxV(C, SureT > 0.f ? TEXT("PRESS AGAIN: IT REPLACES YOUR CHANGES (A COPY IS KEPT)") : TEXT("A mod file holds names, ratings, kits and pictures. It replaces your own changes."), 960, 830, 40, 28, SureT > 0.f ? Gold : Soft, EPFAlign::Center, false, 1120);
		Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("A:IMPORT"), TEXT("B:BACK") });
		break;
	case EPFEdScreen::Message:
		Fl->CWin(C, 360, 330, 1200, 360, FString(), true); Fl->CPx(C, Msg, 960, 400, 3.f, EPFAlign::Center, false, 1100); { TArray<FString> W; Fl->CWrap(C, Msg2, 420, 500, 1080, 34, Wt); }
		Fl->CHints(C, { TEXT("A:CONTINUE") });
		break;
	}
}
