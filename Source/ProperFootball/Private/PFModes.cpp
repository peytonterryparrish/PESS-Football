// BONJOUR FOOTBALL 98 v0.35 - the seven game modes: picking one, the ladder five of them share, and what each match asks of the hands (PFModes.h)
#include "PFModes.h"
#include "PFFlow.h"
#include "PFGame.h"
#include "PFNation.h"
#include "PFSprites.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	struct FInfo { const TCHAR* Name; const TCHAR* Sub; const TCHAR* Say; const TCHAR* How; uint32 Col; };
	const FInfo Info[8] = {
		{ TEXT("ARCADE"), TEXT("FAST AND SIMPLE"), TEXT("Seen from above, up the screen, at full speed. One button: tap to pass, hold to shoot. No whistle for fouls. Score twice running and your side is on fire."), TEXT("MOVE: STICK OR WASD    SPACE / A: TAP TO PASS, HOLD TO SHOOT    WITHOUT THE BALL: SLIDE    Q / LB: OTHER MAN"), 0x2FA84F },
		{ TEXT("BE A PRO"), TEXT("ONE MAN, CUP AFTER CUP"), TEXT("Make your own player and see it all from behind him. Pick a new skill after every win. Lose your lives and the run is over, but the next one starts stronger."), TEXT("SPACE / A: PASS, OR CALL FOR THE BALL    L / B: HOLD TO SHOOT, OR SLIDE    K / X: CROSS    SHIFT / RT: SPRINT"), 0x3D7BFF },
		{ TEXT("MANAGER"), TEXT("BUILD A DYNASTY"), TEXT("Run a nation for as long as they will have you. Scout teenagers, watch them grow, pick the side, change things during the match, and win as many cups as you can."), TEXT(""), 0xC9862B },
		{ TEXT("SCORE MATCH"), TEXT("DRAW IT, TWO MINUTES"), TEXT("Two minutes against the clock. Draw a line and the ball follows it: to a man, into space, round the wall, into the corner. Think too long and he plays without you."), TEXT("HOLD THE LEFT BUTTON ON YOUR MAN AND DRAW: TO A TEAM-MATE, INTO SPACE, OR INTO THE GOAL    SHORT LINE: DRIBBLE"), 0xE0482E },
		{ TEXT("TOP GOAL"), TEXT("TEN BIG CHANCES"), TEXT("Only the moments that matter: ten chances between the two sides. The better your team, the more of them are yours. Draw your passes, then press S and pick your spot."), TEXT("DRAW A LINE TO PASS    S / B: SHOOT, THEN CLICK WHERE IN THE GOAL    THEIR CHANCE: PICK THE SIDE YOUR KEEPER DIVES"), 0xF2B91C },
		{ TEXT("TACTICIAN"), TEXT("PLAN IT, THEN WATCH"), TEXT("The match stands still while you plan: pass, run, pass, shot, with the odds of each on the screen. Press GO and see what your men make of it."), TEXT("DRAG FROM A MAN: TO A MATE, INTO SPACE, INTO THE GOAL    OTHERS: DRAG THEIR RUNS    SPACE: GO    RIGHT CLICK: UNDO"), 0x8A5CF0 },
		{ TEXT("SUPER STRIKERS"), TEXT("SPECIAL SHOTS, WILD SAVES"), TEXT("Football as the cartoons play it. Fill your spirit, let fly with a shot that has a name, wear the keeper down, and pick up what glows on the grass."), TEXT("SPACE / A: TAP TO PASS, HOLD TO SHOOT    I / Y: SPECIAL SHOT    E / RB: SPECIAL DRIBBLE OR TACKLE    MASH SPACE IN THE CUT SCENE"), 0xF0359A },
		{ TEXT("FRIENDLY"), TEXT("ANY TWO NATIONS"), TEXT("An ordinary match between any two of the 32 nations, on any of the ten grounds, with the pad or the mouse."), TEXT(""), 0x7A8AB0 } };
	const TCHAR* const StageName[7] = { TEXT("ROUND ONE"), TEXT("ROUND TWO"), TEXT("ROUND THREE"), TEXT("LAST SIXTEEN"), TEXT("QUARTER-FINAL"), TEXT("SEMI-FINAL"), TEXT("THE FINAL") };
	const TCHAR* const CupName[5] = { TEXT("BRONZE CUP"), TEXT("SILVER CUP"), TEXT("GOLD CUP"), TEXT("MASTERS CUP"), TEXT("LEGENDS CUP") };
	FString P8(const TCHAR* N) { return FString(TEXT("GameData/UI/pens31/")) + N + TEXT(".png"); }
	float Ease(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
}

UPFModes* UPFModes::Get(const UObject* Ctx) { const UPFFlow* Fl = UPFFlow::Get(Ctx); UGameInstance* G = Fl ? Fl->GetGameInstance() : nullptr; return G ? G->GetSubsystem<UPFModes>() : nullptr; }
UPFFlow* UPFModes::F() const { return UPFFlow::Get(this); }
FString UPFModes::File() const { return FPaths::ProjectSavedDir() / TEXT("pf_modes.txt"); }

void UPFModes::Save()
{
	if (bNoSave) return; FString O = TEXT("modes35\n");
	for (int32 i = 1; i < 8; ++i) { const FTour& A = Tour[i]; O += FString::Printf(TEXT("tour %d %d %d %d %d %d %d %d %d\n"), i, A.Nat, A.Stage, A.Cups, A.P, A.W, A.GF, A.GA, A.Best); }
	O += FString::Printf(TEXT("legacy %d %d %d %d %d %d %d %d %d %d\n"), Legacy, ProRuns, ProBest, ProCups, Up[0], Up[1], Up[2], Up[3], Up[4], Up[5]); O += FString::Printf(TEXT("proname %d %d %s\n"), ProRole, ProNat, *ProName);
	if (Pro.bOn)
	{
		O += FString::Printf(TEXT("pro %d %d %d %d %d %d %d %d %d %d %d %d"), Pro.Nat, Pro.Role, Pro.Num, Pro.Game, Pro.Year, Pro.Lives, Pro.Goals, Pro.Assists, Pro.P, Pro.W, Pro.Cups, Pro.Look); O += TEXT("\nprostats"); FPFStats S = Pro.S; for (int32 i = 0; i < PFWorld::NumStats; ++i) O += FString::Printf(TEXT(" %d"), PFWorld::StatRef(S, i));
		O += FString::Printf(TEXT("\nproopp %d %d\nproperks"), OppA, OppB); for (int32 K : Pro.Perks) O += FString::Printf(TEXT(" %d"), K); O += TEXT("\n");
		if (Screen == EPFModeScreen::ProPerk) O += FString::Printf(TEXT("prooffer %d %d %d\n"), Offer[0], Offer[1], Offer[2]);
	}
	PF::SaveSafe(File(), O + TEXT("end35\n"));
}

void UPFModes::Load()
{
	if (bLoaded) return; bLoaded = true; Rng = PF::FRng(FPlatformTime::Cycles64()); FString S; if (bNoSave) return; const int32 R = PF::LoadSafe(File(), S, TEXT("modes35"), TEXT("end35")); if (R < 0) bNoSave = true; if (R <= 0) { MgrLoad(); return; }
	TArray<FString> L; S.ParseIntoArrayLines(L);
	for (const FString& Ln : L)
	{
		TArray<FString> W; Ln.ParseIntoArray(W, TEXT(" ")); if (!W.Num()) continue; auto N = [&](int32 i) { return W.IsValidIndex(i) ? FCString::Atoi(*W[i]) : 0; };
		if (W[0] == TEXT("tour") && N(1) > 0 && N(1) < 8) { FTour& A = Tour[N(1)]; A.Nat = FMath::Clamp(N(2), -1, 31); A.Stage = FMath::Clamp(N(3), 0, 6); A.Cups = N(4); A.P = N(5); A.W = N(6); A.GF = N(7); A.GA = N(8); A.Best = N(9); }
		else if (W[0] == TEXT("legacy")) { Legacy = N(1); ProRuns = N(2); ProBest = N(3); ProCups = N(4); for (int32 i = 0; i < 6; ++i) Up[i] = FMath::Clamp(N(5 + i), 0, 5); }
		else if (W[0] == TEXT("proname")) { ProRole = FMath::Clamp(N(1), 0, 2); ProNat = FMath::Clamp(N(2), 0, 31); FString Nm; for (int32 i = 3; i < W.Num(); ++i) Nm += (i > 3 ? TEXT(" ") : TEXT("")) + W[i]; if (!Nm.IsEmpty()) ProName = Nm; }
		else if (W[0] == TEXT("pro")) { Pro = FPro(); Pro.bOn = true; Pro.Nat = FMath::Clamp(N(1), 0, 31); Pro.Role = FMath::Clamp(N(2), 0, 2); Pro.Num = N(3); Pro.Game = FMath::Clamp(N(4), 0, 6); Pro.Year = N(5); Pro.Lives = N(6); Pro.Goals = N(7); Pro.Assists = N(8); Pro.P = N(9); Pro.W = N(10); Pro.Cups = N(11); Pro.Look = N(12); Pro.Name = ProName; }
		else if (W[0] == TEXT("prostats")) for (int32 i = 0; i < PFWorld::NumStats; ++i) PFWorld::StatRef(Pro.S, i) = uint8(FMath::Clamp(N(i + 1), 20, 99));
		else if (W[0] == TEXT("proopp")) { OppA = FMath::Clamp(N(1), 0, 31); OppB = FMath::Clamp(N(2), 0, 31); }
		else if (W[0] == TEXT("properks")) for (int32 i = 1; i < W.Num(); ++i) Pro.Perks.Add(N(i));
		else if (W[0] == TEXT("prooffer")) for (int32 i = 0; i < 3; ++i) Offer[i] = N(i + 1);
	}
	MgrLoad();
}

void UPFModes::Enter() { Load(); Go(EPFModeScreen::Pick, FMath::Clamp(Mode ? Mode - 1 : 0, 0, 7)); }

// ------------------------------------------------------------------------------------------------ small things
void UPFModes::Move(int32& S, int32 N, const FPFPadState& Pad, int32 Cols)
{
	const int32 Was = S; if (N < 1) { S = 0; return; } S = FMath::Clamp(S, 0, N - 1);
	if (Cols <= 1) { if (Pad.pDown || Pad.pRight) S = (S + 1) % N; if (Pad.pUp || Pad.pLeft) S = (S + N - 1) % N; }
	else { if (Pad.pRight) S = (S + 1) % N; if (Pad.pLeft) S = (S + N - 1) % N; if (Pad.pDown) S = S + Cols < N ? S + Cols : S % Cols; if (Pad.pUp) S = S >= Cols ? S - Cols : FMath::Min(N - 1, S + Cols * ((N - 1) / Cols)); if (S >= N) S = N - 1; }
	if (S != Was) if (UPFFlow* Fl = F()) Fl->PlaySfx(TEXT("ui_move"), 0.5f);
}
void UPFModes::Button(UCanvas* C, const FString& S, float X, float Y, float W, float H, int32 Idx, bool bOn, float Px)
{
	UPFFlow* Fl = F(); const bool b = Idx == Sel; Fl->CNine(C, b ? TEXT("btn_sel") : TEXT("btn"), X, Y, W, H, bOn ? 1.f : 0.45f); Fl->CTxV(C, S, X + W * 0.5f, Y, H, Px, bOn ? (b ? FLinearColor::White : PFHex(0xF4F1E6)) : PFHex(0x8790AC), EPFAlign::Center, true, W - 30); Fl->Hot(X, Y, W, H, &Sel, Idx);
}
void UPFModes::Lines(UCanvas* C, const FString& S, float X, float Y, float W, float Px, FLinearColor Col) { F()->CWrap(C, S, X, Y, W, Px, Col); }
void UPFModes::Bar(UCanvas* C, float X, float Y, float W, float H, float V, FLinearColor Col) { UPFFlow* Fl = F(); Fl->DBox(C, X - 3, Y - 3, W + 6, H + 6, PFHex(0x050A1E, 0.9f)); Fl->DBox(C, X, Y, W, H, PFHex(0x25305A)); V = FMath::Clamp(V, 0.f, 1.f); Fl->DBox(C, X, Y, W * V, H, Col); Fl->DBox(C, X, Y, W * V, H * 0.35f, FLinearColor(1, 1, 1, 0.28f)); }
void UPFModes::LineU(UCanvas* C, FVector2D A, FVector2D B, FLinearColor Col, float W) { FCanvasLineItem I(A, B); I.SetColor(Col); I.LineThickness = W * C->ClipY / 1080.f; I.BlendMode = SE_BLEND_Translucent; C->DrawItem(I); }
void UPFModes::Tri(UCanvas* C, FVector2D A, FVector2D B, FVector2D D, FLinearColor Col) { UPFFlow* Fl = F(); auto Q = [&](FVector2D V) { return FVector2D(Fl->OX + V.X * Fl->MU, Fl->OY + V.Y * Fl->MU); }; FCanvasTriangleItem I(Q(A), Q(B), Q(D), GWhiteTexture); I.SetColor(Col); I.BlendMode = SE_BLEND_Translucent; C->DrawItem(I); }
void UPFModes::Face(UCanvas* C, const FString& Key, float X, float Y, float W, float H) { if (UPFNation* Na = UPFNation::Get(this)) { Na->NumPeople(); Na->DrawFace(C, Key, X, Y, W, H, 1.f); } }

// a man drawn big (the shoot-out's pictures) in his own colours: 0 stands, 1 2 3 the run-up and the strike, 4 after it, 5 joy, 6 despair; keepers 0 .. 5
void UPFModes::BigMan(UCanvas* C, const FPFTeamSetup& Side, const FPFPlayerSetup& Who, int32 Ps, float X, float Y, float K, bool bKeeper, bool bFlip, float A)
{
	UPFFlow* Fl = F(); static const float Kw[7] = { 212, 174, 302, 293, 259, 234, 205 }, Kh[7] = { 462, 422, 409, 411, 426, 515, 466 }, Gw[6] = { 220, 238, 286, 328, 370, 118 }, Gh[6] = { 254, 210, 230, 178, 106, 358 };
	const float W = (bKeeper ? Gw[Ps] : Kw[Ps]) * K, H = (bKeeper ? Gh[Ps] : Kh[Ps]) * K, L = X - W * 0.5f, Tp = Y - H;
	auto Pic = [&](const FString& N, FLinearColor Ti) { UTexture2D* Tx = Fl->GetTex(P8(*FString::Printf(TEXT("%s_%d"), *N, Ps))); if (!Tx || !Tx->GetResource()) return; Ti.A = A; FCanvasTileItem I(Fl->DP(L, Tp), Tx->GetResource(), FVector2D(W, H) * Fl->MU, FVector2D(bFlip ? 1 : 0, 0), FVector2D(bFlip ? 0 : 1, 1), Ti); I.BlendMode = SE_BLEND_Translucent; C->DrawItem(I); };
	FLinearColor R[10]; const bool bLook = PFLooks::Ramps(Who.Portrait, Side.Figure, Who.Name, R); Pic(bKeeper ? TEXT("gk") : TEXT("kk"), FLinearColor::White);
	if (bLook) { Pic(bKeeper ? TEXT("gkskin") : TEXT("kkskin"), R[2] * 1.45f); Pic(bKeeper ? TEXT("gkhair") : TEXT("kkhair"), R[7] * 1.6f); }
	if (bKeeper) Pic(TEXT("kit"), PFKitCol(Side.KeeperKit.Shirt)); else { Pic(TEXT("kkshirt"), PFKitCol(Side.Kit.Shirt)); Pic(TEXT("kkshorts"), PFKitCol(Side.Kit.Shorts)); Pic(TEXT("kksocks"), PFKitCol(Side.Kit.Socks)); }
	if (!bKeeper && A > 0.5f && !bFlip) { static const float Nx[7] = { 0.5f, 0.55f, 0.66f, 0.50f, 0.52f, 0.50f, 0.49f }, Ny[7] = { 0.30f, 0.27f, 0.30f, 0.29f, 0.29f, 0.335f, 0.27f }; Fl->CTxV(C, FString::FromInt(Who.Number), L + W * Nx[Ps], Tp + H * Ny[Ps] - 40.f * K, 80.f * K, 72.f * K, Side.Kit.Shirt.GetLuminance() > 0.35f ? PFHex(0x101830) : PFHex(0xF6F4EA), EPFAlign::Center, true); }
}

// ------------------------------------------------------------------------------------------------ the ladder
int32 UPFModes::Rival(const FTour& O, int32 Stage) const
{
	const TArray<FPFClub>& N = PFWorld::Nations(); TArray<int32> L; for (int32 i = 0; i < N.Num(); ++i) if (i != O.Nat) L.Add(i); L.StableSort([&](int32 A, int32 B) { return N[A].Rating < N[B].Rating; });
	const float Lo = FMath::Min(0.55f, 0.06f + 0.14f * O.Cups); const int32 At = FMath::RoundToInt(FMath::Lerp(Lo, 1.f, Stage / 6.f) * (L.Num() - 1)); return L.Num() ? L[FMath::Clamp(At - (Stage < 6 ? (O.Cups * 3 + Stage) % 2 : 0), 0, L.Num() - 1)] : 0;
}

void UPFModes::Play35(const FPFMatchSetup& S)
{
	UPFFlow* Fl = F(); HoldT = 0.f; bHold = bShooting = false; DragFrom = -1; SkipT = 0.f; Fl->StartMatch(S, [this](const FPFMatch& M)
	{
		UPFFlow* Fl2 = F(); Fl2->Go(EPFScreen::Modes); FPFMatch::GameSpeed = FPFMatch::NormalSpeed; Fl2->ViewWas = -1; Fl2->ViewCheck();
		if (M.Setup.Mode35 == FPFMatch::MD_Pro) { ProAfter(M); return; }
		FTour& O = Tour[FMath::Clamp(M.Setup.Mode35, 1, 7)]; LastFor = M.Score[0]; LastAg = M.Score[1]; bCupWon = false; if (M.bQuit) { Go(EPFModeScreen::Tour); return; }
		++O.P; O.GF += LastFor; O.GA += LastAg; LastRes = LastFor > LastAg ? 1 : LastFor < LastAg ? -1 : 0;
		if (LastRes > 0) { ++O.W; O.Best = FMath::Max(O.Best, O.Cups * 7 + O.Stage + 1); if (O.Stage >= 6) { O.Stage = 0; ++O.Cups; bCupWon = true; if (UPFNation* Na = UPFNation::Get(this)) if (!bNoSave) { Na->NumPeople(); Na->Francs += 50000; Na->SaveNow(); } } else ++O.Stage; }
		Go(EPFModeScreen::Result); Save();
	});
	Fl->Go(EPFScreen::Match); Fl->PlaySfx(TEXT("whistle_short"), 0.7f); Fl->ViewCheck(); Fl->ApplyCamera();
}

void UPFModes::StartTour()
{
	UPFFlow* Fl = F(); const TArray<FPFClub>& N = PFWorld::Nations(); FTour& O = Tour[Mode]; if (!N.IsValidIndex(O.Nat)) return; const int32 Rv = Rival(O, O.Stage);
	FPFMatchSetup S = Fl->NationMatch(N[O.Nat], N[Rv], 0); S.Mode35 = Mode; S.Level = FMath::Clamp(0.12f * O.Cups + 0.04f * O.Stage, 0.f, 0.9f); S.Weather = 0; static const TCHAR* St[3] = { TEXT("Daylight"), TEXT("Sunset"), TEXT("Floodlit_Night") }; S.Stage = St[O.Stage == 6 ? 2 : O.Stage % 3]; if (Fl->Venues().Num()) S.Venue = Fl->Venues()[(O.Stage + O.Cups * 3 + Mode) % Fl->Venues().Num()].Id;
	S.HalfSeconds = Mode == FPFMatch::MD_Score ? 120.f : Mode == FPFMatch::MD_Tac ? 115.f : Mode == FPFMatch::MD_Arcade ? 170.f : 160.f;
	if (Mode == FPFMatch::MD_Score || Mode == FPFMatch::MD_Top || Mode == FPFMatch::MD_Tac) { S.MouseTeam = 0; S.Home.bHuman = S.Away.bHuman = false; S.bWatchOnly = true; }
	Play35(S);
}

void UPFModes::OpenMode(int32 M)
{
	Load(); Mode = M; UPFFlow* Fl = F(); if (M == 8) { Fl->Go(EPFScreen::Friendly); Fl->PNStage = 0; Fl->Sel = Fl->FriendlyHome; Mode = 0; return; }
	if (M == FPFMatch::MD_Pro) { if (Pro.bOn) { if (Offer[0] >= 0) Go(EPFModeScreen::ProPerk); else { if (OppA < 0) ProPaths(); Go(EPFModeScreen::ProHub); } } else Go(EPFModeScreen::ProNew); return; }
	if (M == FPFMatch::MD_Mgr) { if (Mg.bOn) Go(EPFModeScreen::MgrHub); else Go(EPFModeScreen::Nation, 8); return; }
	if (Tour[M].Nat < 0) Go(EPFModeScreen::Nation, 8); else Go(EPFModeScreen::Tour);
}

void UPFModes::Tick(float Dt, const FPFPadState& Pad)
{
	UPFFlow* Fl = F(); T += Dt; if (!Fl) return; const int32 NumN = PFWorld::Nations().Num();
	auto Sfx = [&](const TCHAR* N) { Fl->PlaySfx(N, 0.6f); };
	switch (Screen)
	{
	case EPFModeScreen::Pick:
		Move(Sel, 8, Pad, 4); if (Pad.pA) { Sfx(TEXT("ui_select")); OpenMode(Sel + 1); return; } if (Pad.pB) { Fl->Go(EPFScreen::Main); Fl->Sel = 1; } return;
	case EPFModeScreen::Nation:
		Fl->CGridMove(Sel, Pad); Sel = FMath::Clamp(Sel, 0, FMath::Max(0, NumN - 1)); if (Pad.pB) { Go(EPFModeScreen::Pick, FMath::Max(0, Mode - 1)); return; }
		if (Pad.pA && T > 0.15f) { Sfx(TEXT("ui_select")); if (Mode == FPFMatch::MD_Mgr) { MgrBegin(Sel); return; } FTour& O = Tour[Mode]; if (O.Nat != Sel) { O.Nat = Sel; O.Stage = 0; } Go(EPFModeScreen::Tour); Save(); } return;
	case EPFModeScreen::Tour:
		Move(Sel, 3, Pad); if (Pad.pB) { Go(EPFModeScreen::Pick, Mode - 1); return; } if (!Pad.pA || T < 0.15f) return; Sfx(TEXT("ui_select")); if (Sel == 0) StartTour(); else if (Sel == 1) Go(EPFModeScreen::Nation, FMath::Max(0, Tour[Mode].Nat)); else Go(EPFModeScreen::Pick, Mode - 1); return;
	case EPFModeScreen::Result:
		if (T > 0.8f && (Pad.pA || Pad.pB)) { Sfx(TEXT("ui_select")); Go(EPFModeScreen::Tour); } return;
	case EPFModeScreen::ProNew: case EPFModeScreen::ProHub: case EPFModeScreen::ProPerk: case EPFModeScreen::ProOver: ProTick(Pad); return;
	default: MgrTick(Dt, Pad); return;
	}
}

void UPFModes::Card(UCanvas* C, int32 i, float X, float Y, float W, float H, bool bS)
{
	UPFFlow* Fl = F(); const FInfo& I = Info[i]; const float Dm = bS ? 1.f : 0.66f, Ph = H - 116.f; const FLinearColor Cl = PFHex(I.Col); auto Shade = [&](float K, float A = 1.f) { return FLinearColor(Cl.R * K * Dm, Cl.G * K * Dm, Cl.B * K * Dm, A); };
	Fl->CWin(C, X, Y, W, H, FString(), bS); const float Lx = X + 16, Ty = Y + 16, Pw = W - 32; Fl->DBox(C, Lx, Ty, Pw, Ph, Shade(0.22f)); for (int32 k = 0; k < 7; ++k) Fl->DBox(C, Lx, Ty + Ph * k / 7.f, Pw, Ph / 14.f, Shade(0.30f)); const float Cx = X + W * 0.5f, Cy = Ty + Ph * 0.5f, Tm = Fl->Time; const FLinearColor Wh(Dm, Dm, Dm, 1.f), Gd = FLinearColor(1.f * Dm, 0.66f * Dm, 0.05f * Dm, 1.f);
	auto Ball = [&](float Bx, float By, float S) { Fl->DTex(C, TEXT("GameData/UI/c98/px/ball.png"), Bx - S * 0.5f, By - S * 0.5f, S, S, Wh); };
	const TArray<FPFClub>& N = PFWorld::Nations(); if (N.Num() < 32) return; const int32 Rt = int32(Tm / 3.f);
	if (i == 0) { for (int32 k = 0; k < 3; ++k) Fl->DBox(C, Lx + 24, Ty + 28 + k * (Ph - 56) * 0.5f, Pw - 48, 3, FLinearColor(1, 1, 1, 0.5f * Dm)); Fl->CKitArt(C, N[8].Id, N[8].Kits.Home, Cx - 128, Cy - 72, 144, Dm); Fl->CKitArt(C, N[0].Id, N[0].Kits.Home, Cx + 26, Cy - 72, 144, Dm); Ball(Cx + 8, Cy + 46 - 12 * FMath::Abs(FMath::Sin(Tm * 4.f)), 30); }
	else if (i == 1) { const FPFClub& Nt = N[FMath::Clamp(Pro.bOn ? Pro.Nat : ProNat, 0, 31)]; Fl->CShirtBack(C, Nt.Kits.Home, (Pro.bOn ? Pro.Name : ProName).ToUpper(), Pro.bOn ? Pro.Num : 10, Cx - 82, Cy - 84, 164); }
	else if (i == 2) { const float Bw = 150; Fl->CIcon(C, TEXT("pitch"), Cx - 128, Cy - 66, Bw, 132, Dm); Fl->CIcon(C, TEXT("whistle"), Cx + 36, Cy - 52, 92, 92, Dm); }
	else if (i == 3) { for (int32 k = 0; k < 12; ++k) { const float U = k / 11.f; Fl->DBox(C, FMath::Lerp(Cx - 120, Cx + 96, U), FMath::Lerp(Cy + 50, Cy - 46, U) - 70 * U * (1 - U) * 2.2f, 10, 10, Gd); } Ball(Cx - 118 + 214 * FMath::Frac(Tm * 0.45f), Cy + 54 - 96 * FMath::Frac(Tm * 0.45f) - 154 * FMath::Frac(Tm * 0.45f) * (1 - FMath::Frac(Tm * 0.45f)), 38); }
	else if (i == 4) { Fl->DBox(C, Cx - 120, Cy - 52, 240, 8, Wh); Fl->DBox(C, Cx - 120, Cy - 52, 8, 104, Wh); Fl->DBox(C, Cx + 112, Cy - 52, 8, 104, Wh); for (int32 k = 1; k < 8; ++k) { Fl->DBox(C, Cx - 120 + k * 30, Cy - 44, 2, 96, FLinearColor(1, 1, 1, 0.25f * Dm)); if (k < 4) Fl->DBox(C, Cx - 112, Cy - 44 + k * 24, 224, 2, FLinearColor(1, 1, 1, 0.25f * Dm)); } const float Ax = Cx + 78 * FMath::Sin(Tm * 0.9f), Ay = Cy - 6 + 26 * FMath::Cos(Tm * 1.3f); Fl->DBox(C, Ax - 24, Ay - 3, 48, 6, PFHex(0xFF3B2E)); Fl->DBox(C, Ax - 3, Ay - 24, 6, 48, PFHex(0xFF3B2E)); }
	else if (i == 5) { for (int32 k = 0; k < 7; ++k) { const float Bx = Cx - 120 + ((k * 97) % 240), By = Cy - 54 + ((k * 61) % 108); Fl->DBox(C, Bx - 9, By - 9, 18, 18, k & 1 ? PFHex(0xFF5A4A) : PFHex(0x58B0FF)); } LineU(C, Fl->DP(Cx - 96, Cy + 40), Fl->DP(Cx - 10, Cy - 14), Gd, 6); LineU(C, Fl->DP(Cx - 10, Cy - 14), Fl->DP(Cx + 100, Cy + 20), Gd, 6); Fl->CTxV(C, TEXT("73%"), Cx + 20, Cy - 60, 40, 36, Wh, EPFAlign::Center, true); }
	else if (i == 6) { for (int32 k = 0; k < 14; ++k) { const float A = k * 0.449f + Tm * 0.6f, R0 = 38.f, R1 = 78.f + 24.f * FMath::Sin(Tm * 7.f + k * 1.9f); Tri(C, FVector2D(Cx + FMath::Cos(A - 0.13f) * R0, Cy + FMath::Sin(A - 0.13f) * R0), FVector2D(Cx + FMath::Cos(A + 0.13f) * R0, Cy + FMath::Sin(A + 0.13f) * R0), FVector2D(Cx + FMath::Cos(A) * R1, Cy + FMath::Sin(A) * R1), k & 1 ? FLinearColor(1.f * Dm, 0.35f * Dm, 0.02f, 0.9f) : FLinearColor(1.f * Dm, 0.8f * Dm, 0.1f, 0.9f)); } Ball(Cx, Cy, 82); }
	else { Fl->CFlag(C, N[(Rt * 5 + 8) % 32].Id, Cx - 124, Cy - 42, 114, 76, true, Dm); Fl->CFlag(C, N[(Rt * 11 + 3) % 32].Id, Cx + 12, Cy - 42, 114, 76, true, Dm); }
	Fl->DBox(C, Lx, Ty + Ph, Pw, 6, Shade(1.f)); Fl->CTxV(C, I.Name, Cx, Ty + Ph + 12, 44, 42, bS ? FLinearColor::White : PFHex(0xD8DCEC), EPFAlign::Center, true, Pw - 8); Fl->CTxV(C, I.Sub, Cx, Ty + Ph + 56, 28, 24, bS ? PFHex(0xFFE680) : PFHex(0xA9B0D0), EPFAlign::Center, false, Pw - 8);
	if (i < 7) { const FTour& O = Tour[i + 1]; const int32 Cp = i == 1 ? ProCups : i == 2 ? Mg.Cups : O.Cups; if (Cp > 0) { for (int32 q = 0; q < 5; ++q) { const FVector2D Sc(Lx + 28, Ty + 26); const float A = -PI * 0.5f + q * PI * 0.4f; Tri(C, Sc + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 20.f, Sc + FVector2D(FMath::Cos(A + PI * 0.7f), FMath::Sin(A + PI * 0.7f)) * 9.f, Sc + FVector2D(FMath::Cos(A - PI * 0.7f), FMath::Sin(A - PI * 0.7f)) * 9.f, PFHex(0xFFD23C)); } Fl->CTxV(C, FString::Printf(TEXT("x%d"), Cp), Lx + 52, Ty + 8, 34, 30, FLinearColor::White, EPFAlign::Left, true); } Fl->DBox(C, Lx + Pw - 46, Ty + 6, 40, 40, PFHex(0x050A1E, 0.75f)); Fl->CTxV(C, FString::FromInt(i + 1), Lx + Pw - 26, Ty + 6, 40, 34, PFHex(I.Col == 0x7A8AB0 ? 0xFFFFFF : 0xFFD23C), EPFAlign::Center, true); }
	if (bS) Fl->CNine(C, TEXT("sel"), X - 6, Y - 6, W + 12, H + 12, 0.55f + 0.45f * FMath::Sin(Tm * 7.f)); Fl->Hot(X, Y, W, H, &Sel, i);
}

void UPFModes::DrawNation(UCanvas* C)
{
	UPFFlow* Fl = F(); const TArray<FPFClub>& N = PFWorld::Nations(); Fl->CBg(C, TEXT(""), 0.f); Fl->CHead(C, Info[FMath::Clamp(Mode - 1, 0, 7)].Name, TEXT("PICK YOUR NATION")); if (N.Num() < 32) return; Sel = FMath::Clamp(Sel, 0, 31);
	Fl->CNationGrid(C, Sel, Sel, -1, 48, 134, 158, 206, [](int32) { return -1.f; }); const FPFClub& A = N[Sel]; const float X = 1360, W = 512; Fl->CWin(C, X, 130, W, 850, A.Name, true); Fl->CFlag(C, A.Id, X + 130, 230, 250, 166, true); Fl->CKitArt(C, A.Id, A.Kits.Home, X + 90, 430, 330);
	Fl->CTxV(C, FString::Printf(TEXT("RATING %d"), A.Rating), X + W * 0.5f, 790, 50, 44, PFHex(0xFFD23C), EPFAlign::Center, true); Fl->CTxV(C, A.Rating >= 73 ? TEXT("FAVOURITES") : A.Rating >= 66 ? TEXT("DARK HORSES") : TEXT("UNDERDOGS: THE HARD WAY"), X + W * 0.5f, 850, 40, 30, PFHex(0xC6CCE4), EPFAlign::Center); Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:SELECT"), TEXT("B:BACK") });
}

void UPFModes::DrawTour(UCanvas* C)
{
	UPFFlow* Fl = F(); const TArray<FPFClub>& N = PFWorld::Nations(); const FTour& O = Tour[Mode]; const FInfo& I = Info[Mode - 1]; Fl->CBg(C, TEXT("ph/night"), 0.55f); if (!N.IsValidIndex(O.Nat)) return;
	Fl->CHead(C, I.Name, CupName[FMath::Min(O.Cups, 4)], N[O.Nat].Name, FString::Printf(TEXT("PLAYED %d   WON %d   GOALS %d-%d   CUPS %d"), O.P, O.W, O.GF, O.GA, O.Cups));
	Fl->CWin(C, 48, 130, 800, 720, CupName[FMath::Min(O.Cups, 4)], false);
	for (int32 k = 6; k >= 0; --k)
	{
		const float Y = 748.f - k * 88.f; const int32 R = Rival(O, k); const bool bNow = k == O.Stage, bDone = k < O.Stage; Fl->DBox(C, 80, Y, 736, 78, bNow ? PFHex(I.Col, 0.85f) : PFHex(0x0B1638, bDone ? 0.95f : 0.7f)); Fl->CFlag(C, N[R].Id, 96, Y + 13, 78, 52, false, bDone ? 0.45f : 1.f);
		Fl->CTxV(C, N[R].Name.ToUpper(), 196, Y + 4, 42, 38, bDone ? PFHex(0x8790AC) : FLinearColor::White, EPFAlign::Left, true, 400); Fl->CTxV(C, StageName[k], 196, Y + 46, 26, 23, bNow ? PFHex(0xFFE680) : PFHex(0xA9B0D0)); Fl->CTxV(C, bDone ? FString(TEXT("BEATEN")) : FString::FromInt(N[R].Rating), 792, Y, 78, bDone ? 28 : 40, bDone ? PFHex(0x7CF07C) : PFHex(0xFFD23C), EPFAlign::Right, true);
	}
	const int32 Rv = Rival(O, O.Stage); Fl->CWin(C, 888, 130, 984, 520, StageName[O.Stage], true); Fl->CFlag(C, N[O.Nat].Id, 960, 226, 270, 180, true); Fl->CFlag(C, N[Rv].Id, 1530, 226, 270, 180, true); Fl->CPx(C, TEXT("VS"), 1380, 290, 3.f, EPFAlign::Center);
	Fl->CTxV(C, N[O.Nat].Name.ToUpper(), 1095, 420, 46, 40, FLinearColor::White, EPFAlign::Center, true, 380); Fl->CTxV(C, N[Rv].Name.ToUpper(), 1665, 420, 46, 40, FLinearColor::White, EPFAlign::Center, true, 380); Fl->CTxV(C, FString::Printf(TEXT("%d"), N[O.Nat].Rating), 1095, 470, 50, 46, PFHex(0xFFD23C), EPFAlign::Center, true); Fl->CTxV(C, FString::Printf(TEXT("%d"), N[Rv].Rating), 1665, 470, 50, 46, PFHex(0xFFD23C), EPFAlign::Center, true);
	{ TArray<FString> Hw; FString(I.How).ParseIntoArray(Hw, TEXT("    ")); for (int32 k = 0; k < Hw.Num() && k < 6; ++k) Fl->CTxV(C, Hw[k].TrimStartAndEnd(), Hw.Num() < 4 ? 1380 : 930 + (k & 1) * 460, 534 + (Hw.Num() < 4 ? k : k / 2) * 34, 32, 24, PFHex(0xC6CCE4), Hw.Num() < 4 ? EPFAlign::Center : EPFAlign::Left, false, Hw.Num() < 4 ? 900 : 440); } Button(C, TEXT("KICK OFF"), 888, 672, 984, 84, 0, true, 46); Button(C, TEXT("ANOTHER NATION"), 888, 766, 484, 74, 1); Button(C, TEXT("OTHER MODES"), 1388, 766, 484, 74, 2);
	Fl->CNine(C, TEXT("win"), 48, 868, 1824, 124); Lines(C, I.Say, 90, 890, 1740, 30, FLinearColor::White); Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("A:SELECT"), TEXT("B:BACK") });
}

void UPFModes::DrawResult(UCanvas* C)
{
	UPFFlow* Fl = F(); const TArray<FPFClub>& N = PFWorld::Nations(); const FTour& O = Tour[Mode]; const bool bW = LastRes > 0; Fl->CBg(C, bW ? TEXT("ph/cheer") : TEXT("ph/despair"), 0.45f); Fl->CHead(C, TEXT("FULL TIME"), Info[Mode - 1].Name); if (!N.IsValidIndex(O.Nat)) return;
	const float Pop = 1.f + 0.4f * FMath::Exp(-T * 6.f); Fl->CWin(C, 360, 220, 1200, 620, FString(), true); Fl->CPx(C, bCupWon ? TEXT("CHAMPIONS!") : bW ? TEXT("YOU WIN!") : LastRes < 0 ? TEXT("BEATEN") : TEXT("A DRAW"), 960, 280, 5.f * Pop, EPFAlign::Center, !bW, 1100); Fl->CPx(C, FString::Printf(TEXT("%d - %d"), LastFor, LastAg), 960, 430, 6.f, EPFAlign::Center, true);
	const int32 Nx = Rival(O, O.Stage); const FString S = bCupWon ? FString::Printf(TEXT("The %s is yours, and 50,000 francs for the album. A harder cup is waiting."), CupName[FMath::Clamp(O.Cups - 1, 0, 4)]) : bW ? FString::Printf(TEXT("Next: %s, %s."), *N[Nx].Name, StageName[O.Stage]) : LastRes < 0 ? FString(TEXT("You keep your place on the ladder. Have another go.")) : FString(TEXT("You have to beat them to go on. Again!"));
	Fl->CTxV(C, S, 960, 640, 60, 34, FLinearColor::White, EPFAlign::Center, false, 1120); if (bCupWon) Fl->CPart(C, TEXT("cup"), 1240, 260, 2.f); Fl->CTxV(C, FString::Printf(TEXT("PLAYED %d    WON %d    CUPS %d"), O.P, O.W, O.Cups), 960, 730, 50, 32, PFHex(0xFFD23C), EPFAlign::Center); Fl->CHints(C, { TEXT("A:CONTINUE") });
}

void UPFModes::Draw(UCanvas* C)
{
	UPFFlow* Fl = F(); if (!Fl) return; Load();
	switch (Screen)
	{
	case EPFModeScreen::Pick:
	{
		Fl->CBg(C, TEXT("ph/night"), 0.55f); Fl->CHead(C, TEXT("GAME MODES"), TEXT("SEVEN WAYS TO PLAY")); for (int32 i = 0; i < 8; ++i) Card(C, i, 48 + (i % 4) * 462, 128 + (i / 4) * 372, 438, 350, i == Sel);
		const FInfo& I = Info[FMath::Clamp(Sel, 0, 7)]; Fl->CNine(C, TEXT("win"), 48, 878, 1824, 122); Fl->DBox(C, 62, 892, 8, 94, PFHex(I.Col)); Lines(C, I.Say, 96, 898, 1740, 30, FLinearColor::White); Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:PLAY"), TEXT("B:BACK") }); return;
	}
	case EPFModeScreen::Nation: DrawNation(C); return; case EPFModeScreen::Tour: DrawTour(C); return; case EPFModeScreen::Result: DrawResult(C); return;
	case EPFModeScreen::ProNew: case EPFModeScreen::ProHub: case EPFModeScreen::ProPerk: case EPFModeScreen::ProOver: ProDrawMenu(C); return; default: MgrDraw(C); return;
	}
}
