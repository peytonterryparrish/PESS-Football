// Proper Football v0.25, from the owner's play test of v0.24.0 (2026-12-14).
//   kickoff25   (-pfnokickoff25)   every kick-off - the first, after a goal, the second half - with the same shape for every side, whatever its
//                                  formation and its tactics: the keeper in his goal, the defenders on the edge of the penalty area, the midfield
//                                  in midfield, the forwards at halfway; the side that does not kick off stays out of the circle. The tactics take
//                                  over once it is played ("on kickoff, my entire team and defense is like all the way up to the half-field line").
//                                  After a goal and at the second half the men were placed while the game was still in the phase before the kick-off:
//                                  they got their defending places round the back line as it stood when the ball went in, up to halfway
//   gkdist25    (-pfnogkdist25)    the computer's keeper with the ball: he looks where the room is, runs to that side of his area with it and throws
//                                  it or kicks it there, to a man he has picked ("if there's an opening on the right side of the field, the computer
//                                  goalkeeper needs to run to the right side of the box and then throw the ball or kick the ball"). Long as before
//                                  most of the time, rolled to a wide-open defender about 15 times in 100, thrown to a free man when that is clearly
//                                  the better ball. The person's own keeper does nothing without the person
//   gkangle25   (-pfnogkangle25)   the keeper further out to narrow the angle, against a man through and at home ("closing down angles, coming out
//                                  more"; KeeperOut24 in PFKeeper24.cpp moves him)
//   gkreb25     (-pfnogkreb25)     rebounds a tiny bit harder to score from: a ball he cannot hold goes wider of his goal and less of it back into play,
//                                  he is up a tenth of a second sooner after it, and on the ground he still gets a hand or a leg to what is hit at him
//   saveoff25   (-pfnosaveoff25)   a ball the keeper has had a hand to keeps none of the striker's bend and never goes on into his goal by itself
//                                  (a guard: 0 of 1589 saves measured did)
//   spill25     (-pfnospill25)     a shot he blocks out in front of his goal goes off to the side their nearest man is not on, not back to him
//   keepoff25   (-pfnokeepoff25)   his own men leave a keeper with the ball ten metres and go wide and up the pitch (the review of build 2: a defender
//                                  walked into him), and the outside men of the computer's back line show for it out by the touchline
//   gkstep25    (-pfnogkstep25)    a keeper's walk with the ball in his hands starts on the step that fits his feet (PFGkMotion.cpp)
// The numbers behind them: PFTest25.cpp (-pf24test=kickoff|rebound|gkball) and the PF25 lines of -pfsimtest.
#include "PFMatch.h"
#include "PFCore.h"
#include "PFMoves.h"
#include "PFBallPhys.h"
#include "Misc/CommandLine.h"

namespace PFRun25N
{
	constexpr float HalfLen = 52.5f, HalfWid = 34.f, GoalHalf = 3.66f, G = 13.f;   // as PFMatch.cpp
	inline float T01(uint8 S) { const float R = 62.f + (float(S) - 62.f) * 1.35f; return FMath::Clamp((R - 1.f) / 98.f, 0.f, 1.f); }
	inline FVector2D SafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	inline FVector2D V2(const FVector& V) { return FVector2D(V.X, V.Y); }
	float Tune(const TCHAR* K, float D) { float V = D; FParse::Value(FCommandLine::Get(), K, V); return V; }
	float Table(const float* D, const float* O, int32 N, float X)
	{
		if (X <= D[0]) return O[0];
		for (int32 i = 1; i < N; ++i) if (X < D[i]) return FMath::Lerp(O[i - 1], O[i], (X - D[i - 1]) / (D[i] - D[i - 1]));
		return O[N - 1];
	}
}
using namespace PFRun25N;

bool FPFMatch::Kickoff25() { static const bool b = PF::Ship(TEXT("kickoff25")); return b; }
bool FPFMatch::Dist25() { static const bool b = PF::Ship(TEXT("gkdist25")); return b; }
bool FPFMatch::Angle25() { static const bool b = PF::Ship(TEXT("gkangle25")); return b; }
bool FPFMatch::Reb25() { static const bool b = PF::Ship(TEXT("gkreb25")); return b; }
float FPFMatch::Reb25K() { static const float K = Reb25() ? Tune(TEXT("pfgkreb="), 1.f) : 0.f; return K; }

// played by the computer: either side of a match nobody plays, the other side of one somebody does
bool FPFMatch::ComputersTeam(int32 Team) const { return Setup.bWatchOnly || !(Team == 0 ? Setup.Home : Setup.Away).bHuman; }

// ------------------------------------------------------------------------------------------------ the kick-off
// his place by his line and his post in the formation, nothing else (metres from halfway along his own side's attack)
FVector2D FPFMatch::KickoffSpot25(const FPFPlayer& Pl) const
{
	const int32 D = AttackDir(Pl.Team); const FVector2D Sl = Pl.Setup.Slot;
	if (Pl.bKeeper) return FVector2D(-(HalfLen - 1.2f) * D, 0.f);
	float X, Y;
	switch (Pl.Setup.Role)
	{
	case EPFRole::DEF: X = -36.f + FMath::Clamp(((float)Sl.X - 0.15f) * 20.f, -0.6f, 1.4f); Y = Sl.Y * 24.f; break;                      // the penalty area's edge is 36 m from halfway
	case EPFRole::FWD: X = -2.2f; Y = Sl.Y * 27.f; break;
	default: X = FMath::Clamp(-23.f + ((float)Sl.X - 0.35f) * 55.f, -24.f, -10.f); Y = Sl.Y * 26.f; break;
	}
	return FVector2D(X * D, FMath::Clamp(Y * D, -HalfWid + 2.f, HalfWid - 2.f));
}

// the two on the ball are placed already (PlaceForKickoff): the circle, and where everybody starts from once it is played
void FPFMatch::PlaceKickoff25(int32 KickTeam)
{
	const int32 Dk = AttackDir(KickTeam); int32 Nf = 0; for (const FPFPlayer& Pl : P) Nf += Pl.Team == KickTeam && !Pl.bSentOff && Pl.Setup.Role == EPFRole::FWD;
	for (FPFPlayer& Pl : P)
	{
		Pl.Wish = FVector2D::ZeroVector; Pl.bSprint = false; Pl.AtkRun = 0; Pl.AtkRunCool = 0; Pl.bSettled = false;
		if (Pl.bSentOff || Pl.bKeeper) continue;
		if (Pl.Team == KickTeam)
		{
			// one forward alone up front: the man in the hole comes to the ball with him, nobody else leaves the midfield
			const bool bOnIt = FMath::Abs(Pl.Pos.X + Dk) < 0.01f && FMath::Abs(Pl.Pos.Y - 6.f) < 0.01f;
			if (bOnIt && Nf == 1 && Pl.Setup.Role == EPFRole::MID && !(Pl.Setup.Slot.X > 0.5f && FMath::Abs(Pl.Setup.Slot.Y) < 0.35f)) Pl.Pos = KickoffSpot25(Pl);
			continue;
		}
	}
	// the side that waits: its forwards well apart (two forwards whose posts lie on top of each other stood like one man drawn twice), everybody a clear
	// metre and a half outside the line of the circle
	TArray<FPFPlayer*> Fw; for (FPFPlayer& Pl : P) if (Pl.Team != KickTeam && !Pl.bSentOff && Pl.Setup.Role == EPFRole::FWD) Fw.Add(&Pl);
	Fw.Sort([](const FPFPlayer& A, const FPFPlayer& B) { return A.Pos.Y < B.Pos.Y || (A.Pos.Y == B.Pos.Y && A.Index < B.Index); });
	constexpr float Apart = 9.f;
	for (int32 k = 0; k < 3; ++k) for (int32 i = 1; i < Fw.Num(); ++i)
		if (const float Dy = Fw[i]->Pos.Y - Fw[i - 1]->Pos.Y; Dy < Apart) { const float M = (Apart - Dy) * 0.5f; Fw[i - 1]->Pos.Y -= M; Fw[i]->Pos.Y += M; }
	for (FPFPlayer& Pl : P)
	{
		if (Pl.Team == KickTeam || Pl.bSentOff || Pl.bKeeper) continue;
		const float Y = Pl.Pos.Y, R = 9.15f + 1.6f;
		if (Pl.Pos.Size() < R) Pl.Pos.X = -AttackDir(Pl.Team) * FMath::Sqrt(FMath::Max(1.f, R * R - Y * Y));
	}
	// .. and a man of the midfield whose post is right behind a forward's stands behind him, not on him (both sides)
	for (FPFPlayer& Pl : P)
		if (Pl.Setup.Role == EPFRole::MID && !Pl.bSentOff && !Pl.bKeeper && !(Pl.Team == KickTeam && FMath::Abs(Pl.Pos.X) < 1.1f))
			for (const FPFPlayer& F : P) if (F.Team == Pl.Team && F.Setup.Role == EPFRole::FWD && !F.bSentOff && FVector2D::Distance(F.Pos, Pl.Pos) < 5.f) Pl.Pos.X = F.Pos.X - AttackDir(Pl.Team) * 6.f;
	// the back lines start from where their men stand, and the tactics move them from there
	for (int32 t = 0; t < 2; ++t) { LineX[t] = -34.f; for (int32 j = 0; j < 6; ++j) Job24[t][j] = -1; }
	for (int32 i = 0; i < 22; ++i) MarkOf[i] = -1;
}

// ------------------------------------------------------------------------------------------------ the angles
// how far off his line against a man through, by how far from goal the ball is (v0.24: OutFor in PFKeeper24.cpp, 8.2 m at most)
float FPFMatch::KeeperOutFor25(float Db) const
{
	static const float D[] = { 2.f, 4.f, 7.f, 10.f, 13.f, 16.5f, 20.f, 24.f, 28.f, 34.f };
	static const float O[] = { 1.0f, 2.4f, 4.95f, 7.4f, 9.1f, 9.9f, 9.1f, 7.4f, 5.6f, 3.8f };
	static const float K = Tune(TEXT("pfgkout="), 1.f);
	return Table(D, O, 10, Db) * K;
}
// .. and with men between him and the ball (v0.24: 14% of the distance, 6 m at most)
float FPFMatch::KeeperHome25(float Db) const
{
	static const float D[] = { 4.f, 8.f, 12.f, 16.f, 20.f, 26.f, 34.f, 42.f };
	static const float O[] = { 1.0f, 1.7f, 2.9f, 3.9f, 4.6f, 5.2f, 5.8f, 6.2f };
	static const float K = Tune(TEXT("pfgkhome="), 1.f);
	return Table(D, O, 8, Db) * K;
}

// the room he fills standing in front of a man who shoots from close by: arms and legs out (metres more each side)
float FPFMatch::KeeperSpread25(const FPFPlayer& K, float Away) const
{
	static const float Sp = Angle25() ? Tune(TEXT("pfgkspread="), 0.34f) : 0.f;
	return K.Act == EPFAct::Dive ? 0.f : Sp * FMath::Clamp((5.6f - Away) / 1.6f, 0.f, 1.f) * FMath::Clamp(1.f - (float)K.Vel.Size() / 4.f, 0.f, 1.f);
}

// ------------------------------------------------------------------------------------------------ rebounds
// a dive that gets to a shot out in front of his goal (PFOnBall.cpp's SaveBehind does it near the line): a good keeper palms it on past the post,
// the better he is the more often; true = done
bool FPFMatch::PalmWide25(const FPFPlayer& K)
{
	if (!Reb25() || K.DiveDir.IsNearlyZero() || Ball.Vel.Size() < 9.f) return false;
	const float Gx = GoalCentre(K.Team, false).X, Sg = Gx >= 0.f ? 1.f : -1.f, Dg = FMath::Abs(Gx) - Sg * float(Ball.Pos.X), Sd = FMath::Sign((float)K.DiveDir.Y);
	if (Dg < 1.5f || Dg > 14.f || Rng.Unit() > (0.22f + 0.4f * T01(K.Setup.Stats.Keeping)) * Reb25K()) return false;
	const float Wide = GoalHalf + Rng.Range(2.2f, 5.5f) - Sd * float(Ball.Pos.Y), Tb = FMath::Max3(Dg / 9.f, Wide / 9.5f, 0.25f);
	Ball.Vel = FVector(Sg * Dg / Tb * 1.12f, Sd * Wide / Tb * 1.12f, 1.6f); D25[80]++;
	return true;
}

// v0.25 spill25: blocked out in front of his goal, the ball came up to the man who had struck it, and he volleyed it over the keeper (the review of build 1).
// Out is where it would go: with one of theirs close by on that way it goes to the other side of him, flat. The weaker the keeper, the more often it still comes
bool FPFMatch::SpillAway25(const FPFPlayer& K, FVector& Out)
{
	static const bool b = PF::Ship(TEXT("spill25")); if (!b) return false;
	const FVector2D Gc = GoalCentre(K.Team, false), Way = SafeN(V2(Out)); const float Sg = Gc.X >= 0.f ? 1.f : -1.f, Dg = (Gc.X - Ball.Pos.X) * Sg; if (Dg < 3.5f) return false;
	auto Near = [&](FVector2D D) { float N = 99.f; for (const FPFPlayer& O : P) if (O.Team != K.Team && !O.bSentOff && !O.bKeeper && O.Act != EPFAct::Fall) { const FVector2D To = O.Pos + O.Vel * 0.3f - V2(Ball.Pos); const float Al = FMath::Clamp((float)FVector2D::DotProduct(To, D), 0.f, 6.f); N = FMath::Min(N, (float)FVector2D::Distance(To, D * Al)); } return N; };
	const float N0 = Near(Way); if (N0 > 2.6f || Rng.Unit() > 0.5f + 0.45f * T01(K.Setup.Stats.Keeping)) return false;
	const float Sp = FMath::Max(8.5f, (float)V2(Out).Size()); float Bv = N0 + 0.5f; FVector2D Bd = FVector2D::ZeroVector;
	for (const float Dd : { 62.f, 80.f, 98.f, -62.f, -80.f, -98.f })
	{
		const float A = FMath::DegreesToRadians(Dd); const FVector2D D(-Sg * FMath::Cos(A), FMath::Sin(A));
		if (D.X * Sg > 0.05f && FMath::Abs((float)Ball.Pos.Y + D.Y * Dg / (D.X * Sg)) < GoalHalf + 1.5f) continue;   // (never across his own goal)
		const float N = FMath::Min(Near(D), 5.f) + (D.Y * Ball.Pos.Y > 0.f ? 0.5f : 0.f); if (N > Bv) { Bv = N; Bd = D; }
	}
	if (Bd.IsNearlyZero()) return false;
	Out = FVector(Bd * Sp, 1.4f); D25[92]++;
	return true;
}

// v0.25 saveoff25: a ball he has had a hand to is his ball now: the bend the striker gave it is gone (a curled shot he had pushed away bent on round him
// into the empty net, with SAVE! on the screen), and one still on its way in between the posts goes wide of the nearer one
void FPFMatch::SaveOff25()
{
	static const bool bT = FParse::Param(FCommandLine::Get(), TEXT("pfsavetrace")); static float Tl = 0.f, TwS = 0.f;   // test: the ball from each SAVE! on
	if (bT) { if (SaveTagT > TwS) Tl = 2.2f; TwS = SaveTagT; if (Tl > 0.f) { const int32 a = int32(Tl * 20.f); Tl -= 1.f / 120.f; if (int32(Tl * 20.f) != a) UE_LOG(LogPF, Display, TEXT("PFSAVE %.2f ball %.2f,%.2f,%.2f v %.1f,%.1f,%.1f curl %.1f guide %d owner %d touch %d kind %d saved %d beats %d score %d-%d phase %d"), 2.2f - Tl, Ball.Pos.X, Ball.Pos.Y, Ball.Pos.Z, Ball.Vel.X, Ball.Vel.Y, Ball.Vel.Z, Ball.Curl, Ball.Guide, Ball.Owner, Ball.LastTouch, Ball.LastKind, Ball.bSaved, Ball.bBeatsKeeper, Score[0], Score[1], int32(Phase)); } }
	static const bool b = PF::Ship(TEXT("saveoff25")); if (!b || Phase != EPFPhase::Play) return;
	if (Ball.LastKind != 18 || Ball.Owner >= 0 || !P.IsValidIndex(Ball.LastTouch) || !P[Ball.LastTouch].bKeeper || (StepTouch == Ball.LastTouch && StepKind == 18)) return;
	const FPFPlayer& K = P[Ball.LastTouch]; D25[90] += FMath::Abs(Ball.Curl) > 0.5f; Ball.Curl = 0.f; Ball.Guide = -1; Ball.bSaved = Ball.bBeatsKeeper = false;
	const FVector2D Gc = GoalCentre(K.Team, false); const float Sg = Gc.X >= 0.f ? 1.f : -1.f, Dg = (Gc.X - Ball.Pos.X) * Sg, Vg = Ball.Vel.X * Sg; if (Dg < 0.15f || Vg < 0.4f) return;
	const float Tg = Dg / Vg, Yg = Ball.Pos.Y + Ball.Vel.Y * Tg, Zg = Ball.Pos.Z + Ball.Vel.Z * Tg - 0.5f * G * Tg * Tg; if (FMath::Abs(Yg) > GoalHalf + 0.45f || Zg > 2.44f + 0.2f) return;
	const float Sd = FMath::Abs((float)Ball.Pos.Y) > 0.4f ? FMath::Sign((float)Ball.Pos.Y) : Yg >= 0.f ? 1.f : -1.f, Wide = Sd * (GoalHalf + 1.4f) - Ball.Pos.Y, Tw = FMath::Max3(Tg, Dg / 9.f, FMath::Abs(Wide) / 11.f);
	Ball.Vel.X = Sg * Dg / Tw; Ball.Vel.Y = Wide / Tw; D25[91]++;
}

// ------------------------------------------------------------------------------------------------ the computer's keeper with the ball
// struck from here so that it comes down at To, Zt high, after T seconds in this match's air
FVector FPFMatch::GkFlight25(const FVector& From, FVector2D To, float Zt, float T) const
{
	constexpr float Dt = 1.f / 120.f;
	FVector V((To.X - From.X) / T, (To.Y - From.Y) / T, (Zt - From.Z + 0.5f * G * T * T) / T);
	for (int32 k = 0; k < 6; ++k)
	{
		FVector B = From, Vn = V; float Sp = 0.f;
		for (float t = 0.f; t < T; t += Dt) { Vn.Z -= G * Dt; PFBallPhys::Air(Vn, Sp, Dt); B += Vn * Dt; }
		V += (FVector(To.X, To.Y, Zt) - B) / T;
	}
	const float H = V2(V).Size(); if (H > 34.f) { V.X *= 34.f / H; V.Y *= 34.f / H; }
	return V;
}

// v0.25 keepoff25 (the review of build 2: "his own defender walks into him"): while a keeper has the ball his own men leave him ten metres, going out to their
// side and up the pitch, so that he can see them and the ball has a way out. The man at the pad goes where the pad says
FVector2D FPFMatch::KeepOff25(const FPFPlayer& Pl, FVector2D Wish) const
{
	static const bool b = PF::Ship(TEXT("keepoff25"));
	if (!b || Phase != EPFPhase::Play || Pl.bKeeper || !P.IsValidIndex(Ball.Owner) || Ball.Owner == Pl.Index || (Pl.Index == Human && !Setup.bWatchOnly) || Pl.Strike != 0 || Pl.Act != EPFAct::None) return Wish;
	const FPFPlayer& K = P[Ball.Owner]; if (!K.bKeeper || K.Team != Pl.Team) return Wish;
	const FVector2D R = Pl.Pos - (K.Pos + K.Vel * 0.5f); const float D = R.Size(), Dr = AttackDir(K.Team);
	// the computer's keeper has it in his hands: the outside man of the back line on either side shows for it, out by the touchline level with the edge of the area
	if (bKeeperHands && Pl.Setup.Role == EPFRole::DEF && ComputersTeam(K.Team) && FMath::Abs((float)Pl.Pos.Y) > 4.f)
	{
		const float Sw = FMath::Sign((float)Pl.Pos.Y); bool bOut = true;
		for (const FPFPlayer& Q : P) if (Q.Team == Pl.Team && Q.Index != Pl.Index && Q.Setup.Role == EPFRole::DEF && !Q.bSentOff && Q.Pos.Y * Sw > Pl.Pos.Y * Sw) bOut = false;
		if (bOut)
		{
			const FVector2D To = FVector2D(Dr * (17.f - HalfLen), Sw * 27.f) - Pl.Pos; const float L = To.Size();
			return L < 0.8f ? FVector2D::ZeroVector : SafeN(To) * FMath::Clamp(L / 3.f, 0.3f, 1.f);
		}
	}
	if (D > 11.5f) return Wish;
	const float Sd = FMath::Abs((float)Pl.Pos.Y) > 2.f ? FMath::Sign((float)Pl.Pos.Y) : Pl.Setup.Slot.Y * Dr >= 0.f ? 1.f : -1.f;
	const FVector2D N = SafeN(SafeN(R, FVector2D(Dr, Sd)) + FVector2D(Dr * 0.5f, Sd * 0.45f));
	const float In = FVector2D::DotProduct(Wish, SafeN(R, N)); if (In < 0.f) Wish -= SafeN(R, N) * In * FMath::Clamp((11.5f - D) / 1.5f, 0.f, 1.f);
	if (D < 10.f) Wish += N * FMath::Clamp(0.25f + (10.f - D) / 6.f, 0.25f, 0.95f);
	return Wish.Size() > 1.f ? SafeN(Wish) : Wish;
}

// the side of the pitch with the room on it (-1, 0 the middle, 1), and the place in his area he runs to
void FPFMatch::GkSide25(const FPFPlayer& K, bool bHands)
{
	const int32 D = AttackDir(K.Team); float O[3] = { 0.f, 0.f, 0.f };
	for (const FPFPlayer& Q : P)
	{
		if (Q.bKeeper || Q.bSentOff) continue;
		const float Ah = (Q.Pos.X - K.Pos.X) * D; if (Ah < -2.f || Ah > 62.f) continue;
		float Near = 30.f; if (Q.Team == K.Team) for (const FPFPlayer& E : P) if (E.Team != K.Team && !E.bSentOff && !E.bKeeper) Near = FMath::Min(Near, (float)FVector2D::Distance(E.Pos, Q.Pos));
		for (int32 s = 0; s < 3; ++s)
		{
			const float W = FMath::Clamp(1.f - FMath::Abs((float)Q.Pos.Y - (s - 1) * 20.f) / 15.f, 0.f, 1.f) * (Ah < 40.f ? 1.f : 0.6f);
			O[s] += Q.Team != K.Team ? -W : W * FMath::Clamp((Near - 3.f) / 8.f, 0.f, 1.f);
		}
	}
	// the side he is on already counts for something (across his area is ten metres and two seconds more), and once he is on his way he only turns
	// round in the first second and for a lot
	const float Own = FMath::Clamp((float)K.Pos.Y / 9.f, -1.f, 1.f) * 0.4f; O[2] += Own; O[0] -= Own;
	const float S0 = Gk25.Side; int32 B = O[2] > O[0] ? 2 : 0; Gk25.Gain = FMath::Abs(O[2] - O[0]);
	if (Gk25.T > 0.f) { const int32 C = int32(S0) + 1; if (Gk25.T > 1.2f || O[B] < O[C] + (C == 1 ? 0.9f : 1.5f)) B = C; }
	else if (Gk25.Gain < 0.3f) B = 1;                                                                                // nothing between them: straight up
	Gk25.Side = float(B - 1);
	if (Gk25.T > 0.f && Gk25.Side != S0) ++Gk25.Turns;
	const float Gx = -D * HalfLen, Rel = FMath::Max(bHands ? 13.f : 12.f, (K.Pos.X - Gx) * D);
	FVector2D To(Gx + D * FMath::Min(Rel, 15.4f), Gk25.Side == 0.f ? FMath::Clamp((float)K.Pos.Y, -4.f, 4.f) : Gk25.Side * 11.f);
	// no further than he gets in about two and a half seconds (build 3: 13.5 m; the review found he held it long)
	static const float Far = Tune(TEXT("pfgkway="), 11.f); const FVector2D FromP = Gk25.T > 0.f ? Gk25.From : K.Pos;
	const FVector2D Way = To - FromP; const float L = Way.Size(); if (L > Far) To = FromP + Way * (Far / L);
	Gk25.To = To;
}

// a man he can roll it or throw it to: free, and nobody near the ball's way to him. What it is worth (0: nobody), the man, 1 roll or 2 throw
float FPFMatch::GkShort25(const FPFPlayer& K, int32& Man, int32& Kind, bool bDef) const
{
	const int32 D = AttackDir(K.Team); float Bv = 0.f; Man = -1; Kind = 0;
	for (const FPFPlayer& Q : P)
	{
		if (Q.Team != K.Team || Q.bKeeper || Q.bSentOff || Q.Act == EPFAct::Fall || Q.Act == EPFAct::Slide || (bDef && Q.Setup.Role != EPFRole::DEF)) continue;
		const FVector2D To = Q.Pos - K.Pos; const float L = To.Size(), Up = To.X * D; if (L < 5.f || L > 33.f || Up < -2.f) continue;
		if (!bKeeperHands && L > 24.f) continue;
		if (Gk25.Side != 0.f && Q.Pos.Y * Gk25.Side < -2.f && Up < 16.f) continue;   // (not back across the front of his goal from the side he has run to)
		static const float Free = Tune(TEXT("pfgkfree="), 10.5f);
		const bool bRoll = L <= 19.f; const float Tf = FMath::Clamp(L / 13.f, 0.5f, 2.f);
		if (Q.Pos.X * D > 0.f && Q.Pos.X * D > SecondLastX(1 - K.Team, D)) continue;   // offside
		float Open = 30.f, Then = 30.f, Ahead = 30.f; bool bShut = false;
		for (const FPFPlayer& E : P)
		{
			if (E.Team == K.Team && !E.bSentOff && !E.bKeeper && E.Index != Q.Index) { const float Tm = FMath::Clamp((float)FVector2D::DotProduct(E.Pos - K.Pos, To) / FMath::Max(1.f, L * L), 0.f, 1.f); if (Tm < 0.93f && FVector2D::Distance(E.Pos, K.Pos + To * Tm) < (bRoll ? 2.f : Tm < 0.65f ? 1.f : 2.f)) bShut = true; }   // (his own man in the ball's way)
			if (E.Team == K.Team || E.bSentOff || E.bKeeper) continue;
			Open = FMath::Min(Open, (float)FVector2D::Distance(E.Pos, Q.Pos)); Then = FMath::Min(Then, (float)FVector2D::Distance(E.Pos + E.Vel * Tf, Q.Pos));   // (now, and as he is when it gets there)
			const float Al = (E.Pos.X - Q.Pos.X) * D; if (Al > 0.f && FMath::Abs(E.Pos.Y - Q.Pos.Y) < 4.f + 0.4f * Al) Ahead = FMath::Min(Ahead, Al);
			const float T = FMath::Clamp((float)FVector2D::DotProduct(E.Pos - K.Pos, To) / FMath::Max(1.f, L * L), 0.f, 1.f);
			if (T > 0.05f && FVector2D::Distance(E.Pos, K.Pos + To * T) < (bRoll ? 2.5f : T < 0.65f ? 1.2f : 2.5f) + 2.f * T) bShut = true;   // (a throw goes over a man in the first half of its way)
		}
		if (bShut || Then < Free || Open < FMath::Max(Free, 5.5f + 7.f * (Tf - 0.1f)) || (!bRoll && Q.Setup.Role == EPFRole::DEF && FMath::Abs(To.Y) > 20.f)) continue;   // (theirs start running as it leaves his hand; no long throw across his own area)
		// (the review of build 3: rolled to a man by the D with the pad's man five metres off) in the middle in front of his own goal there must be nobody anywhere near
		if (FMath::Abs((float)Q.Pos.Y) < 12.f && (Q.Pos.X + D * HalfLen) * D < 24.f && (Open < 17.f || Then < 14.f)) continue;
		Open = FMath::Min(Open, Then); const float V = 1.f + 0.22f * FMath::Min(Open - 7.f, 9.f) + 0.07f * FMath::Min(Up, 26.f) + 0.07f * FMath::Min(Ahead, 22.f) + (Gk25.Side != 0.f && Q.Pos.Y * Gk25.Side > 4.f ? 0.5f : 0.f) - (bRoll ? 0.f : 0.3f);
		if (V > Bv) { Bv = V; Man = Q.Index; Kind = bRoll ? 1 : 2; }
	}
	return Bv;
}

// the long ball: to the man with the most room, or the best of them in the air, on the side he has chosen. Returns him (-1 nobody) and the place
int32 FPFMatch::GkLong25(const FPFPlayer& K, FVector2D From, float Side, FVector2D& Aim)
{
	const int32 D = AttackDir(K.Team); const float Line = FMath::Max(SecondLastX(1 - K.Team, D), (float)From.X * D); int32 Best = -1; float Bv = -99.f;
	const bool bGoalKick = Phase != EPFPhase::Play || Restart == EPFRestart::GoalKick;
	for (const FPFPlayer& Q : P)
	{
		if (Q.Team != K.Team || Q.bKeeper || Q.bSentOff || Q.Setup.Role == EPFRole::DEF || Q.Act == EPFAct::Fall || Q.Act == EPFAct::Slide) continue;
		FVector2D At = Q.Pos + Q.Vel * 0.8f;
		if (!bGoalKick && Q.Pos.X * D > 0.f && Q.Pos.X * D > Line + 0.1f) continue;                         // offside
		const FVector2D W = At - From; const float L = W.Size(); if (L < 28.f || W.X * D < 22.f) continue;   // (up the pitch: not over to the other touchline level with his own area)
		if (L > 58.f) At = From + W * (58.f / L);                                                             // as far as he kicks it: the man comes back to it
		if (FMath::Abs(At.Y) > HalfWid - 8.f) At.Y = FMath::Sign((float)At.Y) * (HalfWid - 8.f);                     // (it bounces on from there)
		float Near = 12.f; int32 Crowd = 0, Help = 0; const FPFPlayer* Ne = nullptr;
		for (const FPFPlayer& E : P)
		{
			if (E.bSentOff || E.bKeeper || E.Index == Q.Index) continue; const float Dd = FVector2D::Distance(E.Pos + E.Vel * 0.6f, At);
			if (E.Team == K.Team) { Help += Dd < 11.f; continue; }
			Crowd += Dd < 8.f; if (Dd < Near) { Near = Dd; Ne = &E; }
		}
		const float V = 0.42f * FMath::Min(Near, 10.f) + 1.5f * T01(Q.Setup.Stats.Heading) - 0.45f * Crowd + 0.35f * FMath::Min(Help, 3) + 0.035f * FMath::Clamp((float)At.X * D + 12.f, 0.f, 34.f)
			+ (Side != 0.f ? (At.Y * Side > 5.f ? 1.8f : At.Y * Side < -8.f ? -2.4f : 0.f) : 0.f) + 0.45f * FMath::Clamp(Rng.Gauss(), -2.f, 2.f);
		// a man on him: on the side of him that man is not
		if (Ne && Near < 5.f) At += SafeN(Q.Pos - Ne->Pos, FVector2D(-D, 0)) * 1.6f;
		if (V > Bv) { Bv = V; Best = Q.Index; Aim = At; }
	}
	if (Best < 0) Aim = FVector2D(D * 2.f, Side * 17.f + Rng.Range(-4.f, 4.f));
	return Best;
}

// nobody's keeper has it any more: what he had in mind is forgotten, once the kick he is in the middle of has gone
void FPFMatch::GkReset25()
{
	if (Gk25.bKick) for (const FPFPlayer& K : P) if (K.bKeeper && K.Act == EPFAct::Clip && !K.bEventFired && K.PendingKick != EPFKick::None) return;
	Gk25 = FGk25();
}

// he has it: true = this run and this kick are his own business here
bool FPFMatch::GkPlay25(FPFPlayer& K, float Dt)
{
	if (!Dist25() || Ball.Owner != K.Index || !ComputersTeam(K.Team) || Phase != EPFPhase::Play || (K.Index == Human && !Setup.bWatchOnly)) return false;   // (a keeper the pad has is never touched)
	FGk25& G0 = Gk25; const bool bHands = bKeeperHands; const int32 D = AttackDir(K.Team);
	K.Wish = FVector2D::ZeroVector; K.bSprint = false; K.AIThink -= Dt;
	if (bHands && K.Vel.Size() < 0.6f && K.Act != EPFAct::Clip) G0.Still += Dt;
	if (K.Act != EPFAct::None) return true;
	float Near = 99.f; for (const FPFPlayer& E : P) if (E.Team != K.Team && !E.bSentOff) Near = FMath::Min(Near, (float)FVector2D::Distance(E.Pos + E.Vel * 0.3f, K.Pos));
	static const float RollP = Tune(TEXT("pfgkroll="), 0.2f);   // (a roll needs a defender on his own: more than half the time there is none)
	if (G0.T == 0.f) { G0.From = K.Pos; G0.bRoll = Rng.Unit() < RollP; D25[40]++; D25[41] += G0.bRoll; }
	G0.LookT -= Dt;
	if (G0.LookT <= 0.f) { G0.LookT = 0.2f; if (!G0.bThere) GkSide25(K, bHands); }
	G0.T += Dt;
	const FVector2D To = G0.To - K.Pos; const float Td = To.Size(), Rel = (K.Pos.X + D * HalfLen) * D;
	if (Td < 0.6f || (!bHands && Rel > 15.f)) G0.bThere = true;
	int32 Man = -1, Kind = 0; float V = GkShort25(K, Man, Kind);
	if (G0.bRoll && G0.T > 1.9f) { int32 Md = -1, Kd = 0; const float Vd = GkShort25(K, Md, Kd, true); if (Md >= 0 && Kd == 1) { Man = Md; Kind = Kd; V = Vd; } }
	// he runs first and looks up there. A roll when he means to (15 in 100) and a defender is on his own; a throw or a roll instead of the long ball
	// only when it is clearly the better ball, and before he is there only to a man with half the pitch in front of him
	static const float Clear = Tune(TEXT("pfgkshort="), 6.4f), Quick = Tune(TEXT("pfgkquick="), 6.3f), Hold = Tune(TEXT("pfgkhold25="), 4.4f);
	const bool bPress = !bHands && Near < 6.5f, bLate = bHands ? HoldT > Hold : G0.T > 2.2f, bChase = LastMinuteChase(K.Team) && G0.T > 0.5f, bThere = G0.bThere || bLate;
	const bool bShort = Man >= 0 && !bPress && ((G0.bRoll && G0.T > 1.9f && P[Man].Setup.Role == EPFRole::DEF) || (V > Clear && bThere) || (V > Quick && G0.T > 2.f && Kind == 2 && P[Man].Setup.Role != EPFRole::DEF));
	if (bThere) D25[70 + FMath::Clamp(int32(V * 2.f) - 6, 0, 8)]++;
	if (bShort || G0.bThere || bLate || bChase || bPress)
	{
		G0.bKick = true;
		if (bShort)
		{
			const FPFPlayer& R = P[Man]; StartClip(K, bHands ? TEXT("gk_throw") : TEXT("pass"), bHands ? EPFKick::Throw : EPFKick::Pass);
			K.KickTarget = Man; K.KickPower = 0.6f; K.KickAim = R.Pos + R.Vel * 0.5f; D25[41 + Kind]++;
		}
		else
		{
			const int32 R = GkLong25(K, K.Pos, G0.Side, K.KickAim); const FVector2D Aim = K.KickAim;
			StartClip(K, bHands ? TEXT("gk_punt") : TEXT("lob"), bHands ? EPFKick::Punt : EPFKick::Clear); K.KickAim = Aim; K.KickTarget = R; K.KickPower = 1.f; D25[44]++;
		}
		if (G0.Side != 0.f) { D25[45]++; D25[46] += (K.KickAim.Y - K.Pos.Y * 0.f) * G0.Side > 3.f; D25[47] += K.Pos.Y * G0.Side > 5.f; }
		static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("pfgklog25"));
		if (bLog) for (const FPFPlayer& Q : P) if (Q.Team == K.Team && Q.Setup.Role == EPFRole::DEF && !Q.bSentOff)
		{
			float Nr = 99.f; int32 Ni = -1; for (const FPFPlayer& E : P) if (E.Team != K.Team && !E.bSentOff && FVector2D::Distance(E.Pos, Q.Pos) < Nr) { Nr = FVector2D::Distance(E.Pos, Q.Pos); Ni = E.Index; }
			UE_LOG(LogPF, Display, TEXT("PFGKDEF man %d at %.1f,%.1f, nearest of theirs %d at %.1f,%.1f going %.1f,%.1f, %.1f m%s, his speed %.1f"), Q.Index, (Q.Pos.X + D * HalfLen) * D, Q.Pos.Y, Ni, Ni < 0 ? 0.f : (P[Ni].Pos.X + D * HalfLen) * D, Ni < 0 ? 0.f : P[Ni].Pos.Y, Ni < 0 ? 0.f : P[Ni].Vel.X * D, Ni < 0 ? 0.f : P[Ni].Vel.Y, Nr, Ni == Human ? TEXT(" (the pad's)") : TEXT(""), Q.Vel.Size());
		}
		if (bLog) UE_LOG(LogPF, Display, TEXT("PFGK25 still %.1f | %s %s: start %.1f,%.1f to %.1f,%.1f now %.1f,%.1f side %.0f gain %.1f turns %d, T %.2f held %.2f there %d late %d press %d, short %d worth %.1f kind %d"), G0.Still, bHands ? TEXT("hands") : TEXT("feet"), bShort ? TEXT("short") : TEXT("long"), (G0.From.X + D * HalfLen) * D, G0.From.Y, (G0.To.X + D * HalfLen) * D, G0.To.Y, Rel, K.Pos.Y, G0.Side, G0.Gain, G0.Turns, G0.T, HoldT, G0.bThere, bLate, bPress, Man, V, Kind);
		D25[48] += int64(Rel * 100.f); D25[49]++; D25[50] += int64((bHands ? HoldT : G0.T) * 100.f);
		return true;
	}
	// with the ball to the open side of his area: a jog, slower over the last steps
	static const float JogV = Tune(TEXT("pfgkjog="), 5.f);
	const float Jog = FMath::Min(1.f, JogV / FMath::Max(3.f, K.A.MaxSpeed * 0.85f * 0.8f));   // (a man on the ball runs at 0.8 of his pace)
	if (G0.T > 0.15f) K.Wish = SafeN(To) * FMath::Min(Jog, FMath::Clamp(Td / 1.3f, 0.3f, 1.f));
	return true;
}

// ------------------------------------------------------------------------------------------------ sims: what came of it (no rule reads this)
static double After25[8][2][2][3] = {};
void FPFMatch::Audit25(float Dt)
{
	static const bool b = FString(FCommandLine::Get()).Contains(TEXT("pfsimtest")) || FString(FCommandLine::Get()).Contains(TEXT("pf24test")); if (!b || P.Num() < 22) return;
	FAud25& A = Aud25;
	// a shot: how far out the keeper is (0 count, 1 sum; 2, 3 with the man through on him)
	for (int32 t = 0; t < 2; ++t)
	{
		if (Shots[t] > A.Sh[t] && P.IsValidIndex(Ball.LastTouch))
		{
			for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != t && !K.bSentOff)
			{
				const int32 o = K.GkThru > 0.5f ? 2 : 0; const float Out = FVector2D::Distance(K.Pos, GoalCentre(K.Team, false)), Db = FVector2D::Distance(V2(Ball.Pos), GoalCentre(K.Team, false));
				D25[o]++; D25[o + 1] += int64(Out * 100.f); D25[4] = FMath::Max<int64>(D25[4], int64(Out * 100.f)); D25[5 + o / 2] += int64(Db * 100.f);
			}
			if (A.Reb >= 0 && t == A.Reb && A.RebT > 0.05f && !A.bRebShot) { A.bRebShot = true; D25[12]++; }
		}
		A.Sh[t] = Shots[t];
	}
	// a ball he kept out but did not hold
	const bool bPar = Ball.LastKind == 18 && Ball.Owner < 0 && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].bKeeper && (StepTouch != Ball.LastTouch || StepKind != 18);
	if (bPar) { const int32 At = 1 - P[Ball.LastTouch].Team; if (A.Reb < 0) D25[10]++; else D25[17]++; A.Reb = At; A.RebT = 0.f; A.RebSc = Score[At]; A.bRebShot = false; A.SvPos = Ball.Pos; A.SvVel = Ball.Vel; A.SvClip = P[Ball.LastTouch].Clip; }
	else if (A.Reb >= 0)
	{
		A.RebT += Dt; int32 End = 0;
		if (Score[A.Reb] > A.RebSc) End = 13; else if (Phase != EPFPhase::Play) End = 11; else if (KeeperHolding() && P[Ball.Owner].Team != A.Reb) End = 14; else if (Ball.Owner >= 0 && P[Ball.Owner].Team != A.Reb) End = 15; else if (A.RebT > 4.f) End = 16;
		if (End == 13 && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].bKeeper) { D25[18]++; UE_LOG(LogPF, Display, TEXT("PF25 a save that went in by itself: touched at %.1f,%.1f,%.1f going %.1f,%.1f,%.1f, clip %s, %.2f s"), A.SvPos.X, A.SvPos.Y, A.SvPos.Z, A.SvVel.X, A.SvVel.Y, A.SvVel.Z, *A.SvClip.ToString(), A.RebT); }
		if (End) { D25[End]++; A.Reb = -1; }
	}
	// a keeper out of his area without the ball: how far, how long, how near the ball came, and whether a goal came of it
	for (const FPFPlayer& K : P)
	{
		if (!K.bKeeper || K.bSentOff) continue;
		FOut25& O = Out25A[K.Team & 1]; const FVector2D Gl = GoalCentre(K.Team, false); const float Db = FVector2D::Distance(V2(Ball.Pos), Gl), Over = FMath::Abs((float)(K.Pos.X - Gl.X)) - 16.5f;
		if (Phase == EPFPhase::Play && Ball.Owner != K.Index && Over > 0.3f)
		{
			if (O.T <= 0.f) { O = FOut25(); O.Sc = Score[1 - K.Team]; O.Own = Ball.Owner; O.bRush = K.bGkRush; O.B0 = Ball.Pos; O.K0 = FVector2D::Distance(K.Pos, Gl); }
			O.T += Dt; O.Far = FMath::Max(O.Far, Over); O.DbMin = FMath::Min(O.DbMin, Db); O.bRush |= K.bGkRush; O.After = 0.f;
		}
		else if (O.T > 0.f)
		{
			O.After += Dt; O.DbMin = FMath::Min(O.DbMin, Db); const bool bG = Score[1 - K.Team] > O.Sc;
			if (bG || O.After > 3.5f || Phase != EPFPhase::Play)
			{
				const bool bHot = O.DbMin < 30.f; D25[100]++; D25[101] += int64(O.T * 100.f); D25[102] += bHot; D25[103] += bHot && O.Far > 1.5f; D25[104] += bG; D25[105] += bHot && O.bRush;
				static const bool bLg = FParse::Param(FCommandLine::Get(), TEXT("pfgklog25"));
				if (bLg && bHot) UE_LOG(LogPF, Display, TEXT("PFGKBOX out for %.2f s, %.1f m over the line; rush %d; as he crossed it: ball %.1f,%.1f,%.1f (%.1f m from his goal) owner %d; ball came to %.1f m; goal %d"), O.T, O.Far, O.bRush, O.B0.X, O.B0.Y, O.B0.Z, FVector2D::Distance(V2(O.B0), Gl), O.Own, O.DbMin, bG);
				O = FOut25();
			}
		}
	}
	// the keeper plays it out: who has it next, who has it six seconds on, and whether a goal comes of it
	if (P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].bKeeper && Ball.Owner < 0 && KickN != A.DistBy && (Ball.LastKind == int32(EPFKick::Throw) || Ball.LastKind == int32(EPFKick::Punt) || Ball.LastKind == int32(EPFKick::Clear) || Ball.LastKind == int32(EPFKick::Pass)) && (StepKind != Ball.LastKind || StepTouch != Ball.LastTouch) && ComputersTeam(Ball.LastTeam))
	{ float Nm = 99.f; for (const FPFPlayer& Q : P) if (Q.Team == Ball.LastTeam && Q.Index != Ball.LastTouch && !Q.bSentOff) Nm = FMath::Min(Nm, (float)FVector2D::Distance(Q.Pos, P[Ball.LastTouch].Pos)); D25[97]++; D25[98] += int64(Nm * 100.f); D25[99] += Nm < 4.f;
		A.DistBy = KickN; A.DistT = 0.f; A.DKind = Ball.LastKind; A.DPos = Ball.Pos; A.DVel = Ball.Vel; A.DAim = P[Ball.LastTouch].KickAim; A.DBy = Ball.LastTouch; A.DistKind = 1 + (Ball.LastKind == int32(EPFKick::Punt) || Ball.LastKind == int32(EPFKick::Clear) ? 1 : 0); A.DistSide = Ball.LastTeam; A.bDist1 = false; D25[20 + A.DistKind * 5]++; }
	else if (A.DistKind > 0)
	{
		A.DistT += Dt; const int32 o = 20 + A.DistKind * 5, Tm = int32(A.DistSide);
		if (!A.bDist1 && Ball.Owner >= 0 && !P[Ball.Owner].bKeeper) { A.bDist1 = true; D25[o + 1] += P[Ball.Owner].Team == Tm; D25[o + 2]++; D25[96] += P[Ball.Owner].Team != Tm && FVector2D::Distance(P[Ball.Owner].Pos, GoalCentre(Tm, false)) < 25.f; if (A.DistKind == 1 && P[Ball.Owner].Team == Tm) { float N = 99.f; for (const FPFPlayer& E : P) if (E.Team != Tm && !E.bSentOff) N = FMath::Min(N, (float)FVector2D::Distance(E.Pos, P[Ball.Owner].Pos)); D25[94]++; D25[95] += N < 4.f; D25[81] += int64(N * 100.f); static const bool bDs = FParse::Param(FCommandLine::Get(), TEXT("pfgklog25")); if (bDs) UE_LOG(LogPF, Display, TEXT("PFGKSHORT kind %d from %.1f,%.1f aim %.1f,%.1f: taken by %d at %.1f,%.1f after %.2f s, the nearest of theirs %.1f m"), A.DKind, A.DPos.X, A.DPos.Y, A.DAim.X, A.DAim.Y, Ball.Owner, P[Ball.Owner].Pos.X, P[Ball.Owner].Pos.Y, A.DistT, N); } }
		if (A.DistKind == 2 && !A.bDist1 && Phase == EPFPhase::Out) D25[93]++;
		static const bool bDl = FParse::Param(FCommandLine::Get(), TEXT("pfgklog25"));
		if (bDl && A.DistKind == 2 && !A.bDist1 && Phase != EPFPhase::Play) UE_LOG(LogPF, Display, TEXT("PFGKOUT kind %d from %.1f,%.1f v %.1f,%.1f,%.1f aim %.1f,%.1f; ended %.1f,%.1f after %.2f s, last touch %d (%s) restart %d phase %d"), A.DKind, A.DPos.X, A.DPos.Y, A.DVel.X, A.DVel.Y, A.DVel.Z, A.DAim.X, A.DAim.Y, Ball.Pos.X, Ball.Pos.Y, A.DistT, Ball.LastTouch, Ball.LastTouch == A.DBy ? TEXT("his own") : TEXT("another"), int32(Restart), int32(Phase));
		if (A.DistT > 6.f || Phase != EPFPhase::Play) { D25[o + 3] += (Ball.Owner >= 0 ? P[Ball.Owner].Team : Ball.LastTeam) == Tm; D25[o + 4] += int64(Ball.Pos.X * AttackDir(Tm)); A.DistKind = 0; }
	}
	// every kick-off as it is taken: a defender, a midfielder, a forward or a keeper out of his place
	static EPFPhase Was = EPFPhase::Play; static const FPFMatch* Wm = nullptr; static int32 WasRT = -1;
	if (Phase == EPFPhase::PreKick && (Was != EPFPhase::PreKick || Wm != this)) KickoffLook25(nullptr);
	// .. and how the lines move on from there: the defence, the midfield and the fastest defender, each second for eight seconds
	static float Kt = -1.f; if (Phase == EPFPhase::PreKick) Kt = 0.f; else if (Phase != EPFPhase::Play) Kt = -1.f;
	if (Phase == EPFPhase::Play && Kt >= 0.f)
	{
		const int32 a = int32(Kt); Kt += Dt; if (int32(Kt) != a && a < 8) for (const FPFPlayer& Pl : P) if (!Pl.bKeeper && !Pl.bSentOff && Pl.Setup.Role != EPFRole::FWD)
		{ const int32 r = Pl.Setup.Role == EPFRole::DEF ? 0 : 1, t = Pl.Team == RestartTeam ? 0 : 1; After25[a][t][r][0] += 1.; After25[a][t][r][1] += Pl.Pos.X * AttackDir(Pl.Team); After25[a][t][r][2] += Pl.Vel.Size(); }
		if (Kt > 8.5f) Kt = -1.f;
	}
	Was = Phase; Wm = this; (void)WasRT;
}

// where everybody stands for this kick-off, against what the owner asked for. Bad: adds what is wrong (and returns how many men)
int32 FPFMatch::KickoffLook25(FString* Bad) const
{
	int32 N = 0; float Df[2] = { -99.f, -99.f }; D25[60]++;
	for (const FPFPlayer& Pl : P)
	{
		if (Pl.bSentOff) continue;
		const int32 D = AttackDir(Pl.Team); const float X = Pl.Pos.X * D, R = Pl.Pos.Size(); const TCHAR* W = nullptr; const bool bOn = Pl.Index == RestartTaker || (Pl.Team == RestartTeam && FMath::Abs(Pl.Pos.X) < 1.1f);
		if (Pl.bKeeper) { if (X > -50.4f || FMath::Abs(Pl.Pos.Y) > 1.f) W = TEXT("keeper out of his goal"); }
		else if (Pl.Setup.Role == EPFRole::DEF) { Df[Pl.Team] = FMath::Max(Df[Pl.Team], X); if (X > -33.f || X < -39.f) W = TEXT("defender"); }
		else if (Pl.Setup.Role == EPFRole::MID) { if (!bOn && (X > -8.f || X < -27.f)) W = TEXT("midfielder"); }
		else if (X < -13.f || X > 0.01f) W = TEXT("forward");
		if (!W && Pl.Team != RestartTeam && R < 9.15f) W = TEXT("in the circle");
		if (!W && X > 0.01f) W = TEXT("in their half");
		if (!W) for (const FPFPlayer& Q : P) if (Q.Index > Pl.Index && Q.Team == Pl.Team && !Q.bSentOff && FVector2D::Distance(Q.Pos, Pl.Pos) < 3.5f) W = TEXT("on top of his team-mate");
		if (W) { N++; if (Bad) *Bad += FString::Printf(TEXT(" %s %d %.0f,%.0f;"), W, Pl.Index, X, Pl.Pos.Y); }
	}
	for (int32 t = 0; t < 2; ++t) { D25[61]++; D25[62] += Df[t] > -30.f; D25[63] += Df[t] > -12.f; D25[64] += int64(Df[t] * 100.f); }
	D25[65] += N > 0; return N;
}

void FPFMatch::Report25(int32 N)
{
	const float Fn = FMath::Max(1, N); const int64* A = D25; auto Pc = [](int64 X, int64 Y) { return 100. * X / FMath::Max<int64>(1, Y); }; auto Av = [](int64 X, int64 Y) { return 0.01 * X / FMath::Max<int64>(1, Y); };
	UE_LOG(LogPF, Display, TEXT("PF25 switches: kickoff25 %d, gkreb25 %d, gkangle25 %d, gkdist25 %d"), Kickoff25(), Reb25(), Angle25(), Dist25());
	UE_LOG(LogPF, Display, TEXT("PF25 kick-offs %lld: a back line higher than 30 m from halfway %lld of %lld, within 12 m of halfway %lld; on average %.1f m; with anybody out of his place %lld"), A[60], A[62], A[61], A[63], Av(A[64], A[61]), A[65]);
	if (After25[0][0][0][0] > 0.) for (int32 t = 0; t < 2; ++t)
	{
		FString L; for (int32 a = 0; a < 8; ++a) { const auto& Q = After25[a][t]; L += FString::Printf(TEXT(" %ds %.0f/%.0f (%.1f)"), a + 1, Q[0][1] / FMath::Max(1., Q[0][0]), Q[1][1] / FMath::Max(1., Q[1][0]), Q[0][2] / FMath::Max(1., Q[0][0])); }
		UE_LOG(LogPF, Display, TEXT("PF25 after the kick-off, %s, defence/midfield from halfway (defenders' pace):%s"), t ? TEXT("the other side") : TEXT("who kicked off"), *L);
	}
	UE_LOG(LogPF, Display, TEXT("PF25 keepers as a shot is struck: %.1f m off the line (ball %.1f m from goal, %.1f shots a match), man through %.1f m (ball %.1f, %.1f a match), furthest %.1f m"), Av(A[1], A[0]), Av(A[5], A[0]), A[0] / Fn, Av(A[3], A[2]), Av(A[6], A[2]), A[2] / Fn, 0.01 * A[4]);
	const int64 Rb = A[10]; UE_LOG(LogPF, Display, TEXT("PF25 rebounds: %.2f balls a match kept out and not held; shot again within 4 s %.0f%%, goal %.0f%% (%lld, %.2f a match), out of play %.0f%%, his own %.0f%%, a defender's %.0f%%, nobody's %.0f%%; went in by itself after his touch %lld, a bend taken off %lld, turned past the post %lld, away from their man %lld"), Rb / Fn, Pc(A[12], Rb), Pc(A[13], Rb), A[13], A[13] / Fn, Pc(A[11], Rb), Pc(A[14], Rb), Pc(A[15], Rb), Pc(A[16], Rb), A[18], A[90], A[91], A[92]);
	for (int32 k = 1; k <= 2; ++k) { const int32 o = 20 + k * 5; UE_LOG(LogPF, Display, TEXT("PF25 keeper's ball %s: %lld (%.1f a match), a team-mate has it first %.0f%%, six seconds on it is still his side's %.0f%%, the ball %+.1f m up the pitch"), k == 1 ? TEXT("rolled, thrown or passed") : TEXT("kicked long"), A[o], A[o] / Fn, Pc(A[o + 1], A[o + 2]), Pc(A[o + 3], A[o]), double(A[o + 4]) / FMath::Max<int64>(1, A[o])); }
	UE_LOG(LogPF, Display, TEXT("PF25 gkdist25, what the short ball was worth as he got there (under 3.5, by halves, 7 and more): %lld %lld %lld %lld %lld %lld %lld %lld %lld; palmed past the post from further out %lld"), A[70], A[71], A[72], A[73], A[74], A[75], A[76], A[77], A[78], A[80]);
	UE_LOG(LogPF, Display, TEXT("PF25 keeper out of his area without the ball: %lld times (%.2f a match), %.1f s each; %lld with the ball within 30 m of his goal (%.2f a match), %lld of those more than 1.5 m over the line, %lld after running for a loose ball; a goal came of it %lld times"), A[100], A[100] / float(N), Av(A[101], A[100]), A[102], A[102] / float(N), A[103], A[105], A[104]);
	UE_LOG(LogPF, Display, TEXT("PF25 keeper's ball: long and straight out of play %lld of %lld (%.0f%%); short, as his man takes it the nearest of theirs is %.1f m away, nearer than 4 m %.0f%%; theirs first within 25 m of his goal %lld; as he lets it go his nearest team-mate is %.1f m away, nearer than 4 m %.0f%%"), A[93], A[30], Pc(A[93], A[30]), Av(A[81], A[94]), Pc(A[95], A[94]), A[96], Av(A[98], A[97]), Pc(A[99], A[97]));
	const int64 Al = A[42] + A[43] + A[44]; UE_LOG(LogPF, Display, TEXT("PF25 gkdist25: %lld balls, meant to roll %lld: rolled %.0f%%, thrown %.0f%%, long %.0f%%; an open side %.0f%%: played to that side %.0f%%, from that side of his area %.0f%%; let go %.1f m off his line after %.1f s"), Al, A[41], Pc(A[42], Al), Pc(A[43], Al), Pc(A[44], Al), Pc(A[45], A[49]), Pc(A[46], A[45]), Pc(A[47], A[45]), Av(A[48], A[49]), Av(A[50], A[49]));
}
