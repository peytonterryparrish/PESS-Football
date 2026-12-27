#include "PFCup.h"
#include "PFFlow.h"
#include "PFGame.h"
#include "PFCore.h"
#include "PFNation.h"
#include "PFRun22.h"
#include "Engine/Canvas.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

UPFCup* UPFCup::Get(const UObject* Ctx) { const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr; UGameInstance* GI = W ? W->GetGameInstance() : nullptr; return GI ? GI->GetSubsystem<UPFCup>() : nullptr; }
UPFFlow* UPFCup::F() const { return UPFFlow::Get(this); }
FString UPFCup::RoundName(int32 R) const { static const TCHAR* N[] = { TEXT("GROUPS - DAY 1"), TEXT("GROUPS - DAY 2"), TEXT("GROUPS - DAY 3"), TEXT("LAST SIXTEEN"), TEXT("QUARTER-FINALS"), TEXT("SEMI-FINALS"), TEXT("THE FINAL"), TEXT("THE END") }; return N[FMath::Clamp(R, 0, 7)]; }

FString UPFCup::Nm(int32 i) const { if (bIntl && i == You) if (UPFNation* Na = UPFNation::Get(this)) return Na->MyName(); return PFWorld::Nations().IsValidIndex(i) ? PFWorld::Nations()[i].Name : FString(); }
FString UPFCup::Sh(int32 i) const { if (bIntl && i == You) return TEXT("YOU"); return PFWorld::Nations().IsValidIndex(i) ? PFWorld::Nations()[i].Short : FString(); }
FString UPFCup::File() const { return FPaths::ProjectSavedDir() / (bIntl ? TEXT("pf_intcup.txt") : TEXT("pf_cup.txt")); }
void UPFCup::Leave() { UPFFlow* Fl = F(); if (!Fl) return; if (bIntl) { Fl->Go(EPFScreen::Nation); if (UPFNation* Na = UPFNation::Get(this)) { Na->Screen = EPFNScreen::Hub; Na->Sel = 0; } } else Fl->Go(EPFScreen::Main); }   // v0.23: (it called itself for ever: B on a World Cup screen, or winning it, froze the game)

// v0.15 the International Cup's prize money: every match pays, every round reached pays more, the cup most of all
void UPFCup::Pay(int64 Fr, bool bQuit, int32 For, int32 Against)
{
	UPFNation* Na = UPFNation::Get(this); if (!Na) return;
	const FString Gone = Na->AfterMyMatch(For, Against, bQuit, Fr);
	Earned += Fr; LastPay = FString::Printf(TEXT("+%lld F"), Fr) + (Gone.IsEmpty() ? FString() : TEXT("   RETIRED: ") + Gone);
}

// ------------------------------------------------------------------------------------------------ the tournament
void UPFCup::New(int32 Nation)
{
	You = Nation; Round = 0; bYouOut = false; Seed = FPlatformTime::Cycles64() | 1; bPens26 = false; Earned = 0; LastPay.Reset();
	for (TArray<FGame>& R : G) R.Reset();
	// nations are in group order, four a group: 1-2 3-4, 1-3 2-4, 1-4 2-3
	static const int32 Pr[3][2][2] = { { { 0, 1 }, { 2, 3 } }, { { 0, 2 }, { 1, 3 } }, { { 0, 3 }, { 1, 2 } } };
	for (int32 d = 0; d < 3; ++d) for (int32 g = 0; g < 8; ++g) for (int32 k = 0; k < 2; ++k) { FGame M; M.A = g * 4 + Pr[d][k][0]; M.B = g * 4 + Pr[d][k][1]; G[d].Add(M); }
}

TArray<UPFCup::FRow> UPFCup::Table(int32 Group) const
{
	TArray<FRow> T; for (int32 i = 0; i < 4; ++i) { FRow R; R.N = Group * 4 + i; T.Add(R); }
	for (int32 d = 0; d < 3; ++d) for (const FGame& M : G[d]) if (M.Played() && M.A / 4 == Group)
	{
		FRow& A = T[M.A % 4]; FRow& B = T[M.B % 4]; A.P++; B.P++; A.F += M.Ga; A.Ag += M.Gb; B.F += M.Gb; B.Ag += M.Ga;
		if (M.Ga > M.Gb) { A.W++; B.L++; } else if (M.Ga < M.Gb) { B.W++; A.L++; } else { A.D++; B.D++; }
	}
	const uint64 Sd = Seed;   // points, goal difference, goals, then lots
	T.Sort([Sd](const FRow& A, const FRow& B) { if (A.Pts() != B.Pts()) return A.Pts() > B.Pts(); if (A.F - A.Ag != B.F - B.Ag) return A.F - A.Ag > B.F - B.Ag; if (A.F != B.F) return A.F > B.F; return GetTypeHash(Sd + A.N * 977) < GetTypeHash(Sd + B.N * 977); });
	return T;
}

static int32 Poisson(PF::FRng& R, float L) { const float E = FMath::Exp(-L); float P = 1.f; int32 K = 0; do { ++K; P *= R.Unit(); } while (P > E && K < 12); return K - 1; }

void UPFCup::Sim(FGame& M, bool bKnock)
{
	const TArray<FPFClub>& N = PFWorld::Nations();
	PF::FRng R(Seed ^ (uint64(M.A * 64 + M.B) * 2654435761ull + Round * 7919 + 3)); for (int32 i = 0; i < 8; ++i) R.Next();
	const float D = (N[M.A].Rating - N[M.B].Rating) / 9.f;
	M.Ga = Poisson(R, FMath::Clamp(1.35f + D * 0.55f, 0.3f, 3.6f)); M.Gb = Poisson(R, FMath::Clamp(1.35f - D * 0.55f, 0.3f, 3.6f));
	if (bKnock && M.Ga == M.Gb) { const bool bA = R.Unit() < 0.5f + D * 0.05f; const int32 L = 2 + R.Int(3); M.Pa = bA ? L + 1 + (L < 4 ? R.Int(2) : 0) : L; M.Pb = bA ? L : L + 1 + (L < 4 ? R.Int(2) : 0); M.Pa = FMath::Min(M.Pa, 5); M.Pb = FMath::Min(M.Pb, 5); if (M.Pa == M.Pb) (bA ? M.Pb : M.Pa)--; }
}

UPFCup::FGame* UPFCup::YourGame() { if (Round > 6 || bYouOut) return nullptr; return G[Round].FindByPredicate([this](const FGame& M) { return (M.A == You || M.B == You) && !M.Played(); }); }

// everything of this round that isn't yours is played off, then the next round is drawn
void UPFCup::FinishRound()
{
	if (Round > 6) return; bPens26 = false;
	for (FGame& M : G[Round]) if (!M.Played()) Sim(M, Round >= 3);
	if (Round >= 3 && !bYouOut) { const FGame* M = G[Round].FindByPredicate([this](const FGame& X) { return X.A == You || X.B == You; }); if (!M || M->Win() != You) bYouOut = true; }
	if (Round == 2)
	{
		// winner of one group against the runner-up of its neighbour, as in 1998: A-B, C-D, E-F, G-H
		TArray<FRow> T[8]; for (int32 g = 0; g < 8; ++g) T[g] = Table(g);
		bYouOut = true;
		static const int32 Or[8][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 1, 0 }, { 3, 2 }, { 5, 4 }, { 7, 6 } };
		for (const auto& P : Or) { FGame M; M.A = T[P[0]][0].N; M.B = T[P[1]][1].N; G[3].Add(M); if (M.A == You || M.B == You) bYouOut = false; }
	}
	else if (Round >= 3 && Round < 6) for (int32 i = 0; i + 1 < G[Round].Num(); i += 2) { FGame M; M.A = G[Round][i].Win(); M.B = G[Round][i + 1].Win(); G[Round + 1].Add(M); }
	Round++; ShowT = 0.f;
	if (Round == 7 && Champion() == You && !bNoSave) if (UPFFlow* Fr = F()) Fr->RoomGive33(bIntl ? TEXT("cup2") : TEXT("cup"));   // v0.33
	if (bIntl && !bNoSave && !bYouOut && Round >= 3)
	{
		// through to the next round (or the cup won): the prize for getting this far
		static const int64 Bonus[8] = { 0, 0, 0, 3000, 6000, 12000, 20000, 50000 };
		const int64 B = Round == 7 && Champion() != You ? 0 : Bonus[Round];
		if (B > 0) if (UPFNation* Na = UPFNation::Get(this)) { if (UPFFlow* Fc = F()) Fc->Play26(TEXT("s26_coin"), 0.9f); Na->Francs += B; Earned += B; LastPay += FString::Printf(TEXT("   %s +%lld F"), Round == 7 ? TEXT("CHAMPIONS") : *RoundName(Round), B); }
	}
	Save();
	if (bIntl && !bNoSave) if (UPFNation* Na = UPFNation::Get(this)) Na->SaveNow();
}

void UPFCup::PlayYours()
{
	UPFFlow* Fl = F(); FGame* M = YourGame(); if (!Fl || !M) return;
	if (bPens26)
	{
		Screen = EPFCupScreen::Pens; PenState = 0; PenT = 0.f;
		// left after the last kick: it is over, and only its end is shown (one kick more could turn it round)
		int32 Wa, Wb; if (PensOver(Wa, Wb)) { Turn = Kick[0].Num() > Kick[1].Num() ? 0 : 1; bScored = Kick[Turn].Num() && Kick[Turn].Last() != 0; ShotSide = 0; KeeperSide = bScored ? 2 : 0; PenState = 2; }
		return;
	}   // v0.26: the match is played and paid; the shoot-out goes on where it was
	const TArray<FPFClub>& N = PFWorld::Nations(); const bool bA = M->A == You;
	FPFMatchSetup S;
	if (bIntl)
	{
		// v0.15: your own eleven against the other side (you are the home side on the pitch, whichever way the draw put it)
		UPFNation* Na = UPFNation::Get(this); FString Why;
		if (!Na || !Na->MySetup(S, bA ? M->B : M->A, Why)) { LastPay = TEXT("YOUR TEAM IS NOT COMPLETE: ") + Why; return; }
	}
	else S = Fl->NationMatch(N[M->A], N[M->B], bA ? 0 : 1);
	PF::FRng R(Seed + Round * 131 + 7); for (int32 i = 0; i < 6; ++i) R.Next();
	static const TCHAR* St[] = { TEXT("Daylight"), TEXT("Sunset"), TEXT("Floodlit_Night") };
	S.Stage = Round == 6 ? St[2] : St[R.Int(3)]; S.Venue = Round == 6 || (Round == 0 && You == 8) ? FString(TEXT("saint-denis")) : Fl->Venues()[R.Int(Fl->Venues().Num())].Id; S.Weather = Round < 6 && R.Unit() < 0.18f ? 1 : 0;
	const int32 R0 = Round; S.Level = PFRun23::CupLevel(Round);   // v0.23 cup23: the computer plays better and quicker round by round
	Fl->StartMatch(S, [this, R0](const FPFMatch& Mt)
	{
		UPFFlow* Fw = F(); FGame* Y = YourGame(); if (!Fw || !Y || R0 != Round) { if (Fw) Fw->Go(EPFScreen::Cup); return; }
		int32 A = Mt.Score[0], B = Mt.Score[1]; const bool bYa = Y->A == You;
		if (bIntl)
		{
			// your goals are the home side's: put them on your side of the draw, then pay
			const int32 Mine = Mt.Score[0], Theirs = Mt.Score[1]; A = bYa ? Mine : Theirs; B = bYa ? Theirs : Mine;
			const int32 Tier = PFWorld::Nations()[bYa ? Y->B : Y->A].Tier;
			const int64 Fr = Mt.bQuit ? 0 : (Mine > Theirs ? 1500 + 250 * Tier : Mine == Theirs ? 700 : 250) + 150 * FMath::Min(Mine, 5);
			Pay(Fr, Mt.bQuit, Mine, Theirs);
		}
		if (Mt.bQuit) { if (bYa) { A = 0; B = FMath::Max(3, B); } else { B = 0; A = FMath::Max(3, A); } }   // walking off is a 0-3 defeat
		if (R0 >= 3 && A == B) { Y->Ga = -1; StartPens(Y->A, Y->B); PenScore[0] = A; PenScore[1] = B; Fw->Go(EPFScreen::Cup); Screen = EPFCupScreen::Pens; bPens26 = PF::Ship(TEXT("team26")); Save(); return; }
		Y->Ga = A; Y->Gb = B; UE_LOG(LogPF, Display, TEXT("PFCUP %s: %d-%d"), *RoundName(R0), A, B);
		FinishRound();
		auto Next = [this, Fw]() { Fw->Go(EPFScreen::Cup); Screen = Champion() == You ? EPFCupScreen::Trophy : Round >= 3 ? EPFCupScreen::Bracket : EPFCupScreen::Groups; Sel = 0; ShowT = 0.f; };
		if (Mt.bQuit) Next(); else { Fw->Go(EPFScreen::Result); Fw->AfterResult = Next; }
	});
}

// ------------------------------------------------------------------------------------------------ the save
void UPFCup::Save()
{
	if (bNoSave || bLocked26) return;
	FString O = FString::Printf(TEXT("you=%d\nround=%d\nout=%d\nseed=%llu\n"), You, Round, bYouOut ? 1 : 0, Seed);
	for (int32 r = 0; r < 7; ++r) { FString L; for (const FGame& M : G[r]) L += FString::Printf(TEXT("%s%d:%d:%d:%d:%d:%d"), L.IsEmpty() ? TEXT("") : TEXT(","), M.A, M.B, M.Ga, M.Gb, M.Pa, M.Pb); O += FString::Printf(TEXT("r%d=%s\n"), r, *L); }
	// v0.26: what it has paid you, and a shoot-out under way with its kicks (leaving the game neither pays twice nor plays the match again)
	auto Ks = [this](int32 t) { FString X(TEXT("k")); for (int32 k : Kick[t]) X += k ? TEXT("1") : TEXT("0"); return X; };
	if (bPens26) O += FString::Printf(TEXT("pens=%d:%d:%d:%s:%s\n"), PenScore[0], PenScore[1], Turn, *Ks(0), *Ks(1));
	O += FString::Printf(TEXT("earned=%lld\n"), Earned);
	PF::SaveSafe(File(), O);
}

void UPFCup::Load()
{
	if (bLoaded) return;
	bLoaded = true; bLocked26 = bPens26 = false; FString Pn26;
	FString S; if (bNoSave) return; { const int32 Rd = PF::LoadSafe(File(), S, TEXT("you="), TEXT("r6=")); if (Rd < 0) bLocked26 = true; if (Rd <= 0) return; }
	TArray<FString> L; S.ParseIntoArrayLines(L); bool bBad = false;
	for (const FString& Ln : L)
	{
		FString K, V; if (!Ln.Split(TEXT("="), &K, &V)) continue;
		if (K == TEXT("you")) You = FCString::Atoi(*V); else if (K == TEXT("round")) Round = FCString::Atoi(*V); else if (K == TEXT("out")) bYouOut = V == TEXT("1"); else if (K == TEXT("seed")) Seed = FCString::Strtoui64(*V, nullptr, 10); else if (K == TEXT("pens")) Pn26 = V; else if (K == TEXT("earned")) Earned = FCString::Atoi64(*V);
		else if (K.Len() == 2 && K[0] == 'r' && K[1] >= '0' && K[1] <= '6')
		{
			TArray<FString> P; V.ParseIntoArray(P, TEXT(","));
			for (const FString& X : P) { TArray<FString> Q; X.ParseIntoArray(Q, TEXT(":")); if (Q.Num() != 6) { bBad = true; continue; } FGame M; M.A = FCString::Atoi(*Q[0]); M.B = FCString::Atoi(*Q[1]); M.Ga = FCString::Atoi(*Q[2]); M.Gb = FCString::Atoi(*Q[3]); M.Pa = FCString::Atoi(*Q[4]); M.Pb = FCString::Atoi(*Q[5]); if (M.A < 0 || M.A > 31 || M.B < 0 || M.B > 31) bBad = true; else G[K[1] - '0'].Add(M); }
		}
	}
	static const int32 Want[7] = { 16, 16, 16, 8, 4, 2, 1 };
	if (You < 0 || You > 31 || Round < 0 || Round > 7) bBad = true;
	for (int32 r = 0; !bBad && r < 7; ++r) if (G[r].Num() != (r < 3 || r <= Round ? Want[r] : 0)) bBad = true;
	if (bBad) { UE_LOG(LogPF, Warning, TEXT("PF the saved cup can't be used, a new one is needed")); You = -1; Round = 0; for (TArray<FGame>& R : G) R.Reset(); }
	TArray<FString> Q; Pn26.ParseIntoArray(Q, TEXT(":")); FGame* Y = !bBad && Round >= 3 && Q.Num() == 5 ? YourGame() : nullptr;
	if (Y)
	{
		StartPens(Y->A, Y->B); PenScore[0] = FCString::Atoi(*Q[0]); PenScore[1] = FCString::Atoi(*Q[1]); Turn = FMath::Clamp(FCString::Atoi(*Q[2]), 0, 1); bPens26 = true;
		for (int32 t = 0; t < 2; ++t) for (int32 i = 1; i < FMath::Min(Q[3 + t].Len(), 40); ++i) Kick[t].Add(Q[3 + t][i] == '1' ? 1 : 0);
		Turn = Kick[0].Num() > Kick[1].Num() ? 1 : 0;
	}
}

void UPFCup::Enter(bool bInternational)
{
	// the two cups keep their own saves: switching reads the other one
	if (bInternational != bIntl) { bIntl = bInternational; bLoaded = false; You = -1; Round = 0; bYouOut = false; Earned = 0; for (TArray<FGame>& R : G) R.Reset(); }
	Load(); Sel = 0; SureT26 = -1.f;
	if (bIntl) { Screen = EPFCupScreen::Start; Sel = You >= 0 && Round < 7 && !bYouOut ? 0 : 1; return; }
	Screen = You >= 0 && Round < 7 && !bYouOut ? EPFCupScreen::Start : EPFCupScreen::Pick; if (Screen == EPFCupScreen::Pick) Sel = You >= 0 ? You : 8;
}

// ------------------------------------------------------------------------------------------------ input
void UPFCup::Tick(float Dt, const FPFPadState& Pad)
{
	UPFFlow* Fl = F(); if (!Fl) return;
	ShowT += Dt;
	auto Pick = [Fl]() { Fl->PlaySfx(TEXT("ui_select"), 0.6f); }; auto Move = [Fl]() { Fl->PlaySfx(TEXT("ui_move"), 0.5f); };
	if (PFWorld::Nations().Num() < 32) { if (Pad.pB) Fl->Go(EPFScreen::Main); return; }
	switch (Screen)
	{
	case EPFCupScreen::Start:
		if (Pad.pDown || Pad.pUp) { SureT26 = -1.f; Sel = 1 - FMath::Clamp(Sel, 0, 1); Move(); }
		if (Pad.pA)
		{
			Pick();
			const bool bCan = You >= 0 && Round < 7 && !bYouOut;
			if (Sel == 1 && bCan && PF::Ship(TEXT("team26")) && ShowT > SureT26) { SureT26 = ShowT + 4.f; return; }   // v0.26: a cup under way is asked about once
			if (Sel == 0 && bCan) { Screen = Round >= 3 ? EPFCupScreen::Bracket : EPFCupScreen::Groups; }
			else if (bIntl) { UPFNation* Na = UPFNation::Get(this); New(Na ? Na->KitIndex() : 8); Save(); Screen = EPFCupScreen::Groups; Sel = 0; ShowT = 0.f; }
			else { Screen = EPFCupScreen::Pick; Sel = You >= 0 ? You : 8; }
		}
		else if (Pad.pB) Leave();
		break;
	case EPFCupScreen::Pick:
		Fl->CGridMove(Sel, Pad);
		if (Pad.pX) { Sel = FMath::RandRange(0, 31); Move(); }
		if (Pad.pA) { Pick(); New(Sel); Save(); Screen = EPFCupScreen::Groups; Sel = 0; ShowT = 0.f; }
		else if (Pad.pB) Leave();
		break;
	case EPFCupScreen::Groups:
		if (Pad.pA) { Pick(); if (Round >= 3) { Screen = EPFCupScreen::Bracket; ShowT = 0.f; } else if (YourGame()) PlayYours(); else FinishRound(); }
		else if (Pad.pB) Leave();
		else if (Pad.pX && Round >= 3) { Screen = EPFCupScreen::Bracket; Move(); }
		break;
	case EPFCupScreen::Bracket:
		if (Pad.pA)
		{
			Pick();
			if (Round >= 7) Screen = EPFCupScreen::Trophy;
			else if (YourGame()) PlayYours();
			else { FinishRound(); if (Round >= 7) { Screen = EPFCupScreen::Trophy; ShowT = 0.f; } }
		}
		else if (Pad.pB) Leave();
		else if (Pad.pX) { Screen = EPFCupScreen::Groups; Move(); }
		break;
	case EPFCupScreen::Pens: TickPens(Dt, Pad); break;
	case EPFCupScreen::Trophy:
		if (ShowT >= 0.4f && ShowT - Dt < 0.4f && Champion() == You && UPFFlow::Audio26()) { Fl->PlaySfx(TEXT("crowd_goal"), 0.9f); Fl->PlaySfx(TEXT("crowd_clap"), 0.7f); }   // v0.26: the cup was lifted in silence
		if (ShowT > 1.5f && (Pad.pA || Pad.pB)) { Pick(); Leave(); }
		break;
	default: break;
	}
}

// ------------------------------------------------------------------------------------------------ penalties: stop the bar in the gold, then pick a side; in goal, pick a side to dive
void UPFCup::StartPens(int32 A, int32 B) { PA = A; PB = B; bYouA = A == You; Kick[0].Reset(); Kick[1].Reset(); Turn = 0; PenState = 0; PenT = 0.f; Bar = 0.f; Aim = Dive = 1; }

bool UPFCup::PensOver(int32& Wa, int32& Wb) const
{
	Wa = Wb = 0; for (int32 k : Kick[0]) Wa += k; for (int32 k : Kick[1]) Wb += k;
	const int32 Na = Kick[0].Num(), Nb = Kick[1].Num(), La = FMath::Max(0, 5 - Na), Lb = FMath::Max(0, 5 - Nb);
	if (Na <= 5 && Nb <= 5 && (La > 0 || Lb > 0)) return Wa > Wb + Lb || Wb > Wa + La;
	return Na == Nb && Wa != Wb;
}

void UPFCup::TickPens(float Dt, const FPFPadState& Pad)
{
	UPFFlow* Fl = F(); PenT += Dt; int32 Wa, Wb;
	const bool bYours = (Turn == 0) == bYouA;
	if (PenState == 0)            // the bar swings (yours), or you choose where to dive
	{
		BarV = 1.5f + 0.12f * Kick[Turn].Num(); Bar = 0.5f + 0.5f * FMath::Sin(PenT * BarV * PI);
		int32& Sd = bYours ? Aim : Dive;
		if (Pad.pLeft && Sd > 0) { Sd--; Fl->PlaySfx(TEXT("ui_move"), 0.5f); }
		if (Pad.pRight && Sd < 2) { Sd++; Fl->PlaySfx(TEXT("ui_move"), 0.5f); }
		static const bool bFilm31 = FParse::Param(FCommandLine::Get(), TEXT("pfpensfilm")); if (bFilm31) Sd = (Kick[0].Num() + 2 * Kick[1].Num()) % 3;
		if ((Pad.pA && PenT > 0.35f) || (bFilm31 && PenT > 0.7f))
		{
			const TArray<FPFClub>& N = PFWorld::Nations(); const int32 Me = Turn == 0 ? PA : PB, Op = Turn == 0 ? PB : PA;
			const float D = (N[Me].Rating - N[Op].Rating) * 0.006f, R = FMath::FRand();
			if (bYours) { const float Off = FMath::Abs(Bar - 0.5f) * 2.f; KeeperSide = FMath::RandRange(0, 2); ShotSide = Aim; bScored = Off < 0.28f ? (KeeperSide != ShotSide || R < 0.45f + D) : Off < 0.6f ? (KeeperSide != ShotSide ? R < 0.92f : R < 0.15f) : R < 0.18f; }
			else { ShotSide = FMath::RandRange(0, 2); KeeperSide = Dive; bScored = KeeperSide == ShotSide ? R < 0.30f + D : R < 0.93f; }
			if (bFilm31) { const int32 K31 = Kick[0].Num() + Kick[1].Num(); KeeperSide = K31 & 1 ? 2 : 0; ShotSide = K31 & 1 ? 2 : 0; bScored = (K31 & 2) != 0; }
			PenState = 1; PenT = 0.f; if (!Pens31()) Fl->PlaySfx(TEXT("kick_shot"), 0.8f);
		}
	}
	else if (PenState == 1) { if (Pens31() && PenT >= PenRun31() && PenT - Dt < PenRun31()) Fl->PlaySfx(TEXT("kick_shot"), 0.8f); if (PenT > 0.55f + PenRun31()) { PenState = 2; PenT = 0.f; Kick[Turn].Add(bScored ? 1 : 0); if (bPens26) Save(); Fl->PlaySfx(bScored ? TEXT("crowd_goal") : TEXT("crowd_ooh"), 0.8f); } }
	else if (PenT > 1.3f)
	{
		if (PensOver(Wa, Wb))
		{
			if (PenT < 2.6f || !(Pad.pA || PenT > 6.f)) return;
			FGame* Y = YourGame(); if (Y) { Y->Ga = PenScore[0]; Y->Gb = PenScore[1]; Y->Pa = Wa; Y->Pb = Wb; UE_LOG(LogPF, Display, TEXT("PFCUP penalties %d-%d"), Wa, Wb); if ((Wa > Wb) == bYouA && !bNoSave) Fl->RoomGive33(TEXT("t_star")); FinishRound(); }
			Screen = Champion() == You ? EPFCupScreen::Trophy : EPFCupScreen::Bracket; ShowT = 0.f; return;
		}
		Turn = 1 - Turn; PenState = 0; PenT = 0.f; Aim = Dive = 1;
	}
}

void UPFCup::DrawPens(UCanvas* C)
{
	UPFFlow* Fl = F(); const TArray<FPFClub>& N = PFWorld::Nations(); if (PA < 0) return;
	Fl->CBg(C, Fl->U2(TEXT("2008"), TEXT("ui2/02_floodlight_night")), 0.25f); Fl->CHead(C, TEXT("PENALTIES"), TEXT("THE SHOOT-OUT"), RoundName(Round), FString::Printf(TEXT("%s %d - %d %s"), *Sh(PA), PenScore[0], PenScore[1], *Sh(PB)));
	const bool bYours = (Turn == 0) == bYouA; int32 Wa, Wb; const bool bOver = PensOver(Wa, Wb); const bool b31 = Pens31(); if (b31) { DrawPens31(C, bYours, bOver); Fl->CHead(C, TEXT("PENALTIES"), TEXT("THE SHOOT-OUT"), RoundName(Round), FString::Printf(TEXT("%s %d - %d %s"), *Sh(PA), PenScore[0], PenScore[1], *Sh(PB))); }
	for (int32 t = 0; t < 2; ++t)
	{
		const float X = b31 ? (t ? 1396 : 24) : t ? 1152 : 168; const FPFClub& Nt = N[t ? PB : PA]; const int32 Ni = t ? PB : PA;
		const float Wx = b31 ? 500.f : 600.f; Fl->CWin(C, X, 140, Wx, 180, FString(), Turn == t && !bOver); Fl->CFlag(C, Nt.Id, X + 34, 162, 108, 72, false); Fl->CPx(C, Nm(Ni), X + 166, 180, 2.f, EPFAlign::Left, true, b31 ? 226 : 320); Fl->CPx(C, FString::FromInt(t ? Wb : Wa), X + Wx - 40, 164, 4.f, EPFAlign::Right);
		const int32 Nk = FMath::Max(5, Kick[t].Num()), F0 = FMath::Max(0, Nk - 8);
		for (int32 i = F0; i < Nk; ++i) { const float Dx = X + 34 + (i - F0) * (b31 ? 55 : 60); Fl->CNine(C, TEXT("slot"), Dx, 246, 42, 42); if (Kick[t].IsValidIndex(i)) { Fl->DBox(C, Dx + 9, 255, 24, 24, PFHex(Kick[t][i] ? 0x37D050 : 0xE0262E)); Fl->DBox(C, Dx + 9, 255, 24, 8, FLinearColor(1, 1, 1, 0.3f)); } }
	}
	const float Gx = 560, Gy = 400, Gw = 800, Gh = 330; const FLinearColor Post = PFHex(0xF4F1E6);
	if (!b31) {
	for (int32 i = 0; i < 6; ++i) Fl->Box(C, 0, Fl->OY + (Gy + Gh + i * 50) * Fl->MU, C->ClipX, 51 * Fl->MU, PFHex(i % 2 ? 0x1F7A3C : 0x25893F)); Fl->Box(C, 0, Fl->OY + (Gy + Gh) * Fl->MU, C->ClipX, 6 * Fl->MU, PFHex(0xF4F1E6)); Fl->DBox(C, 300, Gy + Gh + 150, 1320, 5, PFHex(0xF4F1E6, 0.85f)); Fl->DBox(C, 953, Gy + Gh + 112, 14, 8, PFHex(0xF4F1E6)); Fl->DBox(C, Gx, Gy, Gw, Gh, PFHex(0x050A1E, 0.45f));
	for (int32 i = 1; i < 20; ++i) Fl->DBox(C, Gx + i * 40, Gy, 2, Gh, PFHex(0xFFFFFF, 0.28f));
	for (int32 i = 1; i < 9; ++i) Fl->DBox(C, Gx, Gy + i * 37, Gw, 2, PFHex(0xFFFFFF, 0.28f));
	Fl->DBox(C, Gx - 14, Gy - 14, Gw + 28, 14, Post); Fl->DBox(C, Gx - 14, Gy - 14, 14, Gh + 14, Post); Fl->DBox(C, Gx + Gw, Gy - 14, 14, Gh + 14, Post);
	}
	const float Fly = PenState == 0 ? 0.f : PenState == 1 ? FMath::Clamp(PenT / 0.5f, 0.f, 1.f) : 1.f;
	auto Side = [&](int32 s) { return Gx + Gw * (0.17f + 0.33f * s); };
	// the keeper: the nation's own keeper figure, sliding to his side
	const FPFClub& Kn = N[Turn == 0 ? PB : PA]; const float Kx = FMath::Lerp(Gx + Gw * 0.5f, Side(KeeperSide), PenState ? FMath::SmoothStep(0.f, 1.f, Fly) : 0.f);
	if (!b31) Fl->DTex(C, FString::Printf(TEXT("GameData/Nations/figures/%s_keeper.png"), *Kn.Id), Kx - 162, Gy + 34, 324, 300);
	const bool bMiss = PenState && !bScored && KeeperSide != ShotSide;
	const float Tx = Side(ShotSide), Ty = bMiss ? Gy - 70 : Gy + 110, Bx = FMath::Lerp(960.f, Tx, Fly), By = FMath::Lerp(Gy + Gh + 100, Ty, Fly), Bs = FMath::Lerp(78.f, 44.f, Fly);
	if (b31) {} else if (Fl->UI2()) Fl->CBall2(C, false, Bx - Bs * 0.5f, By - Bs * 0.5f, Bs); else Fl->DTex(C, TEXT("GameData/UI/c98/px/ball.png"), Bx - Bs * 0.5f, By - Bs * 0.5f, Bs, Bs);
	if (PenState == 0)
	{
		const int32 Sd = bYours ? Aim : Dive; if (!b31) { for (int32 s = 0; s < 3; ++s) { if (s == Sd) Fl->CNine(C, TEXT("sel"), Side(s) - 110, Gy + 14, 220, Gh - 28, 0.7f + 0.3f * FMath::Sin(Fl->Time * 8.f)); }
		Fl->Hot(Side(0) - 120, Gy, 240, Gh, &(bYours ? Aim : Dive), 0); Fl->Hot(Side(1) - 120, Gy, 240, Gh, &(bYours ? Aim : Dive), 1); Fl->Hot(Side(2) - 120, Gy, 240, Gh, &(bYours ? Aim : Dive), 2); }
		Fl->CPx(C, bYours ? TEXT("YOUR KICK") : TEXT("YOUR KEEPER"), 960, b31 ? 214 : 340, 2.f, EPFAlign::Center, !bYours);
		if (bYours)
		{
			const float Xb = b31 ? 520.f : 0.f;
			Fl->CNine(C, TEXT("track"), 610 + Xb, 918, 700, 54); Fl->DBox(C, 616 + Xb, 924, 688, 42, PFHex(0x8A1420)); Fl->DBox(C, 616 + Xb + 688 * 0.2f, 924, 688 * 0.6f, 42, PFHex(0x2C5AC8)); Fl->DBox(C, 616 + Xb + 688 * 0.36f, 924, 688 * 0.28f, 42, PFHex(0xF6B91C));
			Fl->DBox(C, 616 + Xb + 682 * Bar - 5, 908, 12, 74, FLinearColor::White);
		}
		else Fl->CTxV(C, TEXT("Choose a side, then dive."), b31 ? 1400 : 960, 918, 54, 34, FLinearColor::White, EPFAlign::Center, false, 0, 2);
	}
	else if (PenState == 2) Fl->CRibbon(C, bOver ? FString::Printf(TEXT("%s WIN %d - %d"), *Nm(Wa > Wb ? PA : PB).ToUpper(), FMath::Max(Wa, Wb), FMath::Min(Wa, Wb)) : FString(bScored ? TEXT("GOAL!") : bMiss ? TEXT("OVER THE BAR!") : TEXT("SAVED!")), bOver ? 0 : bScored ? 0 : 1, 960, b31 ? 196 : 800, b31 ? 560 : 620);
	Fl->CHints(C, { TEXT("LR:SIDE"), bYours ? TEXT("A:SHOOT") : TEXT("A:DIVE") });
}

// ------------------------------------------------------------------------------------------------ screens
void UPFCup::Draw(UCanvas* C)
{
	UPFFlow* Fl = F(); const TArray<FPFClub>& N = PFWorld::Nations(); if (!Fl || N.Num() < 32) return;
	const FLinearColor Soft = PFHex(0xA9B0D0), Gold = PFHex(0xFFD23C), Wt = FLinearColor::White;
	FGame* Y = You >= 0 ? YourGame() : nullptr;
	auto NextLine = [&]() -> FString { if (!Y) return bYouOut ? FString::Printf(TEXT("%s ARE OUT"), *Nm(You).ToUpper()) : FString(); return FString::Printf(TEXT("NEXT: %s v %s"), *Nm(Y->A).ToUpper(), *Nm(Y->B).ToUpper()); };
	switch (Screen)
	{
	case EPFCupScreen::Start:
	{
		if (bIntl)
		{
			// v0.15 (owner: "instead of it being play match ... call it International Cup ... an actual proper offline World
			// Cup competition where you can make currency to open sticker packs")
			UPFNation* Na = UPFNation::Get(const_cast<UPFCup*>(this)); const bool bCan = You >= 0 && Round < 7 && !bYouOut;
			const int32 Kw = Na ? Na->KitIndex() : 8, Ki = bCan ? You : Kw;
			Fl->CBg(C, Fl->U2(TEXT("2008"), TEXT("ui2/03_marseille_twilight")), 0.35f); Fl->CHead(C, TEXT("INTERNATIONAL CUP"), TEXT("GROUPS, KNOCKOUTS, PRIZE MONEY"), Na ? FString::Printf(TEXT("%lld F"), Na->Francs) : FString(), bCan ? RoundName(Round) : FString());
			TArray<FPFMenuItem> I; I.SetNum(2); I[0].Label = TEXT("CONTINUE"); I[0].Icon = bCan ? RoundName(Round) + FString::Printf(TEXT(" - EARNED %lld F"), Earned) : FString(TEXT("NO CUP UNDER WAY")); I[0].bEnabled = bCan;
			I[1].Label = ShowT < SureT26 ? TEXT("SURE? PRESS AGAIN") : TEXT("NEW CUP"); I[1].Icon = bCan ? TEXT("START AGAIN - THE OLD ONE IS LOST") : TEXT("32 SIDES, 8 GROUPS, THE KNOCKOUTS");
			Fl->CMenu(C, I, Sel, 120, 300, 860, 140, 40);
			Fl->CWin(C, 1060, 150, 800, 830, Na ? Na->MyName() : FString(), true);
			Fl->CFlag(C, N[Ki].Id, 1310, 220, 300, 200, true); Fl->CPart(C, TEXT("cup"), 1388, 450, 1.3f);
			Fl->CTxV(C, Ki == Kw ? FString::Printf(TEXT("YOU PLAY IN THE PLACE OF %s, IN THEIR KIT"), *N[Ki].Name.ToUpper()) : FString::Printf(TEXT("YOU PLAY IN THE PLACE OF %s"), *N[Ki].Name.ToUpper()), 1460, 690, 34, 24, Soft, EPFAlign::Center, false, 760);
			static const TCHAR* Prize[] = { TEXT("A WIN  1,500 F + MORE AGAINST STRONG SIDES"), TEXT("A DRAW  700 F    A DEFEAT  250 F    A GOAL  150 F"), TEXT("LAST 16  3,000    QUARTERS  6,000    SEMIS  12,000"), TEXT("THE FINAL  20,000    CHAMPIONS  50,000 F") };
			for (int32 i = 0; i < 4; ++i) Fl->CTxV(C, Prize[i], 1460, 738 + i * 50, 44, 26, i < 2 ? Wt : Gold, EPFAlign::Center, false, 760);
			Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:SELECT"), TEXT("B:MY NATION") });
			break;
		}
		Fl->CBg(C, Fl->U2(TEXT("2008"), TEXT("ui2/03_marseille_twilight")), 0.35f); Fl->CHead(C, TEXT("COUPE"), TEXT("THE TOURNAMENT"), Nm(You).ToUpper(), RoundName(Round));
		TArray<FPFMenuItem> I; I.SetNum(2); I[0].Label = TEXT("CONTINUE"); I[0].Icon = RoundName(Round); I[1].Label = ShowT < SureT26 ? TEXT("SURE? PRESS AGAIN") : TEXT("NEW CUP"); I[1].Icon = TEXT("START AGAIN - THE OLD ONE IS LOST");
		Fl->CMenu(C, I, Sel, 160, 360, 800, 140, 40);
		Fl->CWin(C, 1120, 160, 660, 800, Nm(You), true); Fl->CFlag(C, N[You].Id, 1300, 230, 300, 200, true); Fl->CPart(C, TEXT("cup"), 1270, 440, 3.f);
		Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:SELECT"), TEXT("B:MAIN MENU") });
		break;
	}
	case EPFCupScreen::Pick:
		Fl->CBg(C, Fl->U2(TEXT("2003"), TEXT("ui2/18_world_desk")), Fl->UI2() ? 0.3f : 0.55f); Fl->CHead(C, TEXT("CHOOSE YOUR NATION"), TEXT("COUPE - PICK YOUR NATION"), TEXT("32 NATIONS"), TEXT("8 GROUPS OF 4"));
		Fl->CWin(C, 40, 146, 1350, 848); Fl->CNationGrid(C, Sel, -1, -1, 60, 170, 164, 200, [](int32) { return -1.f; }); Fl->CTeamCard(C, N[FMath::Clamp(Sel, 0, 31)], TEXT("YOUR NATION"), 1420, 146, 440, 848, true, false);
		Fl->CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:START THE CUP"), TEXT("X:RANDOM"), TEXT("B:BACK") });
		break;
	case EPFCupScreen::Groups:
		Fl->CBg(C, Fl->U2(TEXT("2039"), TEXT("ui2/25_france_relief")), Fl->UI2() ? 0.42f : 0.6f); Fl->CHead(C, TEXT("GROUPS"), TEXT("THE GROUP STAGE"), RoundName(FMath::Min(Round, 2)), NextLine());
		for (int32 g = 0; g < 8; ++g)
		{
			const float X = 48 + (g % 4) * 462, Y0 = 136 + (g / 4) * 430; const bool bMine = You / 4 == g; Fl->CWin(C, X, Y0, 438, 396, FString::Printf(TEXT("GROUP %c"), TEXT('A') + g), bMine);
			Fl->CNine(C, TEXT("row_dark"), X + 20, Y0 + 44, 398, 36); static const TCHAR* Hd[6] = { TEXT("P"), TEXT("W"), TEXT("D"), TEXT("L"), TEXT("GD"), TEXT("PTS") }; static const float Hx[6] = { 196, 228, 260, 292, 330, 380 };
			for (int32 k = 0; k < 6; ++k) Fl->CTxV(C, Hd[k], X + Hx[k], Y0 + 44, 36, 23, Soft, EPFAlign::Center);
			const TArray<FRow> T = Table(g);
			for (int32 i = 0; i < 4; ++i)
			{
				const FRow& R = T[i]; const float Ry = Y0 + 86 + i * 50; Fl->CRow(C, X + 20, Ry, 398, 46, R.N == You); const int32 V[6] = { R.P, R.W, R.D, R.L, R.F - R.Ag, R.Pts() };
				if (i < 2) Fl->DBox(C, X + 23, Ry + 6, 5, 34, PFHex(0xF6B91C));
				Fl->CFlag(C, N[R.N].Id, X + 38, Ry + 9, 42, 28, false); Fl->CTxV(C, Sh(R.N), X + 92, Ry, 46, 30, Wt);
				for (int32 k = 0; k < 6; ++k) Fl->CTxV(C, k == 4 && V[4] > 0 ? FString::Printf(TEXT("+%d"), V[4]) : FString::FromInt(V[k]), X + Hx[k], Ry, 46, k == 5 ? 32 : 27, k == 5 ? Gold : Wt, EPFAlign::Center);
			}
			// this round's two games
			const int32 D = FMath::Min(Round, 2); int32 Ln = 0;
			for (const FGame& M : G[D]) if (M.A / 4 == g) { const float Ry = Y0 + 294 + Ln++ * 40; Fl->CTxV(C, Sh(M.A), X + 176, Ry, 36, 26, Wt, EPFAlign::Right); Fl->CTxV(C, M.Played() ? FString::Printf(TEXT("%d - %d"), M.Ga, M.Gb) : FString(TEXT("v")), X + 219, Ry, 36, 26, Gold, EPFAlign::Center); Fl->CTxV(C, Sh(M.B), X + 262, Ry, 36, 26, Wt); }
		}
		if (bIntl && !LastPay.IsEmpty()) Fl->CTxV(C, FString::Printf(TEXT("PRIZE MONEY %lld F    LAST: %s"), Earned, *LastPay), 960, 968, 40, 26, Gold, EPFAlign::Center, false, 1800);
		Fl->CHints(C, { Round >= 3 ? TEXT("A:KNOCKOUT ROUNDS") : Y ? TEXT("A:PLAY YOUR MATCH") : TEXT("A:NEXT DAY"), bIntl ? TEXT("B:MY NATION") : TEXT("B:MAIN MENU") });
		break;
	case EPFCupScreen::Bracket:
	{
		Fl->CBg(C, Fl->U2(TEXT("2041"), TEXT("ui2/02_floodlight_night")), Fl->UI2() ? 0.5f : 0.68f); Fl->CHead(C, RoundName(Round), TEXT("THE KNOCKOUT ROUNDS"), Champion() >= 0 ? Nm(Champion()).ToUpper() : FString(), NextLine());
		static const float Xl[4] = { 40, 330, 620, 0 }; const float Bw = 270, Bh = 92;
		auto Cell = [&](int32 R, int32 i, float X, float Yc)
		{
			const FGame* M = G[R].IsValidIndex(i) ? &G[R][i] : nullptr;
			for (int32 k = 0; k < 2; ++k)
			{
				const int32 Nt = M ? (k ? M->B : M->A) : -1; const float Ry = Yc - Bh * 0.5f + k * 47; Fl->CRow(C, X, Ry, Bw, 45, Nt >= 0 && Nt == You); if (Nt < 0) continue;
				const bool bW = M->Played() && M->Win() == Nt; const float Al = M->Played() && !bW ? 0.5f : 1.f;
				Fl->CFlag(C, N[Nt].Id, X + 12, Ry + 9, 40, 27, false, Al); Fl->CTxV(C, Nm(Nt).ToUpper(), X + 62, Ry, 45, 27, FLinearColor(1, 1, 1, Al), EPFAlign::Left, false, 136);
				if (M->Played()) Fl->CTxV(C, M->Pa >= 0 ? FString::Printf(TEXT("%d (%d)"), k ? M->Gb : M->Ga, k ? M->Pb : M->Pa) : FString::FromInt(k ? M->Gb : M->Ga), X + Bw - 12, Ry, 45, 28, bW ? Gold : Soft, EPFAlign::Right);
			}
		};
		auto YOf = [](int32 R, int32 k) { const float S = 208.f * (1 << (R - 3)); return 112.f + S * (k + 0.5f) + 18.f; };
		const FLinearColor Ln = PFHex(0xA9B0D0, 0.9f);
		for (int32 R = 3; R <= 5; ++R)
		{
			const int32 Half = G[R].Num() ? FMath::Max(1, (R == 3 ? 8 : R == 4 ? 4 : 2) / 2) : (R == 3 ? 4 : R == 4 ? 2 : 1);
			for (int32 s = 0; s < 2; ++s) for (int32 k = 0; k < Half; ++k)
			{
				const float X = s ? 1920 - Xl[R - 3] - Bw : Xl[R - 3], Yc = YOf(R, k); Cell(R, s * Half + k, X, Yc);
				if (R < 5) { const float Xe = s ? X - 10 : X + Bw, Ny = YOf(R + 1, k / 2); Fl->DBox(C, Xe, Yc - 2, 10, 4, Ln); Fl->DBox(C, s ? X - 12 : X + Bw + 8, FMath::Min(Yc, Ny) - 2, 4, FMath::Abs(Ny - Yc) + 4, Ln); Fl->DBox(C, s ? X - 20 : X + Bw + 8, Ny - 2, 12, 4, Ln); }
			}
		}
		Fl->CPart(C, TEXT("cup"), 960 - 90, 134, 1.5f);
		Fl->CWin(C, 800, 690, 320, 170, TEXT("FINAL"), true); Cell(6, 0, 825, 786);
		if (bIntl && !LastPay.IsEmpty()) Fl->CTxV(C, FString::Printf(TEXT("PRIZE MONEY %lld F    LAST: %s"), Earned, *LastPay), 960, 900, 40, 26, Gold, EPFAlign::Center, false, 1800);
		Fl->CHints(C, { Round >= 7 ? TEXT("A:THE CUP") : Y ? (bPens26 ? TEXT("A:GO ON WITH THE SHOOT-OUT") : TEXT("A:PLAY YOUR MATCH")) : TEXT("A:NEXT ROUND"), TEXT("X:GROUPS"), bIntl ? TEXT("B:MY NATION") : TEXT("B:MAIN MENU") });
		break;
	}
	case EPFCupScreen::Pens: DrawPens(C); break;
	case EPFCupScreen::Trophy:
	{
		const int32 Ch = Champion(); if (Ch < 0) break; const bool bMe = Ch == You;
		Fl->CBg(C, bMe ? TEXT("2067") : TEXT("1988"), 0.12f);
		for (int32 i = 0; i < 8; ++i) Fl->Box(C, 0, C->ClipY * (0.6f + i * 0.05f), C->ClipX, C->ClipY * 0.05f + 1, PFHex(0x050A1E, i * 0.1f));
		for (int32 i = 0; i < 130; ++i) { const uint32 R = GetTypeHash(i * 911 + 5); const uint32 Co[5] = { 0x1F3FB8, 0xF4F1E6, 0xE0262E, 0xF6B91C, 0x37D050 }; const float Fx = (R % 9973) / 9973.f + 0.02f * FMath::Sin(ShowT * 2 + i), Fy = FMath::Frac(((R >> 9) % 997) / 997.f + ShowT * (0.10f + (i % 7) * 0.02f)); Fl->Box(C, Fx * C->ClipX, Fy * C->ClipY, (8 + i % 6) * Fl->MU, (8 + (i * 3) % 9) * Fl->MU * FMath::Abs(FMath::Sin(ShowT * 4 + i)) + 2, PFHex(Co[i % 5])); }
		const float Up = FMath::SmoothStep(0.f, 1.2f, ShowT);
		Fl->CPart(C, TEXT("cup"), 960 - 240, 330 + (1 - Up) * 700, 4.f);
		Fl->CPart(C, TEXT("arc"), 960 - 144 * 3, 20, 6.f); Fl->CPx(C, TEXT("CHAMPION"), 960, 112, 3.f, EPFAlign::Center, true);
		if (UPFNation* Na = PF::Ship(TEXT("champ32")) ? UPFNation::Get(Fl) : nullptr)   // v0.32 (-pfnochamp32): the men who won it, three on each side of the cup, who come up one after another
		{
			static const int32 No[6] = { 1, 5, 6, 7, 10, 9 };
			for (int32 i = 0; i < 6; ++i)
			{
				int32 Pl = No[i] - 1; if (Na->NumPeople() >= (Ch + 1) * 22) for (int32 k = 0; k < 22; ++k) if (Na->People[Ch * 22 + k].P.Number == No[i]) Pl = k;
				const float U = FMath::SmoothStep(0.f, 0.5f, ShowT - 0.5f - 0.14f * i), Fx = (i < 3 ? 116.f : 1220.f) + (i % 3) * 196.f, Fy = 590.f + (1.f - U) * 60.f - 10.f * FMath::Abs(FMath::Sin(ShowT * 3.1f + i * 1.3f)) * U; if (U <= 0.f) continue;
				Fl->DBox(C, Fx - 5, Fy - 5, 188, 220, PFHex(0xF6B91C, U)); Fl->DBox(C, Fx, Fy, 178, 210, PFHex(0x050A1E, U)); Na->DrawFace(C, FString::Printf(TEXT("%s_%d"), *N[Ch].Id, Pl + 1), Fx + 3, Fy + 3, 172, 168, U);
				if (Na->NumPeople() >= (Ch + 1) * 22) { FString L, R, Nme = Na->People[Ch * 22 + Pl].P.Name; if (Nme.Split(TEXT(". "), &L, &R)) Nme = R; Fl->CTxV(C, Nme.ToUpper(), Fx + 89, Fy + 172, 36, 27, FLinearColor(1, 1, 1, U), EPFAlign::Center, true, 166); }
			}
			Fl->CFlag(C, N[Ch].Id, 292, 372, 236, 158, true); Fl->CFlag(C, N[Ch].Id, 1392, 372, 236, 158, true);
		}
		else { Fl->CFlag(C, N[Ch].Id, 380, 500, 270, 180, true); Fl->CFlag(C, N[Ch].Id, 1270, 500, 270, 180, true); }
		Fl->CRibbon(C, Nm(Ch).ToUpper(), 0, 960, 900, 900, 1.f, 3.f);
		if (bIntl) Fl->CTxV(C, FString::Printf(TEXT("PRIZE MONEY %lld F"), Earned), 960, 1000, 40, 30, Gold, EPFAlign::Center);
		Fl->CHints(C, { bIntl ? TEXT("A:MY NATION") : TEXT("A:MAIN MENU") });   // v0.18: the International Cup goes back to My Nation
		break;
	}
	default: break;
	}
}

// ------------------------------------------------------------------------------------------------ tests
void UPFCup::TestAt(int32 What)
{
	bNoSave = true; bLoaded = true; New(8); Seed = 4242;
	while (Round < (What == 0 ? 2 : What == 3 ? 7 : 5)) { FGame* Y = YourGame(); if (Y) { Y->Ga = Y->A == You ? 2 : 1; Y->Gb = Y->A == You ? 1 : 2; } FinishRound(); }
	Screen = What == 0 ? EPFCupScreen::Groups : What == 1 ? EPFCupScreen::Bracket : What == 2 ? EPFCupScreen::Pens : EPFCupScreen::Trophy; ShowT = What == 3 ? 2.f : 0.f;
	if (What == 2) if (FGame* Y = YourGame()) { StartPens(Y->A, Y->B); PenScore[0] = PenScore[1] = 1; Kick[0] = { 1, 1, 0 }; Kick[1] = { 1, 0, 1 }; }
}

void UPFCup::SelfTest()
{
	bNoSave = true; bLoaded = true; int32 Bad = 0, Champs[32] = {}, Pens = 0; float Goals = 0; int32 Games = 0;
	for (int32 c = 0; c < 400; ++c)
	{
		New(c % 32); Seed = 1000003ull * (c + 1);
		for (int32 r = 0; r < 7; ++r) FinishRound();
		for (int32 g = 0; g < 8; ++g) { int32 P = 0, Gd = 0; for (const FRow& R : Table(g)) { P += R.P; Gd += R.F - R.Ag; } Bad += P != 12 || Gd != 0; }
		static const int32 Want[7] = { 16, 16, 16, 8, 4, 2, 1 }; for (int32 r = 0; r < 7; ++r) { Bad += G[r].Num() != Want[r]; for (const FGame& M : G[r]) { Bad += !M.Played() || (r >= 3 && M.Ga == M.Gb && M.Pa == M.Pb) || M.A == M.B; Pens += M.Pa >= 0; Goals += M.Ga + M.Gb; Games++; } }
		TSet<int32> S; for (const FGame& M : G[3]) { S.Add(M.A); S.Add(M.B); Bad += M.A / 4 == M.B / 4; } Bad += S.Num() != 16; Bad += Champion() < 0; if (Champion() >= 0) Champs[Champion()]++;
	}
	FString L; const TArray<FPFClub>& N = PFWorld::Nations(); TArray<int32> Or; for (int32 i = 0; i < 32; ++i) Or.Add(i); Or.Sort([&Champs](int32 a, int32 b) { return Champs[a] > Champs[b]; }); for (int32 i = 0; i < 8; ++i) L += FString::Printf(TEXT("%s %d  "), *N[Or[i]].Short, Champs[Or[i]]);
	// the save comes back as it went
	New(5); Seed = 77; FinishRound(); FinishRound(); const FString File = FPaths::ProjectSavedDir() / TEXT("pf_cup.txt"); FString Old; const bool bHad = FFileHelper::LoadFileToString(Old, *File); bNoSave = false; Save();
	const int32 Ga = G[1][3].Ga, Y0 = You, R0 = Round; You = -1; for (TArray<FGame>& R : G) R.Reset(); bLoaded = false; Load(); Bad += You != Y0 || Round != R0 || G[1].Num() != 16 || G[1][3].Ga != Ga; bNoSave = true; if (bHad) FFileHelper::SaveStringToFile(Old, *File); else IFileManager::Get().Delete(*File);
	UE_LOG(LogPF, Display, TEXT("PFCUP 400 cups: %d faults, %.2f goals a game, %d shoot-outs, winners %s"), Bad, Goals / FMath::Max(1, Games), Pens, *L);
	KickBackTest();
}

// v0.18 (owner: "When we go into kickoff, and if we want to back out, allow us to back out"): B (or Esc) on the kick-off
// screen goes back to where the match was started, with nothing played: a friendly, a Coupe match, a My Nation match
void UPFCup::KickBackTest()
{
	UPFFlow* Fl = F(); UPFNation* Na = UPFNation::Get(this); if (!Fl) return;
	int32 Fails = 0;
	auto Check = [&Fails](bool bOk, const FString& What) { if (!bOk) Fails++; UE_LOG(LogPF, Display, TEXT("PFCUP kick-off back %s %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What); };
	auto Back = [Fl](bool bEsc) { FPFPadState P0; Fl->Tick(0.4f, P0); FPFPadState Pb; if (bEsc) Pb.pEsc = true; else Pb.pB = true; Fl->Tick(0.016f, Pb); };
	// a friendly: the last Play Now screen
	Fl->Go(EPFScreen::Friendly); Fl->PNStage = 2; Fl->Sel = 0; Fl->StartFriendly();
	const bool bPre1 = Fl->Screen == EPFScreen::PreMatch; Back(false);
	Check(bPre1 && Fl->Screen == EPFScreen::Friendly && Fl->PNStage == 2 && !Fl->MatchDone, FString::Printf(TEXT("friendly: kick-off screen %d, B goes back to the ground and kits (screen %d, stage %d)"), bPre1 ? 1 : 0, int32(Fl->Screen), Fl->PNStage));
	// a Coupe match from the groups (Esc this time), the cup as it was: same day, your match still to play
	TestAt(0); Fl->Go(EPFScreen::Cup); const int32 R0 = Round; FGame* Y0 = YourGame();
	if (Y0) PlayYours();
	const bool bPre2 = Fl->Screen == EPFScreen::PreMatch; Back(true);
	Check(Y0 && bPre2 && Fl->Screen == EPFScreen::Cup && Screen == EPFCupScreen::Groups && Round == R0 && YourGame() && !YourGame()->Played(), FString::Printf(TEXT("Coupe: kick-off screen %d, Esc goes back to the groups (screen %d, cup screen %d, day %d, your match still to play %d)"), bPre2 ? 1 : 0, int32(Fl->Screen), int32(Screen), Round, YourGame() ? 1 : 0));
	// v0.23: and B there leaves the cup for the main menu (Leave called itself for ever: the game froze); each round the computer is further on
	if (!bIntl) { TestAt(0); Fl->Go(EPFScreen::Cup); Back(false); Check(Fl->Screen == EPFScreen::Main, FString::Printf(TEXT("World Cup: B on the groups goes to the main menu (screen %d)"), int32(Fl->Screen)));
		TestAt(3); Fl->Go(EPFScreen::Cup); Screen = EPFCupScreen::Trophy; ShowT = 2.f; Back(false); Check(Fl->Screen == EPFScreen::Main, FString::Printf(TEXT("World Cup won: closing the trophy goes to the main menu (screen %d)"), int32(Fl->Screen))); }
	{ bool bUp = true; FString Lv; for (int32 r = 0; r < 7; ++r) { const float L = PFRun23::CupLevel(r); bUp &= r == 0 || L > PFRun23::CupLevel(r - 1); Lv += FString::Printf(TEXT(" %+.2f"), L); } Check(bUp || !PF::Ship(TEXT("cup23")), TEXT("World Cup: the computer is further on every round:") + Lv); }
	// v0.26: a shoot-out left after its last kick is over when it is gone on with: no kick more; one under way goes on
	{
		TestAt(2); Kick[0] = { 1, 1, 1, 1, 1 }; Kick[1] = { 1, 1, 1, 1, 0 }; bPens26 = true; PlayYours(); const int32 St = PenState; FPFPadState Pp; Pp.pA = true; TickPens(1.4f, Pp); const bool bSame = Kick[0].Num() == 5 && Kick[1].Num() == 5 && PenState == 2;
		Check(YourGame() && St == 2 && bSame, FString::Printf(TEXT("shoot-out 5-4 gone on with: over, state %d, kicks %d and %d"), St, Kick[0].Num(), Kick[1].Num()));
		Kick[0] = { 1, 1 }; Kick[1] = { 1 }; Turn = 1; bPens26 = true; PlayYours(); Check(PenState == 0 && Turn == 1, FString::Printf(TEXT("shoot-out 2-1 after three kicks: goes on, state %d, side %d"), PenState, Turn)); bPens26 = false;
	}
	// a My Nation match from the opponent screen (a stocked album that is never saved)
	if (Na)
	{
		Fl->Go(EPFScreen::Nation); Na->TestFill(); Na->Screen = EPFNScreen::Opponent; Na->Sel = 4;
		FPFPadState Pa; Pa.pA = true; Na->Tick(0.016f, Pa);
		const bool bPre3 = Fl->Screen == EPFScreen::PreMatch; Back(false);
		Check(bPre3 && Fl->Screen == EPFScreen::Nation && Na->Screen == EPFNScreen::Opponent, FString::Printf(TEXT("My Nation: kick-off screen %d, B goes back to the opponents (screen %d, my nation screen %d)"), bPre3 ? 1 : 0, int32(Fl->Screen), int32(Na->Screen)));
	}
	Fl->Go(EPFScreen::Title);
	UE_LOG(LogPF, Display, TEXT("PFCUP kick-off back self test: %d failed"), Fails);
}
