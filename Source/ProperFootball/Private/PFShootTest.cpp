// Proper Football v0.18 match-keepers - the shooting measurement (-pfroundtest=shooting; a measurement run, no checks).
//
// Owner: "I have a 90 overall player that can't score on a 60 overall goalkeeper." Shots through the real Step (the pad's
// strike, the AI's, first time, volleys and headers, the keeper's dive and save), the shooter and the keeper with stat lines
// as the squads give a forward and a keeper of that overall (GameData/Nations/squads: a forward's finishing is his overall
// + 8, a keeper's handling + 2), with a defender closing him down in some. For each pairing and kind of shot: the shots, how
// many were on target (in, or the keeper got to it), and the goals of those. Targets (v0.18 round): on-target shots
// inside the box, 90 v 60 about 45-55% in, 75 v 75 about 30%, 60 v 90 about 15%; long shots lower.
#include "PFMatch.h"
#include "PFCore.h"
#include "Misc/CommandLine.h"

namespace PFShootT
{
	constexpr float HalfLen = 52.5f, HalfWid = 34.f;
	inline FVector2D SafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	inline uint8 C99(int32 V) { return uint8(FMath::Clamp(V, 1, 99)); }
	// a forward of overall R (squads: pace +3, accel +4, agility +1, control +3, passing -2, shooting +8, heading +1,
	// tackling -18, positioning +1, reactions +1)
	FPFStats Forward(int32 R)
	{
		FPFStats S;
		S.Pace = C99(R + 3); S.Accel = C99(R + 4); S.Agility = C99(R + 1); S.Control = C99(R + 3); S.Passing = C99(R - 2); S.Shooting = C99(R + 8);
		S.Heading = C99(R + 1); S.Tackling = C99(R - 18); S.Positioning = C99(R + 1); S.Reactions = C99(R + 1); S.Stamina = C99(R - 1); S.Keeping = 20;
		return S;
	}
	// a keeper of overall R (squads: keeping +2, reactions 0, positioning -2, passing -12, agility -5, the rest low)
	FPFStats Keeper(int32 R)
	{
		FPFStats S;
		S.Keeping = C99(R + 2); S.Reactions = C99(R); S.Positioning = C99(R - 2); S.Passing = C99(R - 12); S.Agility = C99(R - 5);
		S.Pace = C99(R - 19); S.Accel = C99(R - 15); S.Control = C99(R - 17); S.Shooting = C99(R - 34); S.Heading = C99(R - 12); S.Tackling = C99(R - 30); S.Stamina = C99(R - 4);
		return S;
	}
	FPFStats Defender(int32 R)
	{
		FPFStats S;
		S.Pace = S.Accel = S.Agility = S.Control = S.Passing = S.Shooting = S.Heading = S.Positioning = S.Reactions = S.Stamina = C99(R);
		S.Tackling = C99(R + 8); S.Keeping = 20;
		return S;
	}
}

void FPFMatch::ShootTests()
{
	using namespace PFShootT;
	constexpr float Dt = 1.f / 120.f;
	int32 Att = -1, Mate = -1, Def = -1, GK0 = -1, GK1 = -1;
	for (const FPFPlayer& Q : P)
	{
		if (Q.bKeeper) { (Q.Team == 0 ? GK0 : GK1) = Q.Index; continue; }
		if (Q.Team == 0) { if (Att < 0) Att = Q.Index; else if (Mate < 0) Mate = Q.Index; }
		else if (Def < 0) Def = Q.Index;
	}
	if (Att < 0 || Mate < 0 || Def < 0 || GK0 < 0 || GK1 < 0) { UE_LOG(LogPF, Display, TEXT("PFSHOOT no players")); return; }
	auto Clear = [&]()
	{
		for (FPFPlayer& Q : P)
		{
			Q.bSentOff = Q.Index != Att && Q.Index != Mate && Q.Index != Def && Q.Index != GK0 && Q.Index != GK1;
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
	auto Rate = [&](int32 Idx, const FPFStats& S) { P[Idx].Setup.Stats = S; P[Idx].A = PFAbility(S, P[Idx].bKeeper); };
	PF::FRng TR(1818);
	struct FPair { int32 S, K; };
	const FPair Pairs[] = { { 90, 60 }, { 75, 75 }, { 60, 90 }, { 90, 90 }, { 60, 60 } };
	// kinds: 0 the pad's shot in the box (8-17 m, a strike held 0.15-0.6 s, a corner, the middle or let go); 1 the pad's first
	// time shot off a cut-back; 2 the pad's volley off a dropping ball; 3 a header from a cross (as any man meets one);
	// 4 the AI's shot in the box; 5 the pad's shot from 20-28 m
	static const TCHAR* KindName[] = { TEXT("pad shot in the box"), TEXT("pad first time"), TEXT("pad volley"), TEXT("header"), TEXT("AI shot in the box"), TEXT("pad long shot") };
	constexpr int32 NK = 6;
	FString Sum;
	for (const FPair& Pr : Pairs)
	{
		int32 BoxOn = 0, BoxGoals = 0;
		for (int32 Kind = 0; Kind < NK; ++Kind)
		{
			int32 Tries = 0, NShots = 0, OnT = 0, Goals = 0, Caught = 0, Parried = 0, Wide = 0, Blocked = 0, Beaten = 0; double SumBeat = 0; int32 NBeat = 0;
			const int32 Reps = 120;
			for (int32 n = 0; n < Reps; ++n)
			{
				Clear(); Rate(Att, Forward(Pr.S)); Rate(Mate, Forward(70)); Rate(GK1, Keeper(Pr.K)); Rate(Def, Defender(72));
				const bool bPress = (n % 5) < 2 && Kind != 3;   // two in five with a defender closing him down
				const float Dg = Kind == 5 ? TR.Range(20.f, 28.f) : Kind == 1 || Kind == 2 || Kind == 3 ? TR.Range(7.f, 13.f) : TR.Range(8.f, 17.f);
				const float Ang = FMath::DegreesToRadians(TR.Range(-40.f, 40.f) * (Kind == 5 ? 0.6f : 1.f));
				const FVector2D Gc(HalfLen, 0.f);
				FVector2D At = Gc - FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * Dg;
				At.Y = FMath::Clamp(At.Y, -18.f, 18.f);
				P[Att].Pos = At; P[Att].Facing = SafeN(Gc - At); P[Att].Vel = P[Att].Facing * (Kind == 4 ? 1.f : TR.Range(1.5f, 4.f));
				P[GK1].Pos = FVector2D(HalfLen - 1.f - FMath::Min(2.f, Dg * 0.08f), At.Y * 0.15f);
				P[Def].Pos = FVector2D(HalfLen - 3.f, -At.Y * 0.5f + 8.f);   // out of the way
				if (bPress) { P[Def].Pos = At + FVector2D(TR.Range(-0.5f, 1.5f), (n % 2 ? 1.f : -1.f) * TR.Range(1.2f, 2.6f)); P[Def].Facing = SafeN(At - P[Def].Pos); }
				P[Mate].Pos = FVector2D(HalfLen - 5.f, At.Y > 0.f ? -17.f : 17.f);
				const int32 Zone = TR.Int(4);   // 0 the post up the screen, 1 the post down, 2 the middle, 3 let go
				const FVector2D ZDir = Zone == 0 ? FVector2D(0.35f, 1.f) : Zone == 1 ? FVector2D(0.35f, -1.f) : FVector2D(1.f, 0.f);
				const int32 Hold = int32(TR.Range(0.15f, 0.6f) / Dt);
				const int32 PressAt = int32(TR.Range(0.15f, 0.35f) / Dt);
				if (Kind == 0 || Kind == 4 || Kind == 5)
				{
					Ball.Owner = Att; Ball.LastTouch = Att; Ball.LastTeam = 0; Ball.Pos = FVector(At + P[Att].Facing * 0.5f, 0.11f);
					if (Kind == 4) Human = -1;
				}
				else if (Kind == 1)
				{
					// cut back from the byline to his feet
					Ball.Owner = Mate; Ball.Pos = FVector(P[Mate].Pos + SafeN(At - P[Mate].Pos) * 0.5f, 0.11f); P[Mate].Facing = SafeN(At - P[Mate].Pos); PendPassCharge = -1.f;
					Kick(P[Mate], EPFKick::Pass, At, 0.6f, Att); OffsideMask = 0; OffsideTeam = -1;
				}
				else
				{
					// a ball dropping to him (volley: waist high; header: head high) from a cross 0.7 s out
					const float Tt = 0.7f, Zt = Kind == 2 ? 0.95f : 1.85f;
					const FVector From(P[Mate].Pos.X, P[Mate].Pos.Y * 0.6f, 1.2f);
					const FVector To(At + P[Att].Facing * 0.3f, Zt);
					FVector V = (To - From) / Tt; V.Z = (To.Z - From.Z) / Tt + 0.5f * 13.f * Tt;
					Ball.Owner = -1; Ball.Pos = From; Ball.Vel = V; Ball.LastKind = int32(EPFKick::Lob); Ball.LastTeam = 0; Ball.LastTouch = Mate; Ball.Spin = 0.f;
					P[Att].Vel = FVector2D::ZeroVector;
					if (Kind == 3) Human = -1;
				}
				++Tries;
				int32 k = 0, Shot = -1; bool bStruck = false, bKeeperTouch = false, bDefTouch = false; int32 Out = -1;   // Out: 0 wide, 1 goal, 2 saved
				const int32 G0 = Score[0];
				float StruckBeat = -1.f; bool bBeatFlag = false;
				for (float T = 0.f; T < 6.f; T += Dt)
				{
					FPFPadInput In; ++k;
					if (Human == Att && !bStruck)
					{
						if (Kind == 0 || Kind == 5)
						{
							if (k < 6) In.Move = StickFor(P[Att].Facing);
							else if (Shot < 0) { Shot = k; In.bShootPressed = true; In.bShootHeld = true; }
							else if (k - Shot < Hold) In.bShootHeld = true;
							else if (k - Shot == Hold) { In.bShootReleased = true; In.Move = Zone == 3 ? FVector2D::ZeroVector : StickFor(SafeN(ZDir)); }
						}
						else if (Kind == 1 || Kind == 2)
						{
							if (k == PressAt) { Shot = k; In.bShootPressed = true; In.bShootHeld = true; }
							else if (Shot >= 0 && k - Shot < 30) In.bShootHeld = true;
							else if (Shot >= 0 && k - Shot == 30) { In.bShootReleased = true; In.Move = Zone == 3 ? FVector2D::ZeroVector : StickFor(SafeN(ZDir)); }
							else if (Shot >= 0 && k - Shot > 30 && Zone != 3) In.Move = StickFor(SafeN(ZDir));
						}
					}
					Step(Dt, In);
					if (!bStruck && Ball.Owner < 0 && Ball.LastTouch == Att && (Ball.LastKind == int32(EPFKick::Shot) || Ball.LastKind == int32(EPFKick::Header) || Ball.LastKind == int32(EPFKick::Chip)))
					{
						bStruck = true; bBeatFlag = Ball.bBeatsKeeper; StruckBeat = LastBeatP;
					}
					if (bStruck)
					{
						if (Ball.LastTouch == GK1 || KeeperHolding()) bKeeperTouch = true;
						if (Ball.LastTouch == Def) bDefTouch = true;
						if (Score[0] > G0 || Phase == EPFPhase::Goal) { Out = 1; break; }
						if (KeeperHolding()) { Out = 2; break; }
						if (Phase == EPFPhase::Out || Phase == EPFPhase::Restart) { Out = bKeeperTouch ? 2 : 0; break; }
						if (bKeeperTouch && Ball.Owner >= 0) { Out = 2; break; }
						if (bKeeperTouch && T > 4.f) { Out = 2; break; }
						if (Ball.Owner >= 0 && !bKeeperTouch) { Out = bDefTouch ? 3 : 0; break; }
					}
					else if (Ball.Owner >= 0 && Ball.Owner != Att && Ball.Owner != Mate) break;   // lost it before he struck
				}
				if (!bStruck) continue;
				++NShots;
				if (bBeatFlag) ++Beaten;
				if (StruckBeat > 0.f) { SumBeat += StruckBeat; ++NBeat; }
				if (Out == 3 || (bDefTouch && !bKeeperTouch && Out != 1)) { ++Blocked; continue; }
				if (Out == 1) { ++OnT; ++Goals; }
				else if (Out == 2) { ++OnT; if (KeeperHolding()) ++Caught; else ++Parried; }
				else ++Wide;
			}
			const float GR = OnT ? 100.f * Goals / OnT : 0.f;
			if (Kind <= 4) { BoxOn += OnT; BoxGoals += Goals; }
			UE_LOG(LogPF, Display, TEXT("PFSHOOT %d v %d  %-20s tries %3d shots %3d  on target %3d  goals %3d (%3.0f%% of on target)  saved %3d (caught %3d, parried %3d)  wide %3d  blocked %3d  contest won %3d  mean beat %3.0f%%"),
				Pr.S, Pr.K, KindName[Kind], Tries, NShots, OnT, Goals, GR, Caught + Parried, Caught, Parried, Wide, Blocked, Beaten, NBeat ? 100.0 * SumBeat / NBeat : 0.0);
			Phase = EPFPhase::Play;
		}
		const float BR = BoxOn ? 100.f * BoxGoals / BoxOn : 0.f;
		UE_LOG(LogPF, Display, TEXT("PFSHOOT %d v %d  INSIDE THE BOX (all kinds): %d of %d on target in (%.0f%%)"), Pr.S, Pr.K, BoxGoals, BoxOn, BR);
		Sum += FString::Printf(TEXT("%d v %d: %.0f%%  "), Pr.S, Pr.K, BR);
	}
	UE_LOG(LogPF, Display, TEXT("PFSHOOT summary, goals of on-target shots inside the box: %s"), *Sum);
}
