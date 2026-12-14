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
		const float Y = Pl.Pos.Y, R = 9.15f + 0.7f;
		if (Pl.Pos.Size() < R) Pl.Pos.X = -AttackDir(Pl.Team) * FMath::Sqrt(FMath::Max(1.f, R * R - Y * Y));
	}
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
	// no further than he gets in about three seconds
	const FVector2D Way = To - K.Pos; const float L = Way.Size(); if (L > 13.5f) To = K.Pos + Way * (13.5f / L);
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
		const bool bRoll = L <= 19.f; const float Tf = FMath::Clamp(L / 13.f, 0.5f, 2.f);
		if (Q.Pos.X * D > 0.f && Q.Pos.X * D > SecondLastX(1 - K.Team, D)) continue;   // offside
		float Open = 30.f, Ahead = 30.f; bool bShut = false;
		for (const FPFPlayer& E : P)
		{
			if (E.Team == K.Team || E.bSentOff || E.bKeeper) continue;
			Open = FMath::Min(Open, (float)FVector2D::Distance(E.Pos + E.Vel * (0.5f * Tf), Q.Pos));
			const float Al = (E.Pos.X - Q.Pos.X) * D; if (Al > 0.f && FMath::Abs(E.Pos.Y - Q.Pos.Y) < 4.f + 0.4f * Al) Ahead = FMath::Min(Ahead, Al);
			const float T = FMath::Clamp((float)FVector2D::DotProduct(E.Pos - K.Pos, To) / FMath::Max(1.f, L * L), 0.f, 1.f);
			if (T > 0.05f && FVector2D::Distance(E.Pos, K.Pos + To * T) < (bRoll ? 2.5f : T < 0.65f ? 1.2f : 2.5f) + 2.f * T) bShut = true;   // (a throw goes over a man in the first half of its way)
		}
		if (bShut || Open < (Q.Setup.Role == EPFRole::DEF ? 7.f : 8.f)) continue;
		const float V = 1.f + 0.22f * FMath::Min(Open - 7.f, 9.f) + 0.07f * FMath::Min(Up, 26.f) + 0.07f * FMath::Min(Ahead, 22.f) + (Gk25.Side != 0.f && Q.Pos.Y * Gk25.Side > 4.f ? 0.5f : 0.f) - (bRoll ? 0.f : 0.3f);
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
		const FVector2D W = At - From; const float L = W.Size(); if (L < 28.f) continue;
		if (L > 58.f) At = From + W * (58.f / L);                                                             // as far as he kicks it: the man comes back to it
		if (FMath::Abs(At.Y) > HalfWid - 3.f) At.Y = FMath::Sign((float)At.Y) * (HalfWid - 3.f);
		float Near = 12.f; int32 Crowd = 0, Help = 0; const FPFPlayer* Ne = nullptr;
		for (const FPFPlayer& E : P)
		{
			if (E.bSentOff || E.bKeeper || E.Index == Q.Index) continue; const float Dd = FVector2D::Distance(E.Pos + E.Vel * 0.6f, At);
			if (E.Team == K.Team) { Help += Dd < 11.f; continue; }
			Crowd += Dd < 8.f; if (Dd < Near) { Near = Dd; Ne = &E; }
		}
		const float V = 0.42f * FMath::Min(Near, 10.f) + 1.5f * T01(Q.Setup.Stats.Heading) - 0.45f * Crowd + 0.35f * FMath::Min(Help, 3) + 0.035f * FMath::Clamp((float)At.X * D + 12.f, 0.f, 34.f)
			+ (Side != 0.f ? (At.Y * Side > 5.f ? 1.8f : At.Y * Side < -8.f ? -1.2f : 0.f) : 0.f) + 0.45f * FMath::Clamp(Rng.Gauss(), -2.f, 2.f);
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
	if (K.Act != EPFAct::None) return true;
	float Near = 99.f; for (const FPFPlayer& E : P) if (E.Team != K.Team && !E.bSentOff) Near = FMath::Min(Near, (float)FVector2D::Distance(E.Pos + E.Vel * 0.3f, K.Pos));
	if (G0.T == 0.f) { G0.From = K.Pos; G0.bRoll = Rng.Unit() < 0.15f; D25[40]++; D25[41] += G0.bRoll; }
	G0.LookT -= Dt;
	if (G0.LookT <= 0.f) { G0.LookT = 0.2f; if (!G0.bThere) GkSide25(K, bHands); }
	G0.T += Dt;
	const FVector2D To = G0.To - K.Pos; const float Td = To.Size(), Rel = (K.Pos.X + D * HalfLen) * D;
	if (Td < 0.6f || (!bHands && Rel > 15.f)) G0.bThere = true;
	int32 Man = -1, Kind = 0; float V = GkShort25(K, Man, Kind);
	if (G0.bRoll && G0.T > 1.2f) { int32 Md = -1, Kd = 0; const float Vd = GkShort25(K, Md, Kd, true); if (Md >= 0 && Kd == 1) { Man = Md; Kind = Kd; V = Vd; } }
	// he runs first and looks up there. A roll when he means to (15 in 100) and a defender is on his own; a throw or a roll instead of the long ball
	// only when it is clearly the better ball, and before he is there only to a man with half the pitch in front of him
	static const float Clear = Tune(TEXT("pfgkshort="), 6.1f), Quick = Tune(TEXT("pfgkquick="), 6.3f), Hold = Tune(TEXT("pfgkhold25="), 5.2f);
	const bool bPress = !bHands && Near < 6.5f, bLate = bHands ? HoldT > Hold : G0.T > 2.2f, bChase = LastMinuteChase(K.Team) && G0.T > 0.5f, bThere = G0.bThere || bLate;
	const bool bShort = Man >= 0 && !bPress && ((G0.bRoll && G0.T > 1.2f && P[Man].Setup.Role == EPFRole::DEF) || (V > Clear && bThere) || (V > Quick && G0.T > 2.f && Kind == 2 && P[Man].Setup.Role != EPFRole::DEF));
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
		if (bLog) UE_LOG(LogPF, Display, TEXT("PFGK25 %s %s: start %.1f,%.1f to %.1f,%.1f now %.1f,%.1f side %.0f gain %.1f turns %d, T %.2f held %.2f there %d late %d press %d, short %d worth %.1f kind %d"), bHands ? TEXT("hands") : TEXT("feet"), bShort ? TEXT("short") : TEXT("long"), (G0.From.X + D * HalfLen) * D, G0.From.Y, (G0.To.X + D * HalfLen) * D, G0.To.Y, Rel, K.Pos.Y, G0.Side, G0.Gain, G0.Turns, G0.T, HoldT, G0.bThere, bLate, bPress, Man, V, Kind);
		D25[48] += int64(Rel * 100.f); D25[49]++; D25[50] += int64((bHands ? HoldT : G0.T) * 100.f);
		return true;
	}
	// with the ball to the open side of his area: a jog, slower over the last steps
	static const float JogV = Tune(TEXT("pfgkjog="), 4.6f);
	const float Jog = FMath::Min(1.f, JogV / FMath::Max(3.f, K.A.MaxSpeed * 0.85f * 0.8f));   // (a man on the ball runs at 0.8 of his pace)
	if (G0.T > 0.15f) K.Wish = SafeN(To) * FMath::Min(Jog, FMath::Clamp(Td / 2.f, 0.25f, 1.f));
	return true;
}

// ------------------------------------------------------------------------------------------------ sims: what came of it (no rule reads this)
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
	if (bPar) { const int32 At = 1 - P[Ball.LastTouch].Team; if (A.Reb < 0) D25[10]++; else D25[17]++; A.Reb = At; A.RebT = 0.f; A.RebSc = Score[At]; A.bRebShot = false; }
	else if (A.Reb >= 0)
	{
		A.RebT += Dt; int32 End = 0;
		if (Score[A.Reb] > A.RebSc) End = 13; else if (Phase != EPFPhase::Play) End = 11; else if (KeeperHolding() && P[Ball.Owner].Team != A.Reb) End = 14; else if (Ball.Owner >= 0 && P[Ball.Owner].Team != A.Reb) End = 15; else if (A.RebT > 4.f) End = 16;
		if (End) { D25[End]++; A.Reb = -1; }
	}
	// the keeper plays it out: who has it next, who has it six seconds on, and whether a goal comes of it
	if (P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].bKeeper && Ball.Owner < 0 && KickN != A.DistBy && (Ball.LastKind == int32(EPFKick::Throw) || Ball.LastKind == int32(EPFKick::Punt) || Ball.LastKind == int32(EPFKick::Clear) || Ball.LastKind == int32(EPFKick::Pass)) && (StepKind != Ball.LastKind || StepTouch != Ball.LastTouch) && ComputersTeam(Ball.LastTeam))
	{ A.DistBy = KickN; A.DistT = 0.f; A.DistKind = 1 + (Ball.LastKind == int32(EPFKick::Punt) || Ball.LastKind == int32(EPFKick::Clear) ? 1 : 0); A.DistSide = Ball.LastTeam; A.bDist1 = false; D25[20 + A.DistKind * 5]++; }
	else if (A.DistKind > 0)
	{
		A.DistT += Dt; const int32 o = 20 + A.DistKind * 5, Tm = int32(A.DistSide);
		if (!A.bDist1 && Ball.Owner >= 0 && !P[Ball.Owner].bKeeper) { A.bDist1 = true; D25[o + 1] += P[Ball.Owner].Team == Tm; D25[o + 2]++; }
		if (A.DistT > 6.f || Phase != EPFPhase::Play) { D25[o + 3] += (Ball.Owner >= 0 ? P[Ball.Owner].Team : Ball.LastTeam) == Tm; D25[o + 4] += int64(Ball.Pos.X * AttackDir(Tm)); A.DistKind = 0; }
	}
	// every kick-off as it is taken: a defender, a midfielder, a forward or a keeper out of his place
	static EPFPhase Was = EPFPhase::Play; static const FPFMatch* Wm = nullptr; static int32 WasRT = -1;
	if (Phase == EPFPhase::PreKick && (Was != EPFPhase::PreKick || Wm != this)) KickoffLook25(nullptr);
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
	UE_LOG(LogPF, Display, TEXT("PF25 keepers as a shot is struck: %.1f m off the line (ball %.1f m from goal, %.1f shots a match), man through %.1f m (ball %.1f, %.1f a match), furthest %.1f m"), Av(A[1], A[0]), Av(A[5], A[0]), A[0] / Fn, Av(A[3], A[2]), Av(A[6], A[2]), A[2] / Fn, 0.01 * A[4]);
	const int64 Rb = A[10]; UE_LOG(LogPF, Display, TEXT("PF25 rebounds: %.2f balls a match kept out and not held; shot again within 4 s %.0f%%, goal %.0f%% (%lld, %.2f a match), out of play %.0f%%, his own %.0f%%, a defender's %.0f%%, nobody's %.0f%%"), Rb / Fn, Pc(A[12], Rb), Pc(A[13], Rb), A[13], A[13] / Fn, Pc(A[11], Rb), Pc(A[14], Rb), Pc(A[15], Rb), Pc(A[16], Rb));
	for (int32 k = 1; k <= 2; ++k) { const int32 o = 20 + k * 5; UE_LOG(LogPF, Display, TEXT("PF25 keeper's ball %s: %lld (%.1f a match), a team-mate has it first %.0f%%, six seconds on it is still his side's %.0f%%, the ball %+.1f m up the pitch"), k == 1 ? TEXT("rolled, thrown or passed") : TEXT("kicked long"), A[o], A[o] / Fn, Pc(A[o + 1], A[o + 2]), Pc(A[o + 3], A[o]), double(A[o + 4]) / FMath::Max<int64>(1, A[o])); }
	UE_LOG(LogPF, Display, TEXT("PF25 gkdist25, what the short ball was worth as he got there (under 3.5, by halves, 7 and more): %lld %lld %lld %lld %lld %lld %lld %lld %lld; palmed past the post from further out %lld"), A[70], A[71], A[72], A[73], A[74], A[75], A[76], A[77], A[78], A[80]);
	const int64 Al = A[42] + A[43] + A[44]; UE_LOG(LogPF, Display, TEXT("PF25 gkdist25: %lld balls, meant to roll %lld: rolled %.0f%%, thrown %.0f%%, long %.0f%%; an open side %.0f%%: played to that side %.0f%%, from that side of his area %.0f%%; let go %.1f m off his line after %.1f s"), Al, A[41], Pc(A[42], Al), Pc(A[43], Al), Pc(A[44], Al), Pc(A[45], A[49]), Pc(A[46], A[45]), Pc(A[47], A[45]), Av(A[48], A[49]), Av(A[50], A[49]));
}
