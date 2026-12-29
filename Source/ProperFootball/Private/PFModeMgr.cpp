// BONJOUR FOOTBALL 98 v0.35 - THE MANAGER: a nation for as long as they will have you. Two matches a year, a world cup every fourth summer, teenagers to
// find and bring on, men who grow old. The match is worked out here minute by minute from the men's numbers. Saved in Saved/pf_manager.txt
#include "PFModes.h"
#include "PFFlow.h"
#include "PFGame.h"
#include "PFNation.h"
#include "Engine/Canvas.h"
#include "Misc/Paths.h"

namespace
{
	const TCHAR* const FocusNm[4] = { TEXT("ATTACK"), TEXT("MIDFIELD"), TEXT("DEFENCE"), TEXT("YOUTH") }; const TCHAR* const MindNm[3] = { TEXT("SIT BACK"), TEXT("BALANCED"), TEXT("ALL OUT ATTACK") };
	struct FShape { const TCHAR* Name; int32 D, M, F; }; const FShape Shape[4] = { { TEXT("4-4-2"), 4, 4, 2 }, { TEXT("4-3-3"), 4, 3, 3 }, { TEXT("3-5-2"), 3, 5, 2 }, { TEXT("5-3-2"), 5, 3, 2 } };
	const TCHAR* const RoleS[4] = { TEXT("GK"), TEXT("DF"), TEXT("MF"), TEXT("FW") }; const uint32 RoleC[4] = { 0xB07CFF, 0x3FD08A, 0xFFD23C, 0xFF6A4A };
	const TCHAR* const CupNm[7] = { TEXT("GROUP, GAME 1"), TEXT("GROUP, GAME 2"), TEXT("GROUP, GAME 3"), TEXT("LAST SIXTEEN"), TEXT("QUARTER-FINAL"), TEXT("SEMI-FINAL"), TEXT("THE FINAL") };
	FString MFile() { return FPaths::ProjectSavedDir() / TEXT("pf_manager.txt"); }
	int32 Eff(int32 Ovr, int32 Fit, int32 Form) { return FMath::RoundToInt(Ovr * (0.80f + 0.20f * Fit / 100.f) + Form * 0.7f); }
}

void UPFModes::MgrSort() { Mg.Men.StableSort([](const FMan& A, const FMan& B) { return A.bXI != B.bXI ? A.bXI : A.Role != B.Role ? A.Role < B.Role : A.Ovr > B.Ovr; }); }
int32 UPFModes::MgrOvr() const { int32 S = 0, N = 0; for (const FMan& M : Mg.Men) if (M.bXI) { S += Eff(M.Ovr, M.Fit, M.Form); ++N; } return N ? S / N : 40; }

void UPFModes::MgrAuto()
{
	const FShape& Sh = Shape[Mg.Shape & 3]; const int32 Need[4] = { 1, Sh.D, Sh.M, Sh.F }; for (FMan& M : Mg.Men) M.bXI = false; int32 Tot = 0;
	for (int32 r = 0; r < 4; ++r) for (int32 k = 0; k < Need[r]; ++k) { int32 B = -1, Bs = -1; for (int32 i = 0; i < Mg.Men.Num(); ++i) if (!Mg.Men[i].bXI && Mg.Men[i].Role == r) { const int32 V = Eff(Mg.Men[i].Ovr, Mg.Men[i].Fit, Mg.Men[i].Form); if (V > Bs) { Bs = V; B = i; } } if (B >= 0) { Mg.Men[B].bXI = true; ++Tot; } }
	while (Tot < 11) { int32 B = -1, Bs = -1; for (int32 i = 0; i < Mg.Men.Num(); ++i) if (!Mg.Men[i].bXI && Mg.Men[i].Role && Mg.Men[i].Ovr > Bs) { Bs = Mg.Men[i].Ovr; B = i; } if (B < 0) break; Mg.Men[B].bXI = true; ++Tot; } MgrSort();
}

UPFModes::FMan UPFModes::MgrKid()
{
	FMan K; K.Id = Mg.NextId++; { // a first name and a surname out of his own country's squad, never the pair of a man who is in it
		FPFSquadFile Sq; if (PFWorld::LoadNationSquad(PFWorld::Nations()[Mg.Nat].Id, Sq) && Sq.Players.Num() > 1) for (int32 t = 0; t < 40; ++t) { FString A, B, U, V; const FString Na = Sq.Players[Rng.Int(Sq.Players.Num())].Name, Nb = Sq.Players[Rng.Int(Sq.Players.Num())].Name; if (!Na.Split(TEXT(" "), &A, &U) || !Nb.Split(TEXT(" "), &V, &B)) continue; K.Name = A + TEXT(" ") + B; bool bHas = false; for (const FPFSquadPlayer& P : Sq.Players) bHas |= P.Name == K.Name; for (const FMan& M : Mg.Men) bHas |= M.Name == K.Name; for (const FMan& M : Mg.Kids) bHas |= M.Name == K.Name; if (!bHas) break; }
		if (K.Name.IsEmpty()) K.Name = PFWorld::RandomName(Rng); } K.Age = 15 + Rng.Int(4); K.Role = Rng.Unit() < 0.12f ? 0 : 1 + Rng.Int(3); K.Seen = 0; K.bIn = false; K.Pic = FString::Printf(TEXT("%s_%d"), *PFWorld::Nations()[Mg.Nat].Id, 1 + Rng.Int(22));
	int32 Base = 68; if (Mg.Rate.IsValidIndex(Mg.Nat)) Base = Mg.Rate[Mg.Nat]; K.Pot = FMath::Clamp(Base - 3 + FMath::RoundToInt(FMath::Abs(Rng.Gauss()) * 9.f) + (Rng.Unit() < 0.06f ? 10 : 0), 55, 97); K.Ovr = FMath::Clamp(K.Pot - 18 - Rng.Int(13) + (K.Age - 15) * 3, 38, 60 + (K.Age - 15) * 4); return K;
}

void UPFModes::MgrBegin(int32 Nat)
{
	const TArray<FPFClub>& N = PFWorld::Nations(); if (!N.IsValidIndex(Nat)) return; Mg = FMgr(); Mg.bOn = true; Mg.Nat = Nat; Mg.Year = 1998; Mg.Half = 1; Mode = 3;
	for (int32 i = 0; i < N.Num(); ++i) { const FPFTeamSetup Ts = PFWorld::NationTeam(N[i]); int32 S = 0; for (const FPFPlayerSetup& P : Ts.XI) S += P.Stats.Overall(P.Role == EPFRole::GK); Mg.Rate.Add(Ts.XI.Num() ? S / Ts.XI.Num() : N[i].Rating); }
	FPFSquadFile Sq; if (PFWorld::LoadNationSquad(N[Nat].Id, Sq)) for (int32 i = 0; i < Sq.Players.Num(); ++i) { const FPFSquadPlayer& P = Sq.Players[i]; FMan M; M.Id = i; M.Name = P.Name; M.Age = FMath::Clamp(P.Age, 17, 36); M.Role = int32(P.Role); M.Ovr = P.Stats.Overall(P.Role == EPFRole::GK); M.Pot = FMath::Min(97, FMath::Max(M.Ovr, P.Potential > 0 ? P.Potential : M.Ovr + FMath::Max(0, 25 - M.Age) + Rng.Int(4))); M.Pic = FString::Printf(TEXT("%s_%d"), *N[Nat].Id, i + 1); M.Caps = FMath::Max(0, M.Age - 20) * 5; Mg.Men.Add(M); }
	MgrAuto(); for (int32 i = 0; i < 3; ++i) Mg.Kids.Add(MgrKid()); MgrNote(FString::Printf(TEXT("%s have a new manager. The next world cup is in 2002."), *N[Nat].Name)); Go(EPFModeScreen::MgrHub); MgrSave();
}

void UPFModes::MgrSave()
{
	if (bNoSave) return; FString O = TEXT("manager35\n"); O += FString::Printf(TEXT("best %d\n"), MgBest); auto Man = [&](const TCHAR* W, const FMan& M) { O += FString::Printf(TEXT("%s\t%s\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n"), W, *M.Name, *M.Pic, M.Age, M.Ovr, M.Pot, M.Role, M.Caps, M.Goals, M.Fit, M.Form, M.Seen, M.Id, M.bXI ? 1 : 0); };
	if (Mg.bOn) { O += FString::Printf(TEXT("mgr %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n"), Mg.Nat, Mg.Year, Mg.Half, Mg.Trust, Mg.Cups, Mg.Finals, Mg.Points, Mg.Focus, Mg.Shape, Mg.Mind, Mg.P, Mg.W, Mg.D, Mg.L, Mg.QP, Mg.QN, Mg.NextId, Mg.Stage, Mg.bQual ? 1 : 0); O += TEXT("rate"); for (int32 R : Mg.Rate) O += FString::Printf(TEXT(" %d"), R); O += TEXT("\n"); for (const FMan& M : Mg.Men) Man(TEXT("man"), M); for (const FMan& M : Mg.Kids) Man(TEXT("kid"), M); for (const FString& S : Mg.News) O += TEXT("news ") + S + TEXT("\n"); }
	PF::SaveSafe(MFile(), O + TEXT("endmanager\n"));
}

void UPFModes::MgrLoad()
{
	FString S; if (bNoSave || PF::LoadSafe(MFile(), S, TEXT("manager35"), TEXT("endmanager")) <= 0) return; TArray<FString> L; S.ParseIntoArrayLines(L); Mg = FMgr();
	for (const FString& Ln : L)
	{
		TArray<FString> W; Ln.ParseIntoArray(W, TEXT(" ")); auto N = [&](int32 i) { return W.IsValidIndex(i) ? FCString::Atoi(*W[i]) : 0; }; if (!W.Num()) continue;
		if (W[0] == TEXT("best")) MgBest = N(1);
		else if (W[0] == TEXT("mgr") && W.Num() > 19) { Mg.bOn = true; Mg.Nat = FMath::Clamp(N(1), 0, 31); Mg.Year = N(2); Mg.Half = N(3); Mg.Trust = N(4); Mg.Cups = N(5); Mg.Finals = N(6); Mg.Points = N(7); Mg.Focus = N(8) & 3; Mg.Shape = N(9) & 3; Mg.Mind = FMath::Clamp(N(10), 0, 2); Mg.P = N(11); Mg.W = N(12); Mg.D = N(13); Mg.L = N(14); Mg.QP = N(15); Mg.QN = N(16); Mg.NextId = N(17); Mg.Stage = N(18); Mg.bQual = N(19) != 0; }
		else if (W[0] == TEXT("rate")) for (int32 i = 1; i < W.Num(); ++i) Mg.Rate.Add(N(i));
		else if (Ln.StartsWith(TEXT("news "))) Mg.News.Add(Ln.Mid(5));
		else if (Ln.StartsWith(TEXT("man\t")) || Ln.StartsWith(TEXT("kid\t"))) { TArray<FString> V; Ln.ParseIntoArray(V, TEXT("\t"), false); if (V.Num() < 14) continue; auto I = [&](int32 i) { return FCString::Atoi(*V[i]); }; FMan M; M.Name = V[1]; M.Pic = V[2]; M.Age = I(3); M.Ovr = I(4); M.Pot = I(5); M.Role = FMath::Clamp(I(6), 0, 3); M.Caps = I(7); M.Goals = I(8); M.Fit = I(9); M.Form = I(10); M.Seen = I(11); M.Id = I(12); M.bXI = I(13) != 0; (V[0] == TEXT("man") ? Mg.Men : Mg.Kids).Add(M); }
	}
	if (Mg.bOn && (Mg.Men.Num() < 11 || Mg.Rate.Num() < 32)) Mg.bOn = false;
}

FString UPFModes::MgrOccasion() const { if (Mg.Stage >= 0) return FString::Printf(TEXT("WORLD CUP %d, %s"), Mg.Year, CupNm[FMath::Clamp(Mg.Stage, 0, 6)]); return Mg.QN < 6 ? FString::Printf(TEXT("QUALIFIER %d OF 6"), Mg.QN + 1) : FString(TEXT("FRIENDLY")); }

void UPFModes::MgrNextMatch()
{
	// who it is: weaker sides in the qualifiers, better and better ones at the cup
	TArray<int32> L; for (int32 i = 0; i < Mg.Rate.Num(); ++i) if (i != Mg.Nat) L.Add(i); L.StableSort([&](int32 A, int32 B) { return Mg.Rate[A] < Mg.Rate[B]; }); const float K = Mg.Stage < 0 ? (Mg.QN < 6 ? 0.18f + 0.11f * Mg.QN : 0.7f) : 0.25f + 0.115f * Mg.Stage; const uint32 H = GetTypeHash(Mg.Year * 100 + Mg.Half * 10 + Mg.Stage + Mg.Nat * 7777 + Mg.QN * 31); MgOpp = L[FMath::Clamp(FMath::RoundToInt(K * (L.Num() - 1)) + int32(H % 5u) - 2, 0, L.Num() - 1)];
}

void UPFModes::MgrKick()
{
	int32 Xi = 0; for (const FMan& M : Mg.Men) Xi += M.bXI; if (Xi != 11) MgrAuto(); MgMin = 0; MgS[0] = MgS[1] = MgShots[0] = MgShots[1] = 0; MgPens[0] = MgPens[1] = 0; MgT = 0.f; MgSubs = 3; bMgRun = true; bMgEnd = bMgHalf = false; MgLog.Reset(); MgShow = 0.f; MgPoss = 0.5f; MgBx = MgBy = MgBallX = MgBallY = 0.f; SwapA = -1; Go(EPFModeScreen::MgrMatch); MgLog.Add({ 0, 0, 0, FString::Printf(TEXT("%s v %s. We are under way."), *PFWorld::Nations()[Mg.Nat].Name, *PFWorld::Nations()[MgOpp].Name) });
}

FString UPFModes::MgrSay(int32 K, int32 Side, const FString& W)
{
	const int32 R = Rng.Int(4); if (K == 1) { static const TCHAR* S[4] = { TEXT("GOAL! %s finds the corner!"), TEXT("GOAL! %s heads it in!"), TEXT("GOAL! %s, from the edge of the box!"), TEXT("GOAL! %s rounds the keeper and rolls it home!") }; return FString::Printf(TEXT("%s"), *FString(S[R]).Replace(TEXT("%s"), *W)); }
	if (K == 2) { static const TCHAR* S[4] = { TEXT("%s shoots. Saved!"), TEXT("%s hits the post!"), TEXT("%s blazes it over the bar."), TEXT("%s is through, but the keeper smothers it.") }; return FString(S[R]).Replace(TEXT("%s"), *W); } static const TCHAR* S[4] = { TEXT("Neat football from %s in midfield."), TEXT("%s wins it back."), TEXT("%s looks for the pass, nothing on."), TEXT("%s drives forward.") }; return FString(S[R]).Replace(TEXT("%s"), *W);
}

void UPFModes::MgrMinute()
{
	if (bMgEnd) return; ++MgMin; const TArray<FPFClub>& N = PFWorld::Nations(); float A[2] = {}, Md[2] = {}, D[2] = {}, G[2] = {}; int32 C[4] = {}; float R[4] = {};
	for (FMan& M : Mg.Men) if (M.bXI) { R[M.Role] += Eff(M.Ovr, M.Fit, M.Form); ++C[M.Role]; if (MgMin % 3 == 0) M.Fit = FMath::Max(35, M.Fit - 1); }
	auto Av = [&](int32 r, float Df) { return C[r] ? R[r] / C[r] : Df; }; const FShape& Sh = Shape[Mg.Shape & 3]; G[0] = Av(0, 40); D[0] = Av(1, 45) + (Sh.D - 4) * 2.f + (Mg.Mind == 0 ? 4.f : Mg.Mind == 2 ? -5.f : 0.f); Md[0] = Av(2, 45) + (Sh.M - 4) * 2.f; A[0] = Av(3, 45) + (Sh.F - 2) * 2.5f + (Mg.Mind == 2 ? 5.f : Mg.Mind == 0 ? -4.f : 0.f); const float Or = Mg.Rate[MgOpp] + FMath::Min(9.f, 0.35f * (Mg.Year - 1998)) + (Mg.Stage >= 0 ? 2.f + 0.7f * Mg.Stage : 0.f); const float Ch = MgMin > 70 && MgS[1] < MgS[0] ? 3.f : 0.f; A[1] = Or + Ch; Md[1] = Or; D[1] = Or - Ch; G[1] = Or;
	MgPoss = FMath::Clamp(0.5f + (Md[0] - Md[1]) * 0.012f, 0.25f, 0.75f); const int32 S = Rng.Unit() < MgPoss ? 0 : 1; auto Who = [&](bool bShot) { if (S) { FPFSquadFile Sq; static int32 For = -1; static TArray<FString> Nm; if (For != MgOpp) { For = MgOpp; Nm.Reset(); if (PFWorld::LoadNationSquad(N[MgOpp].Id, Sq)) for (const FPFSquadPlayer& P : Sq.Players) if (P.Role != EPFRole::GK) Nm.Add(PFWorld::ShirtName(P.Name, P.Shirt)); } return TPair<int32, FString>(-1, Nm.Num() ? Nm[bShot ? Nm.Num() - 1 - Rng.Int(FMath::Min(5, Nm.Num())) : Rng.Int(Nm.Num())] : FString(TEXT("THEIR MAN"))); } float T2 = 0.f; auto Wg = [&](const FMan& M) { return !M.bXI || !M.Role ? 0.f : (bShot ? (M.Role == 3 ? 5.f : M.Role == 2 ? 2.f : 0.6f) : 1.f) * M.Ovr; }; for (const FMan& M : Mg.Men) T2 += Wg(M); float V = Rng.Unit() * T2; for (int32 i = 0; i < Mg.Men.Num(); ++i) if ((V -= Wg(Mg.Men[i])) <= 0.f && Mg.Men[i].bXI && Mg.Men[i].Role) return TPair<int32, FString>(i, PFWorld::ShirtName(Mg.Men[i].Name, FString())); return TPair<int32, FString>(-1, FString(TEXT("OUR MAN"))); };
	const float Pc = FMath::Clamp(0.17f + (A[S] - D[1 - S]) * 0.007f + (Md[S] - Md[1 - S]) * 0.003f, 0.05f, 0.36f); MgBallX = (S ? -1.f : 1.f) * Rng.Range(-0.2f, 0.6f); MgBallY = Rng.Range(-0.8f, 0.8f);
	if (Rng.Unit() < Pc)
	{
		const TPair<int32, FString> W = Who(true); ++MgShots[S]; const float Pg = FMath::Clamp(0.16f + (A[S] - G[1 - S]) * 0.006f, 0.05f, 0.38f); const bool bG = Rng.Unit() < Pg; MgBallX = S ? -0.97f : 0.97f; MgBallY = Rng.Range(-0.12f, 0.12f); FEvt E; E.Min = MgMin; E.Side = S; E.Kind = bG ? 1 : 2; E.S = MgrSay(E.Kind, S, W.Value); MgLog.Insert(E, 0); if (bG) { ++MgS[S]; if (W.Key >= 0) ++Mg.Men[W.Key].Goals; MgShow = 1.6f; if (UPFFlow* Fl = F()) if (Screen == EPFModeScreen::MgrMatch && !bNoSave) Fl->PlaySfx(S ? TEXT("crowd_groan") : TEXT("crowd_goal"), 0.7f); }
	}
	else if (Rng.Unit() < 0.16f) MgLog.Insert({ MgMin, S, 0, MgrSay(0, S, Who(false).Value) }, 0);
	if (MgMin == 45) { bMgHalf = true; bMgRun = false; MgLog.Insert({ 45, 0, 0, TEXT("Half time.") }, 0); } const bool bKo = Mg.Stage >= 3; if (MgMin >= (bKo && MgS[0] == MgS[1] ? 120 : 90) || (MgMin > 90 && MgS[0] != MgS[1] && MgMin >= 105))
	{
		bMgEnd = true; bMgRun = false; if (bKo && MgS[0] == MgS[1]) { while (MgPens[0] == MgPens[1]) { MgPens[0] = MgPens[1] = 0; for (int32 k = 0; k < 5; ++k) { MgPens[0] += Rng.Unit() < 0.74f + (G[0] - G[1]) * 0.003f; MgPens[1] += Rng.Unit() < 0.74f; } } MgLog.Insert({ MgMin, 0, 0, FString::Printf(TEXT("Penalties: %d - %d."), MgPens[0], MgPens[1]) }, 0); } MgLog.Insert({ MgMin, 0, 0, TEXT("Full time.") }, 0);
	}
}

void UPFModes::MgrTrain()
{
	if (Mg.Points <= 0) return; --Mg.Points; int32 N = 0; for (FMan& M : Mg.Men) { const bool b = Mg.Focus == 3 ? M.Age <= 22 : M.Role == (Mg.Focus == 0 ? 3 : Mg.Focus == 1 ? 2 : 1) || (Mg.Focus == 2 && M.Role == 0); if (b && M.Ovr < M.Pot && Rng.Unit() < (M.Age < 24 ? 0.65f : 0.3f)) { ++M.Ovr; ++N; } } MgrNote(FString::Printf(TEXT("Training camp (%s): %d of the men came on a point."), FocusNm[Mg.Focus], N)); MgrSave();
}

void UPFModes::MgrScout(int32 W)
{
	if (W == 0) { if (Mg.Points <= 0) return; --Mg.Points; const int32 N = 2 + Rng.Int(2); for (int32 i = 0; i < N; ++i) Mg.Kids.Insert(MgrKid(), 0); if (Mg.Kids.Num() > 9) Mg.Kids.SetNum(9); MgrNote(FString::Printf(TEXT("The scouts came back with %d names."), N)); MgrSave(); return; }
	const int32 i = W - 1; if (!Mg.Kids.IsValidIndex(i)) return; FMan& K = Mg.Kids[i]; if (K.Seen < 2) { if (Mg.Points <= 0) return; --Mg.Points; ++K.Seen; MgrSave(); return; }
	if (Mg.Men.Num() >= 26) { int32 B = -1; for (int32 j = 0; j < Mg.Men.Num(); ++j) if (!Mg.Men[j].bXI && (Mg.Men[j].Role || K.Role == 0) && (B < 0 || Mg.Men[j].Ovr + (30 - Mg.Men[j].Age) < Mg.Men[B].Ovr + (30 - Mg.Men[B].Age))) B = j; if (B < 0) return; MgrNote(Mg.Men[B].Name + TEXT(" makes way for a younger man.")); Mg.Men.RemoveAt(B); }
	K.bIn = true; K.Seen = 3; MgrNote(FString::Printf(TEXT("%s, %d, gets his first call-up."), *K.Name, K.Age)); Mg.Men.Add(K); Mg.Kids.RemoveAt(i); MgrSort(); MgrSave();
}

// a match is over: what they think of you, how the men took it, and on to the next date
void UPFModes::MgrFinish()
{
	const TArray<FPFClub>& N = PFWorld::Nations(); const int32 R = MgS[0] != MgS[1] ? (MgS[0] > MgS[1] ? 1 : -1) : Mg.Stage >= 3 ? (MgPens[0] > MgPens[1] ? 1 : -1) : 0; ++Mg.P; (R > 0 ? Mg.W : R < 0 ? Mg.L : Mg.D)++; const float Df = float(Mg.Rate[MgOpp] - MgrOvr()); Mg.Trust += R > 0 ? 4 + FMath::Clamp(FMath::RoundToInt(Df * 0.3f), -2, 5) : R < 0 ? -6 + FMath::Clamp(FMath::RoundToInt(Df * 0.3f), -4, 4) : -1;
	for (FMan& M : Mg.Men) { if (M.bXI) { ++M.Caps; M.Form = FMath::Clamp(M.Form + R + (Rng.Unit() < 0.3f ? (Rng.Unit() < 0.5f ? 1 : -1) : 0), -4, 4); if (M.Age < 25 && M.Ovr < M.Pot && Rng.Unit() < 0.35f) ++M.Ovr; } else if (M.Form) M.Form -= FMath::Sign(M.Form); M.Fit = FMath::Min(100, M.Fit + (Mg.Stage >= 0 ? 34 : 100)); }
	MgrNote(FString::Printf(TEXT("%s: %s %d - %d %s."), *MgrOccasion(), *N[Mg.Nat].Name, MgS[0], MgS[1], *N[MgOpp].Name)); bool bNext = false;
	if (Mg.Stage >= 0)
	{
		if (Mg.Stage < 3) { Mg.QP += R > 0 ? 3 : R == 0 ? 1 : 0; if (++Mg.Stage == 3 && Mg.QP < 4) { MgrNote(TEXT("Out in the group. The papers are not kind.")); Mg.Trust -= 16; bNext = true; } }
		else if (R < 0) { MgrNote(FString::Printf(TEXT("Knocked out: %s."), CupNm[Mg.Stage])); Mg.Trust += Mg.Stage == 6 ? 14 : Mg.Stage == 5 ? 8 : Mg.Stage == 4 ? 2 : -5; if (Mg.Stage == 6) ++Mg.Finals; bNext = true; }
		else if (++Mg.Stage > 6) { ++Mg.Cups; ++Mg.Finals; Mg.Trust = 100; MgBest = FMath::Max(MgBest, Mg.Cups); MgrNote(FString::Printf(TEXT("WORLD CHAMPIONS %d!"), Mg.Year)); bCupWon = true; if (UPFNation* Na = UPFNation::Get(this)) if (!bNoSave) { Na->NumPeople(); Na->Francs += 100000; Na->SaveNow(); } bNext = true; }
		if (bNext) { Mg.Stage = -1; Mg.QP = Mg.QN = 0; Mg.Half = 1; Mg.Points = 3; }
	}
	else
	{
		if (Mg.QN < 6) Mg.QP += R > 0 ? 3 : R == 0 ? 1 : 0; ++Mg.QN; if (Mg.QN == 6) { Mg.bQual = Mg.QP >= 8; MgrNote(Mg.bQual ? FString::Printf(TEXT("Qualified for the world cup with %d points."), Mg.QP) : FString::Printf(TEXT("Not at the world cup: %d points were not enough."), Mg.QP)); if (!Mg.bQual) Mg.Trust -= 30; } Mg.Points = 3;
		if (Mg.Half == 1) { Mg.Half = 0; ++Mg.Year; MgrYear(); } else if ((Mg.Year - 1998) % 4 == 0) { if (Mg.bQual) { Mg.Stage = 0; Mg.QP = 0; MgrNote(TEXT("The world cup starts now. Win it.")); } else { Mg.QP = Mg.QN = 0; Mg.Half = 1; } } else Mg.Half = 1;
	}
	Mg.Trust = FMath::Clamp(Mg.Trust, 0, 100); if (Mg.Trust <= 0) { Mg.bOn = false; Go(EPFModeScreen::MgrOver); MgrSave(); return; } MgrSort(); Go(bCupWon ? EPFModeScreen::MgrNews : EPFModeScreen::MgrHub); MgrSave();
}

// new year: everybody is a year older
void UPFModes::MgrYear()
{
	for (int32 i = Mg.Men.Num() - 1; i >= 0; --i)
	{
		FMan& M = Mg.Men[i]; ++M.Age; const int32 Gap = M.Pot - M.Ovr; if (M.Age <= 23) M.Ovr += FMath::Min(Gap, 1 + Rng.Int(3) + (Mg.Focus == 3 ? 1 : 0)); else if (M.Age <= 28) M.Ovr += FMath::Min(Gap, Rng.Int(3)); else if (M.Age >= (M.Role ? 31 : 34)) M.Ovr -= Rng.Int(3) + (M.Age >= 34 ? 1 : 0); if (M.Age >= 38 || (M.Age >= (M.Role ? 34 : 36) && Rng.Unit() < 0.45f)) { MgrNote(FString::Printf(TEXT("%s retires after %d caps and %d goals."), *M.Name, M.Caps, M.Goals)); Mg.Men.RemoveAt(i); }
	}
	for (int32 i = Mg.Kids.Num() - 1; i >= 0; --i) { FMan& K = Mg.Kids[i]; ++K.Age; K.Ovr += FMath::Min(FMath::Max(0, K.Pot - K.Ovr), 1 + Rng.Int(4)); if (K.Age > 20) Mg.Kids.RemoveAt(i); } for (int32& V : Mg.Rate) V = FMath::Clamp(V + Rng.Int(3) - 1, 55, 92);
	// never short of men: the under-21s fill the gaps
	int32 C[4] = {}; for (const FMan& M : Mg.Men) ++C[M.Role]; static const int32 Mn[4] = { 2, 6, 6, 4 }; for (int32 r = 0; r < 4; ++r) while (C[r] < Mn[r]) { FMan K = MgrKid(); K.Role = r; K.Age = 19 + Rng.Int(3); K.Ovr = FMath::Max(K.Ovr, K.Pot - 9); K.bIn = true; K.Seen = 3; Mg.Men.Add(K); ++C[r]; MgrNote(K.Name + TEXT(" comes up from the under-21s.")); } MgrAuto();
}

void UPFModes::MgrTick(float Dt, const FPFPadState& Pad)
{
	UPFFlow* Fl = F(); auto Snd = [&]() { Fl->PlaySfx(TEXT("ui_select"), 0.6f); }; const bool bA = Pad.pA && T > 0.15f;
	if (Screen == EPFModeScreen::MgrHub)
	{
		if (Pad.pDown) { Sel = (Sel + 1) % 8; Fl->PlaySfx(TEXT("ui_move"), 0.5f); } if (Pad.pUp) { Sel = (Sel + 7) % 8; Fl->PlaySfx(TEXT("ui_move"), 0.5f); } const int32 D = Pad.pRight ? 1 : Pad.pLeft ? -1 : 0; if (D || bA) { const int32 E = D ? D : 1; if (Sel == 3) { Mg.Focus = (Mg.Focus + E + 4) & 3; Snd(); return; } if (Sel == 5) { Mg.Shape = (Mg.Shape + E + 4) & 3; MgrAuto(); Snd(); return; } if (Sel == 6) { Mg.Mind = (Mg.Mind + E + 3) % 3; Snd(); return; } }
		if (Pad.pB) { MgrSave(); Go(EPFModeScreen::Pick, 2); return; } if (!bA) return; Snd(); if (Sel == 0) { MgrNextMatch(); MgrKick(); } else if (Sel == 1) Go(EPFModeScreen::MgrSquad); else if (Sel == 2) Go(EPFModeScreen::MgrScout); else if (Sel == 4) MgrTrain(); else if (Sel == 7) { MgrSave(); Go(EPFModeScreen::Pick, 2); } return;
	}
	if (Screen == EPFModeScreen::MgrSquad)
	{
		const bool bIn = MgMin > 0 && !bMgEnd && MgMin < 120 && bMgHalf != true ? true : MgMin > 0 && !bMgEnd; Move(Sel, Mg.Men.Num() + 1, Pad, 2); if (Pad.pB) { if (SwapA >= 0) { SwapA = -1; return; } Go(bIn ? EPFModeScreen::MgrMatch : EPFModeScreen::MgrHub, 1); MgrSave(); return; } if (!bA) return; Snd(); if (Sel >= Mg.Men.Num()) { if (!bIn) MgrAuto(); SwapA = -1; return; }
		if (SwapA < 0) { SwapA = Sel; return; } FMan& A = Mg.Men[SwapA]; FMan& B = Mg.Men[Sel]; if (A.bXI != B.bXI && (A.Role == 0) == (B.Role == 0)) { if (bIn) { if (MgSubs <= 0) { SwapA = -1; return; } --MgSubs; MgLog.Insert({ MgMin, 0, 0, FString::Printf(TEXT("Substitution: %s on, %s off."), *(A.bXI ? B : A).Name, *(A.bXI ? A : B).Name) }, 0); } Swap(A.bXI, B.bXI); MgrSort(); } SwapA = -1; return;
	}
	if (Screen == EPFModeScreen::MgrScout) { Move(Sel, Mg.Kids.Num() + 1, Pad); if (Pad.pB) { Go(EPFModeScreen::MgrHub, 2); return; } if (bA) { Snd(); MgrScout(Sel); Sel = FMath::Min(Sel, Mg.Kids.Num()); } return; }
	if (Screen == EPFModeScreen::MgrNews) { if ((Pad.pA || Pad.pB) && T > 1.f) { bCupWon = false; Snd(); Go(EPFModeScreen::MgrHub); } return; } if (Screen == EPFModeScreen::MgrOver) { if ((Pad.pA || Pad.pB) && T > 1.f) { Snd(); MgMin = 0; Go(EPFModeScreen::Pick, 2); } return; }
	// ---- the match
	MgBx += (MgBallX - MgBx) * (1.f - FMath::Exp(-Dt * 3.4f)); MgBy += (MgBallY - MgBy) * (1.f - FMath::Exp(-Dt * 3.f)); MgShow = FMath::Max(0.f, MgShow - Dt); Move(Sel, 4, Pad);
	if (bMgRun && MgShow <= 0.f) { MgT += Dt * MgSpeed; if (MgT > 0.34f) { MgT = 0.f; MgrMinute(); } } if (Pad.pB) { if (bMgEnd) { MgrFinish(); MgMin = 0; } else bMgRun = !bMgRun; return; } if (!bA) return; Snd();
	if (bMgEnd) { MgrFinish(); MgMin = 0; return; } if (Sel == 0) { bMgRun = !bMgRun; if (bMgRun) bMgHalf = false; } else if (Sel == 1) Mg.Mind = (Mg.Mind + 1) % 3; else if (Sel == 2) { bMgRun = false; Go(EPFModeScreen::MgrSquad); } else MgSpeed = MgSpeed > 3.f ? 1.f : MgSpeed * 2.f;
}

void UPFModes::MgrDraw(UCanvas* C)
{
	UPFFlow* Fl = F(); const TArray<FPFClub>& N = PFWorld::Nations(); if (N.Num() < 32) return; const FPFClub& Me = N[FMath::Clamp(Mg.Nat, 0, 31)]; const FLinearColor Wh = FLinearColor::White, Gd = PFHex(0xFFD23C), Gy = PFHex(0xA9B0D0), Gn = PFHex(0x8CFF6E), Rd = PFHex(0xFF6A4A); auto Oc = [&](int32 V) { return V >= 80 ? Gn : V >= 70 ? Gd : V >= 60 ? Wh : Gy; };
	auto Tag = [&](int32 R, float X, float Y, float H) { Fl->DBox(C, X, Y, 48, H, PFHex(RoleC[R & 3])); Fl->CTxV(C, RoleS[R & 3], X + 24, Y, H, H * 0.75f, PFHex(0x050A1E), EPFAlign::Center, true); };
	const FString When = Mg.Stage >= 0 ? FString::Printf(TEXT("SUMMER %d"), Mg.Year) : FString::Printf(TEXT("%s %d"), Mg.Half ? TEXT("AUTUMN") : TEXT("SPRING"), Mg.Year); Fl->CBg(C, Screen == EPFModeScreen::MgrOver ? TEXT("ph/despair") : Screen == EPFModeScreen::MgrNews ? TEXT("ph/cheer") : TEXT("ph/night"), 0.62f); if (Screen != EPFModeScreen::MgrOver && Screen != EPFModeScreen::MgrNews) Fl->CHead(C, TEXT("MANAGER"), When + TEXT("     ") + MgrOccasion(), Me.Name, FString::Printf(TEXT("WON %d   DRAWN %d   LOST %d   WORLD CUPS %d"), Mg.W, Mg.D, Mg.L, Mg.Cups));
	if (Screen == EPFModeScreen::MgrHub)
	{
		MgrNextMatch(); const FString L[8] = { TEXT("PLAY THE MATCH"), TEXT("THE SQUAD"), FString::Printf(TEXT("SCOUTING   (%d)"), Mg.Kids.Num()), FString(TEXT("TRAINING:  ")) + FocusNm[Mg.Focus], TEXT("TRAINING CAMP   (1)"), FString(TEXT("SHAPE:  ")) + Shape[Mg.Shape & 3].Name, FString(TEXT("PLAN:  ")) + MindNm[Mg.Mind], TEXT("SAVE AND LEAVE") }; for (int32 i = 0; i < 8; ++i) Button(C, L[i], 48, 130 + i * 92, 560, i ? 76 : 80, i, i != 4 || Mg.Points > 0, i ? 34 : 44);
		Fl->CNine(C, TEXT("win"), 48, 876, 560, 118); Fl->CTxV(C, TEXT("DAYS TO SPEND"), 90, 886, 46, 28, Gy); for (int32 i = 0; i < 3; ++i) Fl->DBox(C, 90 + i * 74, 938, 62, 30, i < Mg.Points ? Gd : PFHex(0x25305A)); Fl->CTxV(C, FString::Printf(TEXT("%d"), Mg.Points), 566, 886, 96, 70, Gd, EPFAlign::Right, true);
		Fl->CWin(C, 648, 130, 600, 470, TEXT("NEXT"), true); Fl->CFlag(C, Me.Id, 690, 230, 210, 140, true); Fl->CFlag(C, N[MgOpp].Id, 996, 230, 210, 140, true); Fl->CTxV(C, FString::FromInt(MgrOvr()), 795, 386, 66, 62, Gd, EPFAlign::Center, true); Fl->CTxV(C, FString::FromInt(Mg.Rate[MgOpp]), 1101, 386, 66, 62, Gd, EPFAlign::Center, true); Fl->CTxV(C, N[MgOpp].Name.ToUpper(), 1101, 456, 44, 36, Wh, EPFAlign::Center, true, 250); Fl->CTxV(C, Me.Name.ToUpper(), 795, 456, 44, 36, Wh, EPFAlign::Center, true, 250); Fl->CTxV(C, MgrOccasion(), 948, 520, 44, 32, PFHex(0xFFE680), EPFAlign::Center, false, 560);
		Fl->CWin(C, 648, 620, 600, 374, TEXT("THE FEDERATION"), false); Fl->CTxV(C, TEXT("THEIR TRUST IN YOU"), 690, 710, 40, 30, Gy); Bar(C, 690, 762, 516, 34, Mg.Trust / 100.f, Mg.Trust > 55 ? PFHex(0x58D878) : Mg.Trust > 25 ? Gd : Rd); Fl->CTxV(C, Mg.Stage >= 3 ? TEXT("WIN OR GO HOME") : Mg.Stage >= 0 ? FString::Printf(TEXT("GROUP POINTS %d. FOUR WILL DO"), Mg.QP) : Mg.QN < 6 ? FString::Printf(TEXT("%d POINTS FROM %d QUALIFIERS. YOU NEED 8"), Mg.QP, Mg.QN) : FString(Mg.bQual ? TEXT("QUALIFIED FOR THE WORLD CUP") : TEXT("NOT QUALIFIED THIS TIME")), 948, 826, 50, 32, Wh, EPFAlign::Center, false, 540); Fl->CTxV(C, TEXT("AT ZERO THEY FIND SOMEBODY ELSE"), 948, 890, 40, 26, Gy, EPFAlign::Center);
		Fl->CWin(C, 1288, 130, 584, 864, TEXT("THE PAPERS"), false); float Y = 220; for (const FString& S : Mg.News) { if (Y > 900) break; Fl->DBox(C, 1322, Y + 6, 8, 60, PFHex(0xE0262E)); Lines(C, S, 1346, Y, 490, 27, Wh); Y += 92; } Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("LR:CHANGE"), TEXT("A:SELECT"), TEXT("B:BACK") }); return;
	}
	if (Screen == EPFModeScreen::MgrSquad)
	{
		Fl->CWin(C, 48, 124, 1300, 876, TEXT("THE SQUAD: PICK A MAN, THEN THE ONE HE CHANGES WITH"), false); const float Rh = FMath::Min(62.f, 780.f / FMath::Max(1, (Mg.Men.Num() + 1) / 2));
		for (int32 i = 0; i < Mg.Men.Num(); ++i) { const FMan& M = Mg.Men[i]; const float X = 72 + (i % 2) * 630, Y = 196 + (i / 2) * Rh, H = Rh - 5; const bool bS = i == Sel; Fl->DBox(C, X, Y, 618, H, i == SwapA ? PFHex(0xC9862B) : bS ? PFHex(0x3D5BC8) : M.bXI ? PFHex(0x1A3A2C) : PFHex(0x0B1638)); Tag(M.Role, X + 4, Y + 4, H - 8); Fl->CTxV(C, M.Name, X + 64, Y, H, 30, M.bXI ? Wh : Gy, EPFAlign::Left, false, 290); Fl->CTxV(C, FString::FromInt(M.Age), X + 400, Y, H, 28, M.Age >= 32 ? Rd : M.Age <= 21 ? Gn : Gy, EPFAlign::Center); Fl->DBox(C, X + 430, Y + H * 0.35f, 90, 10, PFHex(0x25305A)); Fl->DBox(C, X + 430, Y + H * 0.35f, 90 * M.Fit / 100.f, 10, M.Fit > 70 ? Gn : M.Fit > 50 ? Gd : Rd); if (M.Form) Fl->CTxV(C, FString::Printf(TEXT("%+d"), M.Form), X + 540, Y, H, 24, M.Form > 0 ? Gn : Rd, EPFAlign::Center); Fl->CTxV(C, FString::FromInt(M.Ovr), X + 610, Y, H, 36, Oc(M.Ovr), EPFAlign::Right, true); Fl->Hot(X, Y, 618, H, &Sel, i); }
		Fl->CWin(C, 1380, 124, 492, 876, TEXT("REPORT"), true); if (Mg.Men.IsValidIndex(Sel)) { const FMan& M = Mg.Men[Sel]; Face(C, M.Pic, 1496, 210, 260, 300); Fl->CTxV(C, M.Name.ToUpper(), 1626, 524, 50, 40, Wh, EPFAlign::Center, true, 440); const FString V[6] = { FString::Printf(TEXT("AGE  %d"), M.Age), FString::Printf(TEXT("RATING  %d"), M.Ovr), FString::Printf(TEXT("COULD REACH  %d"), FMath::Max(M.Ovr, M.Pot)), FString::Printf(TEXT("CAPS  %d"), M.Caps), FString::Printf(TEXT("GOALS  %d"), M.Goals), FString::Printf(TEXT("FITNESS  %d"), M.Fit) }; for (int32 i = 0; i < 6; ++i) Fl->CTxV(C, V[i], 1626, 586 + i * 46, 44, 32, i == 2 ? Gn : PFHex(0xD8DCEC), EPFAlign::Center); } Button(C, MgMin > 0 && !bMgEnd ? FString::Printf(TEXT("%d CHANGES LEFT"), MgSubs) : FString(TEXT("BEST ELEVEN")), 1420, 890, 412, 80, Mg.Men.Num()); Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("A:SELECT"), TEXT("B:BACK") }); return;
	}
	if (Screen == EPFModeScreen::MgrScout)
	{
		Button(C, TEXT("SEND THE SCOUTS OUT   (1 DAY)"), 48, 130, 900, 84, 0, Mg.Points > 0, 42); Fl->CTxV(C, FString::Printf(TEXT("DAYS LEFT: %d"), Mg.Points), 1872, 130, 84, 50, Gd, EPFAlign::Right, true); Fl->CWin(C, 48, 232, 1824, 768, TEXT("TEENAGERS"), false); if (!Mg.Kids.Num()) Fl->CTxV(C, TEXT("NOBODY YET. SEND THEM OUT."), 960, 560, 60, 44, Gy, EPFAlign::Center);
		for (int32 i = 0; i < Mg.Kids.Num(); ++i) { const FMan& K = Mg.Kids[i]; const float Y = 306 + i * 75; const bool bS = Sel == i + 1; Fl->DBox(C, 80, Y, 1760, 68, bS ? PFHex(0x3D5BC8) : PFHex(0x0B1638)); Tag(K.Role, 92, Y + 14, 40); Fl->CTxV(C, K.Name, 164, Y, 68, 38, Wh, EPFAlign::Left, true, 420); Fl->CTxV(C, FString::Printf(TEXT("AGE %d"), K.Age), 620, Y, 68, 32, Gy); const int32 E = K.Seen == 0 ? 6 : 3; Fl->CTxV(C, K.Seen >= 2 ? FString::Printf(TEXT("NOW %d"), K.Ovr) : FString::Printf(TEXT("NOW %d-%d"), K.Ovr - (K.Id * 3) % E, K.Ovr + E - (K.Id * 3) % E), 790, Y, 68, 34, Wh); const int32 Pe = K.Seen == 0 ? 14 : 6, Po = (K.Id * 7) % Pe; Fl->CTxV(C, K.Seen >= 2 ? FString::Printf(TEXT("COULD REACH %d"), K.Pot) : FString::Printf(TEXT("COULD REACH %d-%d"), K.Pot - Po, FMath::Min(99, K.Pot + Pe - Po)), 1010, Y, 68, 34, K.Seen >= 2 ? Oc(K.Pot) : Gy); Fl->CTxV(C, K.Seen >= 2 ? TEXT("CALL HIM UP") : TEXT("WATCH HIM (1 DAY)"), 1816, Y, 68, 32, K.Seen >= 2 ? Gn : Mg.Points > 0 ? Gd : Gy, EPFAlign::Right, true); Fl->Hot(80, Y, 1760, 68, &Sel, i + 1); }
		Fl->CHints(C, { TEXT("UD:MOVE"), TEXT("A:SELECT"), TEXT("B:BACK") }); return;
	}
	if (Screen == EPFModeScreen::MgrNews) { Fl->CHead(C, TEXT("WORLD CHAMPIONS!"), Me.Name.ToUpper()); Fl->CPart(C, TEXT("cup"), 960 - 180, 190, 3.f); Fl->CWin(C, 360, 700, 1200, 240, FString(), true); Fl->CPx(C, FString::Printf(TEXT("%d  WORLD CUP%s"), Mg.Cups, Mg.Cups == 1 ? TEXT("") : TEXT("S")), 960, 740, 5.f, EPFAlign::Center); Fl->CTxV(C, TEXT("Now stay there: the men are a cycle older."), 960, 850, 50, 36, Wh, EPFAlign::Center); Fl->CHints(C, { TEXT("A:CONTINUE") }); return; }
	if (Screen == EPFModeScreen::MgrOver) { Fl->CHead(C, TEXT("SACKED"), Me.Name.ToUpper()); Fl->CWin(C, 360, 240, 1200, 560, FString(), true); Fl->CPx(C, TEXT("THANK YOU AND GOODBYE"), 960, 300, 4.f, EPFAlign::Center, false, 1120); const FString V[4] = { FString::Printf(TEXT("1998 - %d"), Mg.Year), FString::Printf(TEXT("PLAYED %d   WON %d"), Mg.P, Mg.W), FString::Printf(TEXT("FINALS %d"), Mg.Finals), FString::Printf(TEXT("WORLD CUPS %d   (YOUR BEST: %d)"), Mg.Cups, MgBest) }; for (int32 i = 0; i < 4; ++i) Fl->CTxV(C, V[i], 960, 430 + i * 80, 70, 48, i == 3 ? Gd : Wh, EPFAlign::Center, true); Fl->CHints(C, { TEXT("A:CONTINUE") }); return; }
	// ---- the match: score, the pitch with everybody on it, what is being said
	const FPFClub& Op = N[MgOpp]; Fl->CWin(C, 48, 124, 1824, 150, FString(), false); Fl->CFlag(C, Me.Id, 90, 150, 144, 96, false); Fl->CFlag(C, Op.Id, 1686, 150, 144, 96, false); Fl->CTxV(C, Me.Name.ToUpper(), 260, 150, 96, 54, Wh, EPFAlign::Left, true, 460); Fl->CTxV(C, Op.Name.ToUpper(), 1660, 150, 96, 54, Wh, EPFAlign::Right, true, 460); Fl->CPx(C, FString::Printf(TEXT("%d - %d"), MgS[0], MgS[1]), 960, 142, 3.5f, EPFAlign::Center, true); Fl->CTxV(C, bMgEnd ? (MgPens[0] + MgPens[1] ? FString::Printf(TEXT("PENALTIES %d - %d"), MgPens[0], MgPens[1]) : FString(TEXT("FULL TIME"))) : FString::Printf(TEXT("%d'"), MgMin), 960, 212, 44, 36, Gd, EPFAlign::Center, true);
	const float Px = 48, Py = 292, Pw = 1140, Ph = 560; for (int32 k = 0; k < 12; ++k) Fl->DBox(C, Px + Pw * k / 12.f, Py, Pw / 12.f + 1, Ph, PFHex(k & 1 ? 0x2F8A3C : 0x35963F)); const FLinearColor Ln(1, 1, 1, 0.75f); auto Fr = [&](float X, float Y, float W, float H) { Fl->DBox(C, X, Y, W, 4, Ln); Fl->DBox(C, X, Y + H - 4, W, 4, Ln); Fl->DBox(C, X, Y, 4, H, Ln); Fl->DBox(C, X + W - 4, Y, 4, H, Ln); }; Fr(Px + 14, Py + 14, Pw - 28, Ph - 28); Fl->DBox(C, Px + Pw * 0.5f - 2, Py + 14, 4, Ph - 28, Ln); Fr(Px + 14, Py + 140, 170, Ph - 280); Fr(Px + Pw - 184, Py + 140, 170, Ph - 280); Fr(Px + Pw * 0.5f - 80, Py + Ph * 0.5f - 80, 160, 160);
	auto At = [&](float X, float Y) { return FVector2D(Px + Pw * 0.5f + X * (Pw * 0.5f - 26), Py + Ph * 0.5f + Y * (Ph * 0.5f - 30)); }; const FShape& Sh = Shape[Mg.Shape & 3]; const float Tm = Fl->Time;
	for (int32 s = 0; s < 2; ++s) { const FLinearColor Kc = PFKitCol(s ? (PFWorld::KitsClash(Me.Kits.Home, Op.Kits.Home) ? Op.Kits.Away : Op.Kits.Home).Shirt : Me.Kits.Home.Shirt); const int32 Ln4[4] = { 1, s ? 4 : Sh.D, s ? 4 : Sh.M, s ? 2 : Sh.F }; int32 q = 0; for (int32 r = 0; r < 4; ++r) for (int32 k = 0; k < Ln4[r]; ++k, ++q) { const float Dp = r == 0 ? -0.95f : -0.62f + r * 0.34f - 0.1f + (s ? -MgBx : MgBx) * (r ? 0.32f : 0.f) + (s ? 0.f : (Mg.Mind - 1) * 0.07f * (r > 0)), W = Ln4[r] == 1 ? 0.f : -0.78f + 1.56f * k / (Ln4[r] - 1); FVector2D P(Dp * (s ? -1.f : 1.f) + 0.02f * FMath::Sin(Tm * 1.3f + q * 2.1f + s), W * 0.85f + 0.16f * MgBy + 0.03f * FMath::Cos(Tm * 1.1f + q * 1.7f)); const FVector2D B(MgBx, MgBy); if (r && FVector2D::Distance(P, B) < 0.3f) P = FMath::Lerp(P, B, 0.45f); const FVector2D S = At(FMath::Clamp(float(P.X), -1.f, 1.f), FMath::Clamp(float(P.Y), -1.f, 1.f)); Fl->DBox(C, S.X - 14, S.Y + 11, 28, 6, FLinearColor(0, 0, 0, 0.35f)); Fl->DBox(C, S.X - 14, S.Y - 14, 28, 28, PFHex(0x050A1E)); Fl->DBox(C, S.X - 11, S.Y - 11, 22, 22, r ? Kc : PFHex(0xFFD23C)); } }
	{ const FVector2D S = At(MgBx, MgBy); Fl->DTex(C, TEXT("GameData/UI/c98/px/ball.png"), S.X - 13, S.Y - 13, 26, 26); } if (MgShow > 0.f && MgLog.Num()) { const float A = FMath::Clamp(MgShow * 2.f, 0.f, 1.f); Fl->DBox(C, Px, Py + 200, Pw, 150, PFHex(0x050A1E, 0.82f * A)); Fl->CPx(C, TEXT("GOAL!"), Px + Pw * 0.5f, Py + 222, 6.f, EPFAlign::Center, false, 0, A); }
	Fl->CWin(C, 1212, 292, 660, 560, TEXT("COMMENTARY"), false); for (int32 i = 0; i < FMath::Min(6, MgLog.Num()); ++i) { const FEvt& E = MgLog[i]; const float Y = 374 + i * 66; Fl->DBox(C, 1236, Y, 612, 60, E.Kind == 1 ? (E.Side ? PFHex(0x6A1F1A) : PFHex(0x1E5A2C)) : PFHex(0x0B1638)); Fl->CTxV(C, FString::Printf(TEXT("%d'"), E.Min), 1250, Y, 60, 28, Gd); Fl->CTxV(C, E.S, 1316, Y, 60, 26, E.Kind ? Wh : Gy, EPFAlign::Left, false, 522); }
	if (bMgEnd) { Button(C, TEXT("CONTINUE"), 560, 880, 800, 100, Sel, true, 52); } else { Button(C, bMgRun ? TEXT("PAUSE") : bMgHalf ? TEXT("SECOND HALF") : TEXT("PLAY ON"), 48, 880, 440, 90, 0); Button(C, FString(MindNm[Mg.Mind]), 508, 880, 440, 90, 1); Button(C, FString::Printf(TEXT("CHANGES (%d)"), MgSubs), 968, 880, 440, 90, 2); Button(C, FString::Printf(TEXT("SPEED x%d"), FMath::RoundToInt(MgSpeed)), 1428, 880, 444, 90, 3); }
	Fl->CTxV(C, FString::Printf(TEXT("SHOTS %d - %d     POSSESSION %d%%"), MgShots[0], MgShots[1], FMath::RoundToInt(MgPoss * 100.f)), 1542, 780, 40, 27, Gy, EPFAlign::Center); Fl->CHints(C, { TEXT("LR:MOVE"), TEXT("A:SELECT"), TEXT("B:PAUSE") });
}
