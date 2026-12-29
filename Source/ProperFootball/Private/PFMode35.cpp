// BONJOUR FOOTBALL 98 v0.35 - THE SEVEN GAME MODES, the match's side of them (owner, 28 Dec 2026: "still not having fun. maybe make these 7 game modes").
// The pitch, the men and the ball are the match's own; what differs is who gives the orders, how time runs, where it is seen from and what decides a shot.
// Everything here waits for Setup.Mode35: an ordinary match never comes in. The screens, the ladders and the saves are UPFModes (PFModes.cpp).
#include "PFMatch.h"
#include "PFView28.h"
#include "PFWorld.h"

namespace
{
	constexpr float HL = 52.5f, HW = 34.f;
	FVector2D N35(FVector2D V, FVector2D D = FVector2D(1, 0)) { const float L = V.Size(); return L > 1e-4f ? V / L : D; }
	FVector2D G2(const FVector& V) { return FVector2D(V.X, V.Y); }
	float Q01(float S) { return FMath::Clamp((S - 40.f) / 55.f, 0.f, 1.f); }
	const TCHAR* const OrbName[5] = { TEXT("SPEED!"), TEXT("POWER!"), TEXT("SPIRIT!"), TEXT("ICE!"), TEXT("GUTS!") };
}

FString FPFMatch::Man35(int32 I) const { return P.IsValidIndex(I) ? PFWorld::ShirtName(P[I].Setup.Name, P[I].Setup.Shirt).ToUpper() : FString(); }

int32 FPFMatch::ModeView35() const
{
	switch (Setup.Mode35) { case MD_Arcade: return PFView28::Arcade; case MD_Pro: return PFView28::Pro; case MD_Tac: return PFView28::Tactic; case MD_Score: case MD_Top: return PFView28::Draw; default: return 0; }
}

// how fast the match's time runs against its ordinary pace
float FPFMatch::ModeK35() const
{
	if (M35.Cut.Kind || M35.bAim || M35.bGuess) return 0.f;
	switch (Setup.Mode35)
	{
	case MD_Arcade: return 1.45f; case MD_Pro: return 1.18f; case MD_Score: return Phase != EPFPhase::Play ? 1.6f : Ball.Owner < 0 ? 2.05f : P.IsValidIndex(Ball.Owner) && P[Ball.Owner].Team != Setup.MouseTeam ? 1.75f : 1.5f; case MD_Top: return M35.ResT > 0.f ? 0.7f : 1.25f; case MD_Tsu: return 1.3f;
	case MD_Tac: return M35.bPlan ? 0.f : 1.25f; default: return 1.f;
	}
}

// a match of two or three minutes needs goals at both ends: whoever has the ball gets away from his man a little sooner, and shoots sooner
float FPFMatch::Tune35(int32 W, int32 Team) const
{
	static float V[4] = { -1.f, 0.f, 0.f, 0.f }; if (V[0] < 0.f) { V[0] = V[1] = V[2] = V[3] = 0.f; FParse::Value(FCommandLine::Get(), TEXT("pft0="), V[0]); FParse::Value(FCommandLine::Get(), TEXT("pft1="), V[1]); FParse::Value(FCommandLine::Get(), TEXT("pft2="), V[2]); FParse::Value(FCommandLine::Get(), TEXT("pft3="), V[3]); }
	const bool bMine = Team == Mine35(); static const float Run[8][2] = { { 0, 0 }, { 0.05f, 0.26f }, { 0.12f, 0.24f }, { 0, 0 }, { 0.24f, 0.22f }, { 0.08f, 0.12f }, { 0.12f, 0.18f }, { 0.04f, 0.24f } }, Sh[8][2] = { { 1, 1 }, { 1.f, 1.9f }, { 1.8f, 1.9f }, { 1, 1 }, { 1.5f, 1.8f }, { 1.2f, 1.2f }, { 1.5f, 1.9f }, { 1.f, 1.7f } };
	const int32 M = Setup.Mode35 & 7, S = bMine ? 0 : 1; const float O = V[W * 2 + S]; return O > 0.f ? O : W ? Sh[M][S] : Run[M][S];
}

void FPFMatch::ModeInit35()
{
	M35 = FMode35(); if (!Setup.Mode35) return;
	if (Is35(MD_Tac)) { KickoffTeam = FirstKickoffTeam = Mine35(); PlaceForKickoff(KickoffTeam); }
	if (Is35(MD_Pro)) SwitchHuman(ProIdx35());
	if (Is35(MD_Top))
	{
		// ten chances: how many of them are yours goes by how much better your eleven is
		const int32 Mn = Mine35(), D = TeamOverall(Mn) - TeamOverall(1 - Mn); const int32 Yours = FMath::Clamp(5 + FMath::RoundToInt(D / 5.f), 3, 8);
		TArray<int32> O; for (int32 i = 0; i < 10; ++i) O.Add(i < Yours ? Mn : 1 - Mn); for (int32 i = 9; i > 0; --i) O.Swap(i, Rng.Int(i + 1));
		if (O[0] != Mn) { const int32 K = O.Find(Mn); O.Swap(0, K); }   // the first is always yours
		M35.Order = O; M35.Mark.Init(0, 10); TopNext35();
	}
}

void FPFMatch::ModeCam35(FVector2D& Target) const
{
	if (Is35(MD_Pro) && P.IsValidIndex(Human) && Phase != EPFPhase::Goal && Phase != EPFPhase::FullTime)
	{
		// on your man, leaning a little to the ball; it never turns, so nobody gets dizzy
		const FPFPlayer& H = P[Human]; const FVector2D B = G2(Ball.Pos) - H.Pos; FVector2D L(FMath::Clamp(B.X * 0.30, -9., 9.), FMath::Clamp(B.Y * 0.30, -8., 8.));
		if (Ball.Owner == Human) L = FVector2D::ZeroVector; const FVector2D T = H.Pos + L + FVector2D(AttackDir(H.Team) * CamLead, 0.f); Target = Proj.ToAtlas(FVector(T.X, T.Y, 0));
	}
	else if (Is35(MD_Top) && Phase == EPFPhase::Play && M35.Seq >= 0)
	{
		const int32 Ad = AttackDir(M35.Atk); const FVector2D B = G2(Ball.Pos); const FVector2D T(FMath::Lerp(float(B.X), Ad * 46.f, M35.Atk == Mine35() ? 0.16f : 0.30f), B.Y * 0.8f); Target = Proj.ToAtlas(FVector(T.X, T.Y, 0));
	}
}

// ------------------------------------------------------------------------------------------------ the odds, the same ones the screen shows you
float FPFMatch::ShotOdds35(int32 Who, float Y, float Z) const
{
	if (!P.IsValidIndex(Who)) return 0.f; const FPFPlayer& S = P[Who]; const FVector2D G(GoalCentre(S.Team, true).X, Y); const float D = FVector2D::Distance(S.Pos, G);
	const FPFPlayer* K = nullptr; for (const FPFPlayer& Q : P) if (Q.bKeeper && Q.Team != S.Team) K = &Q;
	const float Sq = Q01(S.Setup.Stats.Shooting), Kq = K ? Q01(K->Setup.Stats.Keeping) : 0.f;
	// how far from him: the corners are worth going for, and easier to miss
	const float Off = K ? FMath::Clamp(FMath::Abs(Y - float(K->Pos.Y)) / 3.4f, 0.f, 1.f) : 1.f, High = FMath::Clamp(Z / 2.2f, 0.f, 1.f), Edge = FMath::Clamp((FMath::Abs(Y) - 2.9f) / 0.7f, 0.f, 1.f) + FMath::Clamp((Z - 1.9f) / 0.5f, 0.f, 1.f);
	float V = 0.44f + 0.40f * Off + 0.08f * High * Off - 0.24f * Edge * (1.1f - Sq) + 0.34f * (Sq - 0.45f) - 0.36f * (Kq - 0.45f) - 0.019f * FMath::Max(0.f, D - 9.f);
	const FVector2D U = N35(G - S.Pos); for (const FPFPlayer& E : P) if (E.Team != S.Team && !E.bKeeper && !E.bSentOff)
	{
		const FVector2D R = E.Pos - S.Pos; const float A = FVector2D::DotProduct(R, U), C = FMath::Abs(FVector2D::CrossProduct(U, R));
		if (R.Size() < 1.8f) V -= 0.07f; if (A > 0.6f && A < D - 2.f && C < 0.8f) V -= 0.13f;
	}
	if (M35.Fire == S.Team || M35.Power[S.Team & 1] > 0.f) V += 0.15f;
	return FMath::Clamp(V, 0.04f, 0.95f);
}

float FPFMatch::PassOdds35(int32 From, FVector2D At, int32 To) const
{
	if (!P.IsValidIndex(From)) return 0.f; const float D = FVector2D::Distance(P[From].Pos, At), Pq = Q01(P[From].Setup.Stats.Passing), Risk = Loft33(From, At, To) ? 0.22f : LaneRisk29(From, At, To);
	return FMath::Clamp(0.98f - 0.70f * Risk - 0.0055f * FMath::Max(0.f, D - 8.f) + 0.22f * (Pq - 0.5f), 0.08f, 0.99f);
}

// a shot leaves the foot: whether it goes in was the odds' to say, the ball flies as it must for that
void FPFMatch::Shot35(FPFPlayer& Pl)
{
	const bool bMouse = Setup.MouseTeam >= 0; if (Is35(MD_Arcade) || Is35(MD_Pro) || (Is35(MD_Tsu) && !Setup.bWatchOnly))
	{
		// played on the pad: the match's own shot; on fire, or with POWER in him, the keeper has less to say
		if ((Is35(MD_Arcade) || Is35(MD_Tsu)) && !Ball.bBeatsKeeper && Rng.Unit() < (M35.Fire == Pl.Team || M35.Power[Pl.Team] > 0.f ? 0.6f : Pl.Index == Human ? 0.16f : Pl.Team != Mine35() ? 0.30f : 0.f)) { Ball.bBeatsKeeper = true; Ball.bSaved = false; }
		if (Is35(MD_Pro) && Pl.Index != Human && !Ball.bBeatsKeeper && Rng.Unit() < (Pl.Team == Mine35() ? 0.15f : 0.30f)) { Ball.bBeatsKeeper = true; Ball.bSaved = false; }
		return;
	}
	if (!bMouse || (Phase == EPFPhase::Restart && Restart == EPFRestart::Penalty && false)) return;
	const FVector2D Gc = GoalCentre(Pl.Team, true); const FPFPlayer* K = nullptr; for (const FPFPlayer& Q : P) if (Q.bKeeper && Q.Team != Pl.Team) K = &Q; if (!K) return;
	const bool bMine = Pl.Team == Setup.MouseTeam; float Y = FMath::Clamp(float(Pl.KickAim.Y), -3.3f, 3.3f), Z = Rng.Range(0.3f, 1.9f), Odds;
	if (M35.bShotSet && M35.ShotBy == Pl.Index) { Y = M35.ShotY; Z = M35.ShotZ; } M35.bShotSet = false; M35.ShotBy = -1;
	if (!bMine) { static const float Zy[3] = { -2.7f, 0.f, 2.7f }; if (Is35(MD_Top)) Y = Zy[M35.Zone] + Rng.Range(-0.4f, 0.4f); else Y = Rng.Range(-3.2f, 3.2f); }
	Odds = ShotOdds35(Pl.Index, Y, Z); if (!bMine) { Odds *= 0.85f; if (M35.bGuessed) Odds = M35.Guess == M35.Zone ? Odds * 0.22f : FMath::Min(0.95f, Odds * 1.25f); } M35.bGuessed = false; M35.ShotP = Odds;
	const float Sq = Q01(Pl.Setup.Stats.Shooting), R = Rng.Unit(), Sp = 23.f + 9.f * Sq; const bool bIn = R < Odds, bWide = !bIn && Rng.Unit() < 0.34f; Ball.bBeatsKeeper = bIn; Ball.bSaved = !bIn && !bWide;
	if (bWide) { if (Rng.Unit() < 0.4f) Z = Rng.Range(2.8f, 3.8f); else Y = (Y >= 0.f ? 1.f : -1.f) * Rng.Range(4.2f, 5.4f); }
	else if (!bIn) { const float Rc = FMath::Clamp(K->A.KeeperReach * 0.72f, 1.2f, 2.8f); Y = FMath::Clamp(Y, float(K->Pos.Y) - Rc, float(K->Pos.Y) + Rc); Z = FMath::Min(Z, 1.7f); }
	const FVector2D To(Gc.X + AttackDir(Pl.Team) * 0.4f, Y), V = To - G2(Ball.Pos); const float D = V.Size(), T = FMath::Max(0.12f, D / Sp); const FVector2D Vh = V / T * (1.f + 0.0035f * D);
	Ball.Vel = FVector(Vh.X, Vh.Y, (FMath::Max(0.15f, Z) - Ball.Pos.Z + 0.5f * 9.81f * T * T) / T); Ball.Curl = 0.f; Ball.Guide = -1; if (Dr34.BendBy == Pl.Index) Dr34.Bend = FMath::Clamp(Dr34.Bend, -0.10f * D, 0.10f * D);
	for (FPFPlayer& E : P) if (E.Index != Pl.Index && !E.bKeeper) E.NoTouch = FMath::Max(E.NoTouch, bIn || bWide ? T + 0.1f : 0.f);   // nobody turns up in the way of what has been decided
	HitStop = 0.05f; ShakeT = 0.f; ShakeAmp = 5.f;
}

// tactical: the ball gets there, or one of theirs has read it
void FPFMatch::Pass35(FPFPlayer& Pl)
{
	int32 Rl = M35.PassRoll; M35.PassRoll = 0; const bool bDraw = Is35(MD_Score) || Is35(MD_Top); if (bDraw && Pl.KickTarget >= 0) { const float Rk = Pl.PendingKick == EPFKick::Lob ? 0.15f : LaneRisk29(Pl.Index, Pl.KickAim, Pl.KickTarget); Rl = Rng.Unit() < FMath::Clamp(1.03f - 0.6f * Rk - 0.004f * FMath::Max(0.f, float(FVector2D::Distance(Pl.Pos, Pl.KickAim)) - 20.f), 0.2f, 1.f) ? 1 : 0; }   // drawn well, it gets there
	if ((!Is35(MD_Tac) && !bDraw) || !Rl || Pl.Team != Setup.MouseTeam || Ball.Owner >= 0) return;
	const FVector2D Vb = G2(Ball.Vel), From = G2(Ball.Pos), U = N35(Vb); const float Sp = Vb.Size(); if (Sp < 2.f) return; const float D = FVector2D::Distance(From, Pl.KickAim), T = D / Sp * 1.3f;
	if (Rl == 1) { for (FPFPlayer& E : P) if (E.Team != Pl.Team) E.NoTouch = FMath::Max(E.NoTouch, T + 0.15f); return; }
	int32 I = -1; float Bs = 1e9f; for (const FPFPlayer& E : P) if (E.Team != Pl.Team && !E.bKeeper && !E.bSentOff) { const FVector2D R = E.Pos - From; const float A = FMath::Clamp(float(FVector2D::DotProduct(R, U)), 2.f, FMath::Max(3.f, D)), C = FVector2D::Distance(E.Pos, From + U * A); if (C < Bs) { Bs = C; I = E.Index; } }
	if (I < 0) return; for (FPFPlayer& Q : P) if (Q.Team == Pl.Team) Q.NoTouch = FMath::Max(Q.NoTouch, 0.9f); const FVector2D W = N35(P[I].Pos + P[I].Vel * 0.3f - From, U) * FMath::Max(Sp, 11.f); Ball.Vel = FVector(W.X, W.Y, FMath::Min(1.5, Ball.Vel.Z)); Ball.Guide = -1; Ball.Curl = 0.f;
}

// ------------------------------------------------------------------------------------------------ every step of open play
bool FPFMatch::ModeEnd35()
{
	if (OneHalf35()) MatchClock = FMath::Min(90.f, HalfT / FMath::Max(1.f, Setup.HalfSeconds) * 90.f);
	if (!Quick35() || Is35(MD_Top)) return false;
	if (HalfT < Setup.HalfSeconds) return false; const bool bAir = Ball.Owner < 0 && FMath::Abs(Ball.Pos.X) > 34.f && Ball.Vel.Size() > 6.f; if (bAir) return false;
	if (Score[0] == Score[1] && HalfT < Setup.HalfSeconds * 1.8f) { if (!M35.bGolden) { M35.bGolden = true; SetBanner(TEXT("NEXT GOAL WINS!"), 2.5f); Sfx.Add(TEXT("whistle_short")); } return false; }
	BlowHalf(); return true;
}

void FPFMatch::ModeStep35(float Dt)
{
	if (Is35(MD_Pro)) ProStep35();
	if (P.IsValidIndex(Ball.Owner) && !P[Ball.Owner].bKeeper && Phase == EPFPhase::Play) { FPFPlayer& C = P[Ball.Owner]; if (C.Vel.X * AttackDir(C.Team) > 1.5f) { const FVector2D D = C.Vel * (Dt * Tune35(0, C.Team)); C.Pos += D; Ball.Pos.X += D.X; Ball.Pos.Y += D.Y; } }
	const int32 Ow = Ball.Owner; if (Ow >= 0 && Ow != M35.LastOwn)
	{
		if (P.IsValidIndex(M35.LastOwn) && M35.LastOwn != Ow) { const bool bSame = P[M35.LastOwn].Team == P[Ow].Team; if (Is35(MD_Tsu)) { float& S = M35.Spirit[P[Ow].Team]; S = FMath::Min(100.f, S + (bSame ? 5.f : 10.f)); } }
		M35.PrevOwn = M35.LastOwn; M35.LastOwn = Ow;
	}
	if (Is35(MD_Arcade) || Is35(MD_Tsu))
	{
		for (FPFPlayer& Q : P) if (!Q.bKeeper && (M35.Fire == Q.Team || M35.Haste[Q.Team] > 0.f)) { Q.BoostMul = 1.f; Q.Pos += Q.Vel * (Dt * 0.18f); }
		if (Is35(MD_Tsu)) for (FPFPlayer& Q : P) if (M35.Ice[Q.Team] > 0.f && !Q.bKeeper) Q.Vel *= FMath::Exp(-Dt * 1.6f);
	}
}

// ------------------------------------------------------------------------------------------------ once a frame, in real time
void FPFMatch::ModeFrame35(float Dt)
{
	if (!Setup.Mode35 || P.Num() < 22) return;
	M35.Real += Dt; M35.CallT = FMath::Max(0.f, M35.CallT - Dt); M35.SayT = FMath::Max(0.f, M35.SayT - Dt);
	// the score match's clock is the one on the wall: thinking costs time
	if (Is35(MD_Score) && Phase == EPFPhase::Play)
	{
		// one of yours has it: four of the others break past the ball, a lane each, so there is always something to draw to
		const int32 Who = Ball.Owner, Tm = Setup.MouseTeam; if (Who >= 0 && P[Who].Team == Tm && Who != M35.RunBy)
		{
			const int32 Ad = AttackDir(Tm); const float X0 = P[Who].Pos.X * Ad; static const float Dx[4] = { 15.f, 20.f, 12.f, 17.f }, Yl[4] = { -21.f, -7.f, 8.f, 21.f }; bool bUsed[22] = {};
			for (int32 k = 0; k < 4; ++k)
			{
				const FVector2D To(FMath::Min(X0 + Dx[(k + M35.Run) & 3], 43.f) * Ad, Yl[k] + Rng.Range(-3.f, 3.f)); int32 B = -1; float Bs = 1e9f; for (const FPFPlayer& Q : P) if (Q.Team == Tm && !Q.bKeeper && Q.Index != Who && !bUsed[Q.Index] && Q.Setup.Role != EPFRole::DEF) { const float D = FVector2D::Distance(Q.Pos, To); if (D < Bs) { Bs = D; B = Q.Index; } }
				if (B >= 0) { bUsed[B] = true; Ms28.RunAt[B] = To; Ms28.RunT[B] = 3.2f; Ms28.Mark[B] = -1; }
			}
			++M35.Run;
		}
		M35.RunBy = Who >= 0 ? Who : M35.RunBy;
	}
	if (Is35(MD_Score) && Phase == EPFPhase::Play) HalfT += Dt * FMath::Max(0.f, 1.f - ModeK35() * Dr34.K);
	if ((Is35(MD_Arcade) || Is35(MD_Tsu)) && !Setup.bWatchOnly && Phase == EPFPhase::Play && P.IsValidIndex(Human))
	{
		// without the ball you are the man who can do something about it
		M35.SwT -= Dt; const int32 T = P[Human].Team; if (M35.SwT <= 0.f && Ball.Owner >= 0 && P[Ball.Owner].Team != T && P[Human].Act == EPFAct::None)
		{ const int32 N = NearestToBall(T, true); if (N >= 0 && N != Human && FVector2D::Distance(P[Human].Pos, G2(Ball.Pos)) > FVector2D::Distance(P[N].Pos, G2(Ball.Pos)) + 3.5f) { SwitchHuman(N); M35.SwT = 0.6f; } }
	}
	if (Is35(MD_Arcade))
	{
		M35.FireT = FMath::Max(0.f, M35.FireT - Dt); if (M35.FireT <= 0.f) M35.Fire = -1;
		if (Phase == EPFPhase::Goal && !M35.bOver) { M35.bOver = true; if (M35.RunBy == GoalTeam) ++M35.Run; else { M35.RunBy = GoalTeam; M35.Run = 1; M35.Fire = -1; } if (M35.Run >= 2) { M35.Fire = GoalTeam; M35.FireT = 26.f; Say35(FString::Printf(TEXT("%s ARE ON FIRE!"), *(GoalTeam == 0 ? Setup.Home.Name : Setup.Away.Name).ToUpper()), 3.f); } }
		if (Phase != EPFPhase::Goal) M35.bOver = false;
	}
	if (Is35(MD_Pro))
	{
		if (Phase == EPFPhase::Goal && !M35.bOver) { M35.bOver = true; const int32 Me = ProIdx35(); if (Me >= 0 && GoalTeam == P[Me].Team) { if (GoalScorer == Me) { ++M35.MyGoals; M35.Rating = FMath::Min(10.f, M35.Rating + 1.2f); } else if (M35.AssistBy >= 0 && M35.AssistBy == GoalScorer) { ++M35.MyAssists; M35.Rating = FMath::Min(10.f, M35.Rating + 0.8f); Say35(TEXT("YOUR ASSIST!"), 2.5f); } } M35.AssistBy = -1; }
		if (Phase != EPFPhase::Goal) M35.bOver = false;
	}
	if (Is35(MD_Top)) TopFrame35(Dt); else if (Is35(MD_Tac)) TacFrame35(Dt); else if (Is35(MD_Tsu)) TsuFrame35(Dt);
}

// ------------------------------------------------------------------------------------------------ 5. TOP GOAL
// a chance set out on the pitch: metres from their goal line and from the middle; the first is the man on the ball
void FPFMatch::Stage35(int32 Atk, int32 Kind)
{
	struct FC { int32 Na, Nd; float A[6][2], D[6][2]; };
	static const FC L[8] = {
		{ 3, 2, { {34,0},{30,-14},{30,14} }, { {24,-3},{24,5} } },
		{ 4, 4, { {20,26},{10,-3},{11,6},{21,8} }, { {17,22},{8,-1},{9,4},{15,10} } },
		{ 5, 4, { {25,-6},{18,8},{14,-12},{27,12},{12,2} }, { {18,-4},{13,4},{13,-9},{20,10} } },
		{ 4, 3, { {38,4},{28,-8},{27,11},{36,-14} }, { {25,-4},{25,4},{33,3} } },
		{ 4, 4, { {9,18},{14,2},{20,-4},{7,-6} }, { {8,13},{9,1},{7,-3},{16,0} } },
		{ 2, 1, { {29,8},{25,-10} }, { {34,5} } },
		{ 5, 5, { {30,2},{20,-10},{19,11},{12,-3},{31,-14} }, { {24,0},{15,-8},{15,8},{10,-1},{10,3} } },
		{ 4, 3, { {24,-24},{12,5},{17,-6},{28,2} }, { {20,-20},{10,3},{13,-5} } } };
	const FC& C = L[((Kind % 8) + 8) % 8]; const int32 Ad = AttackDir(Atk); const float Fl = Rng.Unit() < 0.5f ? 1.f : -1.f;
	Ball = FPFBall(); bKeeperHands = false; HoldT = 0.f; OffsideMask = 0; Wall.Reset(); ReplayN = 0; ReplayIdx = -1; GoalT = -1.f; FadeA = 0.f; PenShotT = -1.f; Ms28 = FMouse28(); Dr34 = FDraw34(); M35.bAim = M35.bShotSet = M35.bGuess = M35.bGuessed = false; M35.PassRoll = 0;
	TArray<int32> S[2]; for (int32 t = 0; t < 2; ++t) { for (const FPFPlayer& Q : P) if (Q.Team == t && !Q.bKeeper) S[t].Add(Q.Index); const bool bA = t == Atk; S[t].Sort([&](int32 A, int32 B) { return bA ? P[A].Setup.Slot.X > P[B].Setup.Slot.X : P[A].Setup.Slot.X < P[B].Setup.Slot.X; }); }
	// your best finisher is not always the one who starts it
	const int32 Rot = Rng.Int(3); if (S[Atk].Num() > 5) S[Atk].Swap(0, Rot + 1);
	for (int32 t = 0; t < 2; ++t)
	{
		const bool bA = t == Atk; const int32 N = bA ? C.Na : C.Nd; int32 k = 0;
		for (const int32 I : S[t])
		{
			FPFPlayer& Q = P[I]; float X, Y; if (k < N) { X = bA ? C.A[k][0] : C.D[k][0]; Y = (bA ? C.A[k][1] : C.D[k][1]) + (k ? Rng.Range(-1.5f, 1.5f) : 0.f); } else { X = (bA ? 52.f : 47.f) + 4.f * (k - N); Y = -24.f + 48.f * FMath::Frac(k * 0.37f); }
			Q.Pos = FVector2D(Ad * (HL - X), Fl * Y); Q.Vel = FVector2D::ZeroVector; Q.Facing = bA ? N35(FVector2D(Ad * HL, 0) - Q.Pos) : FVector2D(-Ad, 0); Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0.f; Q.bSettled = false; Q.Strike = 0; Q.AtkRun = 0; Q.AtkRunT = Q.RunT = Q.BoostT = 0.f; Q.FooledT = Q.FeintT = 0.f; Q.AIDir = FVector2D::ZeroVector; ++k;
		}
		for (FPFPlayer& Q : P) if (Q.Team == t && Q.bKeeper) { Q.Pos = FVector2D((bA ? -Ad : Ad) * (HL - 1.4f), 0.f); Q.Vel = FVector2D::ZeroVector; Q.Facing = FVector2D(bA ? Ad : -Ad, 0); Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0.f; Q.ReactWait = 0.f; }
	}
	const FPFPlayer& B = P[S[Atk][0]]; Ball.Owner = B.Index; Ball.LastTouch = B.Index; Ball.LastTeam = Atk; Ball.Pos = FVector(B.Pos.X + B.Facing.X * 0.5f, B.Pos.Y + B.Facing.Y * 0.5f, 0.11f); Phase = EPFPhase::Play; PhaseT = 0.f; Restart = EPFRestart::FreeKick; RestartTaker = -1; RestartTeam = Atk; SmWas.Reset(); bSmHave = false;
	CamCenter = Proj.ToAtlas(FVector(Ball.Pos.X, Ball.Pos.Y, 0.f)); CamFocusS = CamCenter; CamVel = FVector2D::ZeroVector; Accum = 0.f;
}

void FPFMatch::TopNext35()
{
	++M35.Seq; M35.Res = 0; M35.ResT = M35.SeqT = M35.LostT = 0.f; if (M35.Seq >= M35.Order.Num()) { M35.Seq = M35.Order.Num(); return; }
	M35.Atk = M35.Order[M35.Seq]; const int32 D = TeamOverall(M35.Atk) - TeamOverall(1 - M35.Atk);
	// the better side gets the better chances: fewer men in the way
	static const int32 Good[4] = { 0, 5, 3, 7 }, Hard[4] = { 1, 2, 4, 6 }; M35.Kind = Rng.Unit() < FMath::Clamp(0.5f + D * 0.03f, 0.15f, 0.9f) ? Good[Rng.Int(4)] : Hard[Rng.Int(4)];
	Stage35(M35.Atk, M35.Kind); MatchClock = 90.f * M35.Seq / 10.f + Rng.Range(1.f, 8.f); HalfT = MatchClock / 90.f * Setup.HalfSeconds; Say35(M35.Atk == Mine35() ? TEXT("YOUR CHANCE!") : TEXT("DEFEND!"), 1.6f); Sfx.Add(TEXT("whistle_short"));
}

void FPFMatch::TopFrame35(float Dt)
{
	if (Phase == EPFPhase::FullTime || M35.Seq >= 10) return; const int32 Mn = Mine35();
	if (M35.bGuess) { M35.GuessT -= Dt; if (M35.GuessT <= 0.f) { M35.bGuess = false; M35.bGuessed = M35.Guess >= 0; } return; }
	if (M35.bAim) return;
	auto End = [&](int32 R) { if (M35.Res) return; M35.Res = R; M35.ResT = R == 1 ? 2.6f : 1.5f; M35.Mark[M35.Seq] = R; if (R != 1) Say35(R == 2 ? TEXT("SAVED!") : R == 3 ? TEXT("OFF TARGET!") : M35.Atk == Mn ? TEXT("LOST IT!") : TEXT("WON BACK!"), 1.5f); };
	if (M35.Res)
	{
		M35.ResT -= Dt; if (M35.ResT > 0.f) return;
		if (M35.Seq + 1 >= M35.Order.Num())
		{
			if (Score[0] == Score[1] && M35.Order.Num() < 14) { M35.Order.Add(M35.Order.Num() & 1 ? 1 - Mn : Mn); M35.Order.Add(M35.Order.Num() & 1 ? 1 - Mn : Mn); M35.Mark.SetNumZeroed(M35.Order.Num()); }   // level: one more each
			else { M35.Seq = M35.Order.Num(); GoalT = -1.f; ReplayIdx = -1; FadeA = 0.f; Phase = EPFPhase::Play; Half = 2; BlowHalf(); return; }
		}
		TopNext35(); return;
	}
	M35.SeqT += Dt * Dr34.K;
	if (Phase == EPFPhase::Goal) { End(1); return; }
	if (Phase == EPFPhase::Out || Phase == EPFPhase::Restart) { End(Ball.LastKind == 18 ? 2 : 3); return; }
	if (Ball.Owner >= 0 && P[Ball.Owner].Team != M35.Atk) { M35.LostT += Dt; if (M35.LostT > 0.35f) { End(P[Ball.Owner].bKeeper && (Ball.LastKind == int32(EPFKick::Shot) || Ball.LastKind == 18 || LastShotTeam == M35.Atk) ? 2 : 4); return; } } else M35.LostT = 0.f;
	if (M35.Atk != Mn && P.IsValidIndex(Ball.Owner))
	{
		FPFPlayer& C = P[Ball.Owner]; const float D = FVector2D::Distance(C.Pos, GoalCentre(C.Team, true));
		if (!C.bKeeper && C.Act == EPFAct::None && M35.SeqT > 5.5f && D < 30.f) { StartClip(C, TEXT("shot"), EPFKick::Shot); C.KickAim = GoalCentre(C.Team, true); C.KickPower = 0.8f; C.KickTarget = -1; }
		// he draws back his foot: which way do you send your keeper?
		if (C.PendingKick == EPFKick::Shot && !C.bEventFired && !M35.bGuessed && M35.Guess != -2) { M35.bGuess = true; M35.GuessT = 2.6f; M35.Guess = -2; M35.Zone = Rng.Int(3); M35.bGuessed = false; }
	}
	else if (Ball.Owner < 0 && M35.Guess == -2 && !M35.bGuessed) M35.Guess = -1;
	if (M35.SeqT > 16.f) End(4);
}

// ------------------------------------------------------------------------------------------------ 6. TACTICAL
// who would have the ball after what has been planned so far
int32 FPFMatch::TacFrom35() const
{
	if (M35.Plan.Num()) { const FStep35& S = M35.Plan.Last(); return S.Kind == 3 ? -1 : S.Kind == 5 ? S.From : S.To; }
	return P.IsValidIndex(Ball.Owner) && P[Ball.Owner].Team == Mine35() ? Ball.Owner : -1;
}

void FPFMatch::TacGo35()
{
	if (!M35.bPlan) return; M35.bPlan = false; M35.ExT = M35.StepT = 0.f; M35.bIssued = false; ++M35.Turn; M35.NStep = M35.Plan.Num(); Sfx.Add(TEXT("whistle_short"));
}

bool FPFMatch::TacHold35(FPFPlayer& Pl)
{
	if (Pl.bKeeper) { Pl.Wish = FVector2D::ZeroVector; return true; } FVector2D W(AttackDir(Pl.Team), 0.f); for (const FPFPlayer& E : P) if (E.Team != Pl.Team && !E.bSentOff) { const FVector2D A = Pl.Pos - E.Pos; const float D = A.Size(); if (D < 4.f) W += N35(A) * (4.f - D) * 0.6f; }
	Pl.Wish = N35(W) * 0.3f; Pl.bSprint = false; return true;
}

void FPFMatch::TacFrame35(float Dt)
{
	const int32 Mn = Mine35(); if (Phase == EPFPhase::Goal) { M35.bPlan = false; M35.Plan.Reset(); M35.ExT = 0.f; return; }
	if (Phase == EPFPhase::Restart || Phase == EPFPhase::Out || Phase == EPFPhase::PreKick) { M35.Plan.Reset(); M35.bPlan = false; M35.ExT = 0.f; Ms28.Kind = 0; return; }   // dead balls play themselves
	if (Phase != EPFPhase::Play || M35.bPlan) return;
	FMouse28& O = Ms28; for (float& T : O.RunT) T = FMath::Max(0.f, T - Dt); O.HuntT = FMath::Max(0.f, O.HuntT - Dt); O.IdleT = 99.f; M35.ExT += Dt; M35.StepT += Dt;
	const int32 Ow = Ball.Owner; const bool bMine = Ow >= 0 && P[Ow].Team == Mn, bTheirs = Ow >= 0 && !bMine; bool bEnd = false;
	if (M35.Plan.Num())
	{
		FStep35& S = M35.Plan[0];
		if (!M35.bIssued)
		{
			if (Ow == S.From && P[Ow].Act == EPFAct::None)
			{
				M35.bIssued = true; M35.StepT = 0.f; O.Drib = -1; O.RunT[S.From] = 0.f;
				if (S.Kind == 5) { O.Drib = S.From; O.RunAt[S.From] = S.At; O.RunT[S.From] = 3.f; O.Mark[S.From] = -1; }
				else { if (S.Kind == 1 && P.IsValidIndex(S.To)) S.At = P[S.To].Pos; O.Kind = S.Kind; O.From = S.From; O.To = S.Kind == 1 ? S.To : -1; O.At = S.At; O.Age = 0.f; O.bAim = S.Kind == 3;
					if (S.Kind == 3) { M35.bShotSet = true; M35.ShotBy = S.From; M35.ShotY = S.At.Y; M35.ShotZ = S.Z; } else { S.P = PassOdds35(S.From, S.At, S.To); M35.PassRoll = Rng.Unit() < S.P ? 1 : 2; if (S.Kind == 2 && P.IsValidIndex(S.To)) { O.RunAt[S.To] = S.At; O.RunT[S.To] = 5.f; } } }
				Say35(S.Kind == 5 ? Man35(S.From) + TEXT(" GOES") : S.Kind == 3 ? Man35(S.From) + TEXT(" SHOOTS!") : Man35(S.From) + TEXT(" TO ") + Man35(S.To));
			}
			else if (M35.StepT > 2.8f || (bMine && Ow != S.From && M35.StepT > 0.5f)) bEnd = true;
		}
		else if (S.Kind == 5) { if (FVector2D::Distance(P[S.From].Pos, S.At) < 1.5f || M35.StepT > 3.f) { M35.Plan.RemoveAt(0); M35.bIssued = false; M35.StepT = 0.f; } }
		else if (O.Kind == 0 && Ow != S.From && Ball.LastTouch == S.From) { M35.Plan.RemoveAt(0); M35.bIssued = false; M35.StepT = 0.f; }
		else if (M35.StepT > 2.5f) bEnd = true;
	}
	else if (M35.ExT > (M35.NStep ? 1.f : 2.6f) && (M35.StepT > 0.4f) && Ow >= 0 && P[Ow].Act == EPFAct::None) bEnd = true;
	if (bTheirs && M35.NStep && M35.ExT > 0.4f) bEnd = true; if (M35.ExT > 7.f && Ow >= 0) bEnd = true;
	if (M35.ExT < 0.05f && M35.Turn == 0 && Ow >= 0) bEnd = true;
	if (bEnd && Ow >= 0) { M35.Plan.Reset(); M35.bIssued = false; M35.bPlan = true; M35.PassRoll = 0; O.Kind = 0; O.Drib = -1; O.Hunt = -1; O.HuntT = 0.f; for (float& T : O.RunT) T = 0.f; }
}

// ------------------------------------------------------------------------------------------------ 7. SUPER STRIKERS
bool FPFMatch::TsuShot35(int32 Who)
{
	if (!P.IsValidIndex(Who) || M35.Cut.Kind || Phase != EPFPhase::Play || Ball.Owner != Who || P[Who].bKeeper) return false; FPFPlayer& S = P[Who]; float& Sp = M35.Spirit[S.Team]; const float D = FVector2D::Distance(S.Pos, GoalCentre(S.Team, true));
	if (Sp < 50.f || D > 45.f) { if (Who == Human) Say35(Sp < 50.f ? TEXT("NOT ENOUGH SPIRIT") : TEXT("GET CLOSER"), 1.f); return false; }
	FCut35 C; C.Kind = 1; C.By = Who; for (const FPFPlayer& Q : P) if (Q.bKeeper && Q.Team != S.Team) C.Kp = Q.Index; if (C.Kp < 0) return false;
	C.Move = (S.Setup.Number * 3 + S.Index) % 8; C.Save = P[C.Kp].Setup.Number % 5; C.bMine = P.IsValidIndex(Human) && S.Team == P[Human].Team; const float Use = FMath::Min(Sp, 100.f); Sp -= Use;
	C.Pow = 20.f + 0.42f * S.Setup.Stats.Shooting + 0.28f * (Use - 50.f) - 0.35f * FMath::Max(0.f, D - 16.f) + (M35.Power[S.Team] > 0.f ? 14.f : 0.f) + Rng.Range(-5.f, 5.f); C.G0 = M35.Guts[1 - S.Team]; M35.Cut = C; Sfx.Add(TEXT("crowd_goal")); return true;
}

bool FPFMatch::TsuDribble35(int32 Who)
{
	if (!P.IsValidIndex(Who) || Ball.Owner != Who || Phase != EPFPhase::Play) return false; FPFPlayer& S = P[Who]; float& Sp = M35.Spirit[S.Team]; if (Sp < 18.f || M35.SupT > 0.f) return false; int32 N = 0;
	for (FPFPlayer& E : P) if (E.Team != S.Team && !E.bKeeper && FVector2D::Distance(E.Pos, S.Pos) < 6.f) { StartClip(E, TEXT("fall")); E.Act = EPFAct::Fall; E.ActT = 0.f; E.ActLen = 1.5f; E.Vel = N35(E.Pos - S.Pos) * 7.f; E.NoTouch = 1.6f; ++N; SpawnDust(E.Pos, E.Vel, 8, 3.f); }
	Sp -= 18.f; M35.SupT = 1.2f; M35.Haste[S.Team] = FMath::Max(M35.Haste[S.Team], 1.4f); static const TCHAR* Nm[4] = { TEXT("WHIRLWIND DRIBBLE!"), TEXT("SHADOW STEP!"), TEXT("THUNDER RUN!"), TEXT("COMET DASH!") }; Say35(Nm[S.Setup.Number % 4], 1.4f); HitStop = 0.12f; ShakeT = 0.f; ShakeAmp = 8.f; Sfx.Add(TEXT("crowd_ooh")); return true;
}

bool FPFMatch::TsuTackle35(int32 Who)
{
	if (!P.IsValidIndex(Who) || Phase != EPFPhase::Play || !P.IsValidIndex(Ball.Owner) || P[Ball.Owner].bKeeper) return false; FPFPlayer& S = P[Who]; FPFPlayer& C = P[Ball.Owner]; float& Sp = M35.Spirit[S.Team];
	if (C.Team == S.Team || Sp < 15.f || M35.SupT > 0.f || FVector2D::Distance(C.Pos, S.Pos) > 7.f) return false; Sp -= 15.f; M35.SupT = 1.2f; const FVector2D U = N35(C.Pos - S.Pos);
	StartClip(C, TEXT("fall")); C.Act = EPFAct::Fall; C.ActT = 0.f; C.ActLen = 1.6f; C.Vel = U * 8.f; C.NoTouch = 1.8f; S.Pos = C.Pos - U * 0.6f; S.Vel = U * 3.f; Ball.Owner = Who; Ball.LastTouch = Who; Ball.LastTeam = S.Team; Ball.Vel = FVector::ZeroVector; Ball.LastKind = 0; if (S.Team == P[FMath::Max(0, Human)].Team) SwitchHuman(Who);
	Say35(S.Setup.Number & 1 ? TEXT("EARTHQUAKE TACKLE!") : TEXT("RAZOR SLIDE!"), 1.4f); SpawnDust(C.Pos, U, 16, 5.f); HitStop = 0.14f; ShakeT = 0.f; ShakeAmp = 10.f; return true;
}

// the cut scene runs in real time while the match stands still: 0 he winds up, 1.5 it flies, 2.9 the keeper, 4.3 what came of it
void FPFMatch::TsuCut35(float Dt)
{
	FCut35& C = M35.Cut; const float Was = C.T; C.T += Dt;
	if (Was < 1.5f && C.T >= 1.5f) { Sfx.Add(TEXT("kick_shot")); ShakeT = 0.f; ShakeAmp = 16.f; }
	if (Was < 4.2f && C.T >= 4.2f)
	{
		const int32 Tm = P[C.By].Team; const float Me = FMath::Min(20.f, C.Mash * 1.3f), Pw = C.Pow + (C.bMine ? Me : 0.f), Kq = Q01(P[C.Kp].Setup.Stats.Keeping); float G = C.G0 + 14.f * Kq + (C.bMine ? 0.f : Me);
		G -= Pw; C.bGoal = G <= 0.f || Rng.Unit() < FMath::Clamp(0.12f + (Pw - 45.f) * 0.006f + (50.f - G) * 0.006f, 0.05f, 0.7f); C.G1 = FMath::Clamp(G, 0.f, 100.f); M35.Guts[1 - Tm] = C.bGoal ? 100.f : C.G1; Sfx.Add(C.bGoal ? TEXT("net") : TEXT("crowd_ooh")); ShakeT = 0.f; ShakeAmp = 14.f;
	}
	if (C.T < 6.f) return;
	FPFPlayer& S = P[C.By]; FPFPlayer& K = P[C.Kp]; const int32 Ad = AttackDir(S.Team); const bool bG = C.bGoal; S.Act = EPFAct::None; S.PendingKick = EPFKick::None; ++Shots[S.Team]; LastShotTeam = S.Team; Ball.Owner = -1; Ball.LastTouch = S.Index; Ball.LastTeam = S.Team; Ball.LastKind = int32(EPFKick::Shot); Ball.Curl = 0.f; Ball.Guide = -1; ++KickN;
	if (bG) { Ball.Pos = FVector(Ad * (HL - 5.f), 0.8f, 0.9f); Ball.Vel = FVector(Ad * 30.f, 1.5f, 1.f); Ball.bBeatsKeeper = true; K.Pos = FVector2D(Ad * (HL - 1.2f), -0.4f); K.Act = EPFAct::Fall; K.Clip = TEXT("fall"); K.ActT = 0.f; K.ActLen = 2.f; K.NoTouch = 2.f; for (FPFPlayer& E : P) if (!E.bKeeper) E.NoTouch = 0.6f; }
	else { K.Pos = FVector2D(Ad * (HL - 2.f), 0.f); K.Act = EPFAct::None; K.PendingKick = EPFKick::None; Ball.Pos = FVector(K.Pos.X, K.Pos.Y, 1.f); Ball.Vel = FVector::ZeroVector; Ball.Owner = K.Index; Ball.LastTouch = K.Index; Ball.LastTeam = K.Team; GiveKeeperHands(K); }
	CamCenter = Proj.ToAtlas(FVector(Ball.Pos.X, Ball.Pos.Y, 0.f)); CamFocusS = CamCenter; CamVel = FVector2D::ZeroVector; M35.Cut = FCut35(); M35.SupT = 3.f; Accum = 0.f;
}

void FPFMatch::TsuFrame35(float Dt)
{
	if (M35.Cut.Kind) { TsuCut35(Dt); return; }
	if (Phase != EPFPhase::Play) return; M35.SupT = FMath::Max(0.f, M35.SupT - Dt); M35.GotT = FMath::Max(0.f, M35.GotT - Dt);
	for (int32 t = 0; t < 2; ++t) { M35.Spirit[t] = FMath::Min(100.f, M35.Spirit[t] + Dt * 2.4f); M35.Guts[t] = FMath::Min(100.f, M35.Guts[t] + Dt * 0.6f); for (float* V : { &M35.Haste[t], &M35.Power[t], &M35.Ice[t] }) *V = FMath::Max(0.f, *V - Dt); }
	// what lies on the grass for whoever gets there first
	M35.OrbT -= Dt; if (M35.OrbT <= 0.f && M35.Orbs.Num() < 3) { FOrb35 O; O.Kind = Rng.Int(5); O.At = FVector2D(FMath::Clamp(Ball.Pos.X + Rng.Range(-16.f, 16.f), -44., 44.), FMath::Clamp(Ball.Pos.Y + Rng.Range(-14.f, 14.f), -29., 29.)); M35.Orbs.Add(O); M35.OrbT = Rng.Range(6.f, 10.f); }
	for (int32 i = M35.Orbs.Num() - 1; i >= 0; --i)
	{
		FOrb35& O = M35.Orbs[i]; O.T += Dt; if (O.T > 18.f) { M35.Orbs.RemoveAt(i); continue; } if (O.T < 0.6f) continue;
		for (const FPFPlayer& Q : P) if (!Q.bKeeper && !Q.bSentOff && FVector2D::Distance(Q.Pos, O.At) < 1.6f)
		{
			const int32 t = Q.Team; switch (O.Kind) { case 0: M35.Haste[t] = 9.f; break; case 1: M35.Power[t] = 14.f; break; case 2: M35.Spirit[t] = FMath::Min(100.f, M35.Spirit[t] + 40.f); break; case 3: M35.Ice[1 - t] = 6.f; break; default: M35.Guts[t] = FMath::Min(100.f, M35.Guts[t] + 35.f); }
			M35.Got = O.Kind; M35.GotBy = t; M35.GotT = 1.6f; Say35(FString::Printf(TEXT("%s: %s"), *Man35(Q.Index), OrbName[O.Kind]), 1.4f); Sfx.Add(TEXT("ui_select")); M35.Orbs.RemoveAt(i); break;
		}
	}
	// the other side has its own heroes
	const int32 Ow = Ball.Owner; if (Ow >= 0 && P.IsValidIndex(Human))
	{
		const FPFPlayer& C = P[Ow]; const bool bAuto = Setup.bWatchOnly || bAutoPad; if (C.Team == P[Human].Team && !bAuto) return;
		if (M35.Spirit[C.Team] > 56.f && !C.bKeeper && C.Act == EPFAct::None && FVector2D::Distance(C.Pos, GoalCentre(C.Team, true)) < 38.f && Rng.Unit() < Dt * (0.7f + Setup.Level)) TsuShot35(Ow);
		else if (M35.Spirit[C.Team] > 55.f && Rng.Unit() < Dt * 0.25f) { int32 N = 0; for (const FPFPlayer& E : P) if (E.Team != C.Team && FVector2D::Distance(E.Pos, C.Pos) < 3.5f) ++N; if (N) TsuDribble35(Ow); }
	}
}

// ------------------------------------------------------------------------------------------------ 2. BE A PRO
bool FPFMatch::ProCall35()
{
	const int32 Me = ProIdx35(), Ow = Ball.Owner; if (Me < 0 || M35.CallT > 0.f || Phase != EPFPhase::Play || !P.IsValidIndex(Ow) || Ow == Me || P[Ow].Team != P[Me].Team) return false; M35.CallT = 1.2f; FPFPlayer& M = P[Ow]; const FPFPlayer& H = P[Me];
	if (M.Act != EPFAct::None) { M35.CallT = 0.25f; return false; } const float D = FVector2D::Distance(M.Pos, H.Pos);
	if (M.bKeeper && bKeeperHands) { const bool bFar = D > 30.f; StartClip(M, bFar ? TEXT("gk_punt") : TEXT("gk_throw"), bFar ? EPFKick::Punt : EPFKick::Throw); M.KickPower = bFar ? 1.f : 0.6f; }
	else if (D > 42.f) { Say35(TEXT("TOO FAR AWAY"), 1.f); return false; }
	else if (LaneRisk29(Ow, H.Pos, Me) > 0.55f || D > 30.f) { StartClip(M, TEXT("lob"), EPFKick::Lob); M.KickPower = 0.8f; SetCross(M, H.Pos + H.Vel * 0.7f, FMath::Clamp((D - 12.f) / 26.f, 0.15f, 1.f), false); }
	else { StartClip(M, TEXT("pass"), EPFKick::Pass); M.KickPower = 0.6f; }
	M.KickTarget = Me; if (M.PendingKick != EPFKick::Lob) M.KickAim = H.Pos + H.Vel * 0.45f; Say35(TEXT("PASS IT HERE!"), 0.9f); return true;
}

void FPFMatch::ProStep35()
{
	const int32 Me = ProIdx35(), Ow = Ball.Owner; if (Me < 0) return; if (Ow < 0 || Ow == M35.LastOwn || !P.IsValidIndex(M35.LastOwn)) return; const int32 Lo = M35.LastOwn, T = P[Me].Team;
	if (Lo == Me) { if (P[Ow].Team == T) { ++M35.MyPass; M35.Rating += 0.07f; M35.AssistBy = Ow; } else { ++M35.MyLost; M35.Rating -= 0.06f; } }
	else if (Ow == Me && P[Lo].Team != T) { ++M35.MyWon; M35.Rating += 0.18f; } else if (M35.AssistBy == Lo && Ow != Lo) M35.AssistBy = -1;
	M35.Rating = FMath::Clamp(M35.Rating, 3.f, 10.f);
}
