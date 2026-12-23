// Proper Football v0.18 match-ball (owner's round items 2, 5, 11, 14, 15):
//  netkeep     after a goal the ball stays in the net: the back, roof and side netting soak it up, it drops and rolls dead;
//              it never comes back out over the goal line (shots off the woodwork still come back out)
//  tappass     a tap of A finds the close team-mate the stick points at (the near man, not a better-lined one further on)
//  strikesync  every kick leaves the boot (or the head) on its drawn contact frame: the pad's kicks wait for the strike
//              frame instead of leaving on the press; a first-time strike (B, A, Y or X pressed with the ball on its way) is
//              started early by its wind-up so the foot meets the ball as it arrives - a shot, or a header at head height;
//              headers are started a wind-up before the ball reaches the head
//  crosshead   the man a cross is for attacks it where it reaches head height; B in flight heads it at goal, A heads it on;
//              a pad cross with nobody on the aim line still has a man to go to (control goes to him at the kick)
//  crossdirect crosses are lower and quicker and aimed between the six-yard box and the penalty spot
// Each is a ship-state switch (PF::Ship: -pfno<name> turns it off, -pfv016 all). The match engine calls in at a few small
// hooks (PFMatch.cpp); everything else is here, with the measurements (PFTAP, PFSYNC, PFXSTAT, PFNET) and the films.
#include "PFBallPlay.h"
#include "PFRun22.h"
#include "PFMatch.h"
#include "PFCore.h"
#include "PFSprites.h"
#include "PFBallPhys.h"
#include "PFWorld.h"
#include "UnrealClient.h"

namespace
{
	constexpr float HalfLen = 52.5f, HalfWid = 34.f, GoalHalf = 3.66f, GoalH = 2.44f, G = 13.0f, BallR = 0.11f;   // as PFMatch.cpp
	inline float RateK(float S, float K) { static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("pfoldratings")); return FMath::Clamp(((bOld ? S : 62.f + (S - 62.f) * K) - 1.f) / 98.f, 0.f, 1.f); }
	inline float T01(uint8 S) { return RateK(float(S), 1.35f); }
	inline FVector2D V2(const FVector& V) { return FVector2D(V.X, V.Y); }
	inline FVector2D SafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	inline FVector2D Rot(FVector2D V, float Deg) { const float R = FMath::DegreesToRadians(Deg); const float C = FMath::Cos(R), S = FMath::Sin(R); return FVector2D(V.X * C - V.Y * S, V.X * S + V.Y * C); }

	// the clip's contact (its EventIndex) in clip seconds, and how long the contact frame is held (PFPresent's kick table)
	float ClipEvent(FName Clip)
	{
		const FPFClip& C = PFClips::Get(Clip);
		if (C.EventIndex < 0) return -1.f;
		float Ev = 0.f; for (int32 i = 0; i < C.EventIndex && i < C.Times.Num(); ++i) Ev += C.Times[i];
		return Ev;
	}
	float HoldFor(FName Clip)
	{
		if (Clip == TEXT("header")) return 0.10f;
		if (Clip == TEXT("shot") || Clip == TEXT("volley")) return 0.08f;
		if (Clip == TEXT("pass") || Clip == TEXT("lob")) return 0.07f;
		return 1.f / 30.f;   // a take spread over its clip: one drawn frame
	}

	// ---- the tallies
	enum ESync { SY_Kickoff, SY_Pass, SY_PassFirst, SY_Through, SY_Shot, SY_ShotFirst, SY_Volley, SY_Header, SY_Cross, SY_Lob, SY_Chip, SY_Clear, SY_ThrowIn, SY_KeeperKick, SY_KeeperThrow, SY_Bicycle, SY_N };
	const TCHAR* SyncName[SY_N] = { TEXT("kick-off"), TEXT("pass"), TEXT("first-time pass"), TEXT("through ball"), TEXT("shot"), TEXT("first-time shot"), TEXT("volley"), TEXT("header"), TEXT("cross"),
		TEXT("lofted ball"), TEXT("chip"), TEXT("clearance"), TEXT("throw-in"), TEXT("keeper kick"), TEXT("keeper throw"), TEXT("overhead kick") };
	struct FSyncTally { int32 N = 0, OnFrame = 0, Early = 0, Late = 0, NoClip = 0, PadN = 0, PadOn = 0; double Sum = 0; float MaxAbs = 0; };
	FSyncTally GSync[SY_N];
	int32 GStrikePlanned = 0, GStrikeFired = 0, GStrikeCancelled = 0, GHeadPlanned = 0;
	int32 GWhy[8] = {};
	FString GTapNote;   // the last tap's candidates (the tap test's misses)   // PlanStrike with a button down: 0 his own kick, 1 not coming to him, 2 waist high, 3 head out of range, 4 not yet, 5 planned
	int32 GNetGoals = 0, GNetIn = 0;
	struct FCrossTally { int32 N = 0, Head = 0, Foot = 0, Def = 0, Keeper = 0, None = 0, Headers = 0, HeadOnT = 0, Goals = 0, HeadAtGoal = 0, HeadLineOn = 0, HeadGoal = 0, HeadKeeper = 0, HeadBlock = 0, HeadMate = 0, HeadOut = 0; double PeakSum = 0, HeadDist = 0; };
	FCrossTally GCross[2];
	bool bBP_XLog = false; FVector2D BP_XFromPos = FVector2D::ZeroVector;   // test: log each header at goal off a cross (-pfxheadlog)
}

namespace PFBallPlay
{
	bool NetKeep()     { static const bool b = PF::Ship(TEXT("netkeep"));     return b; }
	bool TapPass()     { static const bool b = PF::Ship(TEXT("tappass"));     return b; }
	bool StrikeSync()  { static const bool b = PF::Ship(TEXT("strikesync"));  return b; }
	bool CrossHead()   { static const bool b = PF::Ship(TEXT("crosshead"));   return b; }
	bool CrossDirect() { static const bool b = PF::Ship(TEXT("crossdirect")); return b; }
}

void PFBallPlayReport(const TCHAR* Tag)
{
	UE_LOG(LogPF, Display, TEXT("PFSWITCH %s: netkeep %d, tappass %d, strikesync %d, crosshead %d, crossdirect %d"), Tag,
		PFBallPlay::NetKeep(), PFBallPlay::TapPass(), PFBallPlay::StrikeSync(), PFBallPlay::CrossHead(), PFBallPlay::CrossDirect());
	int32 TN = 0, TOn = 0, TEarly = 0; float TMax = 0.f; double TSum = 0;
	for (int32 k = 0; k < SY_N; ++k)
	{
		const FSyncTally& S = GSync[k];
		if (!S.N) continue;
		const int32 Timed = S.N - S.NoClip;
		UE_LOG(LogPF, Display, TEXT("PFSYNC %s %-16s %4d kicks: on the contact frame %4d (%3.0f%%), ball gone before it %4d, after it %3d, no drawn kick %3d; gap mean %+6.1f ms, worst %5.1f ms; the pad's %d (on the frame %d)"),
			Tag, SyncName[k], S.N, S.OnFrame, Timed ? 100.f * S.OnFrame / Timed : 0.f, S.Early, S.Late, S.NoClip, Timed ? 1000.0 * S.Sum / Timed : 0.0, 1000.f * S.MaxAbs, S.PadN, S.PadOn);
		TN += Timed; TOn += S.OnFrame; TEarly += S.Early; TMax = FMath::Max(TMax, S.MaxAbs); TSum += S.Sum;
	}
	if (TN) UE_LOG(LogPF, Display, TEXT("PFSYNC %s all %d drawn kicks: on the contact frame %d (%.0f%%), ball gone before the contact frame %d; mean gap %+.1f ms, worst %.1f ms; first-time strikes planned %d (struck %d, called off %d), headers timed %d"),
		Tag, TN, TOn, 100.f * TOn / TN, TEarly, 1000.0 * TSum / TN, 1000.f * TMax, GStrikePlanned, GStrikeFired, GStrikeCancelled, GHeadPlanned);
	if (GNetGoals) UE_LOG(LogPF, Display, TEXT("PFNET %s %d goals: the ball in the net 2 s after %d (%.0f%%)"), Tag, GNetGoals, GNetIn, 100.f * GNetIn / GNetGoals);
	static const TCHAR* Bk[2] = { TEXT("open play"), TEXT("set pieces") };
	for (int32 b = 0; b < 2; ++b)
	{
		const FCrossTally& X = GCross[b];
		if (!X.N) continue;
		UE_LOG(LogPF, Display, TEXT("PFXSTAT %s %s: %d crosses into the box - met by an attacker %d (%.0f%%: head %d, feet %d), defender %d, keeper %d, nobody %d; headers on target %d of %d; goals %d; mean peak %.1f m"),
			Tag, Bk[b], X.N, X.Head + X.Foot, 100.f * (X.Head + X.Foot) / X.N, X.Head, X.Foot, X.Def, X.Keeper, X.None, X.HeadOnT, X.Headers, X.Goals, X.PeakSum / X.N);
		if (X.HeadAtGoal) UE_LOG(LogPF, Display, TEXT("PFXHEAD %s %s: %d headers at goal (%.1f m out): headed on target %d (%.0f%%: between the posts and under the bar at the line); then a goal %d, the keeper %d, blocked by a defender %d, a team-mate %d, wide / over / dead %d"),
			Tag, Bk[b], X.HeadAtGoal, X.HeadDist / X.HeadAtGoal, X.HeadLineOn, 100.f * X.HeadLineOn / X.HeadAtGoal, X.HeadGoal, X.HeadKeeper, X.HeadBlock, X.HeadMate, X.HeadOut);
	}
	for (FSyncTally& S : GSync) S = FSyncTally();
	GStrikePlanned = GStrikeFired = GStrikeCancelled = GHeadPlanned = 0; GNetGoals = GNetIn = 0;
	GCross[0] = GCross[1] = FCrossTally();
}

// ------------------------------------------------------------------------------------------------ the ball in the net
// BallPhysics' first call: from the goal until the kick-off the net owns the ball. Its shape is the drawn goal's (GoalBack):
// the roof from the bar back to 0.94 of its height 0.9 m in, the back net sloping from there to the grass 2 m behind the line,
// the side nets on the posts' lines. The back soaks up a hit (5% comes back), the mesh drags on it (it dies), and the goal
// mouth is a wall from inside: once over the line it never comes back out.
bool FPFMatch::NetKeep(float Dt)
{
	if (Phase != EPFPhase::Goal || !PFBallPlay::NetKeep() || FMath::Abs(Ball.Pos.X) < HalfLen + 0.02f) return false;
	if (Ball.Owner >= 0) { Ball.Owner = -1; bKeeperHands = false; }   // carried over the line: it stays in the net while he wheels away
	FVector& V = Ball.Vel;
	const float Sx = Ball.Pos.X > 0.f ? 1.f : -1.f;
	const int32 g = Sx > 0.f ? 1 : 0;
	Ball.Guide = -1; Ball.Curl = 0.f;
	if (Ball.Pos.Z > 0.12f || V.Z > 0.1f) { V.Z -= G * Dt; PFBallPhys::Air(V, Ball.Spin, Dt); }
	else { FVector2D H(V.X, V.Y); PFBallPhys::Ground(H, Ball.Spin, Surf, Dt); V.X = H.X; V.Y = H.Y; V.Z = 0.f; }
	Ball.Pos += V * Dt;
	if (Ball.Pos.Z < BallR) { Ball.Pos.Z = BallR; if (V.Z < -0.3f) { PFBallPhys::Bounce(V, Ball.Spin, Surf); V.Z *= 0.5f; } else V.Z = 0.f; }   // the net on it: a dead bounce
	float Dx = FMath::Abs(Ball.Pos.X) - HalfLen;
	bool bTouch = false;
	constexpr float Mouth = 0.13f;   // the whole ball over the line, and a little more
	if (Dx < Mouth) { Ball.Pos.X = Sx * (HalfLen + Mouth); Dx = Mouth; if (V.X * Sx < 0.f) V.X = -V.X * 0.1f; }
	const float RoofZ = GoalH * (Dx < 0.9f ? 1.f - 0.06f * Dx / 0.9f : 0.94f) - BallR;
	if (Ball.Pos.Z > RoofZ) { Ball.Pos.Z = RoofZ; if (V.Z > 0.f) V.Z = -V.Z * 0.1f; bTouch = true; }
	const float BackDx = 2.0f - 1.1f * FMath::Clamp((float)Ball.Pos.Z / (GoalH * 0.94f), 0.f, 1.f) - BallR;
	if (Dx > BackDx)
	{
		Ball.Pos.X = Sx * (HalfLen + BackDx);
		if (V.X * Sx > 0.f)
		{
			if (V.X * Sx > 1.5f) { NetHitV[g] = FMath::Abs(V.X); NetHitT[g] = 0.f; if (V.X * Sx > 4.f) Sfx.Add(TEXT("net")); }   // the net bellies out (drawn)
			V.X = -V.X * 0.05f; V.Y *= 0.3f; V.Z = FMath::Min(V.Z, 0.f) * 0.3f; Ball.Spin *= 0.2f;
		}
		bTouch = true;
	}
	const float SideY = GoalHalf - BallR - 0.05f;
	if (FMath::Abs(Ball.Pos.Y) > SideY)
	{
		const float Sy = Ball.Pos.Y > 0.f ? 1.f : -1.f;
		Ball.Pos.Y = Sy * SideY;
		if (V.Y * Sy > 0.f) { V.Y = -V.Y * 0.1f; V.X *= 0.5f; V.Z = FMath::Min(V.Z, 0.f) * 0.5f; }
		bTouch = true;
	}
	const float K = FMath::Exp(-Dt * (bTouch ? 9.f : 2.5f));
	V.X *= K; V.Y *= K;
	if (V.X * Sx < 0.f) V.X *= FMath::Exp(-Dt * 10.f);   // the netting under and behind it holds it: it does not roll back to the line (a top-corner shot stopped 0.17 m in)
	Ball.Roll += FVector2D(V.X, V.Y).Size() * Dt;
	return true;
}

// ------------------------------------------------------------------------------------------------ the watches (each step)
void FPFMatch::BallPlayStep(float Dt)
{
	BP_Clock += Dt;
	BP_PlanCool = FMath::Max(0.f, BP_PlanCool - Dt);
	if (Ball.Owner != BP_Owner) { BP_Owner = Ball.Owner; BP_OwnT = BP_Clock; }
	// the net (whatever the switch): where is the ball 2 s after a goal?
	if (Phase == EPFPhase::Goal)
	{
		if (!bBP_GoalSeen && PhaseT >= 2.f)
		{
			bBP_GoalSeen = true;
			const bool bIn = FMath::Abs(Ball.Pos.X) > HalfLen + 0.11f && FMath::Abs(Ball.Pos.Y) < GoalHalf && Ball.Pos.Z < GoalH;
			++GNetGoals; GNetIn += bIn ? 1 : 0;
			UE_LOG(LogPF, Display, TEXT("PFNET goal: 2 s after it the ball is %s (x %+.2f y %+.2f z %.2f, %.1f m/s)"), bIn ? TEXT("in the net") : TEXT("OUT of the net"), Ball.Pos.X, Ball.Pos.Y, Ball.Pos.Z, Ball.Vel.Size());
		}
	}
	else bBP_GoalSeen = false;
	// a deferred pad kick that never went (he lost the ball in the wind-up): its pad state is cleared
	if (bStrikeDefer)
	{
		const bool bLive = P.IsValidIndex(StrikeDeferBy) && P[StrikeDeferBy].Act == EPFAct::Clip && P[StrikeDeferBy].ActN == StrikeDeferN
			&& (P[StrikeDeferBy].PendingKick != EPFKick::None || P[StrikeDeferBy].Strike != 0);
		if (!bLive) { if (P.IsValidIndex(StrikeDeferBy)) PadKickDone(P[StrikeDeferBy]); bStrikeDefer = false; }
	}
	// a cross into the box (SyncNote saw a lofted ball struck): who met it, a header on target, a goal from it
	if (BP_XState == -1)
	{
		BP_XState = 0;
		if (P.IsValidIndex(BP_XFrom) && Ball.Owner < 0 && Ball.LastTouch == BP_XFrom && Ball.LastKind == int32(EPFKick::Lob) && Phase == EPFPhase::Play)
		{
			const FPFPlayer& K = P[BP_XFrom];
			const int32 Ad = AttackDir(K.Team);
			const float Vz = Ball.Vel.Z, Z0 = Ball.Pos.Z - 1.8f;
			const float Td = (Vz + FMath::Sqrt(FMath::Max(0.f, Vz * Vz + 2.f * G * Z0))) / G;
			const FVector2D L = V2(Ball.Pos) + V2(Ball.Vel) * Td * 0.85f;   // where it comes down through head height (drag shortens it)
			if (L.X * Ad > HalfLen - 18.f && L.X * Ad < HalfLen + 0.5f && FMath::Abs(L.Y) < 21.f && K.Pos.X * Ad > 10.f)
			{
				BP_XState = 1; BP_XTeam = K.Team; BP_XT = 0.f; BP_XFromPos = K.Pos; BP_XScore = Score[K.Team]; BP_XHeader = -1; BP_XPeak = Ball.Pos.Z;
				BP_XBucket = (Restart == EPFRestart::Corner || Restart == EPFRestart::FreeKick) && K.Index == RestartTaker && PhaseT < 3.f ? 1 : 0;
				GCross[BP_XBucket].N++;
			}
		}
	}
	else if (BP_XState >= 1)
	{
		BP_XT += Dt;
		FCrossTally& X = GCross[BP_XBucket & 1];
		const bool bGoal = Score[BP_XTeam] > BP_XScore;
		const int32 Who = Ball.Owner >= 0 ? Ball.Owner : Ball.LastTouch;
		if (BP_XState == 1)
		{
			BP_XPeak = FMath::Max(BP_XPeak, (float)Ball.Pos.Z);
			if (bGoal) { X.None++; X.Goals++; X.PeakSum += BP_XPeak; BP_XState = 0; }
			else if (Who != BP_XFrom && P.IsValidIndex(Who))
			{
				X.PeakSum += BP_XPeak;
				const FPFPlayer& Q = P[Who];
				if (Q.Team == BP_XTeam)
				{
					if (Ball.Owner < 0 && Ball.LastKind == int32(EPFKick::Header))
					{
						X.Head++; X.Headers++; BP_XState = 2; BP_XHeader = Who; BP_XHeadT = 0.f;
						if (bBP_HeadAtGoal)
						{
							// headed on target: its flight crosses the goal line between the posts, under the bar (a bounce first counts as under)
							const int32 Ad = AttackDir(BP_XTeam);
							const float Gx = Ad * HalfLen, Vx = Ball.Vel.X;
							X.HeadAtGoal++; X.HeadDist += FVector2D::Distance(V2(Ball.Pos), GoalCentre(BP_XTeam, true));
							if (bBP_XLog && P.IsValidIndex(BP_XFrom))
								UE_LOG(LogPF, Display, TEXT("PFXHEADAT by %d (the cross was for %d), %.1f m out, %.1f m across; the cross aimed %.1f m out %.1f across, struck from %.1f out %.1f across, %.2f s ago"),
									Who, P[BP_XFrom].KickTarget, HalfLen - Ball.Pos.X * Ad, Ball.Pos.Y * Ad, HalfLen - P[BP_XFrom].KickAim.X * Ad, P[BP_XFrom].KickAim.Y * Ad, HalfLen - BP_XFromPos.X * Ad, BP_XFromPos.Y * Ad, BP_XT);
							if (Vx * Ad > 0.5f)
							{
								const float Tl = (Gx - Ball.Pos.X) / Vx;
								const float Yl = Ball.Pos.Y + Ball.Vel.Y * Tl, Zl = Ball.Pos.Z + Ball.Vel.Z * Tl - 0.5f * G * Tl * Tl;
								X.HeadLineOn += FMath::Abs(Yl) < GoalHalf - 0.11f && Zl < GoalH - 0.11f;
							}
						}
						else BP_XState = 3;   // a headed pass or knock-down (A): not a shot
					}
					else { X.Foot++; BP_XState = 3; }
				}
				else if (Q.bKeeper) { X.Keeper++; BP_XState = 3; }
				else { X.Def++; BP_XState = 3; }
			}
			else if (Phase != EPFPhase::Play || BP_XT > 5.f) { X.None++; X.PeakSum += BP_XPeak; BP_XState = 0; }
		}
		else if (BP_XState == 2)
		{
			BP_XHeadT += Dt;
			if (bGoal) { X.HeadOnT++; X.Goals++; X.HeadGoal++; BP_XState = 0; }
			else if (P.IsValidIndex(Who) && Who != BP_XHeader)
			{
				const bool bK = P[Who].bKeeper && P[Who].Team != BP_XTeam;
				X.HeadOnT += bK; X.HeadKeeper += bK; X.HeadBlock += !bK && P[Who].Team != BP_XTeam; X.HeadMate += P[Who].Team == BP_XTeam;
				BP_XState = 3;
			}
			else if (Phase != EPFPhase::Play || BP_XHeadT > 2.5f) { X.HeadOut++; BP_XState = 0; }
		}
		else
		{
			if (bGoal) { X.Goals++; BP_XState = 0; }
			else if ((Ball.Owner >= 0 && P[Ball.Owner].Team != BP_XTeam) || BP_XT > 6.f || (Phase != EPFPhase::Play && Phase != EPFPhase::Goal)) BP_XState = 0;
		}
	}
}

// ------------------------------------------------------------------------------------------------ kick timing
float FPFMatch::ContactAt(const FPFPlayer& Pl) const
{
	if (Pl.Act != EPFAct::Clip) return -1.f;
	const float Ar = FMath::Max(0.1f, Pl.A.AnimRate);
	if (Pl.Clip == TEXT("bicycle")) return BikeLead;
	if (Pl.Clip == TEXT("header_dive"))
	{
		// drawn spread over the clip (PFPresent): its contact frame comes up at Ev / N of it
		if (Sets.IsValidIndex(Pl.SpriteSet)) { FName Tk; if (const FPFAnim* A = Sets[Pl.SpriteSet].FindAnim(Pl.Clip, Pl.Index, &Tk)) if (A->Ev > 0 && A->N > 1) return Pl.ActLen * float(A->Ev) / float(A->N); }
		return 0.f;
	}
	const float Ev = ClipEvent(Pl.Clip);
	return Ev < 0.f ? -1.f : Ev / Ar;
}

void FPFMatch::SyncNote(const FPFPlayer& Pl, EPFKick Type, FVector2D Aim, int32 Receiver)
{
	if (Type == EPFKick::Header) bBP_HeadAtGoal = Receiver < 0 && FVector2D::Distance(Aim, GoalCentre(Pl.Team, true)) < GoalHalf + 1.5f;
	// which action it is
	const bool bHad = Ball.Owner == Pl.Index && BP_Owner == Pl.Index && BP_Clock - BP_OwnT > 0.25f;   // at his feet a while (not first time)
	const bool bClip = Pl.Act == EPFAct::Clip;
	int32 K;
	if (Phase == EPFPhase::PreKick) K = SY_Kickoff;   // (the kick-off pass has no drawn kick)
	else if (bClip && Pl.Clip == TEXT("volley")) K = SY_Volley;
	else if (Type == EPFKick::Header || (bClip && (Pl.Clip == TEXT("header") || Pl.Clip == TEXT("header_dive")))) K = SY_Header;
	else if (bClip && Pl.Clip == TEXT("bicycle")) K = SY_Bicycle;
	else if (Type == EPFKick::Throw) K = Pl.bKeeper ? SY_KeeperThrow : SY_ThrowIn;
	else if (Type == EPFKick::Punt || (Pl.bKeeper && bClip && Pl.Clip == TEXT("goal_kick"))) K = SY_KeeperKick;
	else switch (Type)
	{
	case EPFKick::Pass: K = bHad ? SY_Pass : SY_PassFirst; break;
	case EPFKick::Through: K = SY_Through; break;
	case EPFKick::Shot: K = bHad ? SY_Shot : SY_ShotFirst; break;
	case EPFKick::Lob: K = Pl.CrossPeak >= 0.f ? SY_Cross : SY_Lob; break;
	case EPFKick::Chip: K = SY_Chip; break;
	case EPFKick::Clear: K = SY_Clear; break;
	default: K = SY_Lob; break;
	}
	FSyncTally& S = GSync[K];
	S.N++;
	const bool bPad = Pl.Index == Human && !Setup.bWatchOnly;
	if (bPad) S.PadN++;
	const float Ct = ContactAt(Pl);
	if (Ct < 0.f) S.NoClip++;
	else
	{
		const float Gap = Pl.ActT - Ct;   // game seconds: < 0 the ball left before the contact frame was drawn
		const float Hold = HoldFor(Pl.Clip) / FMath::Max(0.1f, Pl.A.AnimRate);
		S.Sum += Gap; S.MaxAbs = FMath::Max(S.MaxAbs, FMath::Abs(Gap));
		if (Gap < -0.5f / 120.f) S.Early++;
		else if (Gap > Hold + 0.5f / 120.f) S.Late++;
		else { S.OnFrame++; if (bPad) S.PadOn++; }
	}
	// a lofted ball: a cross into the box? (BallPlayStep, once it is in the air)
	if (Type == EPFKick::Lob) { BP_XState = -1; BP_XFrom = Pl.Index; }
}

// the pad's kick at his feet: its clip plays the wind-up and MovePlayers strikes it on the contact frame (FireKick); the wind-up
// already drawn while a bar filled is not drawn twice (the shot's charge pose is its first wind-up frame; the pass bar's last pose
// its second). A planned first-time strike (BP_PlanActT) starts where it meets the ball.
bool FPFMatch::PadStrikeDefer(FPFPlayer& H)
{
	if (!PFBallPlay::StrikeSync() || H.Act != EPFAct::Clip) { BP_PlanActT = -1.f; return false; }
	const float Ct = ContactAt(H);
	if (Ct <= 0.f) { BP_PlanActT = -1.f; return false; }
	const float Ar = FMath::Max(0.1f, H.A.AnimRate);
	if (BP_PlanActT >= 0.f) H.ActT = FMath::Min(BP_PlanActT, Ct);
	else if (H.Clip == TEXT("shot") && H.PendingKick == EPFKick::Shot) H.ActT = 0.04f / Ar;
	else if (H.Clip == TEXT("pass") && PendHoldT >= 0.20f) H.ActT = 0.03f / Ar;
	else H.ActT = 0.f;
	if (FeelOn(F_Snap)) H.ActT = FMath::Max(H.ActT, Ct - 0.055f * GameSpeed);   // v0.28 SNAP: the ball is off about 55 ms after the press
	BP_PlanActT = -1.f;
	H.bEventFired = false;
	bStrikeDefer = true; StrikeDeferBy = H.Index; StrikeDeferN = H.ActN;
	return true;
}

void FPFMatch::PadKickDone(const FPFPlayer& Pl)
{
	if (!bStrikeDefer || Pl.Index != StrikeDeferBy) return;
	bStrikeDefer = false; StrikeDeferBy = -1;
	bPendSpace = false; bPadThroughFixed = false; PendPassCharge = -1.f;
	PadShotQ = -1.f; PadBeats = -1; PadShotZ = -1.f; PadShotCurl = 0.f;
}

// when and how high the ball reaches him: the first close pass of its predicted path (PathPos, this step's) by his boot (a step
// in front of him) or his head, he carrying on as he moves; false if it does not come within reach
bool FPFMatch::StrikeArrival(const FPFPlayer& Pl, float& OutT, float& OutZ, FVector2D& OutAt, bool bHead, float* OutReachT) const
{
	OutT = 99.f; OutZ = 0.f; OutAt = V2(Ball.Pos);
	if (OutReachT) *OutReachT = 99.f;
	if (Ball.Owner >= 0) { if (Ball.Owner != Pl.Index) return false; OutT = 0.f; OutZ = Ball.Pos.Z; return true; }
	if (PathPos.Num() < 2) return false;
	const FVector2D C0 = bHead ? Pl.Pos : Pl.Pos + Pl.Facing * 0.35f;
	if (ChestOwn24(Pl))   // v0.23.3 chest24: off his own chest: struck as it drops through hip height
	{
		static const bool bLow = PF::Ship(TEXT("chestlow24")); const float ZDrop = bLow ? 0.66f : 0.8f, Far = bLow ? 1.6f : 1.2f; const FVector2D C1 = bLow ? Pl.Pos + (GoalCentre(Pl.Team, true) - Pl.Pos).GetSafeNormal() * 0.35f : C0;   // (v0.24: he is still turning to it)
		if (bHead) return false;
		for (int32 k = 1; k < PathPos.Num(); ++k)
			if (PathPos[k].Z < ZDrop && PathPos[k].Z < PathPos[k - 1].Z) { OutT = k * PathDt; OutZ = ZDrop; OutAt = V2(PathPos[k]); if (OutReachT) *OutReachT = Ball.Pos.Z < ZDrop + 0.15f ? 0.f : OutT; return FVector2D::Distance(OutAt, C1 + Pl.Vel * FMath::Min(OutT, 0.4f)) < Far; }
		return false;
	}
	const float Reach = bHead ? 0.6f + Pl.A.HeadReach * 0.25f : 1.0f;
	float Best = 1e9f, BestT = 0.f, BestZ = 0.f; FVector2D BestAt = OutAt;
	FVector A = Ball.Pos;
	const int32 N = FMath::Min(PathPos.Num(), int32(2.2f / PathDt));
	for (int32 k = 1; k < N; ++k)
	{
		const FVector B = PathPos[k];
		const float T0 = (k - 1) * PathDt, T1 = k * PathDt;
		const FVector2D Cm = C0 + Pl.Vel * FMath::Min(0.5f * (T0 + T1), 0.4f);
		// when it comes within Possession's reach of him (1.2 m from a step in front of him, a ball meant for him): he would
		// take it in there, so a strike has to be under way by then
		if (OutReachT && *OutReachT > 90.f && !bHead && B.Z < 1.f && FVector2D::Distance(Pl.Pos + Pl.Facing * 0.3f + Pl.Vel * FMath::Min(T1, 0.4f), V2(B)) < 1.3f) *OutReachT = T0;
		const FVector2D A2 = V2(A), Ab = V2(B) - A2;
		const float L2 = Ab.SizeSquared();
		const float U = L2 > 1e-6f ? FMath::Clamp((float)FVector2D::DotProduct(Cm - A2, Ab) / L2, 0.f, 1.f) : 0.f;
		const FVector2D Q = A2 + Ab * U;
		const float D = FVector2D::Distance(Q, Cm);
		if (D < Best) { Best = D; BestT = FMath::Lerp(T0, T1, U); BestZ = FMath::Lerp((float)A.Z, (float)B.Z, U); BestAt = Q; }
		else if (Best < Reach && D > Best + 0.05f) break;   // past its closest pass
		A = B;
	}
	if (Best > Reach) return false;
	OutT = BestT; OutZ = BestZ; OutAt = BestAt;
	return true;
}

bool FPFMatch::StrikeInReach(const FPFPlayer& Pl, bool bHead) const
{
	if (Ball.Owner >= 0) return Ball.Owner == Pl.Index && !bHead;
	if (bHead) return Ball.Pos.Z > 1.0f && Ball.Pos.Z < 2.8f && FVector2D::Distance(Pl.Pos, V2(Ball.Pos)) < 0.6f + Pl.A.HeadReach * 0.25f;
	return Ball.Pos.Z < (Pl.Clip == TEXT("volley") ? 1.35f : 0.8f) && FVector2D::Distance(Pl.Pos + Pl.Facing * 0.35f, V2(Ball.Pos)) < (Pl.Clip == TEXT("volley") ? 1.0f : 0.8f);
}

// HumanControl, before the ball is at his feet: B, A, Y or X pressed with the ball on its way to him is struck first time -
// its clip started a wind-up early, so the contact frame comes up as the ball gets there (StrikeStep keeps them in time).
// The ball's height then picks the strike: on the grass the shot, pass, through ball or cross; at head height a header (B at
// goal, A on to a team-mate or down into his path); in between B is a volley as it drops to him (Possession) and A a touch.
// crosshead: a team-mate headed it a moment ago (his 0.3 s no-touch after the kick still running): no second head on it a
// frame later (the cross film had two of ours heading it 0.01 s apart)
static bool MateJustHeaded(const TArray<FPFPlayer>& P, const FPFBall& Ball, const FPFPlayer& Pl)
{
	return PFBallPlay::CrossHead() && Ball.LastKind == int32(EPFKick::Header) && Ball.LastTeam == Pl.Team && P.IsValidIndex(Ball.LastTouch)
		&& Ball.LastTouch != Pl.Index && P[Ball.LastTouch].NoTouch > 0.1f;
}

bool FPFMatch::PlanStrike(FPFPlayer& H, const FPFPadInput& Pad, FVector2D RawDir, FVector2D AimDir)
{
	if (H.Strike != 0)
	{
		if (H.Act == EPFAct::Clip && H.ActN == H.StrikeN)
		{
			// on his way into it: with the stick let go he steps onto the ball's line
			float T, Z; FVector2D At;
			if ((Pad.Move.SizeSquared() < 0.03f || GoFor24()) && StrikeArrival(H, T, Z, At, H.Strike == uint8(EPFKick::Header)))
			{
				const FVector2D C0 = H.Strike == uint8(EPFKick::Header) ? H.Pos : H.Pos + H.Facing * 0.35f;
				const FVector2D To = At - C0;
				if (Pad.Move.SizeSquared() < 0.03f || To.Size() < 0.5f || FVector2D::DotProduct(To.GetSafeNormal(), RawDir) < 0.6f)   // v0.23.2: the stick aims, he meets the ball
				H.Wish = To.Size() > 0.15f ? SafeN(To) * FMath::Clamp(To.Size() / 1.2f, 0.f, 0.7f) : FVector2D::ZeroVector;
			}
			return true;
		}
		H.Strike = 0;
	}
	if (!PFBallPlay::StrikeSync() || Phase != EPFPhase::Play || Ball.Owner >= 0 || H.bKeeper || H.NoTouch > 0.f || BP_PlanCool > 0.f) return false;
	if (!(H.Act == EPFAct::None || (H.Act == EPFAct::Clip && H.PendingKick == EPFKick::None))) return false;
	const uint8 Btn = bPreShot ? 0 : BufPass > 0.f ? 1 : BufThrough > 0.f ? 2 : BufLob > 0.f ? 3 : 4;
	if (Btn == 4 || (Btn != 0 && bPassCharging)) return false;
	if (Btn == 0 && bChestOn && ChestLow24()) return false;   // v0.24: down on his chest first
	if (Ball.LastTouch == H.Index && Ball.LastKind != 16 && Ball.LastKind != 17 && Ball.LastKind != 18) { GWhy[0]++; return false; }   // his own kick
	float T = 99.f, Z = 0.f, ReachT = 99.f; FVector2D At;
	if (!StrikeArrival(H, T, Z, At, false, &ReachT))
	{
		// not to his feet: to his head?
		if (!StrikeArrival(H, T, Z, At, true) || Z < 1.15f) { GWhy[1]++; return false; }
	}
	bool bHead = Z >= 1.15f;
	if (bHead) { if (!StrikeArrival(H, T, Z, At, true) || Z < 1.15f || Z > 2.6f) { GWhy[3]++; return false; } }
	if (bHead && Btn == 0 && Loose24() && (bChestOn || (Z < 1.56f && ChestSet24(H)) || (Ball.LastTouch == H.Index && Ball.LastKind == 16))) return false;   // v0.23.1: on the chest first, then the volley
	// v0.21.1: a waist-high ball with B down is a volley, wound up before it gets there like every other first-time strike (it was
	// left to Possession, which only knew crosses and lobs near goal); A, X and Y take it down
	static const bool bVol21 = PF::Ship(TEXT("firsttime21"));
	const bool bVolley = !bHead && Z >= 0.45f;
	if (bVolley && (Btn != 0 || !bVol21)) { GWhy[2]++; return false; }
	if (bHead && MateJustHeaded(P, Ball, H)) { GWhy[3]++; return false; }   // a team-mate headed it a moment ago (crosshead)
	const FName Clip = bHead ? FName(TEXT("header")) : bVolley ? FName(TEXT("volley")) : Btn == 0 ? FName(TEXT("shot")) : Btn == 3 ? FName(TEXT("lob")) : FName(TEXT("pass"));
	const float Ar = FMath::Max(0.1f, H.A.AnimRate);
	const float Lead = ClipEvent(Clip) / Ar;
	// not yet: planned a wind-up before the ball gets there, and before it is near enough for him to take it in (Possession's
	// reach for a ball meant for him is 1.2 m from his middle: ~0.1 s before it reaches his boot) - the wind-up waits on its
	// first frame for it (StrikeStep)
	if (T > Lead + 0.6f * PathDt && (bHead || ReachT > 1.5f / 120.f)) { GWhy[4]++; return false; }
	if (Quick24() && Btn == 0 && !bHead && !bVolley && Ball.Vel.Size() < 8.f && Ball.Pos.Z < 0.5f)
	{
		const int32 k = FMath::Clamp(FMath::RoundToInt(Lead / PathDt), 0, PathPos.Num() - 1);
		if (FVector2D::Distance(V2(PathPos[k]), H.Pos + H.Facing * 0.35f + H.Vel * FMath::Min(Lead, 0.4f)) > 0.6f) { GWhy[4]++; return false; }   // not there yet: he runs on
	}
	GWhy[5]++;
	BP_PlanActT = FMath::Max(0.f, Lead - T);
	H.StrikeBtn = Btn; H.bCharging = false;
	if (bHead)
	{
		StartClip(H, TEXT("header"));
		H.ActT = BP_PlanActT; BP_PlanActT = -1.f;
		if (Btn == 0)
		{
			// at goal: the stick picks the post (let go: the far one from where he is, away from the keeper)
			const FVector2D Goal = GoalCentre(H.Team, true);
			if (FVector2D::Distance(H.Pos, Goal) > 24.f && HandsOff(H))   // v0.21.1: too far out to score: headed clear, the way the stick points
			{
				H.KickAim = H.Pos + (RawDir.IsZero() ? FVector2D(AttackDir(H.Team), 0.f) : RawDir) * 20.f; H.KickTarget = -1;
				bPreShot = bPreShotHeld = false; ++PT_FirstTime;
			}
			else {
			float KY = Goal.Y; for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != H.Team && !K.bSentOff) KY = K.Pos.Y;
			const float Side = (!RawDir.IsZero() && FMath::Abs(RawDir.Y) > 0.42f) ? FMath::Sign(RawDir.Y) : FMath::Abs(H.Pos.Y - Goal.Y) > 1.5f ? -FMath::Sign(H.Pos.Y - Goal.Y) : (KY > Goal.Y ? -1.f : 1.f);
			H.KickAim = Goal + FVector2D(0.f, Side * (GoalHalf - 1.3f)); H.KickTarget = -1;   // (a header is less exact than a shot: inside the post)
			if (Aim24()) { int32 Zn; float Sd; H.KickAim.Y = Goal.Y + AimY24(H, RawDir, 0.9f, Zn, Sd); }   // v0.23.1: where the stick points
			bPreShot = bPreShotHeld = false; ++PT_FirstTime; ++PT_FirstTimeShots; Diag[55]++;
			}
		}
		else
		{
			// on: to the man the stick picks (none: knocked down into his path)
			FVector2D Sp; const int32 R = PadPassTarget(H, AimDir, PendHoldT, Sp);
			H.KickTarget = R; H.KickAim = R >= 0 ? P[R].Pos + P[R].Vel * 0.4f : H.Pos + AimDir * 4.f;
			++PT_FirstTime;
		}
		BufPass = BufLob = BufThrough = BufShoot = 0.f; PassPick = -1; bPassCharging = false;
		H.Strike = uint8(EPFKick::Header);
		if (BallOn()) RivalJumps(H, At);
	}
	else
	{
		if (Btn == 0)
		{
			bPreShot = bPreShotHeld = false; ++PT_FirstTime; ++PT_FirstTimeShots; Diag[55]++;
			BufPass = BufLob = BufThrough = BufShoot = 0.f; bPassCharging = false;
			PadShoot(H, Pad, RawDir, AimDir, true);   // its clip starts at BP_PlanActT (PadStrikeDefer)
			if (bVolley && H.Act == EPFAct::Clip && H.PendingKick != EPFKick::None)   // the same shot, struck with the volley
			{
				const FVector2D Ai = H.KickAim; const float Pw = H.KickPower; const int32 Tg = H.KickTarget; const EPFKick Kd = H.PendingKick;
				StartClip(H, TEXT("volley"), Kd); H.KickAim = Ai; H.KickPower = Pw; H.KickTarget = Tg; H.ActT = FMath::Max(0.f, Lead - T); H.Facing = SafeN(Ai - H.Pos, H.Facing);
			}
		}
		else
		{
			if (Btn == 1)
			{
				FVector2D Sp; const int32 R = PadPassTarget(H, AimDir, PendHoldT, Sp);
				PendPassCharge = FMath::Clamp(PendHoldT / PassFullT, 0.f, 1.f);
				StartClip(H, TEXT("pass"), EPFKick::Pass); H.KickPower = 0.6f;
				if (R >= 0) { H.KickTarget = R; H.KickAim = P[R].Pos; }
				else
				{
					int32 Ch = -1; float CD = 15.f;
					for (const FPFPlayer& Q : P) if (Q.Team == H.Team && Q.Index != Human && !Q.bSentOff && !Q.bKeeper) { const float Dd = FVector2D::Distance(Q.Pos, Sp); if (Dd < CD) { CD = Dd; Ch = Q.Index; } }
					bPendSpace = true; H.KickTarget = Ch; H.KickAim = Sp;
				}
			}
			else if (Btn == 2)
			{
				FVector2D Pt; float Tt = 0.f;
				const int32 R = PadThroughPick(H, AimDir, PendHoldT, Pad.bChipMod, Pt, Tt);
				bPadThroughFixed = true; PadThroughT = Tt;
				StartClip(H, TEXT("pass"), EPFKick::Through); H.KickTarget = R; H.KickAim = Pt; H.KickPower = 0.75f;
			}
			else
			{
				FVector2D Pt; int32 R = PadCrossPick(H, AimDir, PendLobHoldT, Pt);
				SetCross(H, Pt, CrossChargeFor(PendLobHoldT), PendLobHoldT < PassTapT);
				if (R < 0) R = CrossReceiver(H, H.KickAim);
				PendLobHoldT = 0.25f;
				StartClip(H, TEXT("lob"), EPFKick::Lob); H.KickTarget = R; H.KickPower = 0.85f;
			}
			++PT_FirstTime;
			BufPass = BufLob = BufThrough = BufShoot = 0.f; PassPick = -1; bPassCharging = false;
			PadStrikeDefer(H);
		}
		if (H.Act != EPFAct::Clip || H.PendingKick == EPFKick::None) { BP_PlanActT = -1.f; return true; }   // (PadShoot gave it up)
		H.Strike = uint8(H.PendingKick); H.PendingKick = EPFKick::None;
	}
	H.StrikeN = H.ActN;
	++GStrikePlanned;
	// one man of a side goes for the ball: a team-mate's planned header gives way to the pad's (film: two men headed one cross a frame apart)
	for (FPFPlayer& Q : P) if (Q.Team == H.Team && Q.Index != H.Index && Q.Strike != 0 && Q.StrikeBtn == 4) StrikeCancel(Q);
	return true;
}

// after MovePlayers: a planned strike's wind-up keeps time with the ball (it comes sooner: skip ahead; later: hold the frame);
// on the contact frame it is struck if the ball is there, held a moment for it if it is about to be, else called off
void FPFMatch::StrikeStep(float Dt)
{
	if (!PFBallPlay::StrikeSync()) return;
	// while a man waits on his strike, his team-mates by the ball leave it to him (film: a team-mate's head got there a frame first)
	auto LeaveIt = [&](const FPFPlayer& S) { for (FPFPlayer& Q : P) if (Q.Team == S.Team && Q.Index != S.Index && !Q.bKeeper && Q.Strike == 0 && FVector2D::Distance(Q.Pos, V2(Ball.Pos)) < 3.f) Q.NoTouch = FMath::Max(Q.NoTouch, 1.5f * Dt); };
	for (FPFPlayer& Pl : P)
	{
		if (Pl.Strike == 0) { Pl.StrikeWait = 0.f; continue; }
		if (Pl.Act != EPFAct::Clip || Pl.ActN != Pl.StrikeN || Phase != EPFPhase::Play || (Ball.Owner >= 0 && Ball.Owner != Pl.Index)) { StrikeCancel(Pl); continue; }
		const bool bHead = Pl.Strike == uint8(EPFKick::Header);
		const float Ct = ContactAt(Pl);
		const float Hold = HoldFor(Pl.Clip) / FMath::Max(0.1f, Pl.A.AnimRate);
		float T = 99.f, Z = 0.f; FVector2D At;
		const bool bComing = StrikeArrival(Pl, T, Z, At, bHead);
		if (Pl.ActT < Ct)
		{
			if (bComing)
			{
				const float Want = Ct - T;
				if (Want > Pl.ActT + 0.5f * Dt) { Pl.ActT = FMath::Min(Ct, Want); if (!bHead) Pl.StrikeWait = 0.f; }
				else if (Want < Pl.ActT - 0.5f * Dt && !(Quick24() && !bHead && Pl.Index == Human && !Setup.bWatchOnly && Pl.Clip != TEXT("volley") && Ball.Vel.Size() < 8.f && FVector2D::Distance(Pl.Pos + Pl.Facing * 0.35f, V2(Ball.Pos)) < 0.7f))   // (v0.24: there already: he does not wait over it)
				{
					Pl.ActT = FMath::Max(Pl.ActT - Dt, Want); Pl.StrikeWait += Dt;
					// v0.23 headwait23: a man in the air cannot wait for it. There now: he heads it; not there: he comes down and runs on
					if (bHead && Pl.StrikeWait > 0.1f && PFRun23::HeadWait())
					{
						if (StrikeInReach(Pl, true)) { Pl.ActT = Ct; StrikeFire(Pl); continue; }
						D23[5]++; StrikeCancel(Pl); if (Pl.Index != Human || Setup.bWatchOnly) Pl.NoTouch = 0.12f;
						continue;
					}
				}
			}
			if (Pl.ActT < Ct - 0.25f * Dt) { Pl.NoTouch = FMath::Max(Pl.NoTouch, 1.5f * Dt); LeaveIt(Pl); continue; }
			Pl.ActT = FMath::Max(Pl.ActT, Ct);
		}
		if (StrikeInReach(Pl, bHead)) { StrikeFire(Pl); continue; }
		if (bComing && Pl.ActT - Ct < Hold && T < Hold - (Pl.ActT - Ct) + Dt) { Pl.NoTouch = FMath::Max(Pl.NoTouch, 1.5f * Dt); LeaveIt(Pl); continue; }
		StrikeCancel(Pl);
	}
	PlanHeaders(Dt);
	PlanFirstTime();   // v0.19.3 (PFOnBall.cpp)
}

void FPFMatch::StrikeFire(FPFPlayer& Pl)
{
	const EPFKick K = EPFKick(Pl.Strike);
	Pl.Strike = 0; Pl.bEventFired = true; Pl.NoTouch = 0.f;
	if (Pl.Team == OffsideTeam && Pl.Index < 32 && (OffsideMask & (1u << Pl.Index))) { PadKickDone(Pl); Offside(Pl); return; }
	++GStrikeFired;
	if (K == EPFKick::Header)
	{
		const FVector2D Goal = GoalCentre(Pl.Team, true);
		const bool bAtGoal = Pl.KickTarget < 0 && FVector2D::Distance(Pl.Pos, Goal) < 18.f && FVector2D::Distance(Pl.KickAim, Goal) < GoalHalf + 1.f;
		const bool bOffCross = PFBallPlay::CrossHead() && Ball.LastKind == int32(EPFKick::Lob) && Ball.LastTeam == Pl.Team;
		if (bAtGoal) { Shots[Pl.Team]++; LastShotTeam = Pl.Team; }
		Kick(Pl, EPFKick::Header, Pl.KickAim, 0.7f, Pl.KickTarget);
		// crosshead: a header at goal off a team-mate's cross takes the cross's pace (12 - 19 m/s by his heading; was 8 - 18), and a
		// defender within 2.5 m of him has no time to react to it (0.18 s; the ball is past him first). v0.18 test: 8 - 10 of
		// every 13 - 16 headers at goal were blocked by the man marking him.
		if (bAtGoal && bOffCross)
		{
			const FVector2D Vh = V2(Ball.Vel); const float Want = FMath::Lerp(12.f, 19.f, T01(Pl.Setup.Stats.Heading));
			if (Vh.Size() < Want) { const FVector2D Nv = SafeN(Vh) * Want; Ball.Vel.X = Nv.X; Ball.Vel.Y = Nv.Y; }
			for (FPFPlayer& O : P) if (O.Team != Pl.Team && !O.bKeeper && !O.bSentOff && FVector2D::Distance(O.Pos, Pl.Pos) < 2.5f) O.NoTouch = FMath::Max(O.NoTouch, 0.18f);
		}
		PadKickDone(Pl);
		return;
	}
	Pl.PendingKick = K;
	FireKick(Pl);   // (it clears the pad's deferred state)
}

void FPFMatch::StrikeCancel(FPFPlayer& Pl)
{
	const uint8 Btn = Pl.StrikeBtn;
	Pl.Strike = 0; Pl.CrossPeak = -1.f; ++GStrikeCancelled;
	if (Pl.Act == EPFAct::Clip && Pl.ActN == Pl.StrikeN) { Pl.Act = EPFAct::None; Pl.PendingKick = EPFKick::None; }
	Pl.NoTouch = 0.f;
	if (Pl.Index == Human && !Setup.bWatchOnly && Btn < 4)
	{
		PadKickDone(Pl);
		BP_PlanCool = 0.2f;
		// what was asked is still asked: played as the ball gets to his feet after all
		if (Btn == 0) bPreShot = true; else if (Btn == 1) BufPass = 0.22f; else if (Btn == 2) BufThrough = 0.22f; else BufLob = 0.22f;
	}
}

// the kick-off: the taker plays it back with the pass take, the ball leaving on its contact frame (MovePlayers); it was
// sent the moment play started, with nothing drawn
void FPFMatch::KickoffKick(FPFPlayer& T, int32 R)
{
	if (!PFBallPlay::StrikeSync()) { Kick(T, EPFKick::Pass, P[R].Pos, 0.6f, R); return; }
	StartClip(T, TEXT("pass"), EPFKick::Pass); T.KickTarget = R; T.KickAim = P[R].Pos; T.KickPower = 0.6f;
}

// a strike that has to go now (the ball is at his head already): drawn from its contact frame, so the ball leaves on it
void FPFMatch::StrikeNow(FPFPlayer& Pl)
{
	if (!PFBallPlay::StrikeSync()) return;
	const float Ct = ContactAt(Pl);
	if (Ct > 0.f) Pl.ActT = Ct;
}

// headers (the AI's, and the pad's man's when nothing was pressed): started a wind-up before the ball reaches his head, so his
// head meets it on the contact frame (Possession used to start the clip and send the ball at once, 0.1 s before the drawn contact)
static bool CrossManHasIt(const TArray<FPFPlayer>& P, const FPFBall& Ball, const FPFPlayer& Pl, FVector2D At, float Lead);

void FPFMatch::PlanHeaders(float Dt)
{
	if (Ball.Owner >= 0 || Phase != EPFPhase::Play || Ball.Pos.Z < 0.8f) return;
	// v0.19.3: the best man in the air goes up first (it went by the team sheet: the home side's men always had the first try)
	TArray<int32, TInlineAllocator<32>> Order; for (const FPFPlayer& Q : P) Order.Add(Q.Index);
	if (BallOn())
	{
		TArray<float, TInlineAllocator<32>> Sc; Sc.SetNumZeroed(P.Num());
		for (const FPFPlayer& Q : P) Sc[Q.Index] = FVector2D::Distance(Q.Pos, V2(Ball.Pos)) > 6.f ? 0.f : 1.f + 0.7f * T01(Q.Setup.Stats.Heading) + 0.6f * Rng.Unit();
		Order.StableSort([&](int32 X, int32 Y) { return Sc[X] > Sc[Y]; });
	}
	for (const int32 Oi : Order)
	{
		FPFPlayer& Pl = P[Oi];
		if (Pl.bKeeper || Pl.bSentOff || Pl.NoTouch > 0.f || Pl.Act != EPFAct::None || Pl.Strike != 0) continue;
		{ bool bMate = false; for (const FPFPlayer& Q : P) if (Q.Team == Pl.Team && Q.Strike != 0) { bMate = true; break; } if (bMate) continue; }   // a team-mate already goes for it
		if (Pl.Index == Human && !Setup.bWatchOnly && (bPreShot || BufPass > 0.f || BufThrough > 0.f || BufLob > 0.f || BufShoot > 0.f)) continue;   // the pad asked for something (PlanStrike)
		if (HandsOff(Pl)) continue;   // v0.21.1 (owner: "sometimes the game auto headers balls in the air"): only a button heads it (PlanStrike)
		const float Lead = ClipEvent(TEXT("header")) / FMath::Max(0.1f, Pl.A.AnimRate);
		const FVector B = Ball.Pos + Ball.Vel * Lead - FVector(0.f, 0.f, 0.5f * G * Lead * Lead);
		if (B.Z <= 1.3f || B.Z >= 2.7f) continue;
		if (FVector2D::Distance(Pl.Pos + Pl.Vel * Lead, V2(B)) > 0.5f + Pl.A.HeadReach * 0.25f) continue;
		if (CrossManHasIt(P, Ball, Pl, V2(B), Lead)) continue;   // left to the man the cross is for
		// v0.23 headwait23: not yet. Running along with it his head meets it later than that: he runs on until it is due (he was held in the jump, floating)
		if (PFRun23::HeadWait()) { float Ta = 99.f, Za = 0.f; FVector2D Aa; if (StrikeArrival(Pl, Ta, Za, Aa, true) && Ta > Lead + 0.05f) { D23[4]++; continue; } }
		const FVector2D Goal = GoalCentre(Pl.Team, true);
		if (!bOldAtmos && B.Z < 1.8f && FVector2D::Distance(Pl.Pos, Goal) < 14.f && Pl.Vel.Size() > 2.5f) continue;   // a diving header (Possession, StrikeNow)
		if (Rng.Unit() > HeadWinP(Pl, 0.15f + 0.6f * T01(Pl.Setup.Stats.Heading))) { Pl.NoTouch = 0.3f; continue; }
		StartClip(Pl, TEXT("header"));
		FVector2D Aim;
		const float AimY = PFBallPlay::CrossHead() ? GoalHalf - 1.3f : 3.f;   // crosshead: inside the posts (was +-3 m, 0.66 m in)
		if (FVector2D::Distance(Pl.Pos, Goal) < 18.f) Aim = Goal + FVector2D(0.f, Rng.Range(-AimY, AimY));
		else { const int32 R = BestPassTarget(Pl, FVector2D(AttackDir(Pl.Team), 0.f), false); Aim = R >= 0 ? P[R].Pos : Pl.Pos + FVector2D(AttackDir(Pl.Team) * 15.f, 0.f); }
		Pl.KickAim = Aim; Pl.KickTarget = -1;
		if (BallOn()) HeadTarget(Pl);   // v0.19.3
		Pl.Strike = uint8(EPFKick::Header); Pl.StrikeN = Pl.ActN; Pl.StrikeBtn = 4;
		++GHeadPlanned;
		if (BallOn()) RivalJumps(Pl, V2(B));
		return;   // one man goes for it
	}
}

// ------------------------------------------------------------------------------------------------ crosses
bool FPFMatch::CrossBall() const
{
	return Ball.Owner < 0 && Ball.LastKind == int32(EPFKick::Lob) && (Ball.Pos.Z > 0.6f || Ball.Vel.Z > 0.5f);
}

FVector2D FPFMatch::CrossMeet(const FPFPlayer& R, float* OutT) const
{
	if (PathPos.Num() < 2) return MeetPoint(R, OutT);
	const float Vr = FMath::Max(1.f, RunnerSpeed(R, false));
	const float Reach = 0.5f + R.A.HeadReach * 0.25f;
	// his head: the first head-high point he can get to in time inside the danger zone (within 9 m of the middle, 13 m of the
	// line), else the first anywhere. v0.18 test: he met a low cross at the first point he could reach, often on the near
	// side 11-13 m across (a header from a tight angle); waiting for the point nearest the goal lost more to the defenders.
	const int32 Ad = AttackDir(R.Team);
	int32 Low = -1, Any = -1;
	for (int32 k = 1; k < PathPos.Num(); ++k)
	{
		const FVector& B = PathPos[k];
		const float T = k * PathDt;
		const float Need = 0.1f + FMath::Max(0.f, (float)FVector2D::Distance(R.Pos, V2(B)) - Reach) / Vr;
		if (Need > T) continue;
		if (B.Z >= 1.3f && B.Z <= 2.4f)
		{
			if (FMath::Abs(B.Y) < 9.f && HalfLen - B.X * Ad < 13.f) { if (OutT) *OutT = T; return V2(B); }   // his head, in the zone
			if (Any < 0) Any = k;
		}
		else if (Low < 0 && B.Z < 1.3f) Low = k;                                  // else lower: a volley, his chest, his feet
		if (B.Z < 1.3f && Any >= 0) break;                                         // it has dropped past his head outside the zone
	}
	if (Any >= 0) { if (OutT) *OutT = Any * PathDt; return V2(PathPos[Any]); }
	if (Low >= 0) { if (OutT) *OutT = Low * PathDt; return V2(PathPos[Low]); }
	return MeetPoint(R, OutT);
}

FVector2D FPFMatch::ReceiveAt(const FPFPlayer& R) const
{
	return (PFBallPlay::CrossHead() && CrossBall()) ? CrossMeet(R) : MeetPoint(R);
}

float FPFMatch::AntMaxZ(const FPFPlayer& H) const
{
	// v0.19.3: any ball dropping out of the air is met with the head when a button is down, or when a rival is under it too
	// (he waited for it to come down to his chest, and the other man headed it away in front of him)
	if (BallOn() && Ball.Owner < 0 && Ball.LastTouch != H.Index && (Ball.Pos.Z > 1.6f || Ball.Vel.Z > 5.f))
	{
		if (bPreShot || BufPass > 0.f || BufThrough > 0.f || BufLob > 0.f || BufShoot > 0.f) return 2.35f;
		FVector2D L = V2(Ball.Pos); for (const FVector& B : PathPos) { L = V2(B); if (B.Z < 1.4f && B.Z < PathPos[0].Z) break; }
		for (const FPFPlayer& O : P) if (O.Team != H.Team && !O.bKeeper && !O.bSentOff && FVector2D::Distance(O.Pos, L) < 2.2f) return 2.2f;
	}
	return (PFBallPlay::CrossHead() && CrossBall() && Ball.LastTeam == H.Team) ? 2.4f : 1.4f;
}

// the pad's cross with nobody within the aim line's cone: the team-mate nearest where it comes down attacks it (and control
// goes to him as it is struck, Kick)
int32 FPFMatch::CrossReceiver(const FPFPlayer& From, FVector2D Pt) const
{
	if (!PFBallPlay::CrossHead()) return -1;
	const int32 Ad = AttackDir(From.Team);
	if (Pt.X * Ad < HalfLen - 22.f) return -1;   // not into the box
	const float OffLine = FMath::Max(SecondLastX(1 - From.Team, Ad), (float)Ball.Pos.X * Ad);
	int32 Best = -1; float BD = 14.f;
	for (const FPFPlayer& Q : P)
	{
		if (Q.Team != From.Team || Q.Index == From.Index || Q.bSentOff || Q.bKeeper) continue;
		if (Q.Pos.X * Ad > 0.f && Q.Pos.X * Ad > OffLine + 0.25f) continue;
		const float D = FVector2D::Distance(Q.Pos + Q.Vel * 0.6f, Pt);
		if (D < BD) { BD = D; Best = Q.Index; }
	}
	return Best;
}

// crosshead: a team-mate's cross is left to the man it is for when he is about as near it (he goes for it, nobody else does;
// the cross film had our man further on heading it a frame before him)
static bool CrossManHasIt(const TArray<FPFPlayer>& P, const FPFBall& Ball, const FPFPlayer& Pl, FVector2D At, float Lead)
{
	if (!PFBallPlay::CrossHead() || Ball.LastKind != int32(EPFKick::Lob) || Ball.LastTeam != Pl.Team || !P.IsValidIndex(Ball.LastTouch)) return false;
	const int32 R = P[Ball.LastTouch].KickTarget;
	if (!P.IsValidIndex(R) || R == Pl.Index || P[R].Team != Pl.Team || P[R].bSentOff || P[R].bKeeper || (P[R].NoTouch > 0.f && P[R].Strike == 0)) return false;
	const float Dr = FVector2D::Distance(P[R].Pos + P[R].Vel * Lead, At);
	return Dr < 2.5f && Dr < FVector2D::Distance(Pl.Pos + Pl.Vel * Lead, At) + 0.5f;
}

float FPFMatch::HeadWinP(const FPFPlayer& Pl, float Base) const
{
	if (CrossManHasIt(P, Ball, Pl, V2(Ball.Pos), 0.f) || MateJustHeaded(P, Ball, Pl)) return 0.f;   // left to the man it is for; a team-mate's head was just on it
	if (!PFBallPlay::CrossHead() || Ball.LastKind != int32(EPFKick::Lob) || Ball.LastTeam != Pl.Team || !P.IsValidIndex(Ball.LastTouch))
	{
		// v0.23 headwait23: near half the headers used to miss the ball (they started too soon); now they meet it, so away from both
		// goals fewer men go up, or the ball is nodded on twice as often as before (head tennis)
		if (PFRun23::HeadWait() && FVector2D::Distance(Pl.Pos, GoalCentre(Pl.Team, true)) > 18.f && FVector2D::Distance(Pl.Pos, GoalCentre(Pl.Team, false)) > 18.f)
		{
			static const float K = []() { float V = 0.45f; FParse::Value(FCommandLine::Get(), TEXT("pfnodk="), V); return V; }();
			return Base * K;
		}
		return Base;
	}
	const float H = T01(Pl.Setup.Stats.Heading);
	return FMath::Max(Base, P[Ball.LastTouch].KickTarget == Pl.Index ? 0.35f + 0.55f * H : 0.25f + 0.6f * H);
}

// SetCross, a cross from wide in the last third into the box: aimed between the six-yard box and the penalty spot, no wider
// than the six-yard box (and a little), and whipped in lower and quicker (2.7 m for the middle of the bar's range .. 4.2 m)
void FPFMatch::CrossShape(const FPFPlayer& Pl, FVector2D& Target, float& Peak) const
{
	if (!PFBallPlay::CrossDirect()) return;
	const int32 Ad = AttackDir(Pl.Team);
	if (Pl.Pos.X * Ad < HalfLen - 36.f || FMath::Abs(Pl.Pos.Y) < 12.f || Target.X * Ad < HalfLen - 22.f) return;
	const float X = FMath::Clamp((float)Target.X * Ad, HalfLen - 11.5f, HalfLen - 5.5f);
	Target = FVector2D(X * Ad, FMath::Clamp((float)Target.Y, -7.5f, 7.5f));
	Peak = FMath::Min(Peak, FMath::Lerp(2.7f, 4.2f, FMath::Clamp((Peak - 2.4f) / 4.6f, 0.f, 1.f)));
}

// ------------------------------------------------------------------------------------------------ the tap
// PadPassTarget for a tap (owner: "I have a hard time passing to players close to me, even if I'm just barely tapping the A
// button"): the near man the stick points at. The old score (-2 a degree, -1 a metre off the nearest's distance) let a man
// further on but better lined up win (a man 5 m away 20 degrees off lost to one 12 m away 3 degrees off), and nobody under 3 m
// counted. Now: anyone from 1.5 m in a 50 degree cone; -1 a degree, -2.5 a metre beyond the nearest in a 35 degree cone (a
// keyboard's eight directions are 22.5 degrees from any man), -5 for a lane an opponent stands in. -2: the old way decides.
int32 FPFMatch::TapPassTarget(const FPFPlayer& From, FVector2D Aim, FVector2D& OutSpace) const
{
	if (!PFBallPlay::TapPass()) return -2;
	Aim = SafeN(Aim, From.Facing);
	const FVector2D ScrAim = SafeN(Proj.DirToScreen(Aim), FVector2D(1, 0));
	const int32 Ad = AttackDir(From.Team);
	const float OffLine = FMath::Max(SecondLastX(1 - From.Team, Ad), (float)Ball.Pos.X * Ad);
	struct FC { int32 I; float Ang, D; bool bShut; };
	TArray<FC, TInlineAllocator<11>> Cs;
	float Dmin = 1e9f;
	for (const FPFPlayer& Pl : P)
	{
		if (Pl.Team != From.Team || Pl.Index == From.Index || Pl.bSentOff) continue;
		const FVector2D To = Pl.Pos - From.Pos; const float D = To.Size();
		if (D < 1.5f || D > 40.f) continue;
		const float Ang = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((float)FVector2D::DotProduct(SafeN(Proj.DirToScreen(To)), ScrAim), -1.f, 1.f)));
		if (Ang > 50.f) continue;
		if (Pl.Pos.X * Ad > 0.f && Pl.Pos.X * Ad > OffLine + 0.25f) continue;
		bool bShut = false;
		for (const FPFPlayer& O : P)
		{
			if (O.Team == From.Team || O.bSentOff) continue;
			const float Tt = FVector2D::DotProduct(O.Pos - From.Pos, To) / (D * D);
			if (Tt > 0.1f && Tt < 0.9f && FVector2D::Distance(O.Pos, From.Pos + To * Tt) < 0.8f) { bShut = true; break; }
		}
		Cs.Add({ Pl.Index, Ang, D, bShut });
		if (!Pl.bKeeper && Ang <= 35.f) Dmin = FMath::Min(Dmin, D);
	}
	GTapNote.Reset();
	if (!Cs.Num() || Dmin > 1e8f) { GTapNote = TEXT("nobody near the stick: the old way"); return -2; }
	int32 Best = -1; float BS = -1e9f;
	for (const FC& c : Cs)
	{
		const float S = -1.f * c.Ang - 2.5f * FMath::Max(0.f, c.D - Dmin) - (c.bShut ? 5.f : 0.f) - (P[c.I].bKeeper ? 25.f : 0.f);
		GTapNote += FString::Printf(TEXT(" [%d: %.0f deg %.1f m%s = %.1f]"), c.I, c.Ang, c.D, c.bShut ? TEXT(" shut") : TEXT(""), S);
		if (S > BS) { BS = S; Best = c.I; }
	}
	OutSpace = P[Best].Pos;
	return Best;
}

// ------------------------------------------------------------------------------------------------ the films (test only)
// -pfballfilm=net,tap,oneshot,cross (one or more, in turn), in a rendered off-screen match (-pfmatch -pfnopad, the home side
// on the pad): after the warm-up the scene is set, the pad is scripted and every frame is saved (Saved/Screenshots:
// bf_<tag><scene>_NNNN.png, -pfballfilmtag=<tag> optional; 30 a second of game time, the one-time shot and the cross at half
// speed) until it is over; the next scene waits for the goal show to finish; after the last the game quits.
bool FPFMatch::BallFilm(float& Dt, FPFPadInput& Pad)
{
	static int32 On = -1, Si = 0; static FString Scene, Tag; static TArray<FString> Scenes; static float ShotHold = 0.32f, ShotY = -1.6f;
	if (On < 0)
	{
		FString L; On = FParse::Value(FCommandLine::Get(), TEXT("pfballfilm="), L, false) ? 1 : 0;   // (the list has commas)
		L.ParseIntoArray(Scenes, TEXT(","), true); if (Scenes.Num() == 0) On = 0; else Scene = Scenes[0];
		FParse::Value(FCommandLine::Get(), TEXT("pfballfilmtag="), Tag);
		FString Sh; if (FParse::Value(FCommandLine::Get(), TEXT("pfballfilmshot="), Sh, false)) { FString H, Y; if (Sh.Split(TEXT(","), &H, &Y)) { ShotHold = FCString::Atof(*H); ShotY = FCString::Atof(*Y); } }   // the net scene's B hold and aim
	}
	if (!On || P.Num() < 22 || Human < 0 || Setup.bWatchOnly) return false;
	static float Warm = 6.f, T = 0.f, KickAt = -1.f, GoalAt = -1.f, End = 4.f, Slow = 1.f;
	static int32 Stage = 0, Fr = 0, A = -1, B = -1, Cx = -1, Kp = -1;
	static FVector2D TapStick = FVector2D::ZeroVector, PB0 = FVector2D::ZeroVector, PC0 = FVector2D::ZeroVector;
	static float Rec0 = 0.f; static bool bNetLogged = false;
	if (Warm > 0.f) { if (Phase != EPFPhase::Goal && !InReplay()) Warm -= Dt; return false; }   // the stadium and the sprites load; the match kicks off (or the goal show ends)
	const int32 Team = P[Human].Team;
	const int32 Ad = AttackDir(Team);
	const FVector2D Goal = GoalCentre(Team, true);
	auto Pick = [&](EPFRole R, int32 Not) -> int32
	{
		for (const FPFPlayer& Q : P) if (Q.Team == Team && !Q.bKeeper && !Q.bSentOff && Q.Setup.Role == R && Q.Index != Not) return Q.Index;
		for (const FPFPlayer& Q : P) if (Q.Team == Team && !Q.bKeeper && !Q.bSentOff && Q.Index != Not) return Q.Index;
		return -1;
	};
	if (Stage == 0)
	{
		Stage = 1; T = 0.f; Fr = 0; KickAt = GoalAt = -1.f; Rec0 = 0.f; bNetLogged = false;
		Slow = (Scene == TEXT("oneshot") || Scene == TEXT("cross")) ? 0.5f : 1.f;
		for (FPFPlayer& Q : P) { Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.Strike = 0; Q.NoTouch = 0.f; Q.Vel = FVector2D::ZeroVector; Q.bCharging = false; Q.RunT = 0.f; Q.BoostT = 0.f; Q.AtkRun = 0; }
		Phase = EPFPhase::Play; PhaseT = 0.f; bKeeperHands = false; BufPass = BufLob = BufThrough = BufShoot = 0.f; bPassCharging = false; bPreShot = bPreShotHeld = false;
		OffsideMask = 0; OffsideTeam = -1;
		Ball = FPFBall();
		A = B = Cx = -1;
		Kp = -1; for (const FPFPlayer& Q : P) if (Q.bKeeper && Q.Team != Team) Kp = Q.Index;
		FVector2D Spot;
		if (Scene == TEXT("tap"))
		{
			A = Pick(EPFRole::MID, -1); B = Pick(EPFRole::MID, A); Cx = Pick(EPFRole::FWD, -1);
			Ball.Owner = A; TestTakeShape();
			// as a tap-test case the old pick lost: the thumb 12 deg (on screen, as the camera is when he taps) off the close man,
			// 6 m away, towards a man 16 m away nearly on the same line (6 deg off it)
			P[A].Pos = FVector2D(Ad * -6.f, 4.f); P[A].Facing = FVector2D(Ad, 0.f);
			const FVector2D Line = Rot(FVector2D(Ad, 0.f), 35.f);
			P[B].Pos = PB0 = P[A].Pos + Line * 6.f;                    // the close man
			P[Cx].Pos = PC0 = P[A].Pos + Rot(Line, 6.f) * 16.f;        // a man further on (put 9 deg off him on screen at 0.9 s)
			Spot = P[A].Pos; End = 3.7f; Rec0 = 0.9f;
		}
		else if (Scene == TEXT("oneshot"))
		{
			A = Pick(EPFRole::MID, -1); B = Pick(EPFRole::FWD, -1);
			Ball.Owner = A; TestTakeShape();
			P[A].Pos = FVector2D(Ad * (HalfLen - 29.f), 9.f); P[B].Pos = FVector2D(Ad * (HalfLen - 14.f), -2.f); P[B].Facing = FVector2D(Ad, 0.f);
			P[A].Facing = SafeN(P[B].Pos - P[A].Pos);
			Spot = P[B].Pos; End = 4.2f;
		}
		else if (Scene == TEXT("cross"))
		{
			A = Pick(EPFRole::MID, -1); B = Pick(EPFRole::FWD, -1); Cx = Pick(EPFRole::FWD, B);
			Ball.Owner = A; TestTakeShape();
			P[A].Pos = FVector2D(Ad * (HalfLen - 13.f), 24.f); P[A].Facing = SafeN(FVector2D(Ad, -0.3f));
			P[B].Pos = FVector2D(Ad * (HalfLen - 12.f), 2.f); if (Cx >= 0) P[Cx].Pos = FVector2D(Ad * (HalfLen - 14.f), -7.f);
			Spot = FVector2D(Ad * (HalfLen - 9.f), 0.f); End = 4.8f;
		}
		else   // net
		{
			// the net test's "top corner, rising" (18 m out, 5 m across, into the far top corner at 28 m/s): before v0.18 it
			// came back out over the line 3 m; struck on his shot take's contact frame, the same in both films
			A = Pick(EPFRole::FWD, -1);
			Ball.Owner = A; TestTakeShape();
			P[A].Pos = FVector2D(Ad * (HalfLen - 18.6f), -5.f * Ad); P[A].Facing = FVector2D(Ad, 0.f);
			Spot = P[A].Pos; End = 5.f;
		}
		for (FPFPlayer& Q : P)   // their outfielders clear of the action (a film of the ball, not a tackle)
			if (Q.Team != Team && !Q.bKeeper && FVector2D::Distance(Q.Pos, Spot) < 12.f) Q.Pos = Spot + SafeN(Q.Pos - Spot, FVector2D(-Ad, 0.f)) * 13.f;
		if (Kp >= 0 && Scene != TEXT("tap")) { P[Kp].Pos = FVector2D(Ad * (HalfLen - 0.8f), Scene == TEXT("net") ? 1.5f : 0.f); P[Kp].NoTouch = 20.f; }   // beaten all ends up
		Ball.Owner = A; Ball.LastTouch = A; Ball.LastTeam = Team; Ball.Pos = FVector(P[A].Pos + P[A].Facing * 0.5f, 0.11f);
		SwitchHuman(A);
		UE_LOG(LogPF, Display, TEXT("PFBALLFILM %s: set (switches: netkeep %d tappass %d strikesync %d crosshead %d crossdirect %d)"), *Scene, PFBallPlay::NetKeep(), PFBallPlay::TapPass(), PFBallPlay::StrikeSync(), PFBallPlay::CrossHead(), PFBallPlay::CrossDirect());
	}
	Dt = Slow / 30.f;
	const float Gs = Dt * GameSpeed;
	T += Gs;
	if (Kp >= 0 && Scene != TEXT("tap")) P[Kp].NoTouch = 20.f;
	if (Scene == TEXT("cross") && (Ball.Owner == A || (Ball.Owner < 0 && Ball.LastTouch == A)))   // a film of the header: their defenders kept off the cross
		for (FPFPlayer& Q : P) if (Q.Team != Team && !Q.bKeeper) Q.NoTouch = FMath::Max(Q.NoTouch, 0.1f);
	if (GoalAt < 0.f && Phase == EPFPhase::Goal) { GoalAt = T; End = FMath::Min(End, T + (Scene == TEXT("net") ? 3.2f : 1.6f)); }
	if (KickAt < 0.f && Ball.Owner < 0 && Ball.LastTouch == A && T > 0.1f)
	{
		KickAt = T;
		UE_LOG(LogPF, Display, TEXT("PFBALLFILM %s: struck by %d for %d (the close man %d, the man further on %d); human %d; the tap pick:%s"), *Scene, A, P[A].KickTarget, B, Cx, Human, *GTapNote);
	}
	{
		static int32 LastT = -1, LastK = -1;
		if (KickAt >= 0.f && (Ball.LastTouch != LastT || Ball.LastKind != LastK) && Ball.LastTouch != A && P.IsValidIndex(Ball.LastTouch))
			UE_LOG(LogPF, Display, TEXT("PFBALLFILM %s: frame %d, %.2f s: touched by %d (%s), kind %d, ball z %.2f"), *Scene, Fr, T, Ball.LastTouch, P[Ball.LastTouch].Team == Team ? TEXT("ours") : TEXT("theirs"), Ball.LastKind, Ball.Pos.Z);
		LastT = Ball.LastTouch; LastK = Ball.LastKind;
	}
	if (Scene == TEXT("cross") && KickAt >= 0.f && GoalAt < 0.f)   // who of ours goes for the cross: planned strikes and clips started
	{
		static TArray<int32> SeenN; static TArray<uint8> SeenS;
		if (SeenN.Num() != P.Num()) { SeenN.Init(-1, P.Num()); SeenS.Init(0, P.Num()); }
		for (const FPFPlayer& Q : P)
		{
			if (Q.Team != Team || Q.Index == A) continue;
			const int32 N = Q.Act == EPFAct::Clip ? Q.ActN : -1;
			if (N != SeenN[Q.Index] || Q.Strike != SeenS[Q.Index])
				UE_LOG(LogPF, Display, TEXT("PFBALLFILM %s: frame %d, %.2f s: %d %s, strike %d (btn %d), act t %.3f, no-touch %.2f, ball %.1f m away z %.2f"), *Scene, Fr, T, Q.Index,
					Q.Act == EPFAct::Clip ? *Q.Clip.ToString() : TEXT("-"), Q.Strike, Q.StrikeBtn, Q.ActT, Q.NoTouch, FVector2D::Distance(Q.Pos, V2(Ball.Pos)), Ball.Pos.Z);
			SeenN[Q.Index] = N; SeenS[Q.Index] = Q.Strike;
		}
	}
	Pad = FPFPadInput();
	if (Scene == TEXT("tap"))
	{
		// the camera settles on him first (0.9 s, not recorded); the two team-mates hold their places until the tap (1.3 s)
		if (T >= 0.85f && T < 0.85f + Gs)
		{
			const FVector2D Sb = StickFor(PB0 - P[A].Pos);
			PC0 = P[A].Pos + SafeN(Proj.ScreenDirToWorld(Rot(Sb, 9.f)), PB0 - P[A].Pos) * 16.f;
		}
		if (KickAt < 0.f && T < 1.3f) { P[B].Pos = PB0; P[Cx].Pos = PC0; P[B].Vel = P[Cx].Vel = FVector2D::ZeroVector; P[A].Vel = FVector2D::ZeroVector; }
		if (KickAt < 0.f && T >= 1.f)
		{
			const FVector2D Sb = StickFor(P[B].Pos - P[A].Pos), Sc = StickFor(P[Cx].Pos - P[A].Pos);
			TapStick = Rot(Sb, FVector2D::CrossProduct(Sb, Sc) >= 0.f ? 12.f : -12.f);
			Pad.Move = TapStick;
		}
		if (T >= 1.3f && T < 1.3f + Gs) { Pad.bPass = true; Pad.bPassHeld = true; }
	}
	else if (Scene == TEXT("oneshot"))
	{
		if (KickAt < 0.f) { if (T < 0.6f) Pad.Move = StickFor(P[B].Pos - P[A].Pos); if (T >= 0.25f && T < 0.25f + Gs) { Pad.bPass = true; Pad.bPassHeld = true; } else if (T >= 0.25f && T < 0.5f) Pad.bPassHeld = true; }
		else
		{
			const float U = T - KickAt;
			if (U >= 0.3f && U < 0.42f) { Pad.Move = StickFor(FVector2D(Goal.X, 2.8f) - P[B].Pos); Pad.bShootHeld = true; Pad.bShootPressed = U < 0.3f + Gs; }
			else if (U >= 0.42f && U < 0.42f + Gs) Pad.bShootReleased = true;
		}
	}
	else if (Scene == TEXT("cross"))
	{
		if (KickAt < 0.f) { if (T >= 0.5f && T < 0.72f) { Pad.bLobHeld = true; Pad.bLob = T < 0.5f + Gs; } }
		else
		{
			const float U = T - KickAt;
			if (U >= 0.35f && U < 0.45f) { Pad.bShootHeld = true; Pad.bShootPressed = U < 0.35f + Gs; }
			else if (U >= 0.45f && U < 0.45f + Gs) Pad.bShootReleased = true;
		}
	}
	else
	{
		if (KickAt < 0.f && T >= 0.3f)
		{
			if (P[A].Act != EPFAct::Clip) StartClip(P[A], TEXT("shot"));
			else if (P[A].ActT >= ContactAt(P[A]))
			{
				const FVector From(P[A].Pos.X + Ad * 0.6f, P[A].Pos.Y, 0.11f);
				const FVector2D To(Ad * HalfLen, 2.8f * Ad);
				const float V = 28.f, Dh = FVector2D::Distance(FVector2D(From.X, From.Y), To), Tf = Dh / V;
				const FVector2D Dir = SafeN(To - FVector2D(From.X, From.Y));
				Ball = FPFBall(); Ball.Pos = From; Ball.LastTouch = A; Ball.LastTeam = Team; Ball.LastKind = int32(EPFKick::Shot);
				Ball.Vel = FVector(Dir.X * V, Dir.Y * V, (2.1f - 0.11f + 0.5f * G * Tf * Tf) / Tf); Ball.Spin = V;
				P[A].bEventFired = true; P[A].PendingKick = EPFKick::None; P[A].NoTouch = 1.f;
				Shots[Team]++; LastShotTeam = Team;
			}
		}
		if (GoalAt >= 0.f && !bNetLogged && T >= GoalAt + 2.f)
		{
			bNetLogged = true;
			UE_LOG(LogPF, Display, TEXT("PFBALLFILM %s: 2 s after the goal the ball is %.2f m behind the line (y %.2f, z %.2f, %.1f m/s) - %s"), *Scene, FMath::Abs(Ball.Pos.X) - HalfLen, Ball.Pos.Y, Ball.Pos.Z, Ball.Vel.Size(),
				FMath::Abs(Ball.Pos.X) > HalfLen ? TEXT("in the net") : TEXT("OUT of the net"));
		}
	}
	if (T >= Rec0) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("bf_%s%s_%04d.png"), *Tag, *Scene, Fr++), false, false);
	if (T > End)
	{
		UE_LOG(LogPF, Display, TEXT("PFBALLFILM %s%s: %d frames, struck at %.2f s, goal at %.2f s"), *Tag, *Scene, Fr, KickAt, GoalAt);
		if (++Si < Scenes.Num()) { Scene = Scenes[Si]; Stage = 0; Warm = 1.5f; }
		else { FPlatformMisc::RequestExit(false); On = 0; }
	}
	return false;
}

// ------------------------------------------------------------------------------------------------ the measurements
namespace
{
	void BPReset() { for (FSyncTally& S : GSync) S = FSyncTally(); GStrikePlanned = GStrikeFired = GStrikeCancelled = GHeadPlanned = 0; GNetGoals = GNetIn = 0; GCross[0] = GCross[1] = FCrossTally(); }
	int32 GNetFail = 0;
	void NetCheck(bool bOk, const FString& What) { if (!bOk) ++GNetFail; UE_LOG(LogPF, Display, TEXT("PFBALL %s net: %s"), bOk ? TEXT("ok  ") : TEXT("FAIL"), *What); }
}
int32 FPFMatch::BallPlayTests(const FString& Which)
{
	const TArray<FPFClub>& C = PFWorld::Clubs();
	if (C.Num() < 2) { UE_LOG(LogPF, Display, TEXT("PFBALLPLAY no teams")); return 0; }
	constexpr float Dt = 1.f / 120.f;
	auto NewMatch = [&C](FPFMatch& M, uint64 Seed, int32 Ci, bool bPad)
	{
		FPFMatchSetup S; S.Seed = Seed;
		S.Home = PFWorld::FriendlyTeam(C[(Ci * 5) % C.Num()], false, 11 + Ci); S.Away = PFWorld::FriendlyTeam(C[(Ci * 7 + 3) % C.Num()], true, 13 + Ci);
		S.Home.bHuman = bPad; S.bWatchOnly = !bPad; S.HalfSeconds = 150.f; S.StadiumSlug = C[0].Stadium;
		M.Init(S);
		{ FPFPadInput In; In.bPass = true; M.Tick(Dt, In); }
		FPFPadInput In; for (int32 f = 0; f < 60; ++f) M.Tick(Dt, In);
		for (FPFPlayer& Q : M.P) { Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0; Q.RunT = 0; Q.BoostT = 0; Q.Strike = 0; Q.AtkRun = 0; Q.AtkRunCool = 0; Q.bCharging = false; Q.CrossPeak = -1.f; }
		M.Phase = EPFPhase::Play; M.PhaseT = 5.f; M.BufPass = M.BufLob = M.BufThrough = M.BufShoot = 0.f; M.bPassCharging = false; M.bPreShot = M.bPreShotHeld = false;
		M.OffsideMask = 0; M.OffsideTeam = -1; M.SetBanner(TEXT(""), 0.f);
	};
	// everyone but these off the pitch (the keepers stay on their lines)
	auto Park = [](FPFMatch& M, std::initializer_list<int32> Keep)
	{
		for (FPFPlayer& Q : M.P)
		{
			Q.Vel = FVector2D::ZeroVector; Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0.f; Q.Strike = 0;
			bool bKeep = false; for (int32 i : Keep) bKeep |= i == Q.Index;
			if (Q.bKeeper) { Q.Pos = FVector2D(-M.AttackDir(Q.Team) * (HalfLen - 0.6f), 0.f); Q.Facing = FVector2D(M.AttackDir(Q.Team), 0.f); continue; }
			if (!bKeep) { Q.bSentOff = true; Q.Pos = FVector2D(-40.f + Q.Index * 3.f, Q.Team ? -90.f : 90.f); }
		}
	};
	auto Give = [](FPFMatch& M, int32 Who)
	{
		FPFPlayer& H = M.P[Who];
		M.Ball = FPFBall(); M.Ball.Owner = Who; M.Ball.Pos = FVector(H.Pos + H.Facing * 0.5f, 0.11f); M.Ball.LastTouch = Who; M.Ball.LastTeam = H.Team;
		if (!M.Setup.bWatchOnly && H.Team == 0) M.SwitchHuman(Who);
	};
	auto Pick = [](const FPFMatch& M, int32 Team, EPFRole R, int32 Not, int32 Not2 = -1) -> int32
	{
		for (const FPFPlayer& Q : M.P) if (Q.Team == Team && !Q.bKeeper && !Q.bSentOff && Q.Setup.Role == R && Q.Index != Not && Q.Index != Not2) return Q.Index;
		for (const FPFPlayer& Q : M.P) if (Q.Team == Team && !Q.bKeeper && !Q.bSentOff && Q.Index != Not && Q.Index != Not2) return Q.Index;
		return -1;
	};
	// the pad: Btn (0 B, 1 A, 2 Y, 3 X; 4 none) pressed at T0 and held Hold s, the stick on Stick
	auto PadAt = [](int32 Btn, FVector2D Stick, float T, float T0, float Hold) -> FPFPadInput
	{
		FPFPadInput Q; Q.Move = Stick;
		if (T < T0 || Btn > 3) return Q;
		const bool bFirst = T < T0 + 0.99f * Dt, bHeld = T < T0 + Hold, bLet = !bHeld && T < T0 + Hold + 0.99f * Dt;
		switch (Btn)
		{
		case 0: Q.bShootPressed = bFirst; Q.bShootHeld = bHeld; Q.bShootReleased = bLet; break;
		case 1: Q.bPass = bFirst; Q.bPassHeld = bHeld; break;
		case 2: Q.bThrough = bFirst; Q.bThroughHeld = bHeld; break;
		default: Q.bLob = bFirst; Q.bLobHeld = bHeld; break;
		}
		return Q;
	};
	int32 Fails = 0;
	GameSpeed = NormalSpeed;

	// ---- tap: A barely tapped at a team-mate 5, 8 or 12 m away (owner: "I have a hard time passing to players close to me,
	// even if I'm just barely tapping the A button"), with a man further on nearly in line, a man wide of it, an opponent
	// marking off the lane and one chasing; the thumb 0 / 12 / 22 degrees off him; a quarter of the passers running
	if (Which == TEXT("tap"))
	{
		static const float Dists[3] = { 5.f, 8.f, 12.f };
		int32 AllN = 0, AllOK = 0;
		for (int32 di = 0; di < 3; ++di)
		{
			int32 N = 0, Picked = 0, Got = 0, PickedFar = 0, PickedWide = 0, Space = 0, NoKick = 0, Lost = 0, Arr = 0, OK = 0; float VSum = 0.f, TSum = 0.f;
			for (int32 k = 0; k < 30; ++k)
			{
				TUniquePtr<FPFMatch> Mp = MakeUnique<FPFMatch>(); FPFMatch& M = *Mp;
				NewMatch(M, 9100 + di * 100 + k, k, true);
				const int32 Ad = M.AttackDir(0);
				const int32 Pa = Pick(M, 0, EPFRole::MID, -1), Bm = Pick(M, 0, EPFRole::MID, Pa), Fm = Pick(M, 0, EPFRole::FWD, -1), Wm = Pick(M, 0, EPFRole::DEF, -1);
				const int32 O1 = Pick(M, 1, EPFRole::DEF, -1), O2 = Pick(M, 1, EPFRole::MID, -1), O3 = Pick(M, 1, EPFRole::DEF, O1);
				Park(M, { Pa, Bm, Fm, Wm, O1, O2, O3 });
				const float D = Dists[di];
				const FVector2D From(Ad * (-14.f + (k % 5) * 4.f), (k % 3 - 1) * 9.f);
				const float LineDeg = -60.f + float((k * 37) % 121);   // the line to the close man, -60..+60 degrees off straight ahead
				const FVector2D Line = Rot(FVector2D(Ad, 0.f), LineDeg);
				FPFPlayer& H = M.P[Pa];
				H.Pos = From; H.Facing = SafeN(FVector2D(Ad, 0.f) + Line);
				M.P[Bm].Pos = From + Line * D;
				// (the men off the line are placed by their angle on the screen, where the thumb aims: the camera squeezes angles)
				const FVector2D ScrLine = M.StickFor(Line);
				auto ScrRot = [&](float Deg) { return SafeN(M.Proj.ScreenDirToWorld(Rot(ScrLine, Deg)), Line); };
				M.P[Fm].Pos = From + ScrRot(((k & 1) ? 1.f : -1.f) * ((k % 4 < 2) ? 9.f : 4.f)) * (D + 8.f + (k % 3) * 3.f);   // further on, nearly in line
				M.P[Wm].Pos = From + ScrRot((k & 2) ? 38.f : -38.f) * (D * 1.3f + 2.f);                                         // wide of it
				M.P[O1].Pos = From + Rot(Line, (k & 1) ? -75.f : 75.f) * (D * 0.6f + 2.5f);                                        // marking, off the lane
				M.P[O2].Pos = From - Line * 7.f;                                                                                   // chasing
				M.P[O3].Pos = FVector2D(Ad * 36.f, (k & 1) ? 22.f : -22.f);                                                        // their last man (an offside line), out of the way
				for (int32 i : { Bm, Fm, Wm }) { FPFPlayer& Q = M.P[i]; Q.Vel = FVector2D::ZeroVector; Q.bSettled = true; Q.Facing = SafeN(From - Q.Pos); }
				Give(M, Pa);
				const bool bRun = k % 4 == 3;
				const float Jit = (k % 5 == 0) ? 0.f : (k % 5 == 1) ? 12.f : (k % 5 == 2) ? -12.f : (k % 5 == 3) ? 22.f : -22.f;
				const FVector2D Stick0 = Rot(M.StickFor(M.P[Bm].Pos - From), Jit);
				if (bRun) { H.Vel = SafeN(FVector2D(Ad, 0.f) + Line) * 4.5f; H.Facing = SafeN(H.Vel); M.Ball.Pos = FVector(H.Pos + H.Facing * 0.5f, 0.11f); }
				// the tap: pressed, up again the next frame (the stick stays on him until the ball goes)
				float T = 0.f; bool bGone = false; GTapNote = TEXT("(not asked)");
				for (; T < 0.8f; T += Dt)
				{
					M.Tick(Dt, PadAt(1, Stick0, T, 0.f, Dt));
					if (M.Ball.Owner != Pa) { bGone = M.Ball.Owner < 0 && M.Ball.LastTouch == Pa; break; }
				}
				++N;
				if (!bGone) { ++NoKick; UE_LOG(LogPF, Display, TEXT("PFTAP %.0f m %2d: not struck (ball with %d)"), D, k, M.Ball.Owner); continue; }
				const int32 R = M.P[Pa].KickTarget;
				const float V0 = FVector2D(M.Ball.Vel.X, M.Ball.Vel.Y).Size();
				const int32 Kind0 = M.Ball.LastKind, Guide0 = M.Ball.Guide;
				auto ScrAng = [&](int32 I) { return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((float)FVector2D::DotProduct(SafeN(M.StickFor(M.P[I].Pos - From)), SafeN(Stick0)), -1.f, 1.f))); };
				float T2 = 0.f;
				for (; T2 < 3.f && M.Ball.Owner < 0 && M.Phase == EPFPhase::Play; T2 += Dt) M.Tick(Dt, FPFPadInput());
				const bool bPicked = R == Bm, bGot = M.Ball.Owner == Bm;
				Picked += bPicked; Got += bGot; PickedFar += R == Fm; PickedWide += R == Wm; Space += R < 0; OK += bPicked && bGot;
				Lost += M.Ball.Owner >= 0 && M.P[M.Ball.Owner].Team != 0;
				if (bGot) { ++Arr; VSum += V0; TSum += T2; }
				if (!(bPicked && bGot))
					UE_LOG(LogPF, Display, TEXT("PFTAP %.0f m %2d: thumb %+.0f deg%s -> picked %s, ball with %d (%s) after %.2f s, launched %.1f m/s (kind %d, steered to %d; phase %d %s; ball %.1f m from him; on screen the close man %.0f deg off the stick, the wide man %.0f, the man further on %.0f)"), D, k, Jit, bRun ? TEXT(" running") : TEXT(""),
						R == Bm ? TEXT("the close man") : R == Fm ? TEXT("the man further on") : R == Wm ? TEXT("the wide man") : R < 0 ? TEXT("space") : TEXT("another"), M.Ball.Owner,
						M.Ball.Owner < 0 ? TEXT("loose") : M.Ball.Owner == Bm ? TEXT("him") : M.P[M.Ball.Owner].Team == 0 ? TEXT("a team-mate") : TEXT("them"), T2, V0, Kind0, Guide0, int32(M.Phase), *M.Banner, (float)FVector2D::Distance(M.P[Bm].Pos, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)), ScrAng(Bm), ScrAng(Wm), ScrAng(Fm));
				if (!(bPicked && bGot)) UE_LOG(LogPF, Display, TEXT("PFTAP    close %d wide %d further %d; the pick:%s"), Bm, Wm, Fm, *GTapNote);
			}
			AllN += N; AllOK += OK;
			UE_LOG(LogPF, Display, TEXT("PFTAP %.0f m: %d taps - picked the close man %d (%.0f%%), he had it %d; success %d (%.0f%%); picked the man further on %d, the wide man %d, space %d; not struck %d, lost to them %d; launched %.1f m/s, with him in %.2f s"),
				Dists[di], N, Picked, 100.f * Picked / FMath::Max(1, N), Got, OK, 100.f * OK / FMath::Max(1, N), PickedFar, PickedWide, Space, NoKick, Lost, Arr ? VSum / Arr : 0.f, Arr ? TSum / Arr : 0.f);
		}
		UE_LOG(LogPF, Display, TEXT("PFTAP all %d taps: the close man picked and had it %d (%.0f%%) (tappass %d, strikesync %d)"), AllN, AllOK, 100.f * AllOK / FMath::Max(1, AllN), PFBallPlay::TapPass(), PFBallPlay::StrikeSync());
	}

	// ---- sync: every kind of kick, the gap between its drawn contact frame and the ball leaving (SyncNote): the pad's at his
	// feet, his first-time strikes from a team-mate's pass and cross, and whole AI matches (passes, shots, headers, crosses,
	// clearances, throw-ins, keeper kicks and throws)
	else if (Which == TEXT("sync"))
	{
		BPReset();
		// (a) the pad at his feet: A tapped, A held, Y, X from the wing, B
		static const TCHAR* KdName[5] = { TEXT("A tapped"), TEXT("A held"), TEXT("Y"), TEXT("X"), TEXT("B") };
		for (int32 Kd = 0; Kd < 5; ++Kd)
		{
			int32 N = 0, Struck = 0;
			for (int32 k = 0; k < 8; ++k)
			{
				TUniquePtr<FPFMatch> Mp = MakeUnique<FPFMatch>(); FPFMatch& M = *Mp;
				NewMatch(M, 9500 + Kd * 50 + k, k, true);
				const int32 Ad = M.AttackDir(0);
				const float Side = (k & 1) ? 1.f : -1.f;
				const int32 Pa = Pick(M, 0, Kd == 4 ? EPFRole::FWD : EPFRole::MID, -1);
				FPFPlayer& H = M.P[Pa];
				H.Pos = Kd == 3 ? FVector2D(Ad * (HalfLen - 14.f), Side * 24.f) : Kd == 4 ? FVector2D(Ad * (HalfLen - 20.f), (k % 3 - 1) * 6.f) : FVector2D(Ad * -5.f, (k % 3 - 1) * 8.f);
				H.Facing = FVector2D(Ad, 0.f);
				Give(M, Pa); M.TestTakeShape();
				FPFPadInput Idle; for (int32 f = 0; f < 6; ++f) M.Tick(Dt, Idle);
				if (M.Ball.Owner != Pa) continue;
				FVector2D Aim = FVector2D(Ad, 0.f);
				if (Kd == 4) Aim = M.GoalCentre(0, true) - H.Pos;
				else if (Kd == 3) Aim = FVector2D(Ad * (HalfLen - 8.f), 0.f) - H.Pos;
				else
				{
					int32 Mt = -1; float Bd = 1e9f;
					for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && Q.Index != Pa && !Q.bKeeper && !Q.bSentOff) { const float Dd = FMath::Abs((float)FVector2D::Distance(Q.Pos, H.Pos) - (Kd == 0 ? 9.f : 20.f)); if (Dd < Bd) { Bd = Dd; Mt = Q.Index; } }
					if (Mt >= 0) Aim = M.P[Mt].Pos - H.Pos;
				}
				const FVector2D Stick = M.StickFor(Aim);
				const float Hold = Kd == 0 ? Dt : Kd == 2 ? 0.25f : 0.3f;
				const int32 Btn = Kd <= 1 ? 1 : Kd == 2 ? 2 : Kd == 3 ? 3 : 0;
				++N;
				for (float T = 0.f; T < 1.5f; T += Dt) { M.Tick(Dt, PadAt(Btn, Stick, T, 0.f, Hold)); if (M.Ball.Owner != Pa) break; }
				Struck += M.Ball.Owner < 0 && M.Ball.LastTouch == Pa;
				for (int32 f = 0; f < 40; ++f) M.Tick(Dt, Idle);
			}
			UE_LOG(LogPF, Display, TEXT("PFSYNCPAD %s at his feet: %d, struck %d"), KdName[Kd], N, Struck);
		}
		// (b) first time: B or A pressed with a team-mate's pass (or cross) on its way to the pad's man
		static const TCHAR* FtName[5] = { TEXT("B at a pass"), TEXT("A at a pass"), TEXT("B at a cross"), TEXT("A at a cross"), TEXT("B at a dropping ball") };
		for (int32 Kd = 0; Kd < 5; ++Kd)
		{
			int32 N = 0, Struck = 0, Kinds[11] = {}, Planned = 0; float DwellSum = 0.f;
			for (int32 w = 0; w < 8; ++w) GWhy[w] = 0;
			for (int32 k = 0; k < 10; ++k)
			{
				TUniquePtr<FPFMatch> Mp = MakeUnique<FPFMatch>(); FPFMatch& M = *Mp;
				NewMatch(M, 9800 + Kd * 50 + k, k, true);
				const int32 Ad = M.AttackDir(0);
				const float Side = (k & 1) ? 1.f : -1.f;
				const int32 St = Pick(M, 0, EPFRole::FWD, -1), Pa = Pick(M, 0, EPFRole::MID, -1), Mt = Pick(M, 0, EPFRole::MID, Pa);
				const int32 D1 = Pick(M, 1, EPFRole::DEF, -1), D2 = Pick(M, 1, EPFRole::DEF, D1);
				Park(M, { St, Pa, Mt, D1, D2 });
				const bool bCross = Kd >= 2;
				FPFPlayer& S = M.P[St];
				S.Pos = bCross ? FVector2D(Ad * (HalfLen - 9.f - (k % 3)), (k % 3 - 1) * 2.5f) : FVector2D(Ad * (HalfLen - 15.f - (k % 3) * 2.f), (k % 3 - 1) * 5.f);
				S.Facing = FVector2D(Ad, 0.f);
				FPFPlayer& Q = M.P[Pa];
				Q.Pos = bCross ? FVector2D(Ad * (HalfLen - 12.f - (k % 2) * 4.f), Side * 25.f) : FVector2D(Ad * (HalfLen - 34.f), Side * (8.f + (k % 3) * 3.f));
				Q.Facing = SafeN(S.Pos - Q.Pos);
				M.P[Mt].Pos = FVector2D(Ad * (HalfLen - 20.f), -Side * 9.f);
				M.P[D1].Pos = FVector2D(Ad * (HalfLen - 4.f), 8.f); M.P[D2].Pos = FVector2D(Ad * (HalfLen - 4.f), -8.f);   // a deep line (onside), clear of the ball
				Give(M, Pa); M.SwitchHuman(St);
				// the team-mate plays it, drawn (the AI's way): on the ground to his feet, or a cross to his head (Kd 4: his waist)
				if (bCross) { const FVector2D Tg = S.Pos + FVector2D(Ad * 1.f, 0.f); M.SetCross(Q, Tg, 0.5f, false); if (Kd == 4) Q.CrossZa = 0.8f; M.StartClip(Q, TEXT("lob"), EPFKick::Lob); Q.KickAim = Tg; Q.KickPower = 0.85f; }
				else { M.StartClip(Q, TEXT("pass"), EPFKick::Pass); Q.KickAim = S.Pos; Q.KickPower = 0.6f; }
				Q.KickTarget = St;
				for (float T = 0.f; T < 1.f && M.Ball.Owner == Pa; T += Dt) M.Tick(Dt, FPFPadInput());
				if (M.Ball.Owner >= 0) continue;
				++N;
				const int32 Btn = (Kd == 1 || Kd == 3) ? 1 : 0;
				const float Press = (bCross ? 0.25f : 0.2f) + 0.08f * (k % 5);   // after the ball leaves: early, and later
				const int32 Hm = M.Human;
				const FVector2D Stick = M.StickFor(M.GoalCentre(0, true) + FVector2D(0.f, Side * 2.f) - M.P[Hm].Pos);
				const FVector2D StickA = M.StickFor(M.P[Mt].Pos - M.P[Hm].Pos);
				const int32 P0 = GStrikePlanned, F0 = GStrikeFired, C0 = GStrikeCancelled;
				float TouchT = -1.f, T = 0.f; FString AtTouch, AtPress;
				for (; T < 3.f; T += Dt)
				{
					M.Tick(Dt, PadAt(Btn, Btn == 0 ? Stick : StickA, T, Press, Btn == 0 ? 0.12f : Dt));
					if (AtPress.IsEmpty() && T >= Press + 0.13f) AtPress = FString::Printf(TEXT("after the press: preshot %d bufpass %.2f charging %d ant %.2f, ball %.1f m away at %.1f m/s"), M.bPreShot, M.BufPass, M.bPassCharging, M.AntT, (float)FVector2D::Distance(M.P[Hm].Pos, V2(M.Ball.Pos)), M.Ball.Vel.Size());
					if (TouchT < 0.f && M.Ball.LastTouch != Pa) { TouchT = T; AtTouch = FString::Printf(TEXT("at the touch %.2f s: preshot %d bufpass %.2f strike %d act %d"), T, M.bPreShot, M.BufPass, M.P[Hm].Strike, int32(M.P[Hm].Act)); }
					if (M.Phase != EPFPhase::Play || (TouchT >= 0.f && (M.Ball.Owner < 0 || T - TouchT > 0.4f))) break;
				}
				// first time: it left him within a third of a second of reaching him (the wind-up of a strike at his feet)
				const bool bHit = TouchT >= 0.f && M.Ball.LastTouch == Hm && M.Ball.Owner < 0 && T - TouchT < 0.34f;
				Struck += bHit; Planned += GStrikePlanned > P0;
				if (bHit) DwellSum += T - TouchT;
				if (bHit && M.Ball.LastKind >= 0 && M.Ball.LastKind < 11) Kinds[M.Ball.LastKind]++;
				if (!bHit) UE_LOG(LogPF, Display, TEXT("PFSYNCFT %s %d: not struck first time - ball with %d (pad %d), last touch %d kind %d, %.2f s after it reached him, phase %d, z %.2f; pressed %.2f s after it left; planned %d fired %d called off %d; %s; %s"),
					FtName[Kd], k, M.Ball.Owner, Hm, M.Ball.LastTouch, M.Ball.LastKind, TouchT >= 0.f ? T - TouchT : -1.f, int32(M.Phase), M.Ball.Pos.Z, Press, GStrikePlanned - P0, GStrikeFired - F0, GStrikeCancelled - C0, *AtPress, *AtTouch);
				for (int32 f = 0; f < 60; ++f) M.Tick(Dt, FPFPadInput());
			}
			UE_LOG(LogPF, Display, TEXT("PFSYNCFT %s: %d, struck first time %d (shot %d, volley %d, header %d, pass %d, other %d), planned for the ball's arrival %d, on him %.0f ms before it left; steps with a press waiting: own kick %d, not to him %d, waist high %d, head out of reach %d, not yet %d, planned %d"), FtName[Kd], N, Struck,
				Kinds[int32(EPFKick::Shot)], Kinds[int32(EPFKick::Volley)], Kinds[int32(EPFKick::Header)], Kinds[int32(EPFKick::Pass)], Struck - Kinds[int32(EPFKick::Shot)] - Kinds[int32(EPFKick::Volley)] - Kinds[int32(EPFKick::Header)] - Kinds[int32(EPFKick::Pass)],
				Planned, Struck ? 1000.f * DwellSum / Struck : 0.f, GWhy[0], GWhy[1], GWhy[2], GWhy[3], GWhy[4], GWhy[5]);
		}
		PFBallPlayReport(TEXT("pad"));
		// (c) the AI: whole matches, both sides on their own
		for (int32 m = 0; m < 3; ++m)
		{
			TUniquePtr<FPFMatch> Mp = MakeUnique<FPFMatch>(); FPFMatch& M = *Mp;
			FPFMatchSetup S; S.Seed = 12000 + m;
			S.Home = PFWorld::FriendlyTeam(C[(m * 5) % C.Num()], false, 11 + m); S.Away = PFWorld::FriendlyTeam(C[(m * 7 + 3) % C.Num()], true, 13 + m);
			S.bWatchOnly = true; S.HalfSeconds = 150.f; S.StadiumSlug = C[0].Stadium;
			M.Init(S);
			for (float T = 0.f; T < 300.f && !M.bFinished; T += Dt) M.Tick(Dt, FPFPadInput());
		}
		PFBallPlayReport(TEXT("AI"));
	}

	// ---- cross / setpiece: crosses into the box (BallPlayStep's watch: met by an attacker's head or feet, a defender, the
	// keeper or nobody; headers on target; goals) - the AI's from the wing and the pad's (X, then B, A or nothing while it is
	// in the air; does control go to the man it is for?); for set pieces the AI's and the pad's corners
	else if (Which == TEXT("cross") || Which == TEXT("setpiece"))
	{
		const bool bSet = Which == TEXT("setpiece");
		BPReset(); bBP_XLog = FParse::Param(FCommandLine::Get(), TEXT("pfxheadlog"));
		// (a) the AI's
		for (int32 k = 0; k < 40; ++k)
		{
			TUniquePtr<FPFMatch> Mp = MakeUnique<FPFMatch>(); FPFMatch& M = *Mp;
			NewMatch(M, (bSet ? 13000 : 13500) + k, k, false);
			const int32 Ad = M.AttackDir(0);
			const float Side = (k & 1) ? 1.f : -1.f;
			if (bSet)
			{
				const FVector2D Spot = M.TestRestartSpot(EPFRestart::Corner, 0, k % 3);
				M.TestRestart(EPFRestart::Corner, 0, Spot);
			}
			else
			{
				int32 Wm = -1; for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && Q.Setup.Role == EPFRole::MID && FMath::Abs(Q.Setup.Slot.Y) >= 0.6f && FMath::Sign(Q.Setup.Slot.Y * Ad) == Side) Wm = Q.Index;
				if (Wm < 0) Wm = Pick(M, 0, EPFRole::MID, -1);
				FPFPlayer& W = M.P[Wm];
				W.Pos = FVector2D(Ad * (HalfLen - 12.f - (k % 4) * 3.f), Side * (22.f + (k % 3) * 3.f)); W.Facing = FVector2D(Ad, 0.f);
				Give(M, Wm); M.TestTakeShape();
			}
			for (float T = 0.f; T < 9.f; T += Dt) M.Tick(Dt, FPFPadInput());
		}
		PFBallPlayReport(bSet ? TEXT("AI corners") : TEXT("AI from the wing"));
		// (b) the pad's: X (or the corner's B) held short / middle / long, then B, A or nothing with the ball in the air
		int32 N = 0, Ctrl = 0, CtrlN = 0, Follow[3] = {}, FollowN[3] = {};
		for (int32 k = 0; k < 54; ++k)
		{
			TUniquePtr<FPFMatch> Mp = MakeUnique<FPFMatch>(); FPFMatch& M = *Mp;
			NewMatch(M, (bSet ? 14000 : 14500) + k, k, true);
			const int32 Ad = M.AttackDir(0);
			const float Side = (k & 1) ? 1.f : -1.f;
			const int32 Fu = (k / 2) % 3;   // 0 nothing, 1 B, 2 A
			const float Hold = (k / 6) % 3 == 0 ? 0.08f : (k / 6) % 3 == 1 ? 0.25f : 0.45f;
			int32 Kr = -1;
			FVector2D Stick = FVector2D::ZeroVector;
			if (bSet)
			{
				const FVector2D Spot = M.TestRestartSpot(EPFRestart::Corner, 0, k % 3);
				M.TestRestart(EPFRestart::Corner, 0, Spot);
				Kr = M.RestartTaker;
				const float Ty = ((k / 3) % 3 - 1) * 4.f;
				Stick = M.StickFor(FVector2D(Ad * (HalfLen - 8.f - (k % 4)), Ty) - Spot);
				for (float T = 0.f; T < 0.3f; T += Dt) { FPFPadInput Q; Q.Move = Stick; M.Tick(Dt, Q); }   // he lines it up
			}
			else
			{
				int32 Wm = -1; for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && Q.Setup.Role == EPFRole::MID && FMath::Abs(Q.Setup.Slot.Y) >= 0.6f && FMath::Sign(Q.Setup.Slot.Y * Ad) == Side) Wm = Q.Index;
				if (Wm < 0) Wm = Pick(M, 0, EPFRole::MID, -1);
				FPFPlayer& W = M.P[Wm];
				W.Pos = FVector2D(Ad * (HalfLen - 10.f - (k % 4) * 3.f), Side * (22.f + (k % 3) * 3.f)); W.Facing = FVector2D(Ad, 0.f);
				Give(M, Wm); M.TestTakeShape();
				Kr = Wm;
				Stick = (k % 3 == 0) ? FVector2D::ZeroVector : M.StickFor(FVector2D(Ad * (HalfLen - 9.f), -Side * ((k % 3) * 3.f - 3.f)) - W.Pos);
			}
			if (Kr < 0) continue;
			for (float T = 0.f; T < 1.6f; T += Dt) { M.Tick(Dt, PadAt(bSet ? 0 : 3, Stick, T, 0.f, Hold)); if (M.Ball.Owner != Kr && M.Phase == EPFPhase::Play) break; }
			if (M.Ball.Owner >= 0 || M.Ball.LastTouch != Kr) continue;
			++N;
			const int32 Rc = M.P[Kr].KickTarget;
			if (Rc >= 0) { ++CtrlN; Ctrl += M.Human == Rc; }
			const int32 Hm = M.Human;
			const FVector2D GoalStick = M.StickFor(M.GoalCentre(0, true) - M.P[Hm].Pos);
			int32 Mate = -1; float Bd = 1e9f;
			for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && Q.Index != Hm && Q.Index != Kr && !Q.bKeeper && !Q.bSentOff) { const float Dd = FVector2D::Distance(Q.Pos, M.GoalCentre(0, true)); if (Dd < Bd) { Bd = Dd; Mate = Q.Index; } }
			const FVector2D MateStick = Mate >= 0 ? M.StickFor(M.P[Mate].Pos - M.P[Hm].Pos) : FVector2D::ZeroVector;
			for (float T = 0.f; T < 6.f; T += Dt)
			{
				M.Tick(Dt, PadAt(Fu == 1 ? 0 : Fu == 2 ? 1 : 4, Fu == 1 ? GoalStick : Fu == 2 ? MateStick : FVector2D::ZeroVector, T, 0.3f, Fu == 1 ? 0.12f : Dt));
				if (M.Phase != EPFPhase::Play && M.Phase != EPFPhase::Goal) break;
			}
			FollowN[Fu]++; Follow[Fu] += Hm != Kr && (M.Ball.LastTouch == Hm || (M.Ball.Owner < 0 && Rc == Hm && M.Ball.LastTouch != Kr));
		}
		UE_LOG(LogPF, Display, TEXT("PFXCTRL %s: %d struck by the pad; it was for a team-mate %d, and control went to him at the kick %d (%.0f%%); the man it was for played it - nothing pressed %d/%d, B %d/%d, A %d/%d"),
			bSet ? TEXT("pad corners") : TEXT("pad crosses"), N, CtrlN, Ctrl, 100.f * Ctrl / FMath::Max(1, CtrlN), Follow[0], FollowN[0], Follow[1], FollowN[1], Follow[2], FollowN[2]);
		PFBallPlayReport(bSet ? TEXT("pad corners") : TEXT("pad crosses"));
	}

	// ---- net: shots into the goal stay in the net (where is the ball 2 s after the goal?); shots off the woodwork come back out
	else if (Which == TEXT("net"))
	{
		BPReset(); GNetFail = 0;
		struct FShot { const TCHAR* Name; float X0, Y0, Z0, Y1, Z1, V; bool bGoal; };
		static const FShot Shots[] =
		{
			{ TEXT("low drive"),                     16.f,  3.f, 0.11f, -2.0f, 0.30f, 26.f, true },
			{ TEXT("top corner, rising"),            18.f, -5.f, 0.11f,  2.8f, 2.10f, 28.f, true },
			{ TEXT("across into the side netting"),  10.f, 14.f, 0.11f, -3.2f, 0.60f, 22.f, true },
			{ TEXT("slow roller"),                    8.f,  1.f, 0.11f,  0.5f, 0.11f,  7.f, true },
			{ TEXT("chip dropping in"),              14.f,  0.f, 0.11f,  0.4f, 2.00f, 13.f, true },
			{ TEXT("header"),                         6.f,  1.f, 1.70f, -1.5f, 1.20f, 13.f, true },
			{ TEXT("near post, tight angle"),         4.f, -9.f, 0.11f, -3.2f, 1.00f, 24.f, true },
			{ TEXT("blasted under the bar"),         12.f,  0.f, 0.11f,  1.0f, 2.25f, 32.f, true },
			{ TEXT("off the post"),                  16.f,  0.f, 0.11f,  3.80f, 0.80f, 25.f, false },
			{ TEXT("off the bar"),                    9.f,  1.f, 0.11f,  0.5f, 2.49f, 22.f, false },
		};
		int32 Goals = 0, In = 0;
		for (int32 g = 0; g < 2; ++g)
			for (int32 i = 0; i < UE_ARRAY_COUNT(Shots); ++i)
			{
				const FShot& Sh = Shots[i];
				TUniquePtr<FPFMatch> Mp = MakeUnique<FPFMatch>(); FPFMatch& M = *Mp;
				NewMatch(M, 15000 + g * 50 + i, i, false);
				const int32 Team = g;
				const int32 Ad = M.AttackDir(Team);
				const int32 Sc = Pick(M, Team, EPFRole::FWD, -1);
				Park(M, { Sc });
				for (FPFPlayer& Q : M.P) if (Q.bKeeper && Q.Team != Team) { Q.Pos = FVector2D(Ad * (HalfLen - 3.f), (i & 1) ? 28.f : -28.f); Q.NoTouch = 30.f; }   // beaten: nowhere near it
				FPFPlayer& S = M.P[Sc];
				const FVector From(Ad * (HalfLen - Sh.X0), Sh.Y0, Sh.Z0);
				S.Pos = FVector2D(From.X - Ad * 0.6f, From.Y); S.Facing = FVector2D(Ad, 0.f); S.NoTouch = 30.f;
				const FVector2D To(Ad * HalfLen, Sh.Y1);
				const float Dh = FVector2D::Distance(FVector2D(From.X, From.Y), To), Tf = Dh / Sh.V;
				const FVector2D Dir = SafeN(To - FVector2D(From.X, From.Y));
				M.Ball = FPFBall(); M.Ball.Pos = From; M.Ball.LastTouch = Sc; M.Ball.LastTeam = Team; M.Ball.LastKind = int32(EPFKick::Shot);
				M.Ball.Vel = FVector(Dir.X * Sh.V, Dir.Y * Sh.V, (Sh.Z1 - Sh.Z0 + 0.5f * G * Tf * Tf) / Tf);
				if (Sh.Z1 <= 0.12f && Sh.Z0 <= 0.12f) M.Ball.Vel.Z = 0.f;
				M.Ball.Spin = Sh.V;
				bool bGoal = false, bOut = false, bInNet = false; float MaxBack = 0.f;
				for (float T = 0.f; T < 8.f; T += Dt)
				{
					M.Tick(Dt, FPFPadInput());
					for (FPFPlayer& Q : M.P) Q.NoTouch = FMath::Max(Q.NoTouch, 1.f);
					if (M.Phase == EPFPhase::Goal)
					{
						bGoal = true;
						const float Dx = FMath::Abs(M.Ball.Pos.X) - HalfLen;
						if (M.PhaseT > 0.05f && Dx < 0.11f) bOut = true;   // back out over the line
						MaxBack = FMath::Max(MaxBack, Dx);
						if (M.PhaseT >= 2.f) { bInNet = Dx > 0.11f && FMath::Abs(M.Ball.Pos.Y) < GoalHalf && M.Ball.Pos.Z < GoalH; break; }
					}
					else if (T > 2.5f || M.Phase != EPFPhase::Play) break;
				}
				const FString What = FString::Printf(TEXT("%s into the %s goal"), Sh.Name, Ad > 0 ? TEXT("right") : TEXT("left"));
				if (Sh.bGoal)
				{
					Goals += bGoal; In += bInNet;
					if (!bGoal) { UE_LOG(LogPF, Display, TEXT("PFNET %s: no goal (the shot missed; ball at %+.2f %+.2f %.2f)"), *What, M.Ball.Pos.X, M.Ball.Pos.Y, M.Ball.Pos.Z); continue; }
					NetCheck(!PFBallPlay::NetKeep() || (bInNet && !bOut), FString::Printf(TEXT("%s: 2 s after the goal it is %s (%.2f m behind the line, y %+.2f, z %.2f; deepest %.2f m)%s"), *What,
						bInNet ? TEXT("in the net") : TEXT("OUT of the net"), FMath::Abs(M.Ball.Pos.X) - HalfLen, M.Ball.Pos.Y, M.Ball.Pos.Z, MaxBack, bOut ? TEXT(", came back over the line") : TEXT("")));
				}
				else NetCheck(!bGoal && !bInNet, FString::Printf(TEXT("%s: %s (ball at %+.2f %+.2f %.2f)"), *What, bGoal ? TEXT("a GOAL") : TEXT("came back out, no goal"), M.Ball.Pos.X, M.Ball.Pos.Y, M.Ball.Pos.Z));
			}
		UE_LOG(LogPF, Display, TEXT("PFNET shots: %d goals, the ball in the net 2 s after %d (%.0f%%) (netkeep %d)"), Goals, In, 100.f * In / FMath::Max(1, Goals), PFBallPlay::NetKeep());
		PFBallPlayReport(TEXT("net"));
		Fails += GNetFail;
	}
	return Fails;
}

void PFTapPassTests() { FPFMatch::BallPlayTests(TEXT("tap")); }
void PFBallPlayRun(const FString& Which) { const int32 F = FPFMatch::BallPlayTests(Which); UE_LOG(LogPF, Display, TEXT("PFBALLPLAY %s: %d failed"), *Which, F); }
void PFSyncTests() { FPFMatch::BallPlayTests(TEXT("sync")); }
void PFCrossTests(bool bSetPieces) { FPFMatch::BallPlayTests(bSetPieces ? TEXT("setpiece") : TEXT("cross")); }
int32 PFNetTests() { return FPFMatch::BallPlayTests(TEXT("net")); }
