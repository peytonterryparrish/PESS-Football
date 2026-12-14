// Proper Football v0.23.1 - the keeper comes off his line, and judges crosses.
//
// Owner (2026-12-13): the keepers have to look natural and professional: as a man gets through and into the area he comes off his
// line and narrows the angle between the posts, sets himself before the shot, judges when to go and when to hold, and smothers the
// ball at the man's feet; on corners and crosses he decides to stay, to catch or to punch by the ball's flight and who is near it.
// The man through can still beat him: round him, over him, or past him.
//
// switch gkout24 (-pfnogkout24: as v0.23.0)
//   Through24     how clear a man's way to goal is (a defender goal-side in his path covers it)
//   AngleSpot24   a spot on the line that halves the angle between the posts, so many metres out
//   KeeperOut24   where he stands, when he comes, how fast, when he stops (set for the shot), when he goes down at the man's feet, when
//                 he runs out to a loose ball, and the way back once he is beaten. Never more than 8.5 m out but for a ball he is first to
//   GkSmother24   the dive at his feet: where he believed the ball would be when he went. A late cut takes it round him
//   CarrierOneV24 the computer's man through on him: shoots early, goes round him or chips him
//   Come24        (switch gkcome24, v0.23.2) he comes only to a man who is coming himself
// switch gkcross24 (-pfnogkcross24)
//   KeeperCross24 one decision for each ball in the air near his goal: catch, punch or stay
//   KeeperClaim24 the catch and the punch themselves, before anybody's header
// The measurements: PFTest24.cpp (-pf24test=).
#include "PFMatch.h"
#include "PFCore.h"
#include "PFMoves.h"
#include "PFBallPlay.h"
#include "PFSprites.h"
#include "Misc/CommandLine.h"

namespace PFKeeper24N
{
	constexpr float HalfLen = 52.5f, GoalHalf = 3.66f, G = 13.f;   // as PFMatch.cpp
	inline float T01(uint8 S) { const float R = 62.f + (float(S) - 62.f) * 1.35f; return FMath::Clamp((R - 1.f) / 98.f, 0.f, 1.f); }
	inline FVector2D SafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	inline FVector2D Rot(FVector2D V, float Deg) { const float R = FMath::DegreesToRadians(Deg), C = FMath::Cos(R), S = FMath::Sin(R); return FVector2D(V.X * C - V.Y * S, V.X * S + V.Y * C); }
	inline FVector2D V2(const FVector& V) { return FVector2D(V.X, V.Y); }
	inline float KqOf(const FPFPlayer& K) { return 0.65f * T01(K.Setup.Stats.Keeping) + 0.35f * T01(K.Setup.Stats.Reactions); }
	float Tune(const TCHAR* K, float D) { float V = D; FParse::Value(FCommandLine::Get(), K, V); return V; }

	// how far off his line he comes against a man through, by how far from goal the ball is
	float OutFor(float Db)
	{
		static const float D[] = { 2.f, 4.f, 7.f, 10.f, 13.f, 16.5f, 20.f, 24.f, 28.f, 34.f };
		static const float O[] = { 1.f, 2.2f, 4.4f, 6.6f, 7.8f, 8.2f, 6.8f, 5.2f, 4.0f, 3.0f };
		if (Db <= D[0]) return O[0];
		for (int32 i = 1; i < 10; ++i) if (Db < D[i]) return FMath::Lerp(O[i - 1], O[i], (Db - D[i - 1]) / (D[i] - D[i - 1]));
		return O[9];
	}
}
using namespace PFKeeper24N;

bool FPFMatch::Out24() { static const bool b = PF::Ship(TEXT("gkout24")); return b; }
bool FPFMatch::Come24() { static const bool b = PF::Ship(TEXT("gkcome24")); return b; }
bool FPFMatch::Cross24() { static const bool b = PF::Ship(TEXT("gkcross24")); return b; }

float FPFMatch::Through24(FVector2D At, int32 AtkTeam, float* OutHelp) const
{
	const FVector2D Goal = GoalCentre(AtkTeam, true);
	const float Dg = FVector2D::Distance(At, Goal); const FVector2D L = SafeN(Goal - At);
	float Cover = 0.f, Help = 99.f;
	for (const FPFPlayer& D : P)
	{
		if (D.Team == AtkTeam || D.bKeeper || D.bSentOff || D.Act == EPFAct::Fall || D.Act == EPFAct::Slide) continue;
		const FVector2D R = D.Pos + D.Vel * 0.15f - At; const float Al = FVector2D::DotProduct(R, L), La = FMath::Abs(FVector2D::CrossProduct(L, R));
		Help = FMath::Min(Help, (float)R.Size());
		if (Al < 0.6f || Al > Dg) continue;
		Cover = FMath::Max(Cover, FMath::Clamp(1.f - (La - 1.1f - 0.16f * Al) / 1.5f, 0.f, 1.f));
	}
	if (OutHelp) *OutHelp = Help;
	return 1.f - Cover;
}

FVector2D FPFMatch::AngleSpot24(int32 KTeam, FVector2D At, float Out) const
{
	const FVector2D Goal = GoalCentre(KTeam, false); const float In = AttackDir(KTeam);
	const FVector2D A = SafeN(Goal + FVector2D(0, GoalHalf) - At), B = SafeN(Goal - FVector2D(0, GoalHalf) - At), M = SafeN(A + B, SafeN(Goal - At));
	FVector2D X0 = Goal;
	if (FMath::Abs(M.X) > 0.05) X0.Y = FMath::Clamp(float(At.Y + M.Y * (Goal.X - At.X) / M.X), -GoalHalf * 0.85f, GoalHalf * 0.85f);
	FVector2D S = X0 + SafeN(At - X0, FVector2D(In, 0)) * Out;
	if ((S.X - Goal.X) * In < 0.5) S.X = Goal.X + In * 0.5f;
	S.Y = FMath::Clamp(float(S.Y), -GoalHalf - Out * 0.7f, GoalHalf + Out * 0.7f);
	return S;
}

// off his line, or at home in it: sets his run for this tick. False: not his business (the old way)
bool FPFMatch::KeeperOut24(FPFPlayer& K, float Dt)
{
	const FVector2D Goal = GoalCentre(K.Team, false), BallG = V2(Ball.Pos);
	const float In = AttackDir(K.Team), Db = FVector2D::Distance(BallG, Goal), KOut = FVector2D::Distance(K.Pos, Goal);
	K.GkGoT -= Dt;
	// ---- whose ball it is, and where
	if (Ball.Owner >= 0) { K.bGkRush = false; K.GkTh = P[Ball.Owner].Team != K.Team ? Ball.Owner : -1; K.GkThAt = BallG; K.GkThT = 0.f; K.GkThZ = 0.f; K.GkSeeT = 0.f; }
	else if (Db > 46.f || PathPos.Num() == 0) { K.bGkRush = false; K.GkTh = -1; }
	else
	{
		K.GkThT = FMath::Max(0.f, K.GkThT - Dt); K.GkSeeT -= Dt;
		if (K.GkSeeT <= 0.f)
		{
			K.GkSeeT = 0.05f;
			float To = 99.f, Tm = 99.f, Tk = 99.f; int32 O1 = -1; FVector2D Ao = BallG, Ak = BallG;
			for (const FPFPlayer& O : P)
			{
				if (O.bKeeper || O.bSentOff || O.Act == EPFAct::Fall) continue;
				FVector2D A; float T = 99.f; InterceptFor(O, A, T, O.A.ReactSec * 0.5f, 1.7f);
				if (O.BoostT > 0.f) T *= 0.92f;
				if (O.Team == K.Team) Tm = FMath::Min(Tm, T); else if (T < To) { To = T; O1 = O.Index; Ao = A; }
			}
			// he goes for it himself when he is clearly first, inside his area: the further out, the surer he has to be (out there he
			// leaves an empty goal behind him)
			const bool bK = InterceptFor(K, Ak, Tk, K.bGkRush ? 0.f : K.A.KeeperReact + 0.04f, 2.2f);
			const float Dk = FVector2D::Distance(Ak, Goal), Need = 0.10f + 0.014f * FMath::Max(0.f, Dk - 6.f) - (K.bGkRush ? 0.14f : 0.f);
			bool bGo = bK && InOwnBox(K.Team, Ak + FVector2D(In * 0.6f, 0.f)) && Tk < To - Need;
			if (bGo && Tm < Tk - 0.15f && To > Tm + 0.7f && Dk > 5.5f) bGo = false;   // his own man is there in good time
			if (bGo && Tk > 1.6f && Db > 24.f) bGo = false;                           // not yet
			if (bGo && !K.bGkRush) D24[0]++;
			K.bGkRush = bGo;
			if (!bGo && To < Tm - 0.10f && To < 2.6f) { K.GkTh = O1; K.GkThAt = Ao; K.GkThT = To; K.GkThZ = PathPos[FMath::Clamp(FMath::RoundToInt(To / PathDt), 0, PathPos.Num() - 1)].Z; } else K.GkTh = -1;
		}
		if (K.bGkRush)
		{
			FVector2D At; float T = 99.f; InterceptFor(K, At, T, 0.f, 2.2f);
			const FVector2D To = At - K.Pos; const float Td = To.Size();
			K.bSprint = Td > 1.2f; K.bSettled = false; K.GkWindT = 0.f;
			K.Wish = Td > 0.15f ? SafeN(To) * FMath::Clamp(Td / 0.8f, 0.4f, 1.f) : FVector2D::ZeroVector;
			return true;
		}
	}
	const int32 Th = K.GkTh;
	const FVector2D At = Th >= 0 ? K.GkThAt : BallG;
	const float Da = FVector2D::Distance(At, Goal), Gap = FVector2D::Distance(K.Pos, BallG);
	float Help = 99.f, Thru = 0.f;
	if (Th >= 0 && Da < 36.f && (At.X - Goal.X) * In > 0.5) Thru = Through24(At, 1 - K.Team, &Help);
	// v0.23.2 (Fable's first review: he stood on the edge of the six-yard box for twenty seconds while a man stood with the ball 20 m
	// out): a man who is not coming is not through. With a defender by him, or standing still outside the area, he stays at home
	if (Come24() && Thru > 0.f)
	{
		const FPFPlayer& A = P[Th]; const FVector2D Tg = SafeN(Goal - A.Pos);
		const float Ap = Ball.Owner == Th ? FVector2D::DotProduct(A.Vel, Tg) : 3.f;   // on his way to a loose ball: he is coming
		K.GkApp += (Ap - K.GkApp) * FMath::Min(1.f, Dt * 4.f);
		const float Slow = FMath::Clamp((3.2f - K.GkApp) / 2.2f, 0.f, 1.f) * FMath::Clamp((Da - 12.5f) / 4.f, 0.f, 1.f), Near = FMath::Clamp((4.2f - Help) / 2.f, 0.f, 1.f);
		Thru *= 1.f - Slow * (0.5f + 0.5f * Near);
	}
	K.GkThru += (Thru - K.GkThru) * FMath::Min(1.f, Dt * (Thru > K.GkThru ? 9.f : 5.f));
	// ---- where he stands: at home by the ball's distance, further out the clearer the man's way is
	const float HomeD = Db > 50.f ? FMath::Min(6.f + (Db - 50.f) * (AttackOn() ? 0.27f : 0.15f), AttackOn() ? 17.f : 11.f) : Angle25() ? KeeperHome25(Db) : FMath::Clamp(Db * 0.14f, 1.f, 6.f);   // (v0.25 gkangle25, PFRun25.cpp)
	float Out = HomeD;
	if (K.GkThru > 0.02f && Th >= 0)
	{
		const float Wide = FMath::Atan2(FMath::Abs((float)At.Y), FMath::Max(0.5f, FMath::Abs((float)(At.X - Goal.X))));
		float Full = (Angle25() ? KeeperOutFor25(Da) : OutFor(Da)) * FMath::Clamp(1.f - (Wide - 0.65f) / 0.9f, 0.35f, 1.f);
		// a second man free in the middle: he does not sell himself to the first
		for (const FPFPlayer& O : P)
			if (O.Team != K.Team && !O.bKeeper && !O.bSentOff && O.Index != Th && FVector2D::Distance(O.Pos, Goal) < 15.f && FMath::Abs(O.Pos.Y - At.Y) > 3.5f
				&& (At.X - O.Pos.X) * In > -2.f && Through24(O.Pos, 1 - K.Team) > 0.6f) { Full *= 0.72f; break; }
		// v0.23.2: a ball he cannot get to himself, about to be headed or volleyed: near his line, to have time for it
		if (Come24() && Ball.Owner < 0 && K.GkThZ > 0.9f) Full = FMath::Min(Full, 3.2f);
		Out = FMath::Lerp(HomeD, FMath::Max(Full, FMath::Min(HomeD, 3.f)), FMath::Clamp(K.GkThru, 0.f, 1.f));
	}
	const bool bPast = Th >= 0 && Ball.Owner == Th && KOut > Db - 0.1f && Db < 24.f;   // the man is past him: back to his goal as fast as he can
	if (bPast) Out = FMath::Min(1.2f, Db * 0.35f);
	Out = FMath::Clamp(Out, 0.6f, FMath::Max(0.7f, Da - 1.1f));
	const FVector2D Spot = AngleSpot24(K.Team, At, Out), To = Spot - K.Pos; const float Td = To.Size();
	// ---- the man winds up: he stops and is set for it
	const FPFPlayer* O = Th >= 0 ? &P[Th] : nullptr;
	const bool bWind = O && Ball.Owner == Th && Db < 30.f && ((O->Act == EPFAct::Clip && !O->bEventFired && (O->PendingKick == EPFKick::Shot || O->PendingKick == EPFKick::Chip))
		|| (Th == Human && !Setup.bWatchOnly && O->bCharging && O->Charge > 0.12f));
	K.GkWindT = bWind ? K.GkWindT + Dt : 0.f;
	const bool bSet = K.GkWindT > K.A.KeeperReact * 0.6f + 0.03f;
	// ---- down at his feet: only close, only in his area, and not as soon as he can: the nearer the man and the looser the ball, the likelier
	if (O && K.Act == EPFAct::None && K.NoTouch <= 0.f && Gap < 3.5f && Ball.Pos.Z < 0.8f && InOwnBox(K.Team, BallG) && !bPast && K.GkGoT <= 0.f)
	{
		K.GkGoT = Rng.Range(0.07f, 0.11f);
		const bool bHas = Ball.Owner == Th;
		const float Loose = bHas ? FMath::Clamp(((float)FVector2D::Distance(BallG, O->Pos) - 0.55f) / 0.9f, 0.f, 1.f) : 1.f;
		const FVector2D Kd = SafeN(K.Pos - O->Pos); const float Side = FMath::Abs((float)FVector2D::CrossProduct(Kd, O->Vel)), Close = FMath::Max(0.f, (float)FVector2D::DotProduct(O->Vel - K.Vel, Kd));
		float Pg = Gap < 1.4f ? 0.80f : Gap < 2.0f ? 0.45f : Gap < 2.7f ? 0.16f : 0.03f;
		Pg += 0.22f * Loose + 0.03f * FMath::Min(6.f, Close) * (Gap < 2.7f ? 1.f : 0.4f) + (Side > 3.f && Gap < 2.6f ? 0.2f : 0.f);
		if (Help < 2.5f && Gap > 1.7f) Pg *= 0.45f;          // a defender is at him: he holds and lets him work
		if (K.GkThru < 0.4f && Gap > 1.5f) Pg *= 0.3f;
		if (bSet) Pg = Gap < 2.3f ? 1.f : 0.f;                 // the shot comes: from here he spreads himself at it, from further off he stays on his feet
		static const float GoK = Tune(TEXT("pfgkgo="), 1.f);
		if (!bHas && !(Gap < 2.1f && K.GkThT < 0.35f && V2(Ball.Vel).Size() < 13.f)) Pg = 0.f;
		if (Rng.Unit() < Pg * GoK) { GkGoDown24(K, *O); return true; }
	}
	// ---- how he moves
	const bool bHot = O && K.GkThru > 0.3f && Da < 30.f;
	if (bPast) { K.bSettled = false; K.bSprint = true; K.Wish = Td > 0.2f ? SafeN(To) : FVector2D::ZeroVector; }
	else if (bSet) { K.bSettled = true; K.Wish = FVector2D::ZeroVector; }
	else if (bHot)
	{
		K.bSettled = Td < 0.18f;
		// quickly while the ball is out of playing distance, then small steps: he must be able to stop or go either way
		const float Lim = Gap > 7.5f ? 1.f : Gap > 4.6f ? 0.62f : 0.42f;
		K.bSprint = Gap > 8.f && Td > 1.5f;
		K.Wish = K.bSettled ? FVector2D::ZeroVector : SafeN(To) * FMath::Min(Lim, FMath::Clamp(Td / 1.1f, 0.2f, 1.f));
	}
	else
	{
		// v0.24 gkhome24: with the ball far off he does not shuffle for every metre it moves; near his goal and out of place he runs back
		static const bool bHome = PF::Ship(TEXT("gkhome24"));
		const float Go = Db < 26.f ? 0.6f : !bHome ? 1.1f : Db < 38.f ? 1.5f : 2.6f;
		if (K.bSettled) K.bSettled = Td < Go; else if (Td < 0.2f) K.bSettled = true;
		K.bSprint = Td > (bHome && Db < 28.f && KOut > Out + 1.f ? 2.2f : 6.f) && Db < 45.f;   // a long way from home
		K.Wish = K.bSettled || Td < 0.05f ? FVector2D::ZeroVector : SafeN(To) * FMath::Clamp(Td / (Db < 30.f ? 2.f : 3.f), 0.2f, 1.f);
	}
	if (K.bSettled)
	{
		const FVector2D Fb = SafeN(BallG - K.Pos); const float An = FMath::RadiansToDegrees(FMath::Atan2(FVector2D::CrossProduct(K.Facing, Fb), FVector2D::DotProduct(K.Facing, Fb)));
		K.Facing = SafeN(Rot(K.Facing, FMath::Clamp(An, -720.f * Dt, 720.f * Dt)), Fb);
	}
	return true;
}

// he goes: at where he believes the ball will be as he gets there, from what he saw of the man a moment ago
void FPFMatch::GkGoDown24(FPFPlayer& K, const FPFPlayer& O)
{
	const FVector2D BallG = V2(Ball.Pos); const float Q = KqOf(K);
	FVector2D Pred = BallG + V2(Ball.Vel) * 0.2f;
	if (Ball.Owner == O.Index && CarHistP.Num() == 64)
	{
		const float Lag = 0.05f + 0.18f * (1.f - Q) + 0.14f * FMath::Max(0.f, DribbleSkill(O.Setup.Stats) - Q);
		const int32 Back = FMath::Clamp(FMath::RoundToInt(Lag * 120.f), 0, 63), Idx = ((CarHead - 1 - Back) % 64 + 64) % 64;
		Pred = CarHistP[Idx] + CarHistV[Idx] * (Lag + 0.2f) + SafeN(CarHistV[Idx], O.Facing) * 0.45f;
	}
	const FVector2D To = Pred - K.Pos, D = SafeN(To, SafeN(BallG - K.Pos));
	StartClip(K, TEXT("gk_smother")); K.Act = EPFAct::Dive; K.ActLen = FMath::Max(K.ActLen, 0.86f);
	K.DiveDir = D * 0.3f; K.Facing = D; K.Vel = FVector2D::ZeroVector; K.bSettled = false; K.ReactWait = 0.f;
	K.GkGoDir = D; K.GkGoLen = FMath::Clamp((float)To.Size() - 0.5f, 0.3f, 2.1f); K.bGkTry = false;
	D24[1]++;
}

// on his way down at the man's feet and lying there: the ball within his hands or his body is his, or knocked away, or (once) missed
void FPFMatch::GkSmother24(FPFPlayer& K, float Dt)
{
	constexpr float Mv = 0.32f;
	if (K.ActT < Mv) K.Pos += K.GkGoDir * (K.GkGoLen * 2.f * (1.f - K.ActT / Mv) / Mv * Dt);
	K.Vel = FVector2D::ZeroVector;
	if (Ball.Owner == K.Index || K.NoTouch > 0.f || K.ActT < 0.05f || K.ActT > 0.60f || Ball.Pos.Z > 1.15f || Phase != EPFPhase::Play) return;
	if (Ball.Owner >= 0 && P[Ball.Owner].Team == K.Team) return;
	if (Ball.Owner < 0 && Ball.bBeatsKeeper && Ball.LastKind == int32(EPFKick::Shot) && Ball.LastTeam != K.Team) return;
	const float Q = KqOf(K); const FVector2D B = V2(Ball.Pos);
	// his body across the ball's way: a metre from his hips to his hands
	const float Al = FMath::Clamp((float)FVector2D::DotProduct(B - K.Pos, K.GkGoDir), -0.1f, 0.9f);
	const float Off = FVector2D::Distance(B, K.Pos + K.GkGoDir * Al);
	static const float Arm = Angle25() ? Tune(TEXT("pfgkarm25="), 0.07f) : 0.f;
	if (Off > (Ball.bSaved ? 0.95f : 0.40f + Arm + 0.22f * Q)) return;
	const bool bBox = InOwnBox(K.Team, B);
	auto Hold = [&]() { GiveKeeperHands(K); K.ActLen = FMath::Max(K.ActLen, K.ActT + 0.55f); SetBanner(TEXT("SAVE!"), 0.8f); Sfx.Add(TEXT("catch")); Diag[2]++; D24[2]++; };
	auto Knock = [&](float Sp)
	{
		const float Sd = FMath::Abs(B.Y) > 0.6 ? FMath::Sign((float)B.Y) : (Rng.Unit() < 0.5f ? -1.f : 1.f);
		const FVector2D D = SafeN(FVector2D(AttackDir(K.Team) * Rng.Range(0.25f, 0.9f), Sd));
		Ball.Owner = -1; Ball.Vel = FVector(D * Sp, 0.8f); Ball.LastTouch = K.Index; Ball.LastTeam = K.Team; Ball.LastKind = 18; Ball.bBeatsKeeper = Ball.bSaved = false; Ball.Curl = 0.f; Ball.Guide = -1;
		K.NoTouch = 0.45f; SetBanner(TEXT("SAVE!"), 0.8f); Sfx.Add(TEXT("crowd_ooh")); Sfx.Add(TEXT("kick_pass")); Diag[2]++; D24[3]++;
	};
	if (Ball.Owner >= 0)
	{
		if (K.bGkTry) return;
		K.bGkTry = true;
		FPFPlayer& O = P[Ball.Owner];
		const float Ds = DribbleSkill(O.Setup.Stats), Loose = FMath::Clamp(((float)FVector2D::Distance(B, O.Pos) - 0.55f) / 0.9f, 0.f, 1.f);
		// how squarely he meets it: the nearest the ball comes to his body as it runs on (not where it first came within his arms)
		float Near = Off; for (int32 i = 1; i <= 5; ++i) { const FVector2D Bn = B + O.Vel * (0.03f * i); const float An = FMath::Clamp((float)FVector2D::DotProduct(Bn - K.Pos, K.GkGoDir), -0.1f, 0.9f); Near = FMath::Min(Near, (float)FVector2D::Distance(Bn, K.Pos + K.GkGoDir * An)); }
		static const float WinK = Tune(TEXT("pfgkwin="), 0.90f) + (Angle25() ? Tune(TEXT("pfgkwin25="), 0.08f) : 0.f);   // v0.25 gkangle25: out this far he has to win it there
		if (bBox && Rng.Unit() < FMath::Clamp(WinK - 0.45f * Near / FMath::Max(0.2f, 0.40f + 0.22f * Q) + 0.36f * (Q - Ds) + 0.2f * Loose, 0.25f, 0.96f))
		{
			O.NoTouch = 0.55f; if (O.Vel.Size() > 1.5) O.HopT = 0.36f;
			if (Rng.Unit() < 0.35f + 0.45f * Q) Hold(); else Knock(Rng.Range(6.f, 9.f));
		}
		else { D24[4]++; if (O.Vel.Size() > 1.5) O.HopT = 0.36f; K.NoTouch = FMath::Max(K.NoTouch, 0.5f); }   // over his arms and on
		return;
	}
	const float Sp = Ball.Vel.Size();
	if (bBox && CanHandle(K) && (Sp < 10.f || Rng.Unit() < 0.15f + 0.35f * Q)) Hold(); else Knock(FMath::Clamp(Sp * 0.4f, 5.f, 10.f));
}

// the computer's man through on the keeper. True: his run (or his strike) is set here
bool FPFMatch::CarrierOneV24(FPFPlayer& Pl, float Dt)
{
	if (!Out24()) return false;
	const FVector2D Goal = GoalCentre(Pl.Team, true), B = V2(Ball.Pos); const float DG = FVector2D::Distance(B, Goal);
	const FPFPlayer* K = nullptr; for (const FPFPlayer& Q : P) if (Q.bKeeper && Q.Team != Pl.Team && !Q.bSentOff) K = &Q;
	if (!K || DG > 34.f || FMath::Abs(Pl.Pos.Y) > 15.f || Pl.bKeeper) { Pl.OneV = 0; return false; }
	float Help = 99.f; const float Th = Through24(B, Pl.Team, &Help);
	const float Gap = FVector2D::Distance(K->Pos, B), KOut = FVector2D::Distance(K->Pos, Goal), Ang = FMath::Atan2(FMath::Abs((float)Pl.Pos.Y), FMath::Max(0.3f, FMath::Abs((float)(Goal.X - Pl.Pos.X))));
	if (Th > 0.6f && Gap > 8.f && DG > 14.f && Help > 1.0f && Pl.Act == EPFAct::None) { Pl.OneV = 0; Pl.Wish = SafeN(Goal - Pl.Pos); Pl.AIDir = Pl.Wish; Pl.bSprint = true; return true; }   // nobody in his way: on at goal
	if (Th < 0.35f || Gap > 10.f) { Pl.OneV = 0; return false; }
	if (Pl.OneV == 0 && (Th < 0.55f || KOut < 2.2f)) return false;
	const float Sh = T01(Pl.Setup.Stats.Shooting), Dr = DribbleSkill(Pl.Setup.Stats); const bool bFree = Pl.Act == EPFAct::None;
	const FVector2D Kd = SafeN(K->Pos - B), Ln = SafeN(Goal - Pl.Pos); const float KSide = FVector2D::CrossProduct(Ln, K->Pos - Pl.Pos);
	const bool bPast = DG < KOut - 0.1f || (K->Act == EPFAct::Dive && FMath::Abs((float)FVector2D::CrossProduct(SafeN(Goal - B), K->Pos - B)) > 1.0f);
	Pl.OneVT += Dt;
	if (Pl.OneV == 0)
	{
		const float U = Rng.Unit(), Wr = 0.20f + 0.32f * Dr, Wc = KOut > 5.f && DG > 9.f ? 0.08f + 0.14f * Sh : 0.f;
		Pl.OneV = U < Wr ? 2 : U < Wr + Wc ? 3 : 1; Pl.OneVT = 0.f; Pl.OneVGap = Rng.Range(3.0f, 5.8f);
		Pl.OneVSide = FMath::Abs(KSide) > 0.35f ? -FMath::Sign(KSide) : (Rng.Unit() < 0.5f ? -1.f : 1.f);   // the side of the keeper with more room
		D24[4 + Pl.OneV]++;
	}
	auto Strike = [&](EPFKick Kind, float Y, float Pow) { StartClip(Pl, Kind == EPFKick::Chip ? TEXT("lob") : TEXT("shot"), Kind); Pl.KickAim = Goal + FVector2D(0, Y); Pl.KickPower = Pow; Pl.KickTarget = -1; Pl.OneV = 0; Pl.AIThink = 0.3f; };
	// the side of the goal with more room beside the keeper, seen from the ball
	auto Open = [&]() { const float Dk = FMath::Max(0.5f, FMath::Abs((float)(K->Pos.X - B.X))), Yl = B.Y + (K->Pos.Y - B.Y) * FMath::Abs((float)(Goal.X - B.X)) / Dk; return Yl > 0.f ? -1.f : 1.f; };
	Pl.Wish = Ln; Pl.bSprint = Help > 0.8f && Gap > 5.f; Pl.AIDir = Ln;
	if (bPast && bFree && Ang < 1.35f && DG < 16.f)
	{
		const float S = FMath::Abs((float)(K->Pos.Y - Goal.Y)) > 0.4f ? -FMath::Sign((float)(K->Pos.Y - Goal.Y)) : -FMath::Sign((float)B.Y + 0.01f);
		Strike(EPFKick::Shot, S * Rng.Range(0.6f, 2.2f), Rng.Range(0.45f, 0.7f)); return true;
	}
	const bool bForced = Help < 1.1f || DG < 6.f || Ang > 1.0f;
	if (Pl.OneV == 3 && Gap < 6.8f && Gap > 2.6f && KOut > 4.2f && bFree) { Strike(EPFKick::Chip, Rng.Range(-1.4f, 1.4f), 0.7f); return true; }
	if (Pl.OneV == 2)
	{
		if (Gap < 2.9f || (K->Act == EPFAct::Dive && Gap < 3.5f))
		{
			// the cut: across him and on past him
			Pl.Wish = SafeN(Rot(Kd, Pl.OneVSide * 64.f)); Pl.AIDir = Pl.Wish; Pl.bSprint = true; Pl.OneVT = FMath::Max(Pl.OneVT, 5.f);
			if (Pl.OneVT > 5.8f && bFree) Strike(EPFKick::Shot, Open() * Rng.Range(1.6f, 3.1f), 0.8f);
			return true;
		}
		if (!bForced) return true;
	}
	if (bFree && (Gap < Pl.OneVGap || bForced || Pl.OneVT > 2.5f) && DG < 20.f && Ang < 1.25f)
		Strike(EPFKick::Shot, (Rng.Unit() < 0.55f + 0.4f * Sh ? Open() : -Open()) * Rng.Range(1.7f, GoalHalf - 0.45f), Rng.Range(0.6f, 1.f));
	return true;
}

// ------------------------------------------------------------------------------------------------ crosses
// a ball in the air near his goal: one decision for each touch of it. True: he is on his way to it
bool FPFMatch::KeeperCross24(FPFPlayer& K, float Dt)
{
	const int64 Ev = BallEvent24();
	if (Ball.Owner >= 0 || PathPos.Num() < 3) { K.GkCross = -1; K.GkCrossEv = -1; return false; }
	const float Q = KqOf(K);
	if (K.GkCrossEv != Ev) { K.GkCrossEv = Ev; K.GkCross = -1; K.GkCrossReact = 0.08f + 0.16f * (1.f - Q); }
	if (K.GkCross == 0 || Ball.LastTouch == K.Index) return false;
	const FVector2D Goal = GoalCentre(K.Team, false); const float In = AttackDir(K.Team);
	const float V = FMath::Max(1.f, RunnerSpeed(K, false));
	if (K.GkCross < 0)
	{
		if (Ball.Pos.Z < 1.f && Ball.Vel.Z < 2.f) return false;
		if (Ball.LastTeam != K.Team && Ball.LastKind == int32(EPFKick::Shot)) return false;   // a shot is read as one
		if ((K.GkCrossReact -= Dt) > 0.f) return false;
		K.GkCross = 0;
		// a ball his own man kicked he may not handle
		if (Ball.LastTeam == K.Team && Ball.LastKind != int32(EPFKick::Header) && Ball.LastKind < 16 && Ball.LastKind != 0) return false;
		// the first point he can reach it at with his hands, in the part of his area that is his: deeper for a better keeper
		const float MaxD = 5.2f + 3.2f * Q; int32 Kk = -1; float Dep = 0.f; bool bComes = false;
		for (int32 k = 1; k < PathPos.Num(); ++k)
		{
			const FVector& B = PathPos[k]; const float D0 = float(B.X - Goal.X) * In;
			if (D0 < 0.15f) break;
			if (B.Z < 1.0f && k > 6) break;                                // down: then it is a loose ball
			if (D0 < 13.f && FMath::Abs(B.Y) < 13.f) bComes = true;
			if (B.Z < 1.0f || B.Z > 2.72f || D0 > MaxD || FMath::Abs(B.Y) > 8.2f) continue;
			const float D = FMath::Max(0.f, (float)FVector2D::Distance(K.Pos, V2(B)) - 0.55f), Need = D / V + (D > 0.8f ? 0.16f : 0.06f);
			if (Need <= k * PathDt) { Kk = k; Dep = D0; break; }
		}
		if (bComes) D24[10]++;
		static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("pfcrosslog"));
		if (Kk < 0) { if (bComes) D24[13]++; if (bLog && bComes) CrossNote = FString::Printf(TEXT("cannot reach it (deepest %.1f)"), MaxD); return false; }
		const FVector2D At = V2(PathPos[Kk]); const float Tk = Kk * PathDt;
		float To = 99.f, Tm = 99.f; int32 Bodies = 0;
		for (const FPFPlayer& O : P)
		{
			if (O.bKeeper || O.bSentOff || O.Act == EPFAct::Fall) continue;
			FVector2D A; float T = 99.f; InterceptFor(O, A, T, 0.1f, 1.35f + O.A.HeadReach * 0.4f);   // up to his header
			if (FVector2D::Distance(A, At) > 7.f) T = 99.f;
			if (O.Team == K.Team) { Tm = FMath::Min(Tm, T); continue; }
			To = FMath::Min(To, T);
			if (FVector2D::Distance(O.Pos + O.Vel * FMath::Min(Tk, 0.5f), At) < 1.7f) Bodies++;
		}
		// his reading of it is as good as he is: a poor one comes for balls he does not get to, and stays for some he would
		const float Margin = To - Tk + float(FMath::Clamp(Rng.Gauss(), -2.5f, 2.5f)) * (0.02f + 0.16f * (1.f - Q));
		const bool bSix = Dep <= 5.5f && FMath::Abs(At.Y) <= 9.16f;        // the six-yard box is his
		// v0.23.3: a ball dropping there that he and one of theirs can both be at is his: his hands are higher than any head (he left
		// those before, two metres from his own line). He punches it with a man at him, KeeperClaim24
		static const bool bOwn = PF::Ship(TEXT("gksix24")); static const float SixK = Tune(TEXT("pfgksix="), 1.f);
		const bool bCore = Dep <= 4.5f && FMath::Abs(At.Y) <= 6.5f;
		const float Need = bOwn ? (bCore ? -0.30f * SixK : bSix ? -0.18f * SixK : 0.01f + 0.03f * (Dep - 5.5f)) : bSix ? -0.04f : 0.05f + 0.035f * (Dep - 5.5f);
		const bool bLeave = !bSix && Tm < Tk - 0.25f && To > Tm + 0.5f;     // his own man has it, nobody near
		if (bLog) CrossNote = FString::Printf(TEXT("at %.1f deep, %.1f across, %.1f high in %.2f s; their man %.2f, ours %.2f, margin %.2f need %.2f, bodies %d%s"), Dep, At.Y, PathPos[Kk].Z, Tk, To, Tm, Margin, Need, Bodies, bLeave ? TEXT(", leaves it") : TEXT(""));
		if (Margin < Need || bLeave) { D24[13]++; return false; }
		K.GkCross = ((Bodies >= 2 && Margin < 0.30f) || (Bodies >= 1 && Margin < 0.12f) || V2(Ball.Vel).Size() > 21.f) ? 2 : 1;
		K.GkCrossT = Tk; K.bSettled = false;
		D24[10 + K.GkCross]++;
	}
	K.GkCrossT -= Dt;
	if (K.GkCrossT < -0.2f) { K.GkCross = 0; D24[16]++; return false; }
	const FVector& Pt = PathPos[FMath::Clamp(FMath::RoundToInt(K.GkCrossT / PathDt), 0, PathPos.Num() - 1)];
	const FVector2D To = V2(Pt) - K.Pos; const float Td = FMath::Max(0.f, (float)To.Size() - 0.15f), Vn = Td / FMath::Max(0.05f, K.GkCrossT);
	K.bSprint = Vn > K.A.MaxSpeed * 0.8f;
	K.Wish = Td < 0.1f ? FVector2D::ZeroVector : SafeN(To) * FMath::Clamp(Vn / (K.bSprint ? V : K.A.MaxSpeed * 0.85f), 0.3f, 1.f);
	return true;
}

// his hands get there before anybody's head: after the men have moved, before the headers are struck
void FPFMatch::KeeperClaim24(float Dt)
{
	if (!Cross24() || Ball.Owner >= 0 || Phase != EPFPhase::Play) return;
	for (FPFPlayer& K : P)
	{
		if (!K.bKeeper || K.bSentOff || K.GkCross < 1 || K.Act != EPFAct::None || K.NoTouch > 0.f || K.GkCrossEv != BallEvent24() || !CanHandle(K)) continue;
		if (K.GkCross == 1)
		{
			if (Ball.Pos.Z < 1.f || Ball.Pos.Z > 2.75f || FVector2D::Distance(K.Pos, V2(Ball.Pos)) > 0.85f) continue;
			int32 Near = 0; for (const FPFPlayer& O : P) if (O.Team != K.Team && !O.bSentOff && FVector2D::Distance(O.Pos, K.Pos) < 1.3f) Near++;
			const float Q = KqOf(K);
			if (Rng.Unit() < FMath::Clamp(0.84f + 0.2f * Q - 0.07f * Near, 0.5f, 0.99f)) { GiveKeeperHands(K); StartClip(K, TEXT("gk_catch_high")); Sfx.Add(TEXT("catch")); D24[14]++; }
			else
			{
				// through his hands: it drops in front of him
				const FVector2D D = SafeN(FVector2D(AttackDir(K.Team), Rng.Range(-1.f, 1.f)));
				Ball.Vel = FVector(D * Rng.Range(2.f, 4.5f), 0.5f); Ball.LastTouch = K.Index; Ball.LastTeam = K.Team; Ball.LastKind = 18; Ball.Curl = 0.f;
				K.NoTouch = 0.5f; StartClip(K, TEXT("gk_catch_high")); Sfx.Add(TEXT("crowd_ooh")); D24[17]++;
			}
			return;
		}
		const FVector B3 = Ball.Pos + Ball.Vel * 0.25f - FVector(0, 0, 0.5f * G * 0.0625f);   // where it will be as his fists get there
		if (B3.Z < 1.3f || B3.Z > 2.85f || FVector2D::Distance(K.Pos, V2(B3)) > 1.25f) continue;
		K.Facing = SafeN(V2(Ball.Pos) - K.Pos, K.Facing); StartClip(K, TEXT("gk_punch")); D24[15]++;
		return;
	}
}

// v0.24 savetag24 (Fable's third review): a team-mate's loose ball is gathered, not saved. A shot that came off a team-mate's body is still a save
bool FPFMatch::MatesBall24() const
{
	static const bool b = PF::Ship(TEXT("savetag24"));
	if (!b || !P.IsValidIndex(StepTouch) || P[StepTouch].bKeeper || StepKind == 17) return false;
	const FPFPlayer* K = nullptr; float Bd = 1e9f;
	for (const FPFPlayer& Q : P) if (Q.bKeeper && !Q.bSentOff) { const float D = FVector2D::Distance(Q.Pos, V2(Ball.Pos)); if (D < Bd) { Bd = D; K = &Q; } }
	return K && P[StepTouch].Team == K->Team;
}

// v0.24 punch24: his fists send it high and out of the area, to the side where fewest men of theirs wait for it to come down,
// and never low through a man in front of him
FVector FPFMatch::PunchWay24(const FPFPlayer& K)
{
	static const bool b = PF::Ship(TEXT("punch24")); if (!b) return FVector::ZeroVector;
	const FVector2D B = V2(Ball.Pos), Up(AttackDir(K.Team), 0.f); const float Vz = Rng.Range(5.6f, 6.8f); float Sp = 12.f, BSp = 12.f;
	const float Fl = (Vz + FMath::Sqrt(Vz * Vz + 2.f * G * FMath::Max(0.1f, (float)Ball.Pos.Z))) / G; float Bs = -1e9f; FVector2D Bd = Up;
	for (int32 i = -5; i <= 5; ++i)
	{
		const FVector2D D = Rot(Up, i * 13.f);
		float Ln = 8.f; while (Ln < 20.f && InOwnBox(K.Team, B + D * Ln)) Ln += 0.5f;
		Sp = FMath::Clamp((Ln + 1.5f) / (Fl * 0.9f), 10.f, 14.5f);   // (the fourth review: a punch flew 25 to 30 m: now a little over the edge of his area)
		const FVector2D E = B + D * (Sp * Fl * 0.9f); float S = FMath::Abs((float)E.Y) * 0.10f + (InOwnBox(K.Team, E) ? -4.f : 0.f) - (FMath::Abs((float)E.Y) > 33.f ? 0.8f : 0.f);   // (a throw-in is no harm either)
		for (const FPFPlayer& Q : P)
		{
			if (Q.bKeeper || Q.bSentOff) continue;
			const float Al = FVector2D::DotProduct(Q.Pos - B, D), Of = FMath::Abs((float)FVector2D::CrossProduct(D, Q.Pos - B));
			if (Al > 0.f && Al < 2.2f && Of < 0.7f) S -= 1.5f;                              // a head in front of his fists
			if (Q.Team != K.Team) S -= FMath::Max(0.f, 1.f - (float)FVector2D::Distance(Q.Pos, E) / 9.f) * 1.6f;
		}
		S += Rng.Range(0.f, 0.7f); if (S > Bs) { Bs = S; Bd = D; BSp = Sp; }
	}
	return FVector(Bd * BSp, Vz);
}

// v0.24 mateball24 (the fourth review: he dived full length at a ball his own defender then headed away, and lay there with it loose in his
// area): a header or a touch of his own side's, going his way, is not a shot while one of them gets to it before it gets to him
bool FPFMatch::MateFirst24(const FPFPlayer& K, float TimeTo) const
{
	static const bool b = PF::Ship(TEXT("mateball24"));
	if (!b || Ball.LastTeam != K.Team || Ball.bSaved || Ball.Owner >= 0 || !P.IsValidIndex(Ball.LastTouch) || P[Ball.LastTouch].bKeeper) return false;
	for (const FPFPlayer& Q : P)
	{
		if (Q.Team != K.Team || Q.bKeeper || Q.bSentOff || Q.Act == EPFAct::Fall || Q.Act == EPFAct::Slide || Q.NoTouch > TimeTo) continue;
		FVector2D At; float T = 99.f;
		if (InterceptFor(Q, At, T, 0.05f, 2.2f) && T < TimeTo - 0.08f) return true;
	}
	return false;
}

// v0.24 divestop24 (the same finding: in half of the cases his own man headed or blocked the shot in the tenth of a second in which he was
// going down for it): played away before his feet have left the ground, he stays up
void FPFMatch::DiveStop24()
{
	static const bool b = PF::Ship(TEXT("divestop24"));
	if (!b || Phase != EPFPhase::Play || Ball.LastTouch == StepTouch || !P.IsValidIndex(Ball.LastTouch) || P[Ball.LastTouch].bKeeper) return;
	for (FPFPlayer& K : P)
	{
		if (!K.bKeeper || K.Team != P[Ball.LastTouch].Team || K.Act != EPFAct::Dive || K.DiveDir.IsNearlyZero() || K.ActT > 0.16f || !K.Clip.ToString().StartsWith(TEXT("gk_dive_"))) continue;
		if (Ball.Owner < 0 && Ball.Vel.X * FMath::Sign((float)GoalCentre(K.Team, false).X) > 3.f) continue;   // still going his way
		K.Act = EPFAct::None; K.PendingKick = EPFKick::None; K.DiveDir = FVector2D::ZeroVector; K.bOneHand = false; K.Vel = K.Wish = FVector2D::ZeroVector; K.ReactWait = 0.f; K.PresClip = NAME_None; D24[29]++;
	}
}

// v0.24 gkfling24 (Fable's third review: he stood set as the ball passed his shoulder): struck from so near that he cannot read it, he still
// throws himself at it. A ball his hands meet he may stop; one that beats him beats him, but he has gone for it
bool FPFMatch::KeeperFling24(FPFPlayer& K, float Off, float Z, float TimeTo)
{
	static const bool b = PF::Ship(TEXT("gkfling24"));
	if (!b || K.Act != EPFAct::None || K.NoTouch > 0.f || TimeTo > 0.17f || FMath::Abs(Off) < 0.55f || FMath::Abs(Off) > 2.4f || Z > 2.7f || Ball.LastTeam == K.Team) return false;
	// (not if he will have read it in time for the dive or the catch he means to make)
	const float Rd = K.ReactWait > 0.f ? K.ReactWait : K.A.KeeperReact * (Ball.bSaved ? 0.5f : 1.f); if (Rd < TimeTo - 0.03f) return false;
	const float Gx = GoalCentre(K.Team, false).X; const bool bRight = Off * (Gx > 0.f ? -1.f : 1.f) > 0.f, bHigh = Z > 1.3f;
	Dive2Stance(K); StartClip(K, bHigh ? (bRight ? TEXT("gk_dive_high_R") : TEXT("gk_dive_high_L")) : (bRight ? TEXT("gk_dive_low_R") : TEXT("gk_dive_low_L")));
	K.Act = EPFAct::Dive; K.DiveDir = FVector2D(0.f, FMath::Sign(Off)) * FMath::Clamp((FMath::Abs(Off) + 0.2f) / FMath::Max(K.A.KeeperReach, 0.5f), 0.25f, 0.6f); K.DiveZ = Z; K.bOneHand = Ball.bBeatsKeeper || FMath::Abs(Off) > 1.1f; K.ReactWait = 0.f;
	K.KickAnim = PickDiveTake(K, bHigh, Z, FMath::Abs(Off) / FMath::Max(K.A.KeeperReach, 0.5f), Ball.Vel.Size(), true); K.Facing = FVector2D(-FMath::Sign(Gx), 0.f); D24[18]++;
	return true;
}
