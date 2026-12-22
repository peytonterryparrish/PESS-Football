// v0.14 -pfballtest: the ball physics against the study's numbers (ball_physics_study.md), no endless roll, and the pass
// error spread for a good and a poor passer through the match's real Kick and BallPhysics.
#include "PFMatch.h"
#include "PFWorld.h"
#include "PFBallPhys.h"
#include "PFBallPlay.h"
#include "PFSprites.h"
#include "PFMoves.h"
#include "Engine/Texture2D.h"

static int32 GBallFail = 0;
static void Check(bool bOk, const FString& What)
{
	if (!bOk) GBallFail++;
	UE_LOG(LogPF, Display, TEXT("PFBALL %s %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What);
}
static bool Near(float A, float B, float Tol) { return FMath::Abs(A - B) <= Tol * FMath::Max(FMath::Abs(B), 1e-3f); }

void FPFMatch::BallTests()
{
	using namespace PFBallPhys;
	constexpr float Dt = 1.f / 240.f;
	// the study's table is checked on the study's own grass (v0.16: the match's grass is slower, checked in 2b and 6)
	const FSurface Dry = StudySurface(0), Wet = StudySurface(1), Heavy = StudySurface(2);
	// 1. stopping distance and time against the study's table (+-3 %, +-0.15 s)
	struct FRow { float V0, Spin; const FSurface* S; float Dist, T; const TCHAR* Name; };
	const FRow Rows[] = {
		{ 3.2f, 1.f, &Dry, 5.9f, 3.7f, TEXT("pure roll, dry (ramp test)") }, { 10.f, 1.f, &Dry, 29.7f, 7.7f, TEXT("pure roll, dry") }, { 20.f, 1.f, &Dry, 68.5f, 10.4f, TEXT("pure roll, dry") }, { 30.f, 1.f, &Dry, 102.6f, 11.8f, TEXT("pure roll, dry") },
		{ 5.f, 0.f, &Dry, 6.6f, 3.9f, TEXT("struck, dry") }, { 10.f, 0.f, &Dry, 19.3f, 6.3f, TEXT("struck, dry") }, { 15.f, 0.f, &Dry, 33.2f, 7.8f, TEXT("struck, dry") },
		{ 20.f, 0.f, &Dry, 48.5f, 9.0f, TEXT("struck, dry") }, { 25.f, 0.f, &Dry, 63.0f, 9.8f, TEXT("struck, dry") }, { 30.f, 0.f, &Dry, 76.5f, 10.4f, TEXT("struck, dry") },
		{ 10.f, 0.f, &Wet, 23.9f, 8.0f, TEXT("struck, wet") }, { 30.f, 0.f, &Wet, 87.1f, 12.4f, TEXT("struck, wet") },
		{ 10.f, 0.f, &Heavy, 15.0f, 4.6f, TEXT("struck, heavy (snow)") }, { 30.f, 0.f, &Heavy, 66.7f, 8.2f, TEXT("struck, heavy (snow)") },
	};
	for (const FRow& Rw : Rows)
	{
		float T = 0.f; const float X = GroundDist(Rw.V0, StopV, Rw.Spin, *Rw.S, &T, Dt);
		Check(Near(X, Rw.Dist, 0.03f) && FMath::Abs(T - Rw.T) <= 0.15f, FString::Printf(TEXT("%4.1f m/s %s: stops at %.1f m after %.2f s (study %.1f m, %.1f s)"), Rw.V0, Rw.Name, X, T, Rw.Dist, Rw.T));
	}
	// 2. no endless roll: every speed stops, in under 15 s, and a crawling ball stops at once
	{
		float Worst = 0.f; bool bAll = true;
		for (float V0 = 0.11f; V0 <= 40.f; V0 += 0.37f)
			for (const FSurface* S : { &Dry, &Wet, &Heavy })
			{
				FVector2D V(V0, 0.f); float Spin = 0.f, T = 0.f;
				while (!V.IsZero() && T < 60.f) { Ground(V, Spin, *S, 1.f / 60.f); T += 1.f / 60.f; }
				Worst = FMath::Max(Worst, T); bAll &= V.IsZero() && T < 15.f;
			}
		Check(bAll, FString::Printf(TEXT("every ground ball from 0.1 to 40 m/s stops, on every surface (slowest %.1f s)"), Worst));
		FVector2D V(0.09f, 0.f); float Spin = 0.09f; Ground(V, Spin, Dry, 1.f / 60.f);
		Check(V.IsZero(), TEXT("a ball crawling at 0.09 m/s stops on the next step"));
	}
	// 2b. v0.16 the match's grass (owner: "the ball continues to roll forever"): a misplaced pass still rolling at 12 m/s past
	// its man dies within ~21 m and ~5 s; a 20 m/s drive along the grass within ~32 m
	{
		const FSurface G0 = Surface(0), G1 = Surface(1), G2 = Surface(2);
		for (const FSurface* S : { &G0, &G1, &G2 })
		{
			float Tr = 0.f, Td = 0.f, Ts = 0.f;
			const float Xr = GroundDist(12.f, StopV, 1.f, *S, &Tr, Dt), Xd = GroundDist(20.f, StopV, 0.f, *S, &Td, Dt), Xs = GroundDist(10.f, StopV, 1.f, *S, &Ts, Dt);
			const float Sr = GroundDist(12.f, StopV, 1.f, StudySurface(S == &G0 ? 0 : S == &G1 ? 1 : 2), nullptr, Dt);
			Check(Xr < 27.f && Tr < 6.f && Xd < 40.f && Xr < 0.72f * Sr, FString::Printf(TEXT("match grass (%s): a ball rolling at 12 m/s stops in %.1f m / %.1f s (study grass %.1f m), 10 m/s in %.1f m / %.1f s, a 20 m/s drive in %.1f m / %.1f s"), S->Name, Xr, Tr, Sr, Xs, Ts, Xd, Td));
			UE_LOG(LogPF, Display, TEXT("PFLOOSE stop %s: 12 m/s roll %.1f m in %.1f s (study %.1f m); 10 m/s %.1f m in %.1f s; 20 m/s drive %.1f m in %.1f s"), S->Name, Xr, Tr, Sr, Xs, Ts, Xd, Td);
		}
	}
	// 3. the skid: a 10 m/s ball struck without spin rolls after ~0.80 s, at ~5.32 m/s
	{
		FVector2D V(10.f, 0.f); float Spin = 0.f, T = 0.f;
		while (V.X - Spin > 0.02f && T < 5.f) { Ground(V, Spin, Dry, Dt); T += Dt; }
		Check(FMath::Abs(T - 0.80f) < 0.06f && Near(V.X, 5.32f, 0.04f), FString::Printf(TEXT("skid ends after %.2f s at %.2f m/s (study 0.80 s, 5.32 m/s)"), T, V.X));
	}
	// 4. the solver: 20 m arriving at 6 m/s, no spin -> 15.84 m/s; 10 m at 6 -> 12.42
	{
		const float A = LaunchFor(20.f, 6.f, 0.f, Dry), B = LaunchFor(10.f, 6.f, 0.f, Dry);
		Check(Near(A, 15.84f, 0.03f) && Near(B, 12.42f, 0.03f), FString::Printf(TEXT("launch for 20 m at 6 m/s: %.2f (15.84), for 10 m: %.2f (12.42)"), A, B));
	}
	// 5. a drop from 2 m comes back up to 0.78 m (heavy 0.55)
	{
		for (const FSurface* S : { &Dry, &Heavy })
		{
			FVector V(0, 0, -FMath::Sqrt(2.f * GR * 2.f)); float Spin = 0.f; Bounce(V, Spin, *S);
			const float Hh = V.Z * V.Z / (2.f * GR), Want = S == &Dry ? 0.78f : 0.55f;
			Check(Near(Hh, Want, 0.05f), FString::Printf(TEXT("drop from 2 m on %s rebounds %.2f m (study %.2f)"), S->Name, Hh, Want));
		}
		// a steep spinless landing keeps ~60 % of its pace; a backspun one checks harder
		FVector A(15, 0, -10); float Sa = 0.f; Bounce(A, Sa, Dry);
		FVector B(15, 0, -10); float Sb = -5.f; Bounce(B, Sb, Dry);
		Check(Near(A.X, 9.f, 0.05f) && B.X < A.X, FString::Printf(TEXT("first bounce keeps %.0f%% of its pace (study 60%%), with backspin %.0f%%"), A.X / 15.f * 100.f, B.X / 15.f * 100.f));
	}
	// 6. in the match: a free ball struck at 30 m/s along the grass stops (BallPhysics), near the study's 76.5 m
	{
		Ball.Owner = -1; Ball.Guide = -1; Ball.Curl = 0.f; Ball.Pos = FVector(-50.f, 20.f, 0.11f); Ball.Vel = FVector(30.f, 0.f, 0.f); Ball.Spin = 0.f; Ball.LastKind = 0;
		const EPFPhase Ph = Phase; Phase = EPFPhase::Play;
		float T = 0.f; while (Ball.Vel.SizeSquared() > 0.f && T < 30.f) { BallPhysics(1.f / 120.f); T += 1.f / 120.f; }
		Phase = Ph;
		const float Want = GroundDist(30.f, StopV, 0.f, Surf, nullptr, 1.f / 120.f);
		Check(Ball.Vel.IsZero() && Near(Ball.Pos.X + 50.f, Want, 0.04f) && Want < 60.f, FString::Printf(TEXT("match ball at 30 m/s stops after %.1f m in %.1f s (match grass %.1f m; study 76.5 m, 10.4 s)"), Ball.Pos.X + 50.f, T, Want));
	}
	// 7. passes through Kick: the spread of line and pace for a good (95) and a poor (20) passer, at 10, 25 and 45 m,
	// with nobody near and with a man 1 m away and the passer side-on; where it ends up next to the receiver
	int32 Ps = -1, Rc = -1;
	for (int32 i = 0; i < P.Num(); ++i) if (P[i].Team == 0 && !P[i].bKeeper) { if (Ps < 0) Ps = i; else if (Rc < 0) { Rc = i; break; } }
	int32 Opp = -1; for (int32 i = 0; i < P.Num(); ++i) if (P[i].Team == 1 && !P[i].bKeeper) { Opp = i; break; }
	if (Ps < 0 || Rc < 0 || Opp < 0) { Check(false, TEXT("no players for the pass test")); return; }
	const FPFStats Keep = P[Ps].Setup.Stats;
	float Sd[2][3] = {}, Miss[2][3] = {};
	for (int32 Press = 0; Press < 2; ++Press)
		for (int32 g = 0; g < 2; ++g)
		{
			const int32 Rating = g == 0 ? 95 : 20; P[Ps].Setup.Stats.Passing = Rating;
			const float Ls[3] = { 10.f, 25.f, 45.f };
			for (int32 li = 0; li < 3; ++li)
			{
				const float L = Ls[li]; const int32 N = 300;
				double E2 = 0, Pc2 = 0, Lat2 = 0, ArrSum = 0, SD = 0, SP = 0; int32 Short = 0, Moved = 0;
				
				for (int32 n = 0; n < N; ++n)
				{
					for (FPFPlayer& O : P) { O.Pos = FVector2D(-45.f + O.Index * 0.5f, O.Team == 0 ? 30.f : -30.f); O.Vel = FVector2D::ZeroVector; O.bSprint = false; }
					FPFPlayer& A = P[Ps]; FPFPlayer& B = P[Rc];
					A.Pos = FVector2D(-25.f, 0.f); A.Facing = Press ? FVector2D(0, 1) : FVector2D(1, 0); B.Pos = FVector2D(-25.f + L, 0.f); B.Facing = FVector2D(-1, 0);
					if (Press) P[Opp].Pos = FVector2D(-25.f, -1.f);
					Ball.Owner = Ps; Ball.Pos = FVector(A.Pos + FVector2D(0.5f, 0.f), 0.11f); Ball.Vel = FVector::ZeroVector; PendPassCharge = -1.f;
					Kick(A, EPFKick::Pass, B.Pos, 1.f, Rc);
					if (FMath::Abs(MeetPoint(B).Y - B.Pos.Y) > 0.75f) Moved++;   // he has to move his feet sideways for it
					SD += LastPassSigDeg; SP += LastPassSigPace; E2 += LastPassErrDeg * LastPassErrDeg; Pc2 += (LastPassPace - 1.f) * (LastPassPace - 1.f);
					// let it run to the receiver's line (nobody moves): how far off it is, how fast, or how short it stops
					float T = 0.f;
					while (Ball.Pos.X < B.Pos.X && Ball.Vel.SizeSquared() > 0.f && T < 12.f) { BallPhysics(1.f / 120.f); T += 1.f / 120.f; }
					if (Ball.Pos.X < B.Pos.X) Short++; else { Lat2 += FMath::Square(Ball.Pos.Y); ArrSum += FVector2D(Ball.Vel.X, Ball.Vel.Y).Size(); }
				}
				const int32 Got = FMath::Max(1, N - Short);
				const float SigD = SD / N, SigP = SP / N, SdDeg = FMath::Sqrt(E2 / N), SdPace = FMath::Sqrt(Pc2 / N), LatSd = FMath::Sqrt(Lat2 / Got);
				if (!Press) { Sd[g][li] = SdDeg; Miss[g][li] = LatSd; }
				UE_LOG(LogPF, Display, TEXT("PFBALL pass %s rating %d, %2.0f m: line %.2f deg (model %.2f), pace %.1f%% (model %.1f%%); off line at him %.2f m; arrives %.1f m/s; short %d; he must step across %d of %d"),
					Press ? TEXT("under pressure, side-on") : TEXT("free"), Rating, L, SdDeg, SigD * 0.98f, SdPace * 100.f, SigP * 98.f, LatSd, ArrSum / Got, Short, Moved, N);
				Check(Near(SdDeg, SigD * 0.98f, 0.15f) && Near(SdPace, SigP * 0.98f, 0.15f), FString::Printf(TEXT("pass spread matches the model (rating %d, %.0f m%s)"), Rating, L, Press ? TEXT(", pressed") : TEXT("")));
			}
		}
	P[Ps].Setup.Stats = Keep;
	for (int32 li = 0; li < 3; ++li)
		Check(Miss[1][li] > 2.5f * Miss[0][li] && Sd[1][li] > 2.5f * Sd[0][li], FString::Printf(TEXT("a poor passer misses by %.2f m at his man, a good one by %.2f m (%s)"), Miss[1][li], Miss[0][li], li == 0 ? TEXT("10 m") : li == 1 ? TEXT("25 m") : TEXT("45 m")));
	Ball.Owner = -1; Ball.Vel = FVector::ZeroVector;
}

void PFBallTests()
{
	GBallFail = 0;
	const TArray<FPFClub>& C = PFWorld::Clubs();
	if (C.Num() < 2) { UE_LOG(LogPF, Display, TEXT("PFBALL no teams")); return; }
	FPFMatch M; FPFMatchSetup S; S.Seed = 1414;
	S.Home = PFWorld::FriendlyTeam(C[0], false, 11); S.Away = PFWorld::FriendlyTeam(C[1], true, 13); S.HalfSeconds = 150.f; S.bWatchOnly = true;
	M.Init(S);
	M.BallTests();
	GBallFail += PFNetTests();   // v0.18 netkeep: the ball stays in the net, the woodwork still sends it back out
	UE_LOG(LogPF, Display, TEXT("PFBALL self test: %d failed"), GBallFail);
}

// ------------------------------------------------------------------------------------------------ v0.16 -pfroundtest
// The match round's measurements, through the real Step (AI, the pad's man on a scripted pad, the ball's physics):
//  loose    a ball played loose from midfield: how far it rolls, how soon a man has it, which side
//  anticip  rebounds, passes and loose balls with B (or A) pressed before they arrive: struck first time?
//  onevone  a 1v1 from 13 m by the shooter's and the keeper's ratings: how often it goes in
//  dribble  the pad's man takes a defender on with a cut (and in a straight race) by their ratings
//  goal     a goal: how long the camera holds the ball in the net
//  keeper   shots at the keeper: which dive takes he draws (variety, the dramatic ones)
namespace
{
	constexpr float HalfLen = 52.5f, HalfWid = 34.f, G = 13.0f;   // as PFMatch.cpp
	inline FVector2D SafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	inline FVector2D Rot(FVector2D V, float Deg) { const float R = FMath::DegreesToRadians(Deg); const float C = FMath::Cos(R), S = FMath::Sin(R); return FVector2D(V.X * C - V.Y * S, V.X * S + V.Y * C); }
	FPFStats RatedStats(int32 R, bool bKeeper)
	{
		FPFStats S; const uint8 V = uint8(FMath::Clamp(R, 1, 99));
		S.Pace = S.Accel = S.Agility = S.Control = S.Passing = S.Shooting = S.Heading = S.Tackling = S.Positioning = S.Reactions = S.Stamina = V;
		S.Keeping = bKeeper ? V : 20;
		return S;
	}
}

void FPFMatch::RoundTests(const FString& Which)
{
	if (Which.Contains(TEXT("shooting"))) { ShootTests(); return; }   // v0.18 match-keepers: the shooting measurement (PFShootTest.cpp; only when asked for)
	constexpr float Dt = 1.f / 120.f;
	const bool bAll = Which.IsEmpty() || Which == TEXT("all");
	auto Want = [&](const TCHAR* W) { return bAll || Which.Contains(W); };
	int32 Att = -1, Mate = -1, Def = -1, GK0 = -1, GK1 = -1;
	for (const FPFPlayer& Q : P)
	{
		if (Q.bKeeper) { (Q.Team == 0 ? GK0 : GK1) = Q.Index; continue; }
		if (Q.Team == 0) { if (Att < 0) Att = Q.Index; else if (Mate < 0) Mate = Q.Index; }
		else if (Def < 0) Def = Q.Index;
	}
	if (Att < 0 || Mate < 0 || Def < 0 || GK0 < 0 || GK1 < 0) { Check(false, TEXT("round test: players")); return; }
	const FPFStats Keep0 = P[Att].Setup.Stats, KeepD = P[Def].Setup.Stats, KeepK = P[GK1].Setup.Stats;
	// everyone parked on the far touchline; the two keepers in their goals; a clean ball
	auto Clear = [&](bool bIso)
	{
		for (FPFPlayer& Q : P)
		{
			Q.bSentOff = bIso && Q.Index != Att && Q.Index != Mate && Q.Index != Def && Q.Index != GK0 && Q.Index != GK1;   // only the men in the test
			Q.Pos = FVector2D(-40.f + Q.Index * 3.f, -HalfWid + 1.f); Q.Vel = FVector2D::ZeroVector; Q.Facing = FVector2D(1, 0);
			Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0.f; Q.bCharging = false; Q.Charge = 0.f; Q.ReactWait = 0.f; Q.AIThink = 0.3f;
			Q.FooledT = 0.f; Q.FeintT = 0.f; Q.BoostT = 0.f; Q.RunT = 0.f; Q.CarryT = 0.f; Q.KickTarget = -1; Q.AtkRun = 0; Q.bSettled = false;
		}
		P[GK0].Pos = FVector2D(-HalfLen + 0.5f, 0.f); P[GK0].Facing = FVector2D(1, 0);
		P[GK1].Pos = FVector2D(HalfLen - 0.5f, 0.f); P[GK1].Facing = FVector2D(-1, 0);
		Ball = FPFBall(); Ball.Pos = FVector(0, 0, 0.11f);
		Phase = EPFPhase::Play; PhaseT = 0.f; HalfT = 10.f; Half = 1; bKeeperHands = false; HoldT = 0.f; OffsideMask = 0; OffsideTeam = -1;
		BufPass = BufLob = BufThrough = BufShoot = 0.f; bPassCharging = false; bPreShot = bPreShotHeld = false; AnyPassFrom = -1; PenShotT = -1.f;
		Restart = EPFRestart::Kickoff; Human = Att; Score[0] = Score[1] = 0; bIndirectLive = false;
		CarOwner = -2; PathPos.Reset(); LastBeatP = -1.f; AntT = 99.f;
	};
	auto Run = [&](float Sec, TFunctionRef<FPFPadInput(float)> Pad, TFunctionRef<bool()> Stop)
	{
		float T = 0.f;
		for (; T < Sec; T += Dt) { Step(Dt, Pad(T)); if (Stop()) break; }
		return T;
	};
	auto Rate = [&](int32 Idx, int32 R) { P[Idx].Setup.Stats = RatedStats(R, P[Idx].bKeeper); P[Idx].A = PFAbility(P[Idx].Setup.Stats, P[Idx].bKeeper); };
	PF::FRng TR(4242);

	// ---- loose balls
	if (Want(TEXT("loose")))
	{
		int32 N = 0, Claimed = 0, Within3 = 0, Ours = 0; double SumT = 0, SumRoll = 0, SumStudy = 0; float MaxT = 0.f, MaxStop = 0.f;
		for (int32 n = 0; n < 60; ++n)
		{
			Clear(false); TestTakeShape();
			for (FPFPlayer& Q : P) { Q.Pos += FVector2D(TR.Range(-6.f, 6.f), TR.Range(-5.f, 5.f)); Q.Pos.X = FMath::Clamp(Q.Pos.X, -50.f, 50.f); Q.Pos.Y = FMath::Clamp(Q.Pos.Y, -32.f, 32.f); }
			Human = -1;   // both sides on the AI (the pad's side too): who claims it
			const FVector2D From(TR.Range(-25.f, 25.f), TR.Range(-20.f, 20.f));
			const float Ang = TR.Range(0.f, 360.f), Spd = TR.Range(10.f, 20.f);
			const FVector2D Dir = Rot(FVector2D(1, 0), Ang);
			Ball.Pos = FVector(From, 0.11f); Ball.Vel = FVector(Dir * Spd, 0.f); Ball.Spin = 0.f; Ball.LastTeam = n % 2; Ball.LastKind = 0; Ball.LastTouch = -1;
			// keep the men off it for a beat (a misplaced pass has gone past them)
			for (FPFPlayer& Q : P) if (FVector2D::Distance(Q.Pos, From) < 6.f) Q.Pos += SafeN(Q.Pos - From, FVector2D(0, 1)) * 6.f;
			const float StudyRoll = PFBallPhys::GroundDist(Spd, PFBallPhys::StopV, 0.f, PFBallPhys::StudySurface(Setup.Weather));
			const float GameRoll = PFBallPhys::GroundDist(Spd, PFBallPhys::StopV, 0.f, Surf);
			const float T = Run(10.f, [&](float) { return FPFPadInput(); }, [&]() { return Ball.Owner >= 0 || Phase != EPFPhase::Play; });
			++N; SumStudy += StudyRoll; SumRoll += GameRoll; MaxStop = FMath::Max(MaxStop, GameRoll);
			if (Ball.Owner >= 0) { ++Claimed; SumT += T; MaxT = FMath::Max(MaxT, T); if (T < 3.f) ++Within3; if (P[Ball.Owner].Team == Ball.LastTeam) ++Ours; }
		}
		UE_LOG(LogPF, Display, TEXT("PFLOOSE %d loose balls (10-20 m/s from midfield): claimed %d (%.0f%%), within 3 s %d, mean %.2f s, slowest %.2f s; it would stop after %.1f m on average (longest %.1f m; the study's grass: %.1f m)"),
			N, Claimed, 100.f * Claimed / FMath::Max(1, N), Within3, Claimed ? SumT / Claimed : 0., MaxT, SumRoll / N, MaxStop, SumStudy / N);
		Check(Claimed >= N * 0.9f && SumT / FMath::Max(1, Claimed) < 3.f && SumRoll < SumStudy * 0.75, FString::Printf(TEXT("loose balls are claimed (%d of %d, mean %.2f s) and stop sooner (%.1f m against %.1f)"), Claimed, N, Claimed ? SumT / Claimed : 0., SumRoll / N, SumStudy / N));
	}

	// ---- anticipation: B (or A) pressed while the ball is still coming
	if (Want(TEXT("anticip")))
	{
		const TCHAR* Kinds[3] = { TEXT("rebound off the keeper"), TEXT("pass to his feet"), TEXT("loose ball across the box") };
		for (int32 Kind = 0; Kind < 3; ++Kind)
			for (int32 Btn = 0; Btn < 2; ++Btn)
			{
				if (Btn == 1 && Kind == 0) continue;
				int32 N = 0, Ant = 0, First = 0, Trapped = 0; double SumLead = 0, SumMiss = 0, SumDwell = 0;
				for (int32 n = 0; n < 40; ++n)
				{
					Clear(true); Rate(Att, 80);
					const float Gx = HalfLen;
					P[Att].Pos = FVector2D(Gx - 13.f - TR.Range(0.f, 3.f), TR.Range(-4.f, 4.f)); P[Att].Facing = FVector2D(1, 0);
					P[Mate].Pos = FVector2D(Gx - 30.f, TR.Range(-15.f, 15.f)); P[Mate].Facing = SafeN(P[Att].Pos - P[Mate].Pos);
					if (Kind == 0)
					{   // parried out by the keeper toward him
						const FVector2D From(Gx - 2.f, TR.Range(-3.f, 3.f));
						const FVector2D To = P[Att].Pos + FVector2D(TR.Range(-2.f, 2.f), TR.Range(-2.f, 2.f));
						Ball.Pos = FVector(From, 0.4f); Ball.Vel = FVector(SafeN(To - From) * TR.Range(9.f, 13.f), 1.5f); Ball.LastTeam = 1; Ball.LastTouch = GK1; Ball.LastKind = 18; P[GK1].NoTouch = 1.f; P[GK1].Act = EPFAct::Fall; P[GK1].Clip = TEXT("fall"); P[GK1].ActT = 0.f; P[GK1].ActLen = 1.6f;   // down after the parry
					}
					else if (Kind == 1)
					{   // the team-mate's pass to him
						Ball.Owner = Mate; Ball.Pos = FVector(P[Mate].Pos + P[Mate].Facing * 0.5f, 0.11f); PendPassCharge = -1.f;
						Kick(P[Mate], EPFKick::Pass, P[Att].Pos, 0.6f, Att);
						OffsideMask = 0; OffsideTeam = -1;   // the test's lone defender is parked upfield: he is not offside
						Human = Att;
					}
					else
					{   // a loose ball rolling across the edge of the box, ahead of him
						const FVector2D From(Gx - 20.f, P[Att].Pos.Y - 14.f);
						const FVector2D To = P[Att].Pos + FVector2D(3.f, 0.f);
						Ball.Pos = FVector(From, 0.11f); Ball.Vel = FVector(SafeN(To - From) * TR.Range(9.f, 12.f), 0.f); Ball.LastTeam = 1; Ball.LastKind = 16; Ball.LastTouch = Def;
					}
					PredictBall();
					// the press: half a second into its travel, held 0.25 s
					int32 PressStep = -1, StrikeStep = -1, GotStep = -1; FVector2D PredAt = FVector2D::ZeroVector; bool bSawAnt = false; int32 k = 0;
					const int32 FT0 = PT_FirstTime; const int32 Shots0 = Shots[0];
					Run(3.f, [&](float T)
					{
						FPFPadInput In;
						const bool bPress = T >= 0.3f && PressStep < 0;
						if (bPress) { PressStep = k; bSawAnt = AntT < 90.f; PredAt = AntAt; if (Btn == 0) { In.bShootPressed = true; In.bShootHeld = true; } else { In.bPass = true; In.bPassHeld = true; } }
						else if (PressStep >= 0 && (k - PressStep) < 30) { if (Btn == 0) In.bShootHeld = true; else In.bPassHeld = true; }
						else if (PressStep >= 0 && (k - PressStep) == 30) { if (Btn == 0) In.bShootReleased = true; }
						In.Move = StickFor(FVector2D(0, 1)) * 0.f;   // stick let go
						++k; return In;
					}, [&]()
					{
						if (GotStep < 0 && Ball.Owner == Att) GotStep = k;
						if (StrikeStep < 0 && Ball.Owner < 0 && Ball.LastTouch == Att && (Ball.LastKind == int32(EPFKick::Shot) || Ball.LastKind == int32(EPFKick::Pass) || Ball.LastKind == int32(EPFKick::Through))) StrikeStep = k;
						return StrikeStep >= 0 || (Ball.Owner >= 0 && Ball.Owner != Att);
					});
					++N; if (bSawAnt) ++Ant;
					if (StrikeStep >= 0)
					{
						const int32 Dwell = GotStep >= 0 ? StrikeStep - GotStep : 0;
						if (Dwell <= 2) { ++First; SumDwell += Dwell; SumLead += (StrikeStep - PressStep) * Dt; SumMiss += FVector2D::Distance(PredAt, P[Att].Pos); }
						else ++Trapped;
					}
					(void)FT0; (void)Shots0;
				}
				UE_LOG(LogPF, Display, TEXT("PFANTICIP %s, %s pressed early: he was shown it coming %d of %d, struck first time %d (trapped first %d); pressed %.2f s before the strike, met it %.2f m from the ring"),
					Kinds[Kind], Btn == 0 ? TEXT("B (shot)") : TEXT("A (pass)"), Ant, N, First, Trapped, First ? SumLead / First : 0., First ? SumMiss / First : 0.);
				Check(First >= N * 0.8f, FString::Printf(TEXT("%s, %s early: first time %d of %d"), Kinds[Kind], Btn == 0 ? TEXT("B") : TEXT("A"), First, N));
			}
	}

	// ---- 1v1s by rating
	if (Want(TEXT("onevone")))
	{
		struct FPair { int32 S, K; };
		const FPair Pairs[] = { { 95, 60 }, { 95, 90 }, { 60, 60 }, { 60, 90 }, { 80, 75 } };
		float Rate9560 = 0.f, Rate9590 = 0.f, Rate6090 = 0.f;
		for (const FPair& Pr : Pairs)
		{
			int32 N = 0, Goals = 0, OnT = 0; double SumBeat = 0; int32 ZoneN[4] = {}, ZoneG[4] = {}, ZoneOn[4] = {};
			for (int32 n = 0; n < 200; ++n)
			{
				Clear(true); Rate(Att, Pr.S); Rate(GK1, Pr.K);
				// clean through on goal 13-16 m out (the same spot whatever his pace: a quicker man is not tested closer in)
				const float Dg = TR.Range(13.f, 16.f), Yg = TR.Range(-5.f, 5.f);
				P[Att].Pos = FVector2D(HalfLen - FMath::Sqrt(FMath::Max(1.f, Dg * Dg - Yg * Yg)), Yg); P[Att].Facing = FVector2D(1, 0); P[Att].Vel = FVector2D(2.f, 0.f);
				Ball.Owner = Att; Ball.LastTouch = Att; Ball.LastTeam = 0; Ball.Pos = FVector(P[Att].Pos + FVector2D(0.5f, 0.f), 0.11f);
				P[GK1].Pos = FVector2D(HalfLen - 1.f, P[Att].Pos.Y * 0.2f);
				const int32 Zone = n % 4;   // 0 the post above, 1 the post below, 2 the middle, 3 let go (auto)
				const FVector2D ZDir = Zone == 0 ? FVector2D(0.35f, 1.f) : Zone == 1 ? FVector2D(0.35f, -1.f) : FVector2D(1.f, 0.f);
				int32 k = 0, Shot = -1; const int32 G0 = Score[0];
				Run(4.f, [&](float T)
				{
					FPFPadInput In; ++k;
					if (T < 0.05f) { In.Move = StickFor(FVector2D(1, 0)); return In; }
					if (Shot < 0) { Shot = k; In.bShootPressed = true; In.bShootHeld = true; return In; }
					if (k - Shot < 38) { In.bShootHeld = true; if (k - Shot > 12 && Zone != 3) In.Move = StickFor(SafeN(ZDir)); return In; }   // 0.32 s: a clean strike (v0.23.1: the stick is there before the bar is full, it goes off by itself then)
					if (k - Shot == 38) { In.bShootReleased = true; In.Move = Zone == 3 ? FVector2D::ZeroVector : StickFor(SafeN(ZDir)); }
					return In;
				}, [&]() { return Phase == EPFPhase::Goal || Phase == EPFPhase::Out || (Shot >= 0 && k - Shot > 38 + 300) || KeeperHolding() || (Ball.Owner >= 0 && Ball.Owner != Att); });
				++N; ZoneN[Zone]++;
				if (LastBeatP > 0.f) { ++OnT; SumBeat += LastBeatP; ZoneOn[Zone]++; }
				if (Score[0] > G0) { ++Goals; ZoneG[Zone]++; }
			}
			const float R = float(Goals) / FMath::Max(1, N);
			if (Pr.S == 95 && Pr.K == 60) Rate9560 = R;
			if (Pr.S == 95 && Pr.K == 90) Rate9590 = R;
			if (Pr.S == 60 && Pr.K == 90) Rate6090 = R;
			UE_LOG(LogPF, Display, TEXT("PFONEVONE shooter %d v keeper %d: %d goals in %d 1v1s from 13-16 m (%.0f%%), on target %d (%.0f%%), mean beat chance %.0f%% | goals (on target) of tries: post up %d (%d)/%d, post down %d (%d)/%d, middle %d (%d)/%d, auto %d (%d)/%d"),
				Pr.S, Pr.K, Goals, N, 100.f * R, OnT, 100.f * OnT / FMath::Max(1, N), OnT ? 100. * SumBeat / OnT : 0., ZoneG[0], ZoneOn[0], ZoneN[0], ZoneG[1], ZoneOn[1], ZoneN[1], ZoneG[2], ZoneOn[2], ZoneN[2], ZoneG[3], ZoneOn[3], ZoneN[3]);
			Phase = EPFPhase::Play;
		}
		// v0.18 (owner's targets for on-target shots in the box: 90 v 60 about half, 75 v 75 about 30%, 60 v 90 about 15%;
		// PFGkSave.cpp): v0.16 asked over 60% here; a clean 1v1 for a 95 against a 60 now goes in about 4 in 10 (half of
		// those aimed at a post, fewer at the keeper), clearly more than against a 90, and a 60 seldom beats a 90
		static const bool bOldSave = !PFGkSave::On();
		if (bOldSave) Check(Rate9560 > 0.6f && Rate9560 > Rate9590 + 0.2f, FString::Printf(TEXT("a 95 shooter scores %.0f%% of 1v1s against a 60 keeper, %.0f%% against a 90"), Rate9560 * 100.f, Rate9590 * 100.f));
		else Check(Rate9560 >= 0.35f && Rate9560 > Rate9590 + 0.1f && Rate6090 <= 0.18f, FString::Printf(TEXT("a 95 shooter scores %.0f%% of 1v1s against a 60 keeper, %.0f%% against a 90; a 60 against a 90 %.0f%%"), Rate9560 * 100.f, Rate9590 * 100.f, Rate6090 * 100.f));
	}

	// ---- dribbles by rating
	if (Want(TEXT("dribble")))
	{
		struct FPair { int32 A, D; };
		const FPair Pairs[] = { { 95, 62 }, { 62, 95 }, { 80, 80 }, { 62, 62 } };
		float Beat9562 = 0.f, Beat6295 = 0.f;
		for (const FPair& Pr : Pairs)
		{
			int32 N = 0, Beaten = 0, Lost = 0; double SumLag = 0;
			for (int32 n = 0; n < 80; ++n)
			{
				Clear(true); Rate(Att, Pr.A); Rate(Def, Pr.D);
				P[Att].Pos = FVector2D(-10.f, TR.Range(-3.f, 3.f)); P[Att].Facing = FVector2D(1, 0); P[Att].Vel = FVector2D(4.f, 0.f);
				P[Def].Pos = P[Att].Pos + FVector2D(9.f, TR.Range(-1.f, 1.f)); P[Def].Facing = FVector2D(-1, 0);
				P[GK1].Pos = FVector2D(HalfLen - 1.f, 0.f);
				Ball.Owner = Att; Ball.LastTouch = Att; Ball.LastTeam = 0; Ball.Pos = FVector(P[Att].Pos + FVector2D(0.5f, 0.f), 0.11f);
				SumLag += DefLag(P[Def], P[Att]);
				const float S1 = (n % 2) ? 1.f : -1.f;   // the first cut: left or right
				float CutT = -1.f; bool bDone = false;
				Run(4.f, [&](float T)
				{
					FPFPadInput In; In.bSprint = true;
					const float Gap = (float)P[Def].Pos.X - (float)P[Att].Pos.X;
					if (CutT < 0.f && Gap < 3.2f) CutT = T;
					FVector2D W(1, 0);
					if (CutT >= 0.f) W = T - CutT < 0.30f ? FVector2D(0.45f, S1) : FVector2D(1.f, -S1 * 0.55f);   // shape one way, go the other
					In.Move = StickFor(SafeN(W));
					return In;
				}, [&]()
				{
					if (Ball.Owner != Att) { bDone = true; return true; }
					return P[Att].Pos.X > P[Def].Pos.X + 2.5f && FVector2D::Distance(P[Att].Pos, P[Def].Pos) > 2.5f;
				});
				++N;
				if (Ball.Owner == Att && P[Att].Pos.X > P[Def].Pos.X + 2.5f) ++Beaten; else if (bDone || Ball.Owner != Att) ++Lost;
			}
			const float R = float(Beaten) / FMath::Max(1, N);
			if (Pr.A == 95 && Pr.D == 62) Beat9562 = R;
			if (Pr.A == 62 && Pr.D == 95) Beat6295 = R;
			// the race: side by side from a standing start, 25 m on, the ball at his feet
			Clear(true); Rate(Att, Pr.A); Rate(Def, Pr.D);
			P[Att].Pos = FVector2D(-20.f, 0.f); P[Def].Pos = FVector2D(-21.f, 2.f); P[Def].Facing = FVector2D(1, 0);
			Ball.Owner = Att; Ball.LastTouch = Att; Ball.LastTeam = 0; Ball.Pos = FVector(P[Att].Pos + FVector2D(0.5f, 0.f), 0.11f);
			Run(2.5f, [&](float) { FPFPadInput In; In.bSprint = true; In.Move = StickFor(FVector2D(1, 0)); return In; }, [&]() { return Ball.Owner != Att; });
			const float Race = (float)P[Att].Pos.X - (float)P[Def].Pos.X;
			UE_LOG(LogPF, Display, TEXT("PFDRIBBLE attacker %d v defender %d: beat him with a cut %d of %d (%.0f%%), lost it %d; the defender reads a cut %.2f s late; a 2.5 s race with the ball: %+.1f m ahead (dribble top speed %.1f, defender's sprint %.1f m/s)"),
				Pr.A, Pr.D, Beaten, N, 100.f * R, Lost, SumLag / N, Race, P[Att].A.MaxSpeed * P[Att].A.SprintMul * (0.84f + 0.16f * DribbleSkill(P[Att].Setup.Stats)), P[Def].A.MaxSpeed * P[Def].A.SprintMul);
		}
		Check(Beat9562 > 0.55f && Beat9562 > Beat6295 + 0.3f, FString::Printf(TEXT("a 95 dribbler beats a 62 defender %.0f%% of the time, a 62 beats a 95 %.0f%%"), Beat9562 * 100.f, Beat6295 * 100.f));
	}

	// ---- the goal: the camera holds the ball in the net (Tick: the camera lives there)
	if (Want(TEXT("goal")))
	{
		Clear(true);
		P[Att].Pos = FVector2D(HalfLen - 12.f, 1.f); P[GK1].Pos = FVector2D(HalfLen - 0.5f, -3.f);
		Ball.Pos = FVector(HalfLen - 4.f, 0.5f, 0.6f); Ball.Vel = FVector(16.f, 0.f, 0.f); Ball.LastTouch = Att; Ball.LastTeam = 0; Ball.LastKind = int32(EPFKick::Shot); Ball.bBeatsKeeper = true;
		GoalHoldLogged = -1.f;
		float RealT = 0.f, NetT = -1.f;
		for (int32 f = 0; f < 60 * 6; ++f)
		{
			Tick(1.f / 60.f, FPFPadInput()); RealT += 1.f / 60.f;
			if (Phase == EPFPhase::Goal && NetT < 0.f) NetT = RealT;
			if (GoalHoldLogged >= 0.f) break;
		}
		const float Real = NetT >= 0.f ? RealT - NetT : -1.f;
		UE_LOG(LogPF, Display, TEXT("PFGOALHOLD test: the camera stayed on the ball in the net %.2f s of game time (%.2f real seconds at the normal game speed) before the cut to the scorer"), GoalHoldLogged, Real);
		Check(Real >= 2.f, FString::Printf(TEXT("the ball in the net is held %.2f real seconds (2 wanted)"), Real));
		Phase = EPFPhase::Play;
	}

	// ---- keeper dives: which take he draws
	if (Want(TEXT("keeper")))
	{
		TMap<FName, int32> Cats; TMap<FName, int32> Takes; int32 Dives = 0, Repeats = 0; FName Prev;
		for (int32 n = 0; n < 80; ++n)
		{
			Clear(true); Rate(GK1, 75);
			const float Y = (n % 2 ? 1.f : -1.f) * (0.8f + (n % 5) * 0.6f), Z = (n % 3 == 0) ? 2.0f : (n % 3 == 1) ? 1.0f : 0.25f;
			const FVector From(HalfLen - 16.f, TR.Range(-6.f, 6.f), 0.25f), To(HalfLen, Y, Z);
			const float Spd = 18.f + (n % 4) * 3.f, Tt = FVector::Dist(From, To) / Spd;
			FVector V = (To - From) / Tt; V.Z = (To.Z - From.Z) / Tt + 0.5f * G * Tt;
			Ball.Pos = From; Ball.Vel = V; Ball.LastKind = int32(EPFKick::Shot); Ball.LastTeam = 0; Ball.LastTouch = Att; Ball.bBeatsKeeper = n % 3 == 2;
			FName Got;
			Run(1.5f, [&](float) { return FPFPadInput(); }, [&]() { if (P[GK1].Act == EPFAct::Dive && !P[GK1].DiveDir.IsNearlyZero()) Got = P[GK1].KickAnim; return !Got.IsNone() || Phase != EPFPhase::Play; });
			if (Got.IsNone()) continue;
			++Dives; Takes.FindOrAdd(Got)++; if (Got == Prev) ++Repeats; Prev = Got;
			if (const FPFAnim* A = Sets[P[GK1].SpriteSet].Anims.Find(Got)) Cats.FindOrAdd(A->Cat)++;
			Phase = EPFPhase::Play;
		}
		FString L; for (const auto& KV : Cats) L += FString::Printf(TEXT("%s %d, "), *KV.Key.ToString(), KV.Value);
		UE_LOG(LogPF, Display, TEXT("PFKEEPERDIVES %d dives: %d different takes, %d the same as the one before | %s"), Dives, Takes.Num(), Repeats, *L);
		// v0.21 gkdive22: six dives drawn for each side at each goal instead of thirty-odd mirrored ones: all six are seen, few twice running
		const bool b22 = Sets[P[GK1].SpriteSet].Anims.Contains(TEXT("gk_getup22_a"));
		Check(b22 ? Dives > 20 && Takes.Num() == 6 && Repeats <= Dives / 5 && Cats.FindRef(TEXT("gk_dramatic")) > 0 : Dives > 20 && Takes.Num() > Dives / 3 && Repeats == 0 && Cats.FindRef(TEXT("gk_dramatic")) > 0, FString::Printf(TEXT("keeper dives vary (%d takes in %d dives, %d repeats, %d dramatic)"), Takes.Num(), Dives, Repeats, Cats.FindRef(TEXT("gk_dramatic"))));
	}
	// ---- v0.18 match-keepers (owner: "Let's make the movement free form, so you can move in all and any directions"): the
	// stick held at every 5 degrees round the circle, the ball at his feet and without it: he goes along the stick's own
	// angle (never rounded to 30), the ball pushed along it; half the tilt runs at about half the pace; the stick swept
	// round a full circle keeps his pace and the ball
	if (Want(TEXT("freemove")))
	{
		Clear(true); Rate(Att, 80);
		const bool bOn = PFFreeMove::On();
		int32 Bins[2] = {}, Ok[2] = {}; float MaxErr[2] = {}, MaxBall = 0.f; TSet<int32> Heads[2];
		for (int32 Wb = 0; Wb < 2; ++Wb)   // 0 with the ball, 1 without
			for (int32 k = 0; k < 72; ++k)
			{
				Clear(true); Rate(Att, 80); Human = Att;
				P[Att].Pos = FVector2D(-5.f, 0.f); P[Att].Facing = FVector2D(1, 0);
				P[Def].Pos = FVector2D(40.f, 30.f); P[Mate].Pos = FVector2D(-40.f, 30.f);
				if (Wb == 0) { Ball.Owner = Att; Ball.LastTouch = Att; Ball.LastTeam = 0; Ball.Pos = FVector(P[Att].Pos + FVector2D(0.4f, 0.f), 0.11f); }
				else Ball.Pos = FVector(-40.f, -30.f, 0.11f);
				const float A = FMath::DegreesToRadians(k * 5.f);
				const FVector2D Stick(FMath::Cos(A), FMath::Sin(A));
				const FVector2D WantDir = SafeN(Proj.ScreenDirToWorld(Stick));
				FVector2D P0 = P[Att].Pos; bool bP0 = false;
				Run(1.1f, [&](float T) { FPFPadInput In; In.Move = Stick; if (T > 0.7f && !bP0) { P0 = P[Att].Pos; bP0 = true; } return In; }, [&]() { return Wb == 0 && Ball.Owner != Att; });
				if (Wb == 0 && Ball.Owner != Att) continue;
				const FVector2D Went = P[Att].Pos - P0;
				if (Went.Size() < 0.5f) continue;
				const float Err = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((float)FVector2D::DotProduct(SafeN(Went), WantDir), -1.f, 1.f)));
				++Bins[Wb]; MaxErr[Wb] = FMath::Max(MaxErr[Wb], Err); if (Err <= 3.f) ++Ok[Wb];
				Heads[Wb].Add(FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Atan2(Went.Y, Went.X)) / 2.f));
				if (Wb == 0) { const FVector2D Bo = FVector2D(Ball.Pos.X, Ball.Pos.Y) - P[Att].Pos; if (Bo.Size() > 0.25f) MaxBall = FMath::Max(MaxBall, FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((float)FVector2D::DotProduct(SafeN(Bo), WantDir), -1.f, 1.f)))); }
			}
		// the tilt: half pushed, then fully, without the ball (no sprint button)
		auto PaceAt = [&](float Tilt)
		{
			Clear(true); Rate(Att, 80); Human = Att; P[Att].Pos = FVector2D(-5.f, 0.f); Ball.Pos = FVector(-40.f, -30.f, 0.11f);
			P[Def].Pos = FVector2D(40.f, 30.f); P[Mate].Pos = FVector2D(-40.f, 30.f);   // (nobody nearer the loose ball: the pad stays on him)
			const FVector2D Stick = StickFor(SafeN(FVector2D(1.f, 0.37f))) * Tilt;
			Run(1.2f, [&](float) { FPFPadInput In; In.Move = Stick; return In; }, [&]() { return false; });
			return (float)P[Att].Vel.Size();
		};
		const float PaceHalf = PaceAt(0.5f), PaceFull = PaceAt(0.8f);
		// the sweep: the stick turned a full circle in 2 s, the ball at his feet
		Clear(true); Rate(Att, 80); Human = Att;
		P[Att].Pos = FVector2D(-5.f, 0.f); Ball.Owner = Att; Ball.LastTouch = Att; Ball.LastTeam = 0; Ball.Pos = FVector(P[Att].Pos + FVector2D(0.4f, 0.f), 0.11f);
		P[Def].Pos = FVector2D(40.f, 30.f); P[Mate].Pos = FVector2D(-40.f, 30.f);
		Run(0.8f, [&](float) { FPFPadInput In; In.Move = FVector2D(1, 0); return In; }, [&]() { return false; });
		const float Straight = (float)P[Att].Vel.Size();
		double SumV = 0; int32 Nv = 0; bool bKept = true;
		Run(2.f, [&](float T) { const float A = T * PI; FPFPadInput In; In.Move = FVector2D(FMath::Cos(A), FMath::Sin(A)); return In; }, [&]() { SumV += P[Att].Vel.Size(); ++Nv; if (Ball.Owner != Att) bKept = false; return !bKept; });
		const float SweepV = float(SumV / FMath::Max(1, Nv));
		UE_LOG(LogPF, Display, TEXT("PFFREEMOVE %s: the stick at every 5 degrees - with the ball %d of %d along it within 3 degrees (worst %.1f), %d different headings (2-degree bins); without %d of %d (worst %.1f), %d headings; the ball ahead of him at most %.0f degrees off the stick | pace at half tilt %.2f m/s, at 0.8 %.2f (%.2f) | the stick swept round in 2 s with the ball: %.2f m/s against %.2f straight (%.2f), ball %s"),
			bOn ? TEXT("free") : TEXT("12-way (-pfnofreemove)"), Ok[0], Bins[0], MaxErr[0], Heads[0].Num(), Ok[1], Bins[1], MaxErr[1], Heads[1].Num(), MaxBall, PaceHalf, PaceFull, PaceHalf / FMath::Max(0.01f, PaceFull), SweepV, Straight, SweepV / FMath::Max(0.01f, Straight), bKept ? TEXT("kept") : TEXT("LOST"));
		if (bOn)
			Check(Bins[0] >= 68 && Ok[0] >= Bins[0] - 1 && Bins[1] >= 70 && Ok[1] >= Bins[1] - 1 && Heads[1].Num() >= 60 && PaceHalf < PaceFull * 0.8f && SweepV >= Straight * 0.8f && bKept,
				FString::Printf(TEXT("free movement: along the stick %d/%d with the ball, %d/%d without, %d headings; half tilt %.2f v %.2f; swept %.2f v %.2f, ball %s"), Ok[0], Bins[0], Ok[1], Bins[1], Heads[1].Num(), PaceHalf, PaceFull, SweepV, Straight, bKept ? TEXT("kept") : TEXT("lost")));
	}

	// ---- v0.18 match-keepers (owner: "On kickoff, a player should never be standing in an idle stance holding his leg"):
	// every restart, everyone standing waiting for it: the stance he is drawn in has both feet planted (idle_01 / idle_02),
	// never the stretch (idle_03, one foot held up)
	if (Want(TEXT("stance")))
	{
		static const EPFRestart Kinds[] = { EPFRestart::Kickoff, EPFRestart::ThrowIn, EPFRestart::GoalKick, EPFRestart::Corner, EPFRestart::FreeKick, EPFRestart::Penalty };
		static const TCHAR* KindName[] = { TEXT("kick-off"), TEXT("throw-in"), TEXT("goal kick"), TEXT("corner"), TEXT("free kick"), TEXT("penalty") };
		int32 Still = 0, Planted = 0, OneFoot = 0; FString Per;
		for (int32 i = 0; i < 6; ++i)
			for (int32 Tm = 0; Tm < 2; ++Tm)
				for (int32 Fr = 0; Fr < 4; ++Fr)   // a few moments of the wait (the idle takes loop)
				{
					Clear(false); TestRestart(Kinds[i], Tm, TestRestartSpot(Kinds[i], Tm, 0));
					Phase = Kinds[i] == EPFRestart::Kickoff ? EPFPhase::PreKick : EPFPhase::Restart;
					MatchClock = 10.f + Fr * 0.37f;
					int32 S = 0, Pl1 = 0, O1 = 0;
					for (FPFPlayer& Q : P)
					{
						if (Q.bKeeper || Q.bSentOff) continue;
						Q.Vel = FVector2D::ZeroVector; Q.Act = EPFAct::None;
						const FString Po = PoseFor(Q).ToString();
						if (!Po.StartsWith(TEXT("idle"))) continue;
						++S; if (Po.StartsWith(TEXT("idle_01")) || Po.StartsWith(TEXT("idle_02"))) ++Pl1; if (Po.StartsWith(TEXT("idle_03"))) ++O1;
					}
					Still += S; Planted += Pl1; OneFoot += O1;
					if (Tm == 0 && Fr == 0) Per += FString::Printf(TEXT("%s %d/%d (stretch %d), "), KindName[i], Pl1, S, O1);
				}
		UE_LOG(LogPF, Display, TEXT("PFSTANCE %s: %d men drawn standing waiting for a restart, %d both feet planted, %d in the stretch (one foot held up) | %s"),
			PFStance::On() ? TEXT("planted stance") : TEXT("own idle (-pfnosetstance)"), Still, Planted, OneFoot, *Per);
		if (PFStance::On()) Check(Still > 100 && OneFoot == 0 && Planted == Still, FString::Printf(TEXT("restart stance: %d of %d planted, %d in the stretch"), Planted, Still, OneFoot));
		Phase = EPFPhase::Play;
	}

	P[Att].Setup.Stats = Keep0; P[Def].Setup.Stats = KeepD; P[GK1].Setup.Stats = KeepK;
	for (FPFPlayer& Q : P) Q.bSentOff = false;

	// v0.17 (-pffans2; the owner: make sure they're "watching the actual game"): every nation's crowd faces the pitch in
	// every stand. For each Fans2 nation (at home, the next nation away) a stadium is built, the lights taking turns: the
	// stands the camera sees from behind (the near paddock, the west end) draw their fans' back views, the far stand and
	// the east end their fronts; those back views are the sheet's own, texel for texel, with no face left where the front
	// shows one and nothing under a seated fan's seat; every backrest is behind its fan, and the face of it the camera
	// sees is drawn, in that face's art (the shell's back from behind).
	if (Want(TEXT("crowd")))
	{
		const TArray<FPFClub>& Na = PFWorld::Nations();
		FPFProjection Pv = Proj; Pv.Az *= HeightScale;
		static const TCHAR* Stages[] = { TEXT("Daylight"), TEXT("Sunset"), TEXT("Floodlit") };
		auto SheetOf = [](const FPFClub& C)
		{
			for (const FString& K : { C.Slug, C.Id })
			{
				const FString R = FString::Printf(TEXT("GameData/Fans2/%s.png"), *K);
				if (!K.IsEmpty() && FPaths::FileExists(PF::DataPath(R))) return R;
			}
			return FString();
		};
		FPFStadium3D::bAuditSheet = true;
		int32 Built = 0;
		for (int32 i = 0; i < Na.Num(); ++i)
		{
			const FString Home = SheetOf(Na[i]), Away = SheetOf(Na[(i + 1) % Na.Num()]);
			if (Home.IsEmpty()) continue;
			FPFStadium3D St; St.SetAwaySheet(Away);
			St.Build(Pv, Home, Na[i].Kits.Home.Shirt, Na[i].Kits.Home.Trim, Stages[i % 3], 7000u + uint32(i));
			const FPFStadium3D::FCrowdAudit& A = St.Audit();
			const bool bViews = !A.bSeenFromBehind[0] && A.bSeenFromBehind[1] && A.bSeenFromBehind[2] && !A.bSeenFromBehind[3];
			int32 Wrong = 0, Empty = 0;
			for (int32 s = 0; s < 4; ++s) { Wrong += A.WrongView[s]; Empty += A.StandFans[s] == 0; }
			Check(A.bFans2 && A.bBaked && A.BakedDiff == 0 && A.FaceCells >= 80 && A.FaceLeft == 0 && A.SeatedCells == 20 && A.BelowSeat == 0 && bViews && Wrong == 0 && Empty == 0
				&& A.Seats > 10000 && A.SeatWrongSide == 0 && A.SeatHidden == 0 && A.SeatWrongMat == 0,
				FString::Printf(TEXT("crowd faces the pitch: %s v %s (%s) - back views %s, %d texels off, a face left in %d of %d, under the seat %d of %d; fans far %d near %d west %d east %d, %d the wrong way round; seats %d: %d on his pitch side, %d hidden, %d in the wrong face's art"),
					*FPaths::GetBaseFilename(Home), *FPaths::GetBaseFilename(Away), Stages[i % 3], A.bBaked ? TEXT("the sheet's own") : TEXT("DERIVED from the front"), A.BakedDiff, A.FaceLeft, A.FaceCells,
					A.BelowSeat, A.SeatedCells, A.StandFans[0], A.StandFans[1], A.StandFans[2], A.StandFans[3], Wrong, A.Seats, A.SeatWrongSide, A.SeatHidden, A.SeatWrongMat));
			++Built;
		}
		FPFStadium3D::bAuditSheet = false;
		Check(Built == 32, FString::Printf(TEXT("crowd faces the pitch: %d of 32 nations have a Fans2 sheet"), Built));
	}
}

void PFRoundTests()
{
	GBallFail = 0;
	const TArray<FPFClub>& C = PFWorld::Clubs();
	if (C.Num() < 2) { UE_LOG(LogPF, Display, TEXT("PFROUND no teams")); return; }
	FString Which; FParse::Value(FCommandLine::Get(), TEXT("pfroundtest="), Which);
	FPFMatch* M = new FPFMatch(); FPFMatchSetup S; S.Seed = 1616;
	S.Home = PFWorld::FriendlyTeam(C[0], false, 11); S.Away = PFWorld::FriendlyTeam(C[1], true, 13); S.HalfSeconds = 150.f; S.Home.bHuman = true;
	M->Init(S);
	M->RoundTests(Which);
	UE_LOG(LogPF, Display, TEXT("PFROUND self test: %d failed"), GBallFail);
	delete M;
}

// v0.14.1 -pfanimtest: the owner's approved takes in every nation's sets: each take resolves a frame of its own in every
// direction it is drawn in (no fallback to another direction or the still), kicks have a contact frame, dives know where
// they land, the recolour moved the kit (and only for other nations), and how long a nation's set takes to make
void PFAnimTests()
{
	GBallFail = 0;
	static const TCHAR* Player[] = { TEXT("walk"), TEXT("jog"), TEXT("run"), TEXT("sprint"), TEXT("dribble"), TEXT("idle"), TEXT("jockey"), TEXT("shot"), TEXT("shot_hard"), TEXT("pass"), TEXT("pass_short"),
		TEXT("through_ball"), TEXT("pass_long"), TEXT("cross"), TEXT("corner"), TEXT("volley"), TEXT("header"), TEXT("chest"), TEXT("first_touch"), TEXT("throwin"), TEXT("celebrate"), TEXT("slide"), TEXT("tackle"), TEXT("block") };
	static const TCHAR* Keeper[] = { TEXT("gk_set"), TEXT("gk_ready"), TEXT("gk_getup"), TEXT("gk_high"), TEXT("gk_punch"), TEXT("gk_tip"), TEXT("gk_parry"), TEXT("gk_dive_low"), TEXT("gk_dive_high") };
	static const TCHAR* Kicks[] = { TEXT("shot"), TEXT("shot_hard"), TEXT("pass"), TEXT("pass_short"), TEXT("through_ball"), TEXT("pass_long"), TEXT("cross"), TEXT("corner"), TEXT("volley"), TEXT("header"), TEXT("throwin"), TEXT("slide"), TEXT("tackle") };
	const TArray<FPFClub>& N = PFWorld::Nations();
	double Slowest = 0.; int32 Sets = 0, Takes = 0, Frames = 0;
	uint32 FranceShirt = 0;
	int32 HeadFrames = 0;   // v0.17 heads: resolved frames that carry a head anchor (-pfheads only)
	int32 NoBox = 0;        // v0.17 heads_keepers: anchored frames without a drawn-head overlay box (H12)
	for (const FPFClub& Nt : N)
		for (const TCHAR* Kd : { TEXT("player"), TEXT("away"), TEXT("keeper") })
		{
			FPFSpriteSet S; const double T0 = FPlatformTime::Seconds();
			const bool bOk = S.Load(FString::Printf(TEXT("W98/%s_%s"), *Nt.Id, Kd));
			Slowest = FMath::Max(Slowest, FPlatformTime::Seconds() - T0); ++Sets;
			if (!bOk || !S.bTakes) { Check(false, FString::Printf(TEXT("%s %s loads the approved takes"), *Nt.Id, Kd)); continue; }
			const bool bK = FCString::Strcmp(Kd, TEXT("keeper")) == 0;
			// v0.17 looks: with -pflooks every set carries its role's look map (and without it none is made)
			Check(PFLooks::On() ? S.Looks != nullptr : S.Looks == nullptr, FString::Printf(TEXT("%s %s: look map %s"), *Nt.Id, Kd, PFLooks::On() ? TEXT("made") : TEXT("not made")));
			// v0.17 heads_keepers: with -pfheads every set has its drawn-head overlay (and its look map with -pflooks), and a
			// keeper's head cells are drawn bigger (H3); without it none
			if (PFHeads::On())
				Check(S.HeadOrig != nullptr && (!PFLooks::On() || S.HeadOrigLook != nullptr) && (bK ? S.HeadScale > 1.01f : FMath::IsNearlyEqual(S.HeadScale, 1.f)),
					FString::Printf(TEXT("%s %s: drawn-head overlay %s, look %s, head scale %.3f"), *Nt.Id, Kd, S.HeadOrig ? TEXT("made") : TEXT("missing"), S.HeadOrigLook ? TEXT("made") : TEXT("none"), S.HeadScale));
			else Check(S.HeadOrig == nullptr && S.HeadOrigLook == nullptr, FString::Printf(TEXT("%s %s: no drawn-head overlay with heads off"), *Nt.Id, Kd));
			int32 Bad = 0;
			for (const TCHAR* Ac : (bK ? TArrayView<const TCHAR*>(Keeper) : TArrayView<const TCHAR*>(Player)))
			{
				const TArray<FName>* Tk = S.AnimTakes.Find(FName(Ac));
				if (!Tk || !Tk->Num()) { ++Bad; UE_LOG(LogPF, Display, TEXT("PFANIMTEST %s %s: no takes for %s"), *Nt.Id, Kd, Ac); continue; }
				for (const FName& T : *Tk)
				{
					const FPFAnim& A = S.Anims[T]; ++Takes;
					const bool bKick = !bK && TArrayView<const TCHAR*>(Kicks).ContainsByPredicate([Ac](const TCHAR* K) { return FCString::Strcmp(K, Ac) == 0; });
					if (bKick && A.Ev < 0) { ++Bad; UE_LOG(LogPF, Display, TEXT("PFANIMTEST %s: %s has no contact frame"), Kd, *T.ToString()); }
					if (bK && FString(Ac).StartsWith(TEXT("gk_dive")) && A.Ground[1] < 0) { ++Bad; UE_LOG(LogPF, Display, TEXT("PFANIMTEST %s: %s has no landing"), Kd, *T.ToString()); }
					const TArray<int32> Want = bK ? TArray<int32>{ 0 } : TArray<int32>{ 0, 3, 6, 9, 12, 15, 18, 21 };
					for (int32 Sl : Want)
						for (int32 i = 0; i < A.N; ++i)
						{
							uint8 Got = 255; const FPFFrame& F = S.Get(EPFDir(Sl), FPFSpriteSet::AnimFrame(T, i), &Got); ++Frames;
							if (F.HeadDir >= 0) { ++HeadFrames; if (F.HeadOrigPx.X <= 0.f) ++NoBox; }
							if (!F.bValid || !F.bRect || Got != Sl) { ++Bad; if (Bad < 6) UE_LOG(LogPF, Display, TEXT("PFANIMTEST %s %s: %s frame %d in %s drew %s"), *Nt.Id, Kd, *T.ToString(), i, FPFSpriteSet::DirName(EPFDir(Sl)), Got < 24 ? FPFSpriteSet::DirName(EPFDir(Got)) : TEXT("nothing")); }
						}
				}
			}
			if (Bad) Check(false, FString::Printf(TEXT("%s %s: %d problems"), *Nt.Id, Kd, Bad));
			{	// v0.17 the owner's picks (picks.json) took in this set
				FString Why; const int32 PB = PFAnimPicks::Check(S, Why);
				if (PB) UE_LOG(LogPF, Display, TEXT("PFANIMTEST %s %s picks: %s"), *Nt.Id, Kd, *Why);
				Check(PB == 0, FString::Printf(TEXT("%s %s: the owner's picks (%d problems)"), *Nt.Id, Kd, PB));
			}
			// the shirt: the colour at a fixed shirt texel of the first walk frame facing the camera
			if (!bK && S.Atlas)
			{
				const FPFFrame& F = S.Get(EPFDir::S, FPFSpriteSet::AnimFrame(TEXT("walk"), 0));
				FTexture2DMipMap& M = S.Atlas->GetPlatformData()->Mips[0];
				const uint8* Pxl = static_cast<const uint8*>(M.BulkData.LockReadOnly());
				const int32 X = int32((F.UV0.X + F.UV1.X) * 0.5f * S.AtlasPx.X), Y = int32((F.UV0.Y * 0.62f + F.UV1.Y * 0.38f) * S.AtlasPx.Y);
				const uint8* Q = Pxl + (int64(Y) * int64(S.AtlasPx.X) + X) * 4; const uint32 C = (uint32(Q[2]) << 16) | (uint32(Q[1]) << 8) | Q[0];
				M.BulkData.Unlock();
				if (Nt.Id == TEXT("france") && FCString::Strcmp(Kd, TEXT("player")) == 0) FranceShirt = C;
				UE_LOG(LogPF, Display, TEXT("PFANIMTEST %-12s %-6s shirt texel #%06X (kit %s)"), *Nt.Id, Kd, C, *Nt.Kits.Home.Shirt.ToFColor(false).ToHex().Left(6));
			}
		}
	// v0.17 candidate -pfgkdive2: both keeper sets of every nation carry a redrawn frame for each side of every dive and get-up frame
	if (PFGkDive2::On())
	{
		int32 D2 = 0, D2Bad = 0, Mir = 0, MirBad = 0, Paths = 0, PathBad = 0, Hand = 0, HandBad = 0; float HandRaw = 0.f;
		for (const FPFClub& Nt : N)
			for (const TCHAR* Kd : { TEXT("keeper"), TEXT("keeperback") })
			{
				FPFSpriteSet S;
				if (!S.Load(FString::Printf(TEXT("W98/%s_%s"), *Nt.Id, Kd))) { Check(false, FString::Printf(TEXT("gkdive2: %s %s loads"), *Nt.Id, Kd)); continue; }
				for (const TCHAR* Ac : { TEXT("gk_dive_low"), TEXT("gk_dive_high"), TEXT("gk_getup") })
					if (const TArray<FName>* Tk = S.AnimTakes.Find(FName(Ac)))
						for (const FName& T : *Tk)
						{
							for (int32 i = 0; i < S.Anims[T].N; ++i)
							{
								for (const TCHAR* Sd : { TEXT("_dl"), TEXT("_dr") })
								{
									const FName Pz(*(FPFSpriteSet::AnimFrame(T, i).ToString() + Sd)); ++D2;
									if (!S.Has(Pz) || !S.Get(EPFDir::S, Pz).bValid || !S.Get(EPFDir::S, Pz).bRect) { if (++D2Bad < 6) UE_LOG(LogPF, Display, TEXT("PFANIMTEST gkdive2 %s %s: no %s"), *Nt.Id, Kd, *Pz.ToString()); }
								}
								// the dive mirror (owner, 2026-12-05): screen-right is the screen-left frame mirrored about his feet
								const FName PL(*(FPFSpriteSet::AnimFrame(T, i).ToString() + TEXT("_dl"))), PR(*(FPFSpriteSet::AnimFrame(T, i).ToString() + TEXT("_dr")));
								if (!S.Has(PL) || !S.Has(PR) || S.Anims[T].Off22 >= 0) continue;   // (v0.21 gkdive22: each side its own drawing)
								const FPFFrame& FL = S.Get(EPFDir::S, PL); const FPFFrame& FR = S.Get(EPFDir::S, PR); ++Mir;
								if (FL.UV0 != FR.UV0 || FL.Px != FR.Px || FL.bFlip == FR.bFlip || !FMath::IsNearlyEqual(FR.Off.X, -(FL.Off.X + FL.Px.X), 0.05) || !FMath::IsNearlyEqual(FR.Off.Y, FL.Off.Y, 0.05))
									if (++MirBad < 6) UE_LOG(LogPF, Display, TEXT("PFANIMTEST gkdive2 %s %s: %s is not %s mirrored"), *Nt.Id, Kd, *PR.ToString(), *PL.ToString());
							}
							// each dive carries its ground path (the game moves him along it, his shadow under him)
							const FPFAnim& A = S.Anims[T];
							if (FCString::Strcmp(Ac, TEXT("gk_getup")) != 0) { if (A.Ground[1] > A.Ground[0] && A.D2Path.Num() == A.Ground[1] - A.Ground[0] + 1) ++Paths; else ++PathBad; }
							// set -> take-off (FPFMatch::Dive2Begin): from every set / ready stance frame the take-off starts where the stance
							// left him, so the hand-over is known for each pair (feet data for both) and within the 1.5 m the game moves him
							if (FCString::Strcmp(Ac, TEXT("gk_getup")) != 0 && A.Ground[0] >= 0)
								for (const TCHAR* Sd : { TEXT("_dl"), TEXT("_dr") })
								{
									const FName TO(*(FPFSpriteSet::AnimFrame(T, A.Ground[0]).ToString() + Sd));
									TArray<FName> St; if (const TArray<FName>* Sk = S.AnimTakes.Find(TEXT("gk_set"))) St = *Sk; St.Add(TEXT("gk_ready"));
									for (const FName& Sn : St) if (const FPFAnim* SA = S.Anims.Find(Sn))
										for (int32 i = 0; i < SA->N; ++i)
										{
											FVector2D Tex; ++Hand;
											if (!S.D2Handover(FPFSpriteSet::AnimFrame(Sn, i), TO, Tex) || Tex.Size() > 120.f) { if (++HandBad < 6) UE_LOG(LogPF, Display, TEXT("PFANIMTEST gkdive2 %s %s: no hand-over %s_f%02d > %s"), *Nt.Id, Kd, *Sn.ToString(), i, *TO.ToString()); }
											else HandRaw = FMath::Max(HandRaw, float(Tex.Size()));
										}
								}
						}
			}
		Check(Hand > 0 && HandBad == 0, FString::Printf(TEXT("gkdive2: the take-off carries on from every set / ready stance frame (%d hand-overs, %d without; art jump before the blend up to %.1f texels)"), Hand, HandBad, HandRaw));
		Check(Mir > 0 && MirBad == 0, FString::Printf(TEXT("gkdive2: every screen-right frame is its screen-left frame mirrored (%d, %d not)"), Mir, MirBad));
		Check(Paths > 0 && PathBad == 0, FString::Printf(TEXT("gkdive2: every dive take carries its ground path (%d, %d without)"), Paths, PathBad));
		UE_LOG(LogPF, Display, TEXT("PFANIMTEST gkdive2: %d mirrored pairs (%d not), %d dive takes with a ground path (%d without)"), Mir, MirBad, Paths, PathBad);
		Check(D2 > 0 && D2Bad == 0, FString::Printf(TEXT("gkdive2: %d redrawn dive frames resolve (%d missing)"), D2, D2Bad));
		UE_LOG(LogPF, Display, TEXT("PFANIMTEST gkdive2: %d redrawn frames checked, %d missing"), D2, D2Bad);
	}
	Check(FranceShirt != 0, TEXT("France's shirt texel was read"));
	if (PFLooks::On())
	{
		// v0.17 looks: every nation's 22 men have a look read off their portrait, a side is not one look, and an edited
		// picture still gets one (a squad mate's, by name)
		int32 Men = 0, Flat = 0; TMap<int32, int32> SkinUse, HairUse;
		for (const FPFClub& Nt : N)
		{
			TSet<int32> Seen;
			for (int32 i = 1; i <= 22; ++i)
			{
				FLinearColor R[10]; int32 Sk = -1, Hr = -1;
				const bool bOk = PFLooks::Ramps(FString::Printf(TEXT("%s_%d"), *Nt.Id, i), Nt.Id, TEXT("x"), R, &Sk, &Hr);
				Check(bOk, FString::Printf(TEXT("%s_%d has a look"), *Nt.Id, i)); ++Men;
				Seen.Add(Sk * 16 + Hr); ++SkinUse.FindOrAdd(Sk); ++HairUse.FindOrAdd(Hr);
			}
			if (Seen.Num() < 2) ++Flat;
		}
		FLinearColor R[10];
		Check(PFLooks::Ramps(TEXT("D:/my_picture.png"), TEXT("brazil"), TEXT("Edited Man"), R), TEXT("an edited picture still has a look"));
		Check(Flat == 0, FString::Printf(TEXT("%d nations with one look for all 22"), Flat));
		FString U; for (const auto& KV : SkinUse) U += FString::Printf(TEXT("s%d=%d "), KV.Key, KV.Value);
		for (const auto& KV : HairUse) U += FString::Printf(TEXT("h%d=%d "), KV.Key, KV.Value);
		UE_LOG(LogPF, Display, TEXT("PFANIMTEST looks: %d men, %s"), Men, *U);
	}
	// v0.22.1 awaykits23: every nation but Iran (no sheet) has its away kit from the owner's sheets, and its colours are the strip's
	if (PFKitParts::AwayKits23())
	{
		int32 New = 0, Off = 0;
		for (const FPFClub& Nt : N)
		{
			TArray<uint8> St; FString From;
			if (!PFKitParts::LoadStrip(Nt.Id, TEXT("away"), St, &From) || !From.Contains(TEXT("/away23/"))) continue;
			++New; const uint8* C = &St[(60 * 64 + 4) * 4]; const FLinearColor& Sh = Nt.Kits.Away.Shirt;   // the strip's own note of its shirt colour
			if (FMath::Abs(Sh.R * 255.f - C[2]) + FMath::Abs(Sh.G * 255.f - C[1]) + FMath::Abs(Sh.B * 255.f - C[0]) > 12.f) ++Off;
		}
		Check(New >= N.Num() - 1, FString::Printf(TEXT("awaykits23: %d of %d nations have their away kit from the sheets"), New, N.Num()));
		Check(Off == 0, FString::Printf(TEXT("awaykits23: %d away kits whose colours in the match data are not the strip's"), Off));
	}
	// v0.22.1 number23: each outfield set has its number map; nearly every drawing seen from behind shows a number; the ink stands out
	if (PFNum23::On() && N.Num())
	{
		int32 Kits = 0, NoMap = 0, Back = 0, BackNum = 0, NoMid = 0, Weak = 0;
		for (int32 n = 0; n < FMath::Min(12, N.Num()); ++n) for (const TCHAR* Kit : { TEXT("player"), TEXT("away") })
		{
			FPFSpriteSet S;
			if (!S.Load(FString::Printf(TEXT("W98/%s_%s"), *N[n].Id, Kit))) continue;
			++Kits; if (!S.NumMap) { ++NoMap; continue; }
			if (Kits == 1) for (const auto& KV : S.Frames) if (KV.Key.ToString().StartsWith(TEXT("north/"))) { ++Back; if (KV.Value.Num[0] >= 0) ++BackNum; }
			if (!PFNum23::Make(S) || PFNum23::Say(7).ToFColor(true).R != 7 || PFNum23::Say(23).ToFColor(true).R != 23) ++NoMid;
			const FLinearColor D = S.NumInk[0] - S.NumInk[1]; if (S.NumInk[1].A > 0.f && FMath::Abs(D.R) + FMath::Abs(D.G) + FMath::Abs(D.B) < 0.5f) ++Weak;
		}
		Check(Kits > 0 && NoMap == 0, FString::Printf(TEXT("number23: %d of %d outfield sets have no number map"), NoMap, Kits));
		Check(NoMid == 0, FString::Printf(TEXT("number23: %d sets cannot draw their numbers (M_PFNumber23, numbers23.png)"), NoMid));
		Check(BackNum >= Back * 0.97 && Back > 0, FString::Printf(TEXT("number23: %d of %d drawings from behind show a number"), BackNum, Back));
		Check(Weak == 0, FString::Printf(TEXT("number23: %d numbers with an edge of their own colour"), Weak));
	}
	// v0.17 heads: with -pfheads nearly every frame carries a head anchor (the rest keep the drawn head), every man has a
	// head type, and every head type has its upper cell in every facing and tilt; without it no frame carries one
	if (PFHeads::On())
	{
		Check(HeadFrames >= Frames * 0.97, FString::Printf(TEXT("heads: %d of %d frames carry a head anchor"), HeadFrames, Frames));
		Check(NoBox <= HeadFrames / 200, FString::Printf(TEXT("heads: %d of %d anchored frames have no drawn-head overlay box"), NoBox, HeadFrames));
		// v0.17 heads_keepers: the keeper seen from behind carries anchors and its overlay too (four nations: a set is slow to make)
		for (int32 n = 0; n < FMath::Min(4, N.Num()); ++n)
		{
			FPFSpriteSet S;
			if (!S.Load(FString::Printf(TEXT("W98/%s_keeperback"), *N[n].Id))) { Check(false, FString::Printf(TEXT("heads: %s keeperback loads"), *N[n].Id)); continue; }
			int32 Fr = 0, An = 0;
			for (const auto& KV : S.Frames) { ++Fr; if (KV.Value.HeadDir >= 0) ++An; }
			Check(An >= Fr * 0.85 && S.HeadOrig != nullptr && S.HeadScale > 1.01f, FString::Printf(TEXT("heads: %s keeperback %d of %d frames anchored, overlay %s, head scale %.3f"), *N[n].Id, An, Fr, S.HeadOrig ? TEXT("made") : TEXT("missing"), S.HeadScale));
		}
		{
			int32 Mu = -1;
			for (int32 h = 0; h < 256 && Mu < 0; ++h) if (PFHeads::HeadName(h) == TEXT("mullet")) Mu = h;
			Check(Mu >= 0 && PFHeads::KeepsDrawn(Mu), TEXT("heads: the France head (mullet) is kept as drawn"));
			int32 Fl = -1;
			for (int32 h = 0; h < 256 && Fl < 0; ++h) if (PFHeads::HeadName(h) == TEXT("flat_top")) Fl = h;
			Check(Fl < 0, TEXT("heads: no flat_top head (owner)"));
		}
		Check(PFHeads::Atlas() != nullptr, TEXT("heads: the heads atlas loads"));
		if (PFLooks::On()) Check(PFHeads::Look() != nullptr, TEXT("heads: the heads look map loads"));
		int32 Men = 0, NoHead = 0, Missing = 0; TMap<FString, int32> Use;
		for (const FPFClub& Nt : N)
			for (int32 i = 1; i <= 22; ++i)
			{
				const int32 H = PFHeads::HeadOf(FString::Printf(TEXT("%s_%d"), *Nt.Id, i), Nt.Id, TEXT("x")); ++Men;
				if (H < 0) { ++NoHead; continue; }
				++Use.FindOrAdd(PFHeads::HeadName(H));
			}
		for (const auto& KV : Use)
		{
			int32 H = -1;
			for (int32 h = 0; h < 256 && H < 0; ++h) if (PFHeads::HeadName(h) == KV.Key) H = h;
			for (int32 d = 0; d < 8; ++d) for (int32 a = -180; a < 180; a += 15) { PFHeads::FCell Cl; if (!PFHeads::Cell(H, d, float(a), false, Cl)) ++Missing; }
		}
		Check(NoHead == 0, FString::Printf(TEXT("heads: %d of %d men without a head type"), NoHead, Men));
		Check(Missing == 0, FString::Printf(TEXT("heads: %d head cells missing"), Missing));
		Check(PFHeads::HeadOf(TEXT("D:/my_picture.png"), TEXT("brazil"), TEXT("Edited Man")) >= 0, TEXT("heads: an edited picture still has a head"));
		// owner (heads board): a distinctive head is its one man's. Every man of every squad (places 1-30, so a longer edited
		// squad too) and 40 edited pictures per nation: a distinctive head is worn once, and a fallback is always basic
		{
			TMap<int32, int32> Worn; int32 FallDistinct = 0;
			for (const FPFClub& Nt : N)
			{
				for (int32 i = 1; i <= 30; ++i)
				{
					const FString Id = FString::Printf(TEXT("%s_%d"), *Nt.Id, i);
					const int32 H = PFHeads::HeadOf(Id, Nt.Id, Id);
					if (H >= 0 && !PFHeads::IsBasic(H)) ++Worn.FindOrAdd(H);
				}
				for (int32 k = 0; k < 40; ++k)
				{
					const int32 H = PFHeads::HeadOf(FString::Printf(TEXT("D:/edited_%d.png"), k), Nt.Id, FString::Printf(TEXT("Edited Man %d"), k * 7919));
					if (H >= 0 && !PFHeads::IsBasic(H)) ++FallDistinct;
				}
			}
			int32 Shared = 0; FString Dl;
			for (const auto& KV : Worn) { if (KV.Value != 1) ++Shared; Dl += FString::Printf(TEXT("%s "), *PFHeads::HeadName(KV.Key)); }
			Check(Worn.Num() > 0 && Shared == 0 && FallDistinct == 0, FString::Printf(TEXT("heads: %d distinctive heads, %d worn by more than one man, %d fallbacks distinctive"), Worn.Num(), Shared, FallDistinct));
			UE_LOG(LogPF, Display, TEXT("PFANIMTEST heads unique: %d distinctive heads each on one man, %d edited pictures all basic: %s"), Worn.Num(), N.Num() * 40, *Dl);
		}
		FString U; for (const auto& KV : Use) U += FString::Printf(TEXT("%s=%d "), *KV.Key, KV.Value);
		UE_LOG(LogPF, Display, TEXT("PFANIMTEST heads: %d of %d frames anchored, %d men, %d head types used: %s"), HeadFrames, Frames, Men, Use.Num(), *U);
	}
	else Check(HeadFrames == 0, FString::Printf(TEXT("heads off: %d frames carry a head anchor"), HeadFrames));
	// v0.17 the keeper's motion through the real game: no foot sliding, no snaps between takes, never into the net (PFGkMotion.cpp)
	{
		const TArray<FPFClub>& C = PFWorld::Clubs();
		if (C.Num() >= 2)
		{
			FPFMatch* M = new FPFMatch(); FPFMatchSetup Su; Su.Seed = 1717;
			Su.Home = PFWorld::FriendlyTeam(C[0], false, 11); Su.Away = PFWorld::FriendlyTeam(C[1], true, 13); Su.HalfSeconds = 150.f;
			M->Init(Su);
			GBallFail += M->GkMotionTest();
			delete M;
			// v0.18 match-keepers: the ball in his drawn gloves through every frame of his catches (PFGkCatch.cpp)
			FPFMatch* M2 = new FPFMatch(); M2->Init(Su);
			GBallFail += M2->GkCatchTest();
			delete M2;
		}
		else Check(false, TEXT("keeper motion: teams"));
	}
	UE_LOG(LogPF, Display, TEXT("PFANIMTEST %d sets, %d takes checked, %d frames resolved; slowest set %.2f s"), Sets, Takes, Frames, Slowest);
	UE_LOG(LogPF, Display, TEXT("PFANIMTEST self test: %d failed"), GBallFail);
}
