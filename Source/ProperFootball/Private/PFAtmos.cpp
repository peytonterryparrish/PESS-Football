// Proper Football v0.10.3 - atmosphere: the crowd's heat, near misses as events, hidden added time, half-time and
// full-time scenes. Design: fable_iss_advice_v3 (an ISS Deluxe study: design only, nothing of its art or sound is used).
// Owner: "make the atmosphere more fun, the fans more fun, the match to feel a little bit more exhilarating".
// -pfoldatmos keeps the v0.10.2 behaviour (one crowd loop at a fixed level, the whistle at the half's length).
#include "PFMatch.h"
#include "Misc/CommandLine.h"

namespace PFAtmosNS
{
	constexpr float AHalfLen = 52.5f, AHalfWid = 34.f, AGoalHalf = 3.66f, AGoalH = 2.44f;
	inline FVector2D AV2(const FVector& V) { return FVector2D(V.X, V.Y); }
	inline FVector2D ASafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	float ZoneM()
	{
		// how far from the goal line the attack makes the crowd loud (ISS: the last 30-35 m); -pfheatzone=M to tune
		static float Z = -1.f;
		if (Z < 0.f) { Z = 30.f; FParse::Value(FCommandLine::Get(), TEXT("pfheatzone="), Z); }
		return Z;
	}
	float ExitT()
	{
		// how long it stays loud after the ball leaves the zone (-pfheatexit=S): long enough that a pass back out and in
		// again is one swell, not two (ISS bursts last 3-10 s, typically 5)
		static float E = -1.f;
		if (E < 0.f) { E = 2.5f; FParse::Value(FCommandLine::Get(), TEXT("pfheatexit="), E); }
		return E;
	}
}
using namespace PFAtmosNS;

int64 FPFMatch::HeatDiag[8] = {};
TArray<float> FPFMatch::HeatBursts;

float FPFMatch::HalfLenNow() const
{
	if (bOldAtmos) return Setup.HalfSeconds;
	// ISS (v1 footage): the clock sits at 0:00 for 33-170 s while play goes on. Ours: +3 s a goal, +2 a booking, +1.5 any
	// other foul, held to 6-25 s for a 150 s half, plus 0-6 s nobody can predict
	const float K = Setup.HalfSeconds / 150.f;
	// v0.19.3: one to four minutes, as a referee of 1998 gave them (it ran to +9: 13 s is four minutes of a 150 s half)
	if (BallOn()) return Setup.HalfSeconds + FMath::Clamp(AddedT * 0.5f, 2.5f * K, 10.f * K) + AddedRoll * 0.5f * K;
	return Setup.HalfSeconds + FMath::Clamp(AddedT, 6.f * K, 25.f * K) + AddedRoll * K;
}

float FPFMatch::ClockLeft() const
{
	return FMath::Max(0.f, Setup.HalfSeconds - HalfT);
}

FString FPFMatch::MinuteLabel() const
{
	if (!bOldAtmos && Phase != EPFPhase::PreKick && HalfT > Setup.HalfSeconds)
	{
		const int32 N = FMath::Max(1, FMath::CeilToInt((HalfT - Setup.HalfSeconds) / Setup.HalfSeconds * 45.f));
		return FString::Printf(TEXT("%d+%d'"), Half * 45, N);
	}
	return FString::Printf(TEXT("%d'"), FMath::Max(1, FMath::CeilToInt(MatchClock)));
}

bool FPFMatch::LastMinuteChase(int32 Team) const
{
	if (bOldAtmos || Half != 2 || (Phase != EPFPhase::Play && Phase != EPFPhase::Restart)) return false;
	return HalfT > Setup.HalfSeconds - 30.f && Score[1 - Team] - Score[Team] == 1;
}

// ------------------------------------------------------------------------------------------------ crowd heat
void FPFMatch::UpdateHeat(float Dt)
{
	HeatShotT = FMath::Max(0.f, HeatShotT - Dt); HeatSaveT = FMath::Max(0.f, HeatSaveT - Dt);
	HeatHoldT = FMath::Max(0.f, HeatHoldT - Dt); HeatMidT = FMath::Max(0.f, HeatMidT - Dt);
	if (ClapAt >= 0.f) { ClapAt -= Dt; if (ClapAt < 0.f) { Sfx.Add(TEXT("crowd_clap")); ClapAt = -1.f; } }
	// ISS (v1 audio, 18 onsets checked): loud when the attack reaches the last 30-35 m, a shot, a free kick in range and
	// the whole goal; mid after a goal's kick-off and waiting on a penalty; calm otherwise. A step, not a slow fade.
	float H = 0.f;
	switch (Phase)
	{
	case EPFPhase::Goal: H = 1.f; break;
	case EPFPhase::FullTime: H = Score[0] > Score[1] ? 1.f : Score[0] < Score[1] ? 0.f : 0.5f; break;
	case EPFPhase::HalfTime: H = PhaseT < 2.f ? 0.5f : 0.f; break;
	case EPFPhase::PreKick: H = 0.f; break;
	case EPFPhase::Out: H = HeatHoldT > 0.f ? 1.f : 0.5f; break;
	case EPFPhase::Restart:
	{
		HeatZoneT = 0.f; HeatShotT = 0.f; HeatSaveT = 0.f;   // the whistle stops the swell
		const FVector2D Gc = GoalCentre(RestartTeam, true);
		if (Restart == EPFRestart::Penalty) H = 0.5f;
		else if (Restart == EPFRestart::Corner || (Restart == EPFRestart::FreeKick && FVector2D::Distance(RestartSpot, Gc) < 30.f)) H = 1.f;
		if (HeatHoldT > 0.f) H = 1.f;   // the "ooh" of a near miss rings on through the whistle
		break;
	}
	case EPFPhase::Play:
	{
		// the side attacking the end the ball is in, with it or with the last touch
		const float Bx = Ball.Pos.X;
		const int32 Att = (Bx >= 0.f) == (AttackDir(0) > 0) ? 0 : 1;
		const bool bTheirs = Ball.Owner >= 0 ? P[Ball.Owner].Team == Att : Ball.LastTeam == Att;
		const bool bHeld = KeeperHolding() && HoldT > 0.5f;   // the keeper has it: calm 0.5 s after the catch
		if (bHeld) { HeatZoneT = HeatShotT = HeatSaveT = 0.f; }
		if (!bHeld && bTheirs && AHalfLen - FMath::Abs(Bx) < ZoneM()) HeatZoneT = ExitT();   // stays up a moment after it leaves the zone
		else HeatZoneT = FMath::Max(0.f, HeatZoneT - Dt);
		H = (HeatZoneT > 0.f || HeatShotT > 0.f || HeatSaveT > 0.f || HeatHoldT > 0.f) ? 1.f : 0.f;
		if (H < 0.75f && bHeatWasLoud && HeatBurstT < 3.f && !bHeld) H = 1.f;   // a swell lasts at least 3 s (no flicker)
		break;
	}
	}
	// floors: 30 s after a goal's kick-off, while the clock shows 0:00, and the last 30 s of a close half
	if (Phase == EPFPhase::Play || Phase == EPFPhase::Restart || Phase == EPFPhase::PreKick)
	{
		if (HeatMidT > 0.f || InAddedTime() || (HalfT > Setup.HalfSeconds - 30.f && FMath::Abs(Score[0] - Score[1]) <= 1)) H = FMath::Max(H, 0.5f);
	}
	CrowdHeat = H;
	// sim log: how much of open play is loud, and how long the bursts and gaps are (ISS: loud 40%, bursts 3-10 s)
	if (Phase == EPFPhase::Play)
	{
		const bool bLoud = H > 0.75f;
		HeatDiag[0] += int64(Dt * 1e6);
		if (bLoud) { HeatDiag[1] += int64(Dt * 1e6); HeatBurstT += Dt; if (!bHeatWasLoud && HeatGapT > 0.f) { HeatDiag[4]++; HeatDiag[5] += int64(HeatGapT * 1e6); HeatGapT = 0.f; } }
		else { HeatGapT += Dt; if (bHeatWasLoud && HeatBurstT > 0.f) { HeatBursts.Add(HeatBurstT); HeatDiag[2]++; HeatBurstT = 0.f; } }
		bHeatWasLoud = bLoud;
	}
	else if (bHeatWasLoud && HeatBurstT > 0.f) { HeatBursts.Add(HeatBurstT); HeatDiag[2]++; HeatBurstT = 0.f; bHeatWasLoud = false; }
}

// ------------------------------------------------------------------------------------------------ near misses
void FPFMatch::NearMiss(const FVector& At)
{
	// within 4 m of a post (not sky-high), or under 1.5 m over the bar
	const bool bWide = FMath::Abs(At.Y) < AGoalHalf + 4.f && At.Z < AGoalH + 2.5f;
	const bool bOver = FMath::Abs(At.Y) < AGoalHalf + 0.5f && At.Z < AGoalH + 1.5f;
	if (!bWide && !bOver) return;
	HeatDiag[3]++;
	Sfx.Add(TEXT("crowd_ooh"));
	if (!(Phase == EPFPhase::Goal)) { CrowdMood = -1; CrowdTeam = LastShotTeam >= 0 ? LastShotTeam : 0; CrowdT = 2.f; }
	ShakeT = 0.f; ShakeAmp = 3.f;
	HeatHoldT = 1.2f;
	// the shooter can't believe it: hands on head for a second
	if (P.IsValidIndex(NearMissBy) && !P[NearMissBy].bKeeper && !P[NearMissBy].bSentOff && P[NearMissBy].Index != RestartTaker)
	{
		FPFPlayer& S = P[NearMissBy];
		S.Act = EPFAct::Celebrate; S.Clip = TEXT("dejected"); S.ActT = 0.f; S.ActLen = 1.0f; S.Vel *= 0.3f; S.PendingKick = EPFKick::None;
	}
	NearMissBy = -1;
}

void FPFMatch::Woodwork()
{
	++LooseN;   // v0.23.1 loose24: off the post it is a new loose ball
	if (bOldAtmos) return;
	HitStop = FMath::Max(HitStop, 0.06f); ShakeT = 0.f; ShakeAmp = 6.f;
	HeatSaveT = 2.f;                    // the rebound is live
	if (ClapAt < 0.f) ClapAt = 1.5f;    // applause after the "ooh"
}

// ------------------------------------------------------------------------------------------------ the whistle
void FPFMatch::BlowHalf()
{
	DropPresses26();
	if (Half == 1 && !OneHalf35()) { Phase = EPFPhase::HalfTime; PhaseT = 0; SetBanner(TEXT("HALF TIME"), bOldAtmos ? 3.f : 2.f); Sfx.Add(TEXT("whistle_long")); }
	else { Phase = EPFPhase::FullTime; PhaseT = 0; SetBanner(TEXT("FULL TIME"), 3.f); Sfx.Add(TEXT("whistle_three")); bResultSet = false; }
	if (bOldAtmos) return;
	// play stops where it is: nobody keeps the ball, actions finish as they are
	Ball.Owner = -1; bKeeperHands = false; bSPAim = false; bPassCharging = false;
	for (FPFPlayer& Pl : P) { Pl.PendingKick = EPFKick::None; Pl.bCharging = false; if (Pl.Act == EPFAct::Clip) Pl.Act = EPFAct::None; }
}

// ISS: "HALF TIME" 2 s, then the players walk for 4 s with the HUD off, black, the stats over the stadium; teams change
// ends. Ours: band 0-2 s, walk to the tunnel side 2-6 s, fade 6-6.5, stats 6.5-11 (a button skips from 7.5 s)
void FPFMatch::HalfTimeScene(float Dt, const FPFPadInput& Pad)
{
	for (FPFPlayer& Pl : P)
	{
		if (Pl.bSentOff) continue;
		Pl.bSprint = false;
		if (PhaseT < 2.f) Pl.Wish = FVector2D::ZeroVector;
		else
		{
			const FVector2D To(Pl.Pos.X * 0.7f, -AHalfWid - 3.f);   // toward the near touchline (the tunnel side)
			Pl.Wish = FVector2D::Distance(To, Pl.Pos) < 0.25f ? FVector2D::ZeroVector : ASafeN(To - Pl.Pos, FVector2D(0, -1)) * 0.32f;   // (v0.24: there: he does not turn to and fro on the spot)
		}
	}
	MovePlayers(Dt);
	BallPhysics(Dt);
	const bool bPress = !Setup.bWatchOnly && (Pad.bPass || Pad.bShootPressed || Pad.bLob || Pad.bThrough);
	if (PhaseT > 11.f || (PhaseT > 7.5f && bPress))
	{
		Half = 2; HalfT = 0; AddedT = 0.f; AddedRoll = AtmosRng.Range(0.f, 6.f);
		HeatMidT = 0.f;
		for (FPFPlayer& Pl : P) { Pl.Act = EPFAct::None; Pl.Vel = FVector2D::ZeroVector; }
		PlaceForKickoff(1 - FirstKickoffTeam);
		CamCenter = Proj.ToAtlas(FVector(Ball.Pos.X, Ball.Pos.Y, 0.f)); CamFocusS = CamCenter; CamVel = FVector2D::ZeroVector;
		FadeA = 1.f;   // the pitch fades up from black (PresentTick)
	}
}

// ISS: "TIME UP" 3 s, the score 2 s, "WIN" 1.5 s while the winners stand arms up and the losers drop to their knees
void FPFMatch::FullTimeScene(float Dt)
{
	if (!bResultSet)
	{
		bResultSet = true;
		const int32 Wn = Score[0] > Score[1] ? 0 : Score[1] > Score[0] ? 1 : -1;
		ResultLine = Wn < 0 ? FString(TEXT("DRAW")) : FString::Printf(TEXT("%s WIN"), *(Wn == 0 ? Setup.Home.Name : Setup.Away.Name).ToUpper());
		int32 k = 0;
		for (FPFPlayer& Pl : P)
		{
			if (Pl.bSentOff || Wn < 0) continue;
			Pl.Act = EPFAct::Celebrate; Pl.ActLen = 99.f; Pl.PendingKick = EPFKick::None; Pl.Vel *= 0.4f;
			if (Pl.Team == Wn) { Pl.Clip = TEXT("celebrate"); Pl.ActT = -0.08f * (k++ % 6); Pl.Facing = FVector2D(0, -1); }
			else { Pl.Clip = TEXT("dejected"); Pl.ActT = 0.f; }
		}
		// the home crowd: a roar if they won, a groan if they lost
		if (Wn == 0) Sfx.Add(TEXT("crowd_goal")); else if (Wn == 1) Sfx.Add(TEXT("crowd_groan"));
		GoalCeleb = int32(Score[0] * 5 + Score[1] * 11);
	}
	for (FPFPlayer& Pl : P) { Pl.Wish = FVector2D::ZeroVector; Pl.bSprint = false; }
	MovePlayers(Dt);
	BallPhysics(Dt);
	if (PhaseT >= 5.f && PhaseT - Dt < 5.f) SetBanner(ResultLine, 1.5f);
	bFinished = PhaseT > 6.5f;
}
