// BONJOUR FOOTBALL 98 v0.35 - BE A PRO: one man of your own through world cup after world cup, seen from behind him. A win brings a choice of three cards,
// a defeat costs a life, and with none left the run is over; the legacy he leaves makes the next man better from the start. The match is Setup.Mode35 == MD_Pro
#include "PFModes.h"
#include "PFFlow.h"
#include "PFGame.h"
#include "PFNation.h"
#include "Engine/Canvas.h"

namespace
{
	struct FPerk { const TCHAR* Name; const TCHAR* Say; bool bGold; uint32 Col; };
	constexpr int32 NPerk = 18;
	const FPerk Perk[NPerk] = {
		{ TEXT("ROCKET BOOTS"), TEXT("Pace and acceleration +6"), false, 0x3FA0FF }, { TEXT("SNIPER"), TEXT("Shooting +8"), false, 0xFF5A3C }, { TEXT("SILK FEET"), TEXT("Control +8, agility +5"), false, 0xB07CFF }, { TEXT("PLAYMAKER"), TEXT("Passing +8"), false, 0x3FD08A },
		{ TEXT("IRON LEGS"), TEXT("Stamina +10, tackling +6"), false, 0x9AA6C0 }, { TEXT("AIR MAIL"), TEXT("Heading +10"), false, 0x7FC4FF }, { TEXT("SIXTH SENSE"), TEXT("Positioning and reactions +8"), false, 0xFFB03C }, { TEXT("CAPTAIN"), TEXT("Every team-mate +3 at everything"), true, 0xFFD23C },
		{ TEXT("BRICK WALL"), TEXT("Your defenders +6"), false, 0xC07A4A }, { TEXT("SAFE HANDS"), TEXT("Your keeper +10"), false, 0x58D878 }, { TEXT("SECOND WIND"), TEXT("One more life"), true, 0xFF4A7A }, { TEXT("FAN CLUB"), TEXT("+2 legacy for every match you win"), false, 0xF08CC8 },
		{ TEXT("BUTTERFINGERS"), TEXT("Their keepers -8"), false, 0xE8E04A }, { TEXT("THE JINX"), TEXT("Every opponent -3 at everything"), true, 0x9A4DFF }, { TEXT("FLYING START"), TEXT("Every match begins with you 1-0 up"), true, 0xFF8A1C }, { TEXT("OVERTIME"), TEXT("Halves are 15 seconds longer"), false, 0x8AA0B8 },
		{ TEXT("STRIKE PARTNERS"), TEXT("Your forwards +6"), false, 0xFF7A5C }, { TEXT("ALL-ROUNDER"), TEXT("You are +3 at everything"), false, 0x7CF07C } };
	const TCHAR* const UpName[6] = { TEXT("BORN FAST"), TEXT("BORN FINISHER"), TEXT("BORN PASSER"), TEXT("BORN DRIBBLER"), TEXT("THICK SKIN"), TEXT("LUCKY STAR") }; const TCHAR* const UpSay[6] = { TEXT("START WITH +4 PACE"), TEXT("START WITH +4 SHOOTING"), TEXT("START WITH +4 PASSING"), TEXT("START WITH +4 CONTROL"), TEXT("START WITH A LIFE MORE"), TEXT("MORE GOLD CARDS") }; const int32 UpCost[5] = { 4, 7, 11, 16, 22 };
	const TCHAR* const RoleNm[3] = { TEXT("DEFENDER"), TEXT("MIDFIELDER"), TEXT("FORWARD") }; const TCHAR* const GameNm[7] = { TEXT("GROUP, GAME 1"), TEXT("GROUP, GAME 2"), TEXT("GROUP, GAME 3"), TEXT("LAST SIXTEEN"), TEXT("QUARTER-FINAL"), TEXT("SEMI-FINAL"), TEXT("THE FINAL") };
	void Plus(FPFStats& S, int32 A, bool bKeep = false) { for (int32 i = 0; i < PFWorld::NumStats; ++i) { if (i == PFWorld::NumStats - 1 && !bKeep) break; uint8& V = PFWorld::StatRef(S, i); V = uint8(FMath::Clamp(int32(V) + A, 20, 99)); } }
	void Add(uint8& V, int32 A) { V = uint8(FMath::Clamp(int32(V) + A, 20, 99)); }
}

void UPFModes::ProBegin()
{
	Load(); Pro = FPro(); Pro.bOn = true; Pro.Nat = ProNat; Pro.Role = ProRole; Pro.Name = ProName; Pro.Num = ProRole == 0 ? 5 : ProRole == 1 ? 10 : 9; Pro.Lives = 1 + FMath::Min(2, Up[4]); Pro.Look = Rng.Int(22); ++ProRuns; const int32 B = 62;
	for (int32 i = 0; i < PFWorld::NumStats; ++i) PFWorld::StatRef(Pro.S, i) = uint8(B + Rng.Int(5)); Pro.S.Keeping = 20; if (ProRole == 0) { Add(Pro.S.Tackling, 12); Add(Pro.S.Heading, 8); } else if (ProRole == 1) { Add(Pro.S.Passing, 11); Add(Pro.S.Control, 9); } else { Add(Pro.S.Shooting, 12); Add(Pro.S.Pace, 8); }
	Add(Pro.S.Pace, Up[0] * 4); Add(Pro.S.Accel, Up[0] * 3); Add(Pro.S.Shooting, Up[1] * 4); Add(Pro.S.Passing, Up[2] * 4); Add(Pro.S.Control, Up[3] * 4); Add(Pro.S.Agility, Up[3] * 3); Offer[0] = -1; ProPaths(); Go(EPFModeScreen::ProHub); Save();
}

// two ways on: the one you would expect, and a better side for a better card
void UPFModes::ProPaths()
{
	FTour O; O.Nat = Pro.Nat; O.Stage = Pro.Game; O.Cups = Pro.Cups; OppA = Rival(O, Pro.Game); const TArray<FPFClub>& N = PFWorld::Nations(); TArray<int32> L; for (int32 i = 0; i < N.Num(); ++i) if (i != Pro.Nat && i != OppA) L.Add(i); L.StableSort([&](int32 A, int32 B) { return N[A].Rating < N[B].Rating; });
	int32 K = 0; while (K < L.Num() - 1 && N[L[K]].Rating < N[OppA].Rating + 4) ++K; OppB = L[FMath::Clamp(K + Rng.Int(3), 0, L.Num() - 1)]; if (N[OppB].Rating < N[OppA].Rating) Swap(OppA, OppB);
}

void UPFModes::ProPlay(bool bHard)
{
	UPFFlow* Fl = F(); const TArray<FPFClub>& N = PFWorld::Nations(); Bet = bHard ? 1 : 0; const int32 Op = bHard ? OppB : OppA; if (!N.IsValidIndex(Op) || !N.IsValidIndex(Pro.Nat)) return; FPFMatchSetup S = Fl->NationMatch(N[Pro.Nat], N[Op], 0); S.Mode35 = FPFMatch::MD_Pro; S.Weather = Pro.Game == 2 ? 1 : 0; S.HalfSeconds = 85.f + 15.f * PerkN(15); S.Level = FMath::Clamp(0.10f * Pro.Cups + 0.05f * Pro.Game, 0.f, 0.95f); static const TCHAR* St[3] = { TEXT("Daylight"), TEXT("Sunset"), TEXT("Floodlit_Night") }; S.Stage = St[Pro.Game >= 5 ? 2 : Pro.Game % 3]; if (Fl->Venues().Num()) S.Venue = Fl->Venues()[(Pro.Game + Pro.Cups * 7) % Fl->Venues().Num()].Id;
	const EPFRole R = Pro.Role == 0 ? EPFRole::DEF : Pro.Role == 1 ? EPFRole::MID : EPFRole::FWD; int32 Me = -1; float Bd = 1e9f; for (int32 i = 0; i < S.Home.XI.Num(); ++i) if (S.Home.XI[i].Role == R) { const float D = FMath::Abs(S.Home.XI[i].Slot.Y) - (R == EPFRole::MID ? S.Home.XI[i].Slot.X * 0.3f : 0.f); if (D < Bd) { Bd = D; Me = i; } } if (Me < 0) Me = S.Home.XI.Num() - 1;
	for (int32 i = 0; i < S.Home.XI.Num(); ++i) { FPFPlayerSetup& P = S.Home.XI[i]; if (i == Me) continue; const bool bK = P.Role == EPFRole::GK; Plus(P.Stats, 3 * PerkN(7), bK); if (P.Role == EPFRole::DEF) Plus(P.Stats, 6 * PerkN(8)); if (P.Role == EPFRole::FWD) Plus(P.Stats, 6 * PerkN(16)); if (bK) Add(P.Stats.Keeping, 10 * PerkN(9)); if (P.Number == Pro.Num) P.Number = S.Home.XI[Me].Number; }
	for (FPFPlayerSetup& P : S.Away.XI) { const bool bK = P.Role == EPFRole::GK; Plus(P.Stats, -3 * PerkN(13), bK); if (bK) Add(P.Stats.Keeping, -8 * PerkN(12)); }
	FPFPlayerSetup& P = S.Home.XI[Me]; P.Name = Pro.Name; P.Shirt = Pro.Name; P.Number = Pro.Num; P.Stats = Pro.S; P.Portrait = FString::Printf(TEXT("%s_%d"), *N[Pro.Nat].Id, FMath::Clamp(Pro.Look, 1, 21) + 1); S.ProMan = Me; Play35(S);
	if (HasPerk(14) && Fl->MatchActor) Fl->MatchActor->Match.Score[0] = 1; if (Fl->MatchActor && FCString::Stristr(FCommandLine::Get(), TEXT("-pfmodetest="))) Fl->MatchActor->Match.bAutoPad = true;
}

void UPFModes::ProAfter(const FPFMatch& M)
{
	Mode = 2; if (M.bQuit) { Go(EPFModeScreen::ProHub); return; } LastFor = M.Score[0]; LastAg = M.Score[1]; LastRating = M.M35.Rating; LastG = M.M35.MyGoals; LastA = M.M35.MyAssists; Pro.Goals += LastG; Pro.Assists += LastA; ++Pro.P; LastRes = LastFor > LastAg ? 1 : LastFor < LastAg ? -1 : 0;
	// a good match makes a better player
	const int32 Gr = LastRating >= 8.5f ? 4 : LastRating >= 7.5f ? 3 : LastRating >= 6.5f ? 2 : 1; for (int32 k = 0; k < Gr; ++k) Add(PFWorld::StatRef(Pro.S, Rng.Int(PFWorld::NumStats - 1)), 1); Earned = 0; bCupWon = false;
	if (LastRes > 0)
	{
		++Pro.W; Earned = 1 + Bet + 2 * PerkN(11); if (Pro.Game >= 6) { bCupWon = true; ++Pro.Cups; ++ProCups; Pro.Game = 0; Pro.Year += 4; Earned += 10; ++Pro.Lives; if (UPFNation* Na = UPFNation::Get(this)) if (!bNoSave) { Na->NumPeople(); Na->Francs += 80000; Na->SaveNow(); } } else ++Pro.Game;
		Legacy += Earned; ProBest = FMath::Max(ProBest, Pro.Cups * 7 + Pro.Game); ProPaths(); ProDeal(); Go(EPFModeScreen::ProPerk);
	}
	else if (LastRes < 0) { --Pro.Lives; if (Pro.Lives < 0) { ProBest = FMath::Max(ProBest, Pro.Cups * 7 + Pro.Game); Earned = Pro.W; Legacy += 2; Pro.bOn = false; Go(EPFModeScreen::ProOver); } else Go(EPFModeScreen::ProHub); }
	else Go(EPFModeScreen::ProHub);
	Save();
}

void UPFModes::ProDeal()
{
	for (int32 i = 0; i < 3; ++i) for (int32 k = 0; k < 60; ++k) { const int32 V = Rng.Int(NPerk); if (Perk[V].bGold && !(Bet && i == 0) && Rng.Unit() > 0.25f + 0.12f * Up[5]) continue; if (Bet && i == 0 && !Perk[V].bGold) continue; if (V == 14 && HasPerk(14)) continue; bool b = false; for (int32 j = 0; j < i; ++j) b |= Offer[j] == V; if (!b) { Offer[i] = V; break; } }
}

void UPFModes::ProTake(int32 i)
{
	const int32 K = Offer[FMath::Clamp(i, 0, 2)]; FPFStats& S = Pro.S; Pro.Perks.Add(K); Offer[0] = Offer[1] = Offer[2] = -1;
	switch (K) { case 0: Add(S.Pace, 6); Add(S.Accel, 6); break; case 1: Add(S.Shooting, 8); break; case 2: Add(S.Control, 8); Add(S.Agility, 5); break; case 3: Add(S.Passing, 8); break; case 4: Add(S.Stamina, 10); Add(S.Tackling, 6); break; case 5: Add(S.Heading, 10); break; case 6: Add(S.Positioning, 8); Add(S.Reactions, 8); break; case 10: ++Pro.Lives; break; case 17: Plus(S, 3); break; default: break; }
	Go(EPFModeScreen::ProHub); Save();
}

void UPFModes::ProTick(const FPFPadState& Pad)
{
	UPFFlow* Fl = F(); auto Snd = [&]() { Fl->PlaySfx(TEXT("ui_select"), 0.6f); }; const bool bA = Pad.pA && T > 0.2f;
	if (Screen == EPFModeScreen::ProNew)
	{
		Move(Sel, 10, Pad); if (Pad.pB) { Go(EPFModeScreen::Pick, 1); return; } if (Sel == 1 && (Pad.pLeft || Pad.pRight)) {} if (!bA) return; Snd();
		if (Sel == 0) ProBegin(); else if (Sel == 1) Fl->AskText(TEXT("YOUR PLAYER'S NAME"), ProName, 12, [this](const FString& S) { FString K; for (TCHAR Ch : S.ToUpper()) if (Ch != TEXT('\n') && Ch != TEXT('\r')) K += Ch; K.TrimStartAndEndInline(); if (!K.IsEmpty()) ProName = K; Save(); }); else if (Sel == 2) { ProRole = (ProRole + 1) % 3; Save(); } else if (Sel == 3) { ProNat = (ProNat + 1) % FMath::Max(1, PFWorld::Nations().Num()); Save(); }
		else { const int32 k = Sel - 4, Mx = k == 4 ? 2 : 5; if (Up[k] < Mx && Legacy >= UpCost[Up[k]]) { Legacy -= UpCost[Up[k]]; ++Up[k]; Save(); } }
		return;
	}
	if (Screen == EPFModeScreen::ProPerk) { Move(Sel, 3, Pad); if (bA && T > 0.7f) { Snd(); ProTake(Sel); } return; }
	if (Screen == EPFModeScreen::ProOver) { if ((Pad.pA || Pad.pB) && T > 0.8f) { Snd(); Go(EPFModeScreen::ProNew); } return; }
	Move(Sel, 3, Pad); if (Pad.pB) { Go(EPFModeScreen::Pick, 1); return; } if (!bA) return; Snd(); if (Sel < 2) ProPlay(Sel == 1); else { Pro.bOn = false; Pro.Lives = -1; Earned = Pro.W; Legacy += 2; Go(EPFModeScreen::ProOver); Save(); }
}

void UPFModes::ProDrawMenu(UCanvas* C)
{
	UPFFlow* Fl = F(); const TArray<FPFClub>& N = PFWorld::Nations(); if (N.Num() < 32) return; const FLinearColor Wh = FLinearColor::White, Gd = PFHex(0xFFD23C), Gy = PFHex(0xA9B0D0); static const TCHAR* Sn[6] = { TEXT("PACE"), TEXT("SHOOTING"), TEXT("PASSING"), TEXT("CONTROL"), TEXT("TACKLING"), TEXT("HEADING") };
	auto Stats = [&](const FPFStats& S, float X, float Y, float W) { const int32 V[6] = { S.Pace, S.Shooting, S.Passing, S.Control, S.Tackling, S.Heading }; for (int32 i = 0; i < 6; ++i) { Fl->CTxV(C, Sn[i], X, Y + i * 46, 38, 28, Gy); Bar(C, X + 170, Y + 10 + i * 46, W - 240, 20, V[i] / 99.f, V[i] >= 85 ? PFHex(0x8CFF6E) : V[i] >= 70 ? Gd : PFHex(0x7FC4FF)); Fl->CTxV(C, FString::FromInt(V[i]), X + W, Y + i * 46, 38, 36, Wh, EPFAlign::Right, true); } };
	Fl->CBg(C, Screen == EPFModeScreen::ProOver ? TEXT("ph/despair") : TEXT("ph/night"), 0.55f);
	if (Screen == EPFModeScreen::ProNew)
	{
		Fl->CHead(C, TEXT("BE A PRO"), TEXT("A NEW PLAYER"), FString::Printf(TEXT("LEGACY %d"), Legacy), FString::Printf(TEXT("RUNS %d   WORLD CUPS %d"), ProRuns, ProCups)); const FPFClub& Nt = N[ProNat]; Fl->CWin(C, 48, 130, 640, 850, TEXT("YOU"), true); Fl->CShirtBack(C, Nt.Kits.Home, ProName.ToUpper(), ProRole == 0 ? 5 : ProRole == 1 ? 10 : 9, 208, 210, 320);
		Button(C, TEXT("START THE RUN"), 88, 580, 560, 90, 0, true, 48); Button(C, TEXT("NAME:  ") + ProName, 88, 684, 560, 70, 1); Button(C, FString(TEXT("PLAYS:  ")) + RoleNm[ProRole], 88, 768, 560, 70, 2); Button(C, TEXT("NATION:  ") + Nt.Name.ToUpper(), 88, 852, 560, 70, 3);
		Fl->CWin(C, 728, 130, 1144, 850, TEXT("LEGACY: WHAT EVERY NEW MAN STARTS WITH"), false);
		for (int32 k = 0; k < 6; ++k) { const float X = 768 + (k % 2) * 540, Y = 220 + (k / 2) * 230; const int32 Mx = k == 4 ? 2 : 5; const bool bMax = Up[k] >= Mx, bCan = !bMax && Legacy >= UpCost[Up[k]], bS = Sel == k + 4; Fl->DBox(C, X, Y, 520, 206, bS ? PFHex(0xFFD23C) : PFHex(0x2A3568)); Fl->DBox(C, X + 4, Y + 4, 512, 198, PFHex(bS ? 0x1C2A60 : 0x0B1638)); Fl->CTxV(C, UpName[k], X + 22, Y + 14, 48, 42, bCan || bMax ? Wh : Gy, EPFAlign::Left, true, 470); Fl->CTxV(C, UpSay[k], X + 22, Y + 68, 36, 27, Gy); for (int32 i = 0; i < Mx; ++i) Fl->DBox(C, X + 22 + i * 44, Y + 120, 36, 18, i < Up[k] ? PFHex(0x8CFF6E) : PFHex(0x25305A)); Fl->CTxV(C, bMax ? FString(TEXT("COMPLETE")) : FString::Printf(TEXT("COSTS %d"), UpCost[Up[k]]), X + 498, Y + 146, 44, 34, bMax ? PFHex(0x8CFF6E) : bCan ? Gd : PFHex(0xFF6A4A), EPFAlign::Right, true); Fl->Hot(X, Y, 520, 206, &Sel, k + 4); }
		Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("A:SELECT"), TEXT("B:BACK") }); return;
	}
	if (Screen == EPFModeScreen::ProOver)
	{
		Fl->CHead(C, TEXT("BE A PRO"), TEXT("THE RUN IS OVER")); Fl->CWin(C, 360, 190, 1200, 700, FString(), true); Fl->CPx(C, Pro.Name.ToUpper(), 960, 240, 5.f, EPFAlign::Center, false, 1100); Fl->CTxV(C, TEXT("HANGS UP HIS BOOTS"), 960, 350, 60, 48, Wh, EPFAlign::Center, true); const FString A[4] = { FString::Printf(TEXT("WORLD CUPS  %d"), Pro.Cups), FString::Printf(TEXT("WON  %d OF %d"), Pro.W, Pro.P), FString::Printf(TEXT("GOALS  %d"), Pro.Goals), FString::Printf(TEXT("ASSISTS  %d"), Pro.Assists) }; for (int32 i = 0; i < 4; ++i) Fl->CTxV(C, A[i], i & 1 ? 1260 : 660, 450 + (i / 2) * 90, 70, 46, Gd, EPFAlign::Center, true);
		Fl->CTxV(C, FString::Printf(TEXT("LEGACY TO SPEND ON THE NEXT ONE: %d"), Legacy), 960, 680, 60, 42, PFHex(0x8CFF6E), EPFAlign::Center, true); Fl->CTxV(C, TEXT("Every run makes the next man better. Go again."), 960, 770, 50, 34, Wh, EPFAlign::Center); Fl->CHints(C, { TEXT("A:CONTINUE") }); return;
	}
	if (Screen == EPFModeScreen::ProPerk)
	{
		Fl->CHead(C, bCupWon ? TEXT("WORLD CHAMPIONS!") : TEXT("YOU WIN!"), FString::Printf(TEXT("%d - %d     YOUR RATING %.1f     GOALS %d     ASSISTS %d     LEGACY +%d"), LastFor, LastAg, LastRating, LastG, LastA, Earned)); Fl->CPx(C, bCupWon ? TEXT("THE CUP IS YOURS. PICK A CARD") : TEXT("PICK A CARD"), 960, 150, 4.f, EPFAlign::Center, true, 1700);
		for (int32 i = 0; i < 3; ++i) { const int32 K = Offer[i]; if (K < 0 || K >= NPerk) continue; const FPerk& P = Perk[K]; const bool bS = i == Sel; const float In = FMath::Clamp((T - 0.12f * i) * 4.f, 0.f, 1.f), W = 460, X = 210 + i * 520, Y = 270 - (bS ? 20 : 0) + 500 * (1 - In) * (1 - In); Fl->DBox(C, X - 8, Y - 8, W + 16, 636, bS ? Wh : PFHex(0x050A1E)); Fl->DBox(C, X, Y, W, 620, PFHex(P.bGold ? 0x6A4A08 : 0x0B1638)); Fl->DBox(C, X, Y, W, 300, PFHex(P.Col)); for (int32 k = 0; k < 6; ++k) Fl->DBox(C, X, Y + k * 50, W, 25, FLinearColor(1, 1, 1, 0.10f)); if (P.bGold) for (int32 k = 0; k < 3; ++k) for (int32 q = 0; q < 5; ++q) { const FVector2D O(X + 150 + k * 80, Y + 48); const float A = -PI * 0.5f + q * PI * 0.4f; Tri(C, O + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 30.f, O + FVector2D(FMath::Cos(A + PI * 0.7f), FMath::Sin(A + PI * 0.7f)) * 13.f, O + FVector2D(FMath::Cos(A - PI * 0.7f), FMath::Sin(A - PI * 0.7f)) * 13.f, PFHex(0x5A3A00)); } { static const TCHAR* Ic[NPerk] = { TEXT("deck_next"), TEXT("-ball"), TEXT("kit_socks"), TEXT("dpad"), TEXT("kit_shorts"), TEXT("wind"), TEXT("sun"), TEXT("whistle"), TEXT("face_3"), TEXT("-gk_0"), TEXT("medic"), TEXT("face_5"), TEXT("-gk_4"), TEXT("wx_rain"), TEXT("deck_fast"), TEXT("clock"), TEXT("kit_shirt"), TEXT("gear") }; const float Yy = Y + 92 + 10 * FMath::Sin(Fl->Time * 3.f + i); const FString In2 = Ic[K]; if (In2 == TEXT("-ball")) Fl->DTex(C, TEXT("GameData/UI/c98/px/ball.png"), X + 145, Yy, 170, 170); else if (In2[0] == TEXT('-')) { Fl->DTexFit(C, TEXT("GameData/UI/pens31/") + In2.Mid(1) + TEXT(".png"), X + 90, Yy - 10, 280, 200); Fl->DTexFit(C, TEXT("GameData/UI/pens31/kit_") + In2.Right(1) + TEXT(".png"), X + 90, Yy - 10, 280, 200, PFHex(0xFFD23C)); } else Fl->CIcon(C, *In2, X + 130, Yy, 200, 180); } Fl->CTxV(C, P.Name, X + W * 0.5f, Y + 326, 60, 50, P.bGold ? Gd : Wh, EPFAlign::Center, true, W - 30); Lines(C, P.Say, X + 40, Y + 410, W - 80, 36, PFHex(0xD8DCEC)); if (const int32 H = PerkN(K)) Fl->CTxV(C, FString::Printf(TEXT("YOU HAVE %d"), H), X + W * 0.5f, Y + 550, 40, 30, Gy, EPFAlign::Center); Fl->Hot(X, Y, W, 620, &Sel, i); }
		Fl->CHints(C, { TEXT("LR:CHOOSE"), TEXT("A:TAKE IT") }); return;
	}
	Fl->CHead(C, TEXT("BE A PRO"), FString::Printf(TEXT("WORLD CUP %d     %s"), Pro.Year, GameNm[Pro.Game]), N[Pro.Nat].Name, FString::Printf(TEXT("PLAYED %d   WON %d   GOALS %d   ASSISTS %d"), Pro.P, Pro.W, Pro.Goals, Pro.Assists));
	Fl->CWin(C, 48, 130, 620, 850, Pro.Name.ToUpper(), true); Fl->CShirtBack(C, N[Pro.Nat].Kits.Home, Pro.Name.ToUpper(), Pro.Num, 88, 212, 230); Fl->CTxV(C, RoleNm[Pro.Role], 350, 220, 44, 36, Gd, EPFAlign::Left, true); Fl->CTxV(C, TEXT("LIVES"), 350, 280, 40, 30, Gy); for (int32 i = 0; i < FMath::Min(8, Pro.Lives + 1); ++i) { Fl->DBox(C, 350 + (i % 6) * 48, 326 + (i / 6) * 44, 38, 34, PFHex(0xE0262E)); Fl->DBox(C, 356 + (i % 6) * 48, 332 + (i / 6) * 44, 10, 8, PFHex(0xFFC0C0)); } Stats(Pro.S, 88, 480, 540);
	Fl->CTxV(C, TEXT("CARDS"), 88, 770, 36, 28, Gy); FString Pk; for (int32 K = 0; K < NPerk; ++K) if (const int32 H = PerkN(K)) Pk += (Pk.IsEmpty() ? TEXT("") : TEXT(",  ")) + FString(Perk[K].Name) + (H > 1 ? FString::Printf(TEXT(" x%d"), H) : FString()); Lines(C, Pk.IsEmpty() ? FString(TEXT("None yet. Win a match and pick one.")) : Pk, 88, 810, 540, 25, Wh);
	Fl->CTxV(C, TEXT("WHO DO YOU WANT NEXT?"), 1290, 130, 60, 48, Wh, EPFAlign::Center, true);
	for (int32 i = 0; i < 2; ++i) { const int32 O = i ? OppB : OppA; if (!N.IsValidIndex(O)) continue; const float X = 708 + i * 594, Y = 206; const bool bS = Sel == i; Fl->CWin(C, X, Y, 570, 590, i ? TEXT("THE HARD WAY") : TEXT("THE EASY WAY"), bS); Fl->CFlag(C, N[O].Id, X + 150, Y + 100, 270, 180, true); Fl->CTxV(C, N[O].Name.ToUpper(), X + 285, Y + 310, 56, 48, Wh, EPFAlign::Center, true, 520); Fl->CTxV(C, FString::Printf(TEXT("RATING %d"), N[O].Rating), X + 285, Y + 374, 50, 40, Gd, EPFAlign::Center, true); Fl->CTxV(C, i ? TEXT("A GOLD CARD IS SURE") : TEXT("THREE ORDINARY CARDS"), X + 285, Y + 446, 40, 32, i ? Gd : Gy, EPFAlign::Center); Fl->CTxV(C, FString::Printf(TEXT("LEGACY +%d"), 1 + i + 2 * PerkN(11)), X + 285, Y + 492, 40, 32, PFHex(0x8CFF6E), EPFAlign::Center); if (bS) Fl->CNine(C, TEXT("sel"), X - 6, Y - 6, 582, 602, 0.6f + 0.4f * FMath::Sin(Fl->Time * 7.f)); Fl->Hot(X, Y, 570, 590, &Sel, i); }
	if (Pro.P && LastRes <= 0) Fl->CTxV(C, FString::Printf(TEXT("LAST TIME: %d - %d. %s"), LastFor, LastAg, LastRes < 0 ? TEXT("THAT COST A LIFE") : TEXT("A DRAW: PLAY ON")), 1290, 810, 44, 32, PFHex(0xFF9A7A), EPFAlign::Center); Button(C, TEXT("END THIS RUN"), 1050, 862, 480, 70, 2); Fl->DBox(C, 700, 942, 1172, 66, PFHex(0x050A1E, 0.8f)); Fl->CTxV(C, TEXT("SPACE / A: PASS, OR CALL FOR THE BALL      L / B: HOLD TO SHOOT, OR SLIDE"), 1286, 944, 32, 25, PFHex(0xC6CCE4), EPFAlign::Center, false, 1140); Fl->CTxV(C, TEXT("K / X: CROSS      I / Y: THROUGH BALL      SHIFT / RT: SPRINT"), 1286, 974, 32, 25, PFHex(0xC6CCE4), EPFAlign::Center, false, 1140); Fl->CHints(C, { TEXT("LR:CHOOSE"), TEXT("A:PLAY"), TEXT("B:BACK") });
}
