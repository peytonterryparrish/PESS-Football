// Proper Football v0.19.3: on the ball (switch ball193; -pfnoball193: as v0.19.2).
//
// Owner: "I want you to work on shots ... passing ... allowing us to head the ball in the air better. First-time shots.
// Goalkeeper saves, goalkeeper parries, upper V saves. When the shots are going upper V, make those saves look beautiful."
//
// What was wrong: every shot on target was one contest (PFGkSave.cpp), and when the keeper won it the ball was bent to
// within 0.45 of his reach of him - so a save was nearly always a short hop and nobody ever flew for a top corner. The
// computer's shots had a random height and almost none missed. A header had a random height too.
// Now: the ball goes where it was struck and the keeper goes to it, as far as the time he has lets him (SaveRoom); at full
// stretch he pushes it over the bar or round the post; the computer picks a spot and a height by its finishing and misses by
// it as well; headers are aimed (down, or under the bar), nodded down to a team-mate or cleared; a man the ball is played to
// in front of goal strikes it first time.
#include "PFMatch.h"
#include "PFCore.h"
#include "PFMoves.h"
#include "PFBallPlay.h"
#include "PFSprites.h"
#include "Misc/CommandLine.h"

extern float PFShotVz(FVector From, FVector2D Dir, float Spd, float D, float Z, float Curl);   // PFMatch.cpp

namespace PFOnBallN
{
	constexpr float HalfLen = 52.5f, HalfWid = 34.f, GoalHalf = 3.66f, GoalH = 2.44f, G = 13.f;   // as PFMatch.cpp
	inline float T01(uint8 S) { const float R = 62.f + (float(S) - 62.f) * 1.35f; return FMath::Clamp((R - 1.f) / 98.f, 0.f, 1.f); }
	inline FVector2D SafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	inline FVector2D V2(const FVector& V) { return FVector2D(V.X, V.Y); }
	float Tune(const TCHAR* K, float D) { float V = D; FParse::Value(FCommandLine::Get(), K, V); return V; }
}
using namespace PFOnBallN;

int64 FPFMatch::BallDiag[24] = {};

bool FPFMatch::BallOn() { static const bool b = PF::Ship(TEXT("ball193")); return b; }

// how far across he gets to a ball that reaches him in T seconds, once he has read it
float FPFMatch::SaveRoom(const FPFPlayer& K, float T) const
{
	const float Fr = FMath::Clamp((T - 0.5f * K.A.KeeperReact) / 0.5f, 0.f, 1.f);
	return K.A.KeeperReach * FMath::Lerp(PFGkSave::ReadReach(), 0.98f, Fr);
}

static float PressOn(const TArray<FPFPlayer>& P, const FPFPlayer& Pl)
{
	float Pr = 0.f;
	for (const FPFPlayer& O : P) if (O.Team != Pl.Team && !O.bKeeper && !O.bSentOff) Pr = FMath::Max(Pr, FMath::Clamp(1.f - ((float)FVector2D::Distance(O.Pos, Pl.Pos) - 0.6f) / 1.6f, 0.f, 1.f));
	return Pr;
}

// a shot by anybody but the pad's own strike (PadShoot aims its own): the spot by his finishing, off by his spread, the
// distance and the man on him. False: not a shot at goal (the old way strikes it)
bool FPFMatch::AimShot(FPFPlayer& Pl, const FVector2D& From, const FVector2D& Target, float Power, FVector& V, float& OutCurl, FVector2D& OutOff)
{
	OutCurl = 0.f; OutOff = FVector2D::ZeroVector;
	const FVector2D Gc = GoalCentre(Pl.Team, true);
	const float Dg = FVector2D::Distance(From, Gc);
	if (!BallOn() || Dg > 36.f || Dg < 1.f || FMath::Abs(Target.Y - Gc.Y) > GoalHalf + 1.f) return false;
	const float Sq = T01(Pl.Setup.Stats.Shooting);
	const bool bAir = Ball.Pos.Z > 0.45f, bPad = Pl.Index == Human && !Setup.bWatchOnly;
	const float Side = FMath::Abs(Target.Y - Gc.Y) > 0.15f ? FMath::Sign(Target.Y - Gc.Y) : (Rng.Unit() < 0.5f ? -1.f : 1.f);
	static const float SprK = Tune(TEXT("pfbspread="), 1.4f), TopK = Tune(TEXT("pfbtop="), 0.24f);
	const float Corner = Gc.Y + Side * (GoalHalf - FMath::Lerp(1.05f, 0.42f, Sq));
	const float K = SprK * (0.5f + Dg / 24.f) * (1.f + 0.45f * PressOn(P, Pl)) * (Pl.bSprint ? 1.15f : 1.f) * (bAir ? 1.2f : 1.f) * (bPad ? 0.65f / SprK : 1.f);
	const float Ty = FMath::Lerp((float)Target.Y, Corner, bPad && Aim24() ? 0.f : FMath::Clamp(0.3f + 0.7f * Sq, 0.f, 1.f)) + FMath::Clamp(Rng.Gauss(), -2.5f, 2.5f) * FMath::Lerp(1.05f, 0.3f, Sq) * K;
	const float R = Rng.Unit(), U = Rng.Unit(), Top = TopK + 0.2f * Sq;
	const bool bPadSpot = bPad && Aim24();   // v0.23.1: the pad's spot is the pad's: only his own spread on it
	float Z = R < Top ? FMath::Lerp(1.65f, 2.14f, U) : R < 0.78f ? FMath::Lerp(0.15f, 0.6f, U) : FMath::Lerp(0.6f, 1.5f, U);
	Z = FMath::Max(0.12f, Z + FMath::Clamp(Rng.Gauss(), -2.5f, 2.5f) * FMath::Lerp(0.55f, 0.16f, Sq) * K);
	float Spd = FMath::Lerp(17.f, Pl.A.ShotPower, Power);
	FVector2D To = FVector2D(Gc.X, Ty) - From; const float D = FMath::Max(1.f, (float)To.Size()); const FVector2D Dir = To / D;
	// from the side of the box a good finisher curls it: round the keeper and back inside the far post
	if (!bPadSpot && !bAir && Dg > 12.f && Dg < 27.f && Pl.Setup.Stats.Shooting >= 72 && FMath::Abs(From.Y - Gc.Y) > 3.f && Side != FMath::Sign(From.Y - Gc.Y) && Rng.Unit() < 0.4f)
	{
		Spd *= 0.86f;
		const float Tl = FMath::Max(0.2f, D / FMath::Max(8.f, Spd)), Bend = 6.f;
		OutOff = FVector2D(0.f, Side * FMath::Min(2.5f, Bend * Tl * Tl * 0.5f * FMath::Max(0.4f, 1.f - 0.3f * Tl)));
		OutCurl = -Side * Bend * AttackDir(Pl.Team);
	}
	V = FVector(Dir * Spd, PFShotVz(FVector(From, Ball.Pos.Z), Dir, Spd, D, Z, 0.f));
	BallDiag[0]++; if (Z > 1.6f) BallDiag[1]++; if (FMath::Abs(Ty - Gc.Y) > GoalHalf - 0.1f || Z > GoalH - 0.1f) BallDiag[2]++; if (OutCurl != 0.f) BallDiag[3]++;
	return true;
}

// a header: at goal, nodded down to a team-mate, or cleared. False: the old way
bool FPFMatch::AimHeader(FPFPlayer& Pl, const FVector2D& From, const FVector2D& Target, int32 Receiver, FVector& V)
{
	if (!BallOn()) return false;
	const float H = T01(Pl.Setup.Stats.Heading), Z0 = Ball.Pos.Z;
	const FVector2D Gc = GoalCentre(Pl.Team, true);
	const float Dg = FVector2D::Distance(From, Gc);
	const bool bPad = Pl.Index == Human && !Setup.bWatchOnly;
	const int32 Ad = AttackDir(Pl.Team);
	if (Receiver < 0 && Dg < 20.f && FMath::Abs(Target.X - Gc.X) < 1.f && FMath::Abs(Target.Y - Gc.Y) < GoalHalf + 1.5f)
	{
		// at goal: the side he was told, inside the post by his heading; half of them down into the grass, the best ones under the bar
		const float Side = FMath::Abs(Target.Y - Gc.Y) > 0.15f ? FMath::Sign(Target.Y - Gc.Y) : (Rng.Unit() < 0.5f ? -1.f : 1.f);
		const float K = (0.45f + Dg / 16.f) * (bPad ? 0.6f : 1.f);
		const float Ty = (bPad && Aim24() ? (float)Target.Y : float(Gc.Y + Side * (GoalHalf - FMath::Lerp(1.5f, 0.6f, H)))) + FMath::Clamp(Rng.Gauss(), -2.5f, 2.5f) * FMath::Lerp(1.15f, 0.4f, H) * K;
		const float R = Rng.Unit(), U = Rng.Unit();
		float Z = R < 0.5f ? FMath::Lerp(0.2f, 0.7f, U) : R < 0.7f + 0.2f * H ? FMath::Lerp(1.5f, 2.1f, U) : FMath::Lerp(0.7f, 1.5f, U);
		Z = FMath::Max(0.15f, Z + FMath::Clamp(Rng.Gauss(), -2.5f, 2.5f) * FMath::Lerp(0.5f, 0.18f, H) * K);
		const FVector2D To = FVector2D(Gc.X, Ty) - From; const float D = FMath::Max(1.f, (float)To.Size()), Spd = FMath::Lerp(12.5f, 20.f, H);
		V = FVector(To / D * Spd, PFShotVz(FVector(From, Z0), To / D, Spd, D, Z, 0.f));
		BallDiag[4]++; if (Z > 1.5f) BallDiag[5]++;
		return true;
	}
	const FVector2D To = Target - From; const float D = FMath::Max(1.f, (float)To.Size());
	const FVector2D Dir = SafeN(To, Pl.Facing).GetRotated((float)(Rng.Gauss() * (bPad ? 2.f : 2.f + 7.f * (1.f - H))));
	if (Receiver >= 0 || D < 9.f)
	{
		// nodded down: it drops at the man's feet as he gets there
		const float T = FMath::Clamp(D / 11.f, 0.36f, 1.2f);
		V = FVector(Dir * FMath::Min(D / T, 17.f), FMath::Clamp((0.35f - Z0 + 0.5f * G * T * T) / T, -5.f, 8.f));
		BallDiag[6]++;
		return true;
	}
	if (From.X * Ad < -HalfLen + 34.f)
	{
		// cleared: high, long, and away to the side he is on
		V = FVector(Dir * FMath::Lerp(13.f, 18.f, H), 6.f + 1.5f * H);
		BallDiag[7]++;
		return true;
	}
	V = FVector(Dir * FMath::Lerp(11.f, 17.f, H), FMath::Lerp(2.5f, 4.5f, FMath::Clamp((D - 9.f) / 15.f, 0.f, 1.f)));
	return true;
}

// the computer's man (and the pad's, when nothing was pressed) under a ball in the air: whom it goes to
void FPFMatch::HeadTarget(FPFPlayer& Pl)
{
	const FVector2D Gc = GoalCentre(Pl.Team, true), Own = GoalCentre(Pl.Team, false);
	const int32 Ad = AttackDir(Pl.Team);
	const float Dg = FVector2D::Distance(Pl.Pos, Gc), H = T01(Pl.Setup.Stats.Heading);
	Pl.KickTarget = -1;
	auto Open = [&](const FPFPlayer& Q) { float O2 = 9.f; for (const FPFPlayer& O : P) if (O.Team != Pl.Team && !O.bKeeper && !O.bSentOff) O2 = FMath::Min(O2, (float)FVector2D::Distance(O.Pos, Q.Pos)); return O2; };
	if (Dg < 18.f)
	{
		// far out or at the far post: back across to a man better placed
		if (Dg > 9.f && Rng.Unit() < 0.45f)
		{
			int32 R = -1; float Bs = 2.2f;
			for (const FPFPlayer& Q : P)
			{
				if (Q.Team != Pl.Team || Q.Index == Pl.Index || Q.bKeeper || Q.bSentOff) continue;
				const float Dq = FVector2D::Distance(Q.Pos, Gc), Dp = FVector2D::Distance(Q.Pos, Pl.Pos);
				if (Dp < 2.5f || Dp > 13.f || Dq > Dg - 1.f || FMath::Abs(Q.Pos.Y) > 9.f) continue;
				const float S = Open(Q) + 0.2f * (Dg - Dq); if (S > Bs) { Bs = S; R = Q.Index; }
			}
			if (R >= 0) { Pl.KickTarget = R; Pl.KickAim = P[R].Pos + P[R].Vel * 0.4f; return; }
		}
		float KY = Gc.Y; for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != Pl.Team && !K.bSentOff) KY = K.Pos.Y;
		const float Side = Rng.Unit() < 0.45f + 0.4f * H ? (KY > Gc.Y ? -1.f : 1.f) : (Rng.Unit() < 0.5f ? -1.f : 1.f);
		Pl.KickAim = Gc + FVector2D(0.f, Side * (GoalHalf - 1.f));
		return;
	}
	if (FVector2D::Distance(Pl.Pos, Own) < 24.f)
	{
		// his own box: out of it, upfield and to the side he is on
		const float Sd = FMath::Abs(Pl.Pos.Y) > 2.f ? FMath::Sign(Pl.Pos.Y) : (Rng.Unit() < 0.5f ? -1.f : 1.f);
		Pl.KickAim = Pl.Pos + FVector2D(Ad * 18.f, Sd * Rng.Range(5.f, 14.f));
		return;
	}
	// midfield: on to a free man near him, or flicked forward
	int32 R = -1; float Bs = 3.f;
	for (const FPFPlayer& Q : P)
	{
		if (Q.Team != Pl.Team || Q.Index == Pl.Index || Q.bKeeper || Q.bSentOff) continue;
		const float Dp = FVector2D::Distance(Q.Pos, Pl.Pos); if (Dp < 3.f || Dp > 16.f) continue;
		const float S = FMath::Min(6.f, Open(Q)) + 0.12f * float((Q.Pos.X - Pl.Pos.X) * Ad) - 0.08f * Dp; if (S > Bs) { Bs = S; R = Q.Index; }
	}
	Pl.KickTarget = R; Pl.KickAim = R >= 0 ? P[R].Pos + P[R].Vel * 0.4f : Pl.Pos + FVector2D(Ad * 14.f, Rng.Range(-5.f, 5.f));
}

// a computer man's tackle that missed the ball: now and then he has the man instead, and it is a free kick (both advisors: no
// fouls in a whole match; only slides could be fouls). More from behind, hardly ever in his own box. The pad's own tackles
// are let go (the owner's three crosses are for slides)
bool FPFMatch::TripFoul(FPFPlayer& Off, FPFPlayer& Vic)
{
	if (!BallOn() || Phase != EPFPhase::Play || KeeperHolding() || Vic.bKeeper || Vic.Act != EPFAct::None) return false;
	static const float FoulK = Tune(TEXT("pfbfoul="), 1.f);
	const FVector2D ToDef = SafeN(Off.Pos - Vic.Pos); const float Away = FVector2D::DotProduct(SafeN(Vic.Vel, Vic.Facing), ToDef);
	float Pf = Away < -0.3f ? 0.30f : Away < 0.4f ? 0.18f : 0.08f;
	Pf *= FoulK * (1.35f - 0.7f * T01(Off.Setup.Stats.Tackling)) * (InOwnBox(Off.Team, Vic.Pos) ? 0.2f : 1.f) * (Vic.Vel.Size() > 3.f ? 1.f : 0.6f);
	if (Rng.Unit() >= Pf) return false;
	Vic.Act = EPFAct::Fall; Vic.Clip = TEXT("fall"); Vic.ActT = 0; Vic.ActLen = PFClips::Get(Vic.Clip).Length(); Vic.Vel *= 0.4f;
	bSoftFoul = true; Foul(Off, Vic); bSoftFoul = false;
	BallDiag[17]++;
	return true;
}

// two men go up for a ball in the air: the nearest rival under it jumps as well (he lost it already: HeadWinP, or he is beaten
// to it), instead of standing and watching the other one head it
void FPFMatch::RivalJumps(const FPFPlayer& Pl, FVector2D At)
{
	FPFPlayer* J = nullptr; float Bd = 1.5f;
	for (FPFPlayer& O : P)
	{
		if (O.Team == Pl.Team || O.bKeeper || O.bSentOff || O.Act != EPFAct::None || O.Strike != 0 || O.PendingKick != EPFKick::None) continue;
		if (O.Index == Human && !Setup.bWatchOnly) continue;
		const float D = FVector2D::Distance(O.Pos + O.Vel * 0.15f, At); if (D < Bd) { Bd = D; J = &O; }
	}
	if (!J) return;
	J->Facing = SafeN(At - J->Pos, J->Facing);
	StartClip(*J, TEXT("header")); J->bEventFired = true; J->KickTarget = -1;
	J->NoTouch = FMath::Max(J->NoTouch, 0.45f);
	BallDiag[16]++;
}

// a man in front of goal with the ball on its way to his feet (a pass, a ball cut back, a rebound off the keeper or a block)
// hits it as it comes; one thought per ball. Started a wind-up early, struck on its contact frame (StrikeStep)
void FPFMatch::PlanFirstTime()
{
	if (!BallOn() || !PFBallPlay::StrikeSync() || Ball.Owner >= 0 || Phase != EPFPhase::Play || Ball.Pos.Z > 1.2f) return;
	const bool bReb = Ball.LastKind == 17 || Ball.LastKind == 18;
	if (!bReb && Ball.LastKind != int32(EPFKick::Pass) && Ball.LastKind != int32(EPFKick::Through) && Ball.LastKind != int32(EPFKick::Lob) && Ball.LastKind != int32(EPFKick::Header)) return;
	for (FPFPlayer& Pl : P)
	{
		if (Pl.bKeeper || Pl.bSentOff || Pl.NoTouch > 0.f || Pl.Act != EPFAct::None || Pl.Strike != 0 || Pl.FtN == KickN || Pl.Index == Ball.LastTouch) continue;
		if ((Pl.Index == Human && !Setup.bWatchOnly) || HandsOff(Pl)) continue;   // v0.21.1: nor his team-mates
		if ((Pl.Team == Ball.LastTeam) == bReb) continue;
		const FVector2D Gc = GoalCentre(Pl.Team, true);
		const float Dg = FVector2D::Distance(Pl.Pos, Gc);
		if (Dg > 20.f) continue;
		if (!bReb && !(P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].KickTarget == Pl.Index)) continue;
		float T, Z, Rt; FVector2D At;
		if (!StrikeArrival(Pl, T, Z, At, false, &Rt) || Z >= 0.45f) continue;
		const float Ct = [&]() { const FPFClip& C = PFClips::Get(TEXT("shot")); float S = 0.f; for (int32 i = 0; i < C.EventIndex && i < C.Times.Num(); ++i) S += C.Times[i]; return S; }() / FMath::Max(0.1f, Pl.A.AnimRate);
		if (T > Ct + 0.04f && Rt > 1.5f / 120.f) continue;
		Pl.FtN = KickN;
		const FVector2D L = SafeN(Gc - Pl.Pos);
		const float Ang = FMath::Atan2(FMath::Abs(float(Pl.Pos.Y - Gc.Y)), FMath::Abs(float(Gc.X - Pl.Pos.X)));
		if (Ang > 1.15f || FVector2D::DotProduct(Pl.Facing, L) < -0.35f) continue;
		int32 Lane = 0;
		for (const FPFPlayer& O : P) if (O.Team != Pl.Team && !O.bKeeper && !O.bSentOff) { const FVector2D Rl = O.Pos - Pl.Pos; const float Al = FVector2D::DotProduct(Rl, L); if (Al > 0.4f && Al < Dg && FMath::Abs(FVector2D::CrossProduct(L, Rl)) < 1.f) Lane++; }
		const float Sq = T01(Pl.Setup.Stats.Shooting);
		static const float FtK = Tune(TEXT("pfbfirst="), 1.5f);
		if (Rng.Unit() > FtK * (0.3f + 0.5f * Sq) * (Lane == 0 ? 1.f : Lane == 1 ? 0.45f : 0.15f) * (Dg < 12.f ? 1.25f : Dg < 16.f ? 0.9f : 0.55f)) continue;
		float KY = Gc.Y; for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != Pl.Team && !K.bSentOff) KY = K.Pos.Y;
		const float Side = Rng.Unit() < 0.5f + 0.4f * Sq ? (KY > Gc.Y ? -1.f : 1.f) : (Rng.Unit() < 0.5f ? -1.f : 1.f);
		StartClip(Pl, TEXT("shot"));
		Pl.ActT = FMath::Clamp(Ct - T, 0.f, Ct);
		Pl.KickAim = Gc + FVector2D(0.f, Side * Rng.Range(1.6f, GoalHalf - 0.5f)); Pl.KickPower = Rng.Range(0.55f, 0.9f); Pl.KickTarget = -1;
		Pl.Strike = uint8(EPFKick::Shot); Pl.StrikeN = Pl.ActN; Pl.StrikeBtn = 4;
		BallDiag[8]++;
		return;
	}
}

// a ball the keeper gets a hand to at full stretch, on its way in: over the bar, or round the post. False: the usual parry
bool FPFMatch::SaveBehind(const FPFPlayer& K)
{
	if (!BallOn() || K.DiveDir.IsNearlyZero()) return false;
	const float Gx = GoalCentre(K.Team, false).X, Sg = Gx >= 0.f ? 1.f : -1.f, Dg = FMath::Abs(Gx) - Sg * float(Ball.Pos.X);
	const float Ay = FMath::Abs((float)Ball.Pos.Y), Sd = FMath::Abs((float)Ball.Pos.Y) > 0.1f ? FMath::Sign((float)Ball.Pos.Y) : FMath::Sign((float)K.DiveDir.Y);
	const float St = FMath::Abs((float)K.DiveDir.Y);
	if (Dg < 0.12f || Dg > 4.5f) return false;
	if (Ball.Pos.Z > 1.55f && (St > 0.6f || K.bOneHand))
	{
		const float Tb = FMath::Clamp(Dg / 7.f, 0.14f, 0.5f);
		Ball.Vel = FVector(Sg * Dg / Tb, Sd * 1.6f, (3.f - Ball.Pos.Z) / Tb + 0.5f * G * Tb);
		BallDiag[12]++; bSaveBig = true;
		return true;
	}
	if (Ay > 1.9f && St > 0.55f)
	{
		const float Out = GoalHalf + 0.75f - Ay, Tb = FMath::Max3(Dg / 8.f, Out / 12.f, 0.1f);
		Ball.Vel = FVector(Sg * Dg / Tb, Sd * Out / Tb, 1.2f);
		BallDiag[13]++; bSaveBig = St > 0.85f;
		return true;
	}
	return false;
}

// test only, -pfposeaudit: a man whose way to go jumps by more than 60 degrees and back, or stops and goes again, within 0.25 s (PFSTEER lines)
void FPFMatch::SteerAudit(const FPFPlayer& Pl, FVector2D Wish, float Dt)
{
	struct FS { float T = 0.f, JumpT = -9.f, StopT = -9.f, A = 0.f, A0 = 0.f; bool bOn = false; };
	static FS Ss[64]; static TMap<FString, int32> Cn; static float Sum = 0.f, Next = 20.f; static int32 Shown = 0;
	if (Pl.Index < 0 || Pl.Index >= 64) return;
	FS& S = Ss[Pl.Index]; S.T += Dt; Sum += Dt;
	const bool bOn = Wish.SizeSquared() > 0.02f; const float A = bOn ? FMath::RadiansToDegrees(FMath::Atan2(Wish.Y, Wish.X)) : S.A;
	static const TCHAR* PhN[] = { TEXT("pre"), TEXT("play"), TEXT("goal"), TEXT("restart"), TEXT("half"), TEXT("full"), TEXT("out") };
	auto Hit = [&](const TCHAR* K)
	{
		const float Db = FVector2D::Distance(Pl.Pos, FVector2D(Ball.Pos.X, Ball.Pos.Y));
		const FString W = FString::Printf(TEXT("%s%s %s %s %s"), K, Pl.bKeeper ? TEXT(" K") : Pl.Index == Human ? TEXT(" pad") : TEXT(""), PhN[FMath::Min(6, int32(Phase))], Ball.Owner < 0 ? TEXT("loose") : Ball.Owner == Pl.Index ? TEXT("on ball") : P[Ball.Owner].bKeeper ? TEXT("keeper has it") : P[Ball.Owner].Team == Pl.Team ? TEXT("ours") : TEXT("theirs"), Db < 4.f ? TEXT("<4m") : Db < 12.f ? TEXT("<12m") : TEXT("far"));
		Cn.FindOrAdd(W)++;
		static int32 Nth = 0; if (Shown < 400 && ++Nth % 19 < 2) { ++Shown; const int32* Jb = Job24[Pl.Team & 1]; UE_LOG(LogPF, Display, TEXT("PFSTEERX %s | man %d t %.2f from %.0f over %.0f to %.0f wish %.2f v %.1f at %.1f %.1f run %d settled %d kind %d sprint %d | jobs p%d c%d l%d s%d %d q%d target %d boost %.1f"), *W, Pl.Index, S.T, S.A0, S.A, A, Wish.Size(), Pl.Vel.Size(), Pl.Pos.X, Pl.Pos.Y, int32(Pl.AtkRun), Pl.bSettled ? 1 : 0, Ball.LastKind, Pl.bSprint ? 1 : 0, Jb[0], Jb[1], Jb[2], Jb[3], Jb[4], Jb[5], P.IsValidIndex(Ball.LastTouch) ? P[Ball.LastTouch].KickTarget : -9, Pl.BoostT); }
	};
	if (bOn && S.bOn && FMath::Abs(FMath::FindDeltaAngleDegrees(S.A, A)) > 60.f)
	{
		if (S.T - S.JumpT < 0.25f && FMath::Abs(FMath::FindDeltaAngleDegrees(S.A0, A)) < 40.f) Hit(TEXT("zigzag"));
		S.A0 = S.A; S.JumpT = S.T;
	}
	if (S.bOn && !bOn) S.StopT = S.T;
	if (!S.bOn && bOn && S.T - S.StopT < 0.25f && Pl.Vel.SizeSquared() > 0.f) Hit(TEXT("stop-go"));
	if (bOn) S.A = A; S.bOn = bOn;
	if (Sum > Next * 22.f) { Next += 20.f; Cn.ValueSort([](int32 X, int32 Y) { return X > Y; }); int32 i = 0, Tot = 0; for (const auto& KV : Cn) Tot += KV.Value; UE_LOG(LogPF, Display, TEXT("PFSTEER %.0f s of play, %d"), Sum / 22.f, Tot); for (const auto& KV : Cn) if (++i < 30) UE_LOG(LogPF, Display, TEXT("PFSTEER  %5d %s"), KV.Value, *KV.Key); }
}

// test only, -pfposeaudit: every drawn frame of every man is compared with the one before it. Counted: a take shown for less
// than 0.08 s between two others (a flash), a take left and come back to within 0.25 s (a flicker), a drawn direction that
// swings a quarter turn or more in one frame, or goes and comes back, a running cycle that jumps frames or runs backwards,
// and a man who moves further in a frame than anyone can run. PFPOSE lines every 20 s, the worst kinds first.
void FPFMatch::PoseAudit(const FPFPlayer& Pl, FName Pose, uint8 Dir, int32 N)
{
	struct FH { FString Take, Prev, Prev2; int32 Fr = -1, Slot = -1, SlotP = -1; double At = 0, PrevAt = 0, DirAt = 0, Last = 0; FVector2D Pos = FVector2D::ZeroVector; int32 Ph = -1; };
	static FH Hs[64]; static TMap<FString, int32> Cnt; static TMap<FString, FString> Ex; static double ManS = 0, NextLog = 0;
	if (Pl.Index < 0 || Pl.Index >= 64 || Pl.bSentOff) return;
	FH& H = Hs[Pl.Index]; const double Now = AtmosTime, Dt = Now - H.Last; H.Last = Now;
	FString Take, Fn; int32 Fr = -1;
	const FString Ps = Pose.ToString();
	if (Ps.Split(TEXT("_f"), &Take, &Fn, ESearchCase::CaseSensitive, ESearchDir::FromEnd) && Fn.IsNumeric()) Fr = FCString::Atoi(*Fn); else Take = Ps;
	// the family: run_03 -> run
	FString Fam = Take; { int32 U; if (Fam.FindLastChar('_', U) && Fam.Mid(U + 1).IsNumeric()) Fam = Fam.Left(U); }
	static TMap<FString, double> Tm; if (Dt > 0. && Dt < 0.12) Tm.FindOrAdd(Take) += Dt;   // seconds each take is on the screen
	static const TCHAR* PhN[] = { TEXT("pre"), TEXT(""), TEXT("goal"), TEXT("restart"), TEXT("half"), TEXT("full"), TEXT("out") };
	auto Hit = [&](const FString& K0, const FString& E)
	{
		const FString K = (Pl.bKeeper ? TEXT("K ") : TEXT("")) + K0 + (Phase == EPFPhase::Play ? TEXT("") : *FString::Printf(TEXT(" @%s"), PhN[FMath::Min(6, int32(Phase))]));
		int32& C = Cnt.FindOrAdd(K); if (++C <= 1) Ex.Add(K, E);
		if (C <= 6 && (K0.StartsWith(TEXT("flicker")) || K0.StartsWith(TEXT("direction")) || K0.StartsWith(TEXT("swings")))) UE_LOG(LogPF, Display, TEXT("PFPOSEX %s | %s | clock %.3f dt %.3f held %.3f face %.0f vel %.1f at %.0f wish %.2f slot %d<%d<%d stop %.2f go %.2f settled %d human %d own %d ball %.1f"), *K, *E, AtmosTime, Dt, Now - H.At,
			FMath::RadiansToDegrees(FMath::Atan2(Pl.Facing.Y, Pl.Facing.X)), Pl.Vel.Size(), FMath::RadiansToDegrees(FMath::Atan2(Pl.Vel.Y, Pl.Vel.X)), Pl.Wish.Size(), int32(Dir), H.Slot, H.SlotP, Pl.StopT, Pl.GoT, Pl.bSettled ? 1 : 0, Pl.Index == Human ? 1 : 0, Ball.Owner, FVector2D::Distance(Pl.Pos, FVector2D(Ball.Pos.X, Ball.Pos.Y)));
	};
	const bool bFresh = Dt <= 0. || Dt > 0.12 || H.Ph != int32(Phase) || InReplay();
	if (!bFresh)
	{
		ManS += Dt;
		const FString W = FString::Printf(TEXT("man %d at %.2f"), Pl.Index, MatchClock);
		if (Fam != H.Take)
		{
			const double Held = Now - H.At;
			if (Held < 0.08 && !H.Prev.IsEmpty() && H.Prev != Fam) Hit(FString::Printf(TEXT("flash %s > %s > %s"), *H.Prev, *H.Take, *Fam), W);
			if (H.Prev == Fam && Held < 0.25) Hit(FString::Printf(TEXT("flicker %s > %s > %s"), *H.Prev, *H.Take, *Fam), W);
		}
		else if (Fr >= 0 && H.Fr >= 0 && Fr != H.Fr && N > 3 && (Fam == TEXT("run") || Fam == TEXT("sprint") || Fam == TEXT("walk") || Fam.StartsWith(TEXT("jog")) || Fam.StartsWith(TEXT("dribble")) || Fam.StartsWith(TEXT("gk_run")) || Fam.StartsWith(TEXT("gk_walk"))))
		{
			const int32 D = (Fr - H.Fr + N) % N;
			if (D > N / 2 && Pl.bKeeper) {} else if (D > N / 2) Hit(TEXT("backwards ") + Fam, W); else if (D > 2 && Dt < 0.04) Hit(FString::Printf(TEXT("skips frames %s"), *Fam), W);
		}
		if (H.Slot >= 0 && Dir != H.Slot && Dir < 24)
		{
			int32 D = FMath::Abs(int32(Dir) - H.Slot) % 24; D = FMath::Min(D, 24 - D);
			const bool bSame = Fam == H.Take;
			if (D >= 6) Hit(FString::Printf(TEXT("swings %d deg %s > %s"), D * 15, *H.Take, *Fam), W);
			if (H.SlotP == Dir && Now - H.DirAt < 0.2 && bSame) Hit(TEXT("direction to and fro ") + Fam, W);
		}
		const float Mv = FVector2D::Distance(Pl.Pos, H.Pos);
		if (Mv > 14.f * Dt * GameSpeed + 0.25f) Hit(FString::Printf(TEXT("jumps %s > %s"), *H.Take, *Fam), W + FString::Printf(TEXT(" %.2f m"), Mv));
	}
	if (Fam != H.Take || bFresh) { H.Prev2 = H.Prev; H.Prev = bFresh ? FString() : H.Take; H.PrevAt = H.At; H.At = bFresh ? Now - 1. : Now; H.Take = Fam; }
	if (H.Slot != Dir) { H.SlotP = bFresh ? -1 : H.Slot; H.DirAt = Now; H.Slot = Dir; }
	H.Fr = Fr; H.Pos = Pl.Pos; H.Ph = int32(Phase);
	if (Now > NextLog)
	{
		NextLog = Now + 20.; Cnt.ValueSort([](int32 A, int32 B) { return A > B; });
		int32 Tot = 0, i = 0; for (const auto& KV : Cnt) Tot += KV.Value;
		UE_LOG(LogPF, Display, TEXT("PFPOSE %.0f man-seconds, %d marks (%.2f a man-minute)"), ManS, Tot, ManS > 0 ? Tot / ManS * 60. : 0.);
		for (const auto& KV : Cnt) { if (++i > 45) break; UE_LOG(LogPF, Display, TEXT("PFPOSE   %5d  %s  (%s)"), KV.Value, *KV.Key, *Ex[KV.Key]); }
		Tm.ValueSort([](double A, double B) { return A > B; }); FString Ln; for (const auto& KV : Tm) Ln += FString::Printf(TEXT("%s %.1f, "), *KV.Key, KV.Value); UE_LOG(LogPF, Display, TEXT("PFPOSETIME %s"), *Ln);
	}
}

FLinearColor FPFMatch::SideColour(int32 Team) const
{
	auto Lum = [](const FLinearColor& X) { return 0.299f * X.R + 0.587f * X.G + 0.114f * X.B; };
	auto D = [](const FLinearColor& X, const FLinearColor& Y) { return FMath::Abs(X.R - Y.R) + FMath::Abs(X.G - Y.G) + FMath::Abs(X.B - Y.B); };
	// dark shirts lifted: they sit on the radar's dark blue
	auto Lift = [&](FLinearColor C) { const float L = Lum(C); if (L < 0.34f) { const float Mx = FMath::Max3(C.R, C.G, C.B); C = Mx > 0.25f ? C * (0.9f / Mx) + FLinearColor(0.16f, 0.16f, 0.16f, 0.f) : FLinearColor(0.45f, 0.47f, 0.52f); } C.A = 1.f; return C.GetClamped(); };
	const FPFKit &K0 = Setup.Home.Kit, &K1 = Setup.Away.Kit;
	// v0.19.5: worked out in the colours the eye sees (the lift above is done in light, so France's blue came out as pale as a
	// white shirt); team 2 is the ball: white, or orange beside a white side, or a side near it
	static const bool bDots = PF::Ship(TEXT("dots195"));
	if (bDots)
	{
		auto See = [](const FLinearColor& X) { const FColor Q = X.ToFColor(true); return FLinearColor(Q.R / 255.f, Q.G / 255.f, Q.B / 255.f, 1.f); };
		auto Back = [](const FLinearColor& X) { return FLinearColor(FColor(uint8(X.R * 255.f), uint8(X.G * 255.f), uint8(X.B * 255.f))); };
		auto Up = [&](const FLinearColor& X) { FLinearColor Q = See(X); if (Lum(Q) < 0.42f) { const float Mx = FMath::Max3(Q.R, Q.G, Q.B), Mn = FMath::Min3(Q.R, Q.G, Q.B); if (Mx - Mn < 0.12f) Q = FLinearColor(0.56f, 0.58f, 0.64f); else { Q = Q * (1.f / Mx); Q = Q + (FLinearColor::White - Q) * 0.20f; } } Q.A = 1.f; return Q.GetClamped(); };
		const FLinearColor Sa = Up(K0.Shirt); FLinearColor Sb = Up(K1.Shirt); const float Need = 0.75f;
		if (D(Sa, Sb) < Need) { const FLinearColor Alt[5] = { Up(K1.Trim), Up(K1.Shorts), FLinearColor(0.97f, 0.96f, 0.92f), FLinearColor(0.95f, 0.28f, 0.28f), FLinearColor(1.f, 0.82f, 0.24f) }; for (const FLinearColor& X : Alt) if (D(Sa, X) >= Need) { Sb = X; break; } }
		if (Team == 2) { const FLinearColor Bs[3] = { FLinearColor(1.f, 1.f, 1.f), FLinearColor(1.f, 0.55f, 0.1f), FLinearColor(0.3f, 1.f, 0.95f) }; for (const FLinearColor& X : Bs) if (D(X, Sa) >= 0.6f && D(X, Sb) >= 0.6f) return Back(X); return Back(Bs[0]); }
		return Back(Team == 0 ? Sa : Sb);
	}
	if (Team == 2) return FLinearColor::White;
	const FLinearColor A = Lift(K0.Shirt); FLinearColor B = Lift(K1.Shirt);
	if (D(A, B) < 0.6f) { const FLinearColor Alt[3] = { Lift(K1.Trim), Lift(K1.Shorts), Lum(A) > 0.55f ? FLinearColor(0.88f, 0.15f, 0.18f) : FLinearColor(0.96f, 0.95f, 0.9f) }; for (const FLinearColor& X : Alt) if (D(A, X) >= 0.6f) { B = X; break; } }
	return Team == 0 ? A : B;
}
