// Proper Football v0.18 match-keepers - the save: how often a shot on target beats the keeper.
//
// Owner: "I have a 90 overall player that can't score on a 60 overall goalkeeper." Measured (-pfroundtest=shooting,
// PFShootTest.cpp; the squads' stat lines for a forward and a keeper of each overall), v0.17 gave its two kinds of shot
// two different keepers: the pad's own strike (PadShoot) went in 90% of the time 90 v 60 and 48% 60 v 90 - its contest
// gave the rating gap 1.1 and started at 40% - while everything else (the pad's volleys and overhead kicks, the AI's shots:
// a 0.15 share of the same contest, nothing past 21 m) and every header (no contest at all) left it to the keeper's dive,
// which reaches nearly everything: volleys 3-11% and headers 0-7% at every pairing. Now every shot on target is one
// contest, by the same numbers:
//   the logit  Base + Gap (finishing - keeping) + Pf (placement for his reach - 0.7) + Pace (how little time he has - 0.3)
//              + Q (the strike - 0.6) + 1.3 for a ball met in the air (volley, overhead kick, header)
//              (finishing: shooting, heading for a header; keeping: 0.65 handling + 0.35 reactions; ratings stretched as
//              everywhere: T01); the pad's power and finesse shots and a keeper caught moving keep their small extra
//   then x the distance (full to 13 m, 0.28 of it from 35 m) and x the angle (full inside 34 degrees off the goal's middle,
//   0.45 of it from the byline)
// Targets (v0.18 round, on-target shots inside the box): 90 v 60 about half in, 75 v 75 about 30%, 60 v 90 about 15%; long
// shots fewer. A shot that loses the contest is read by the keeper: it goes within 0.45 of his dive's reach of him (the
// pad's went within 0.8: a weak keeper still let a third of those in, so the ratings counted twice), so he gets a hand to
// it - catches the soft ones, parries the hard ones - and one that wins it is past his fingertips (the flag MovePlayers
// reads; a header, which no flag reaches, keeps his gloves off it for its flight). Ship state on; -pfnogksave: v0.17's two
// contests. Tuning (measurement only): -pfsavebase= -pfsavegap= -pfsavepf= -pfsavepace= -pfsaveq= -pfsaveread= -pfsaveair=
// -pfsavehead=
#include "PFMatch.h"
#include "PFMoves.h"
#include "PFCore.h"
#include "Misc/CommandLine.h"

namespace PFGkSaveN
{
	// calibrated on -pfroundtest=shooting (v018_match-keepers.md: base -1.25 .. -3.0, gap 1.6 .. 2.6, read 0.45 .. 0.8)
	struct FK { float Base = -2.4f, Gap = 1.7f, Pf = 1.6f, Pace = 0.8f, Q = 1.4f, Read = 0.45f, Air = 1.3f, Head = 2.0f; };   // v0.18 play test: Head 1.3 -> 2.0 (headers on target 15-38% in, was 4-25%)
	const FK& K()
	{
		static FK k = []()
		{
			FK v; const TCHAR* C = FCommandLine::Get();
			FParse::Value(C, TEXT("pfsavebase="), v.Base); FParse::Value(C, TEXT("pfsavegap="), v.Gap); FParse::Value(C, TEXT("pfsavepf="), v.Pf);
			FParse::Value(C, TEXT("pfsavepace="), v.Pace); FParse::Value(C, TEXT("pfsaveq="), v.Q); FParse::Value(C, TEXT("pfsaveread="), v.Read);
			FParse::Value(C, TEXT("pfsaveair="), v.Air); FParse::Value(C, TEXT("pfsavehead="), v.Head);
			return v;
		}();
		return k;
	}
	inline FVector2D SafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	// PFMatch.cpp's own (file-local there): the goal mouth, the fall, the stretched ratings
	constexpr float GoalHalf = 3.66f, GoalH = 2.44f, Grav = 13.f;
	inline float T01(uint8 S) { static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("pfoldratings")); const float R = float(S); return FMath::Clamp(((bOld ? R : 62.f + (R - 62.f) * 1.35f) - 1.f) / 98.f, 0.f, 1.f); }
}

bool PFGkSave::On()
{
	static const bool b = PF::Ship(TEXT("gksave"));
	return b;
}

float PFGkSave::ReadReach() { return PFGkSaveN::K().Read; }

float PFGkSave::BeatP(float Sq, float Kq, float Pf, float Pace, float Q, float Dist, float Ang, float Extra)
{
	const PFGkSaveN::FK& k = PFGkSaveN::K();
	const float L = k.Base + k.Gap * (Sq - Kq) + k.Pf * (Pf - 0.7f) + k.Pace * (Pace - 0.3f) + k.Q * (Q - 0.6f) + Extra;
	const float Pr = 1.f / (1.f + FMath::Exp(-L));
	const float Df = FMath::Clamp(1.f - (Dist - 13.f) / 22.f, 0.28f, 1.f);
	const float Af = FMath::Clamp(1.f - (Ang - 0.6f) / 0.97f * 0.55f, 0.45f, 1.f);
	return FMath::Clamp(Pr * Df * Af, 0.03f, 0.90f);
}

// a shot (or a header at goal) struck by anyone but the pad's own strike (PadShoot decides its own): the contest, and the
// ball within his reach when he wins it. V: the ball's velocity off the boot (re-aimed here); From: where it was struck
void FPFMatch::ShotContest(FPFPlayer& Pl, FVector& V, const FVector2D& From, bool bHeader)
{
	using PFGkSaveN::GoalHalf; using PFGkSaveN::GoalH; using PFGkSaveN::SafeN; using PFGkSaveN::T01;
	if (Restart == EPFRestart::Penalty && Pl.Index == RestartTaker && PhaseT < 0.6f) return;   // the penalty's own guess decides it
	const FVector2D Gc = GoalCentre(Pl.Team, true);
	const FVector2D H(V.X, V.Y);
	const float Spd = float(H.Size());
	if (Spd < 3.f) return;
	const FVector2D D = H / Spd;
	const float Dx = float(Gc.X - From.X);
	if (FMath::Abs(D.X) < 0.05f || D.X * Dx <= 0.f) return;   // not toward his goal
	const float Dg = float(FVector2D::Distance(From, Gc));
	if (Dg > 35.f || (bHeader && Dg > 18.f)) return;
	FPFPlayer* K = nullptr; for (FPFPlayer& Q : P) if (Q.bKeeper && Q.Team != Pl.Team && !Q.bSentOff) K = &Q;
	if (!K) return;
	const float Yc = float(From.Y + D.Y * Dx / D.X);
	// on target: inside the posts, and under the bar where it crosses the line
	const float Tl = FMath::Abs(Dx) / FMath::Max(1.f, FMath::Abs(D.X) * Spd);
	const float Zl = float(Ball.Pos.Z) + V.Z * Tl - 0.5f * PFGkSaveN::Grav * Tl * Tl;
	// v0.18 play test: a header headed down bounces before the line (Zl below the grass) and is still on target: it was
	// left out of the contest, so the keeper's own save reached 25 of 25 headers off crosses (13-14 m) whatever the odds
	if (FMath::Abs(Yc - Gc.Y) >= GoalHalf - 0.1f || Zl >= GoalH - 0.05f || (Zl < -1.f && !bHeader)) return;
	const float Sq = T01(bHeader ? Pl.Setup.Stats.Heading : Pl.Setup.Stats.Shooting);
	const float Lat = FMath::Abs(Yc - float(K->Pos.Y));
	const float Pf = FMath::Clamp((Lat - 0.4f) / FMath::Max(1.f, K->A.KeeperReach * 0.85f), 0.f, 1.2f) + (Zl > 1.6f && Lat > 1.2f ? 0.12f : 0.f);
	const float Pace = FMath::Clamp((0.75f - FMath::Max(0.5f, (float)FVector2D::Distance(Pl.Pos, K->Pos)) / FMath::Max(8.f, Spd)) / 0.55f, 0.f, 1.f);
	// the strike: the AI's by its finishing and a little luck (a header a little less clean); a keeper not set (still moving
	// across, or off the line of the shot: a cut-back, a rebound) is caught out
	const bool bUnset = K->Vel.Size() > 1.2f || K->Act != EPFAct::None || FMath::Abs(FVector2D::CrossProduct(SafeN(Gc - Pl.Pos), K->Pos - Pl.Pos)) > 1.2f;
	const float Q = FMath::Clamp((bHeader ? 0.38f : 0.45f) + 0.25f * Sq + 0.2f * (Rng.Unit() - 0.5f) + (bUnset ? 0.1f : 0.f), 0.f, 1.f);
	const float Ang = FMath::Atan2(FMath::Abs(float(From.Y - Gc.Y)), FMath::Abs(Dx));
	// a ball met in the air (a volley, an overhead kick, a header) is struck the instant it arrives: he reads its flight,
	// not the man's shape (without this the keeper's dive reached nearly every one: 0-11% of them in)
	static const float AiK = []() { float V = 0.8f; FParse::Value(FCommandLine::Get(), TEXT("pfsaveai="), V); return V; }();   // v0.19.3: the computer aims now, and misses by its aim too: one on target is worth more
	const float Extra = (BallOn() ? AiK : 0.f) + (bHeader ? PFGkSaveN::K().Head : Ball.Pos.Z > 0.45f ? PFGkSaveN::K().Air : 0.f);
	float Beat = PFGkSave::BeatP(Sq, KeeperQ(Pl.Team), Pf, Pace, Q, Dg, Ang, Extra);
	if (Aim24())   // v0.23.1 (PFAim24.cpp): where he stands now, how far he has to go, the time he has; the ball stays where it was struck
	{
		static const float HeadX = []() { float W = 0.75f; FParse::Value(FCommandLine::Get(), TEXT("pfaimhead="), W); return W; }(), AirX = []() { float W = 0.5f; FParse::Value(FCommandLine::Get(), TEXT("pfaimair="), W); return W; }(), AiX = []() { float W = -0.2f; FParse::Value(FCommandLine::Get(), TEXT("pfaimai="), W); return W; }();
		Beat = BeatChance24(Pl, *K, From, D, Spd, Zl, Sq, Q, AiX + (bHeader ? HeadX : Ball.Pos.Z > 0.45f ? AirX : 0.f));
	}
	LastBeatP = Beat;
	if (Rng.Unit() < Beat)
	{
		if (bHeader) K->NoTouch = FMath::Max(K->NoTouch, Tl + 0.15f);   // past his fingertips (a header carries no flag)
		else Ball.bBeatsKeeper = true;
		return;
	}
	if (BallOn())
	{
		// v0.19.3: he reads it and goes to it, as far as the time lets him (SaveRoom), judged where it passes him; only what is
		// beyond that comes nearer him (the ball used to be bent to within 0.45 of his reach: no save was ever at full stretch)
		Ball.bSaved = true; BallDiag[15]++;
		const float Dk = float(K->Pos.X - From.X);
		if (Dk * Dx > 0.f && FMath::Abs(Dk) > 0.6f)
		{
			const float Tk = FMath::Abs(Dk) / FMath::Max(1.f, FMath::Abs(D.X) * Spd), Yk = float(From.Y + D.Y * Dk / D.X), Off = Yk - float(K->Pos.Y), Room = SaveRoom(*K, Tk);
			if (FMath::Abs(Off) > Room && !Aim24())
			{
				const FVector2D Nd = SafeN(FVector2D(K->Pos.X, K->Pos.Y + FMath::Sign(Off) * Room) - From, D);
				V.X = Nd.X * Spd; V.Y = Nd.Y * Spd; BallDiag[16]++;
			}
		}
		return;
	}
	// he reads it: within his dive (the side it was going, nearer him), as the pad's lost contest
	const float Rch = PFGkSaveN::K().Read * K->A.KeeperReach;
	if (Lat > Rch)
	{
		const float Yt = float(K->Pos.Y) + FMath::Sign(Yc - float(K->Pos.Y)) * Rch;
		const FVector2D Nd = SafeN(FVector2D(Gc.X, Yt) - From, D);
		V.X = Nd.X * Spd; V.Y = Nd.Y * Spd;
	}
}
