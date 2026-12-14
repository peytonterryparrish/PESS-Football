// Proper Football v0.23.1 - shots go where the stick points (switch aim24, -pfnoaim24: as v0.23.0).
//
// Owner (2026-12-13): near post, far post and the places between must go where the stick points, for ordinary, first-time, volley and
// headed shots.
//
// What was wrong: the stick only chose one of three spots; a shot the keeper was going to save was bent in toward him, so an aim at a
// post came out in the middle; and holding the stick on after the strike bent the ball further (the aftertouch), often wide.
// Now:
//   AimY24        the stick's angle is a place on the goal line: straight at goal the middle (just off the keeper), then further across the
//                 more it points up or down the screen, the post from 43 degrees on. Let go: the far post
//   BeatChance24  the keeper is judged where he stands as it is struck: how far across he has to go to it, how far he can get in the time.
//                 Out of his reach is out of his reach; in his reach it is the two men's ratings, the strike and the stretch. The ball is
//                 never moved to him
//   the aftertouch (HumanControl) only counts a stick that has moved since the strike
#include "PFMatch.h"
#include "PFCore.h"
#include "PFMoves.h"
#include "Misc/CommandLine.h"

namespace PFAim24N
{
	constexpr float GoalHalf = 3.66f;   // as PFMatch.cpp
	float Tune(const TCHAR* K, float D) { float V = D; FParse::Value(FCommandLine::Get(), K, V); return V; }
}

bool FPFMatch::Aim24() { static const bool b = PF::Ship(TEXT("aim24")); return b; }

// where across the goal line the stick points (metres from the middle of the goal, + up the screen). Inset: how far inside the post
float FPFMatch::AimY24(const FPFPlayer& H, FVector2D RawDir, float Inset, int32& OutZone, float& OutSide) const
{
	using PFAim24N::GoalHalf;
	const FVector2D Goal = GoalCentre(H.Team, true);
	float KY = 0.f, KX = 0.f; bool bK = false; for (const FPFPlayer& K : P) if (K.bKeeper && K.Team != H.Team && !K.bSentOff) { KY = K.Pos.Y; KX = K.Pos.X; bK = true; }
	// where the keeper stands as the ball sees the goal line
	const float Bx = Ball.Pos.X, By = Ball.Pos.Y, Dk = FMath::Abs(KX - Bx), Dg = FMath::Abs((float)Goal.X - Bx);
	const float KL = bK && Dk > 0.8f && Dk < Dg + 0.5f ? FMath::Clamp(By + (KY - By) * Dg / Dk, -GoalHalf, GoalHalf) : 0.f;
	if (RawDir.IsZero())
	{
		OutZone = 2; OutSide = FMath::Abs((float)(H.Pos.Y - Goal.Y)) > 1.5f ? -FMath::Sign(float(H.Pos.Y - Goal.Y)) : (KL > 0.f ? -1.f : 1.f);
		return OutSide * (GoalHalf - Inset);
	}
	const float L = float(RawDir.Y / FMath::Max(0.001, RawDir.Size()));
	constexpr float L0 = 0.14f, L1 = 0.68f;
	if (FMath::Abs(L) < L0) { OutZone = 0; OutSide = KL >= 0.f ? -1.f : 1.f; return FMath::Abs(KL) < 1.1f ? OutSide * 0.75f : 0.f; }
	OutSide = FMath::Sign(L); const float F = FMath::Clamp((FMath::Abs(L) - L0) / (L1 - L0), 0.f, 1.f);
	OutZone = F > 0.25f ? (L > 0.f ? 1 : -1) : 0;
	return OutSide * FMath::Lerp(0.8f, GoalHalf - Inset, F);
}

// the chance a shot on target goes past the keeper: struck at From along Dir at Spd m/s, about Z high. Sq the finisher, Q the strike
float FPFMatch::BeatChance24(const FPFPlayer& Sh, const FPFPlayer& K, FVector2D From, FVector2D Dir, float Spd, float Z, float Sq, float Q, float Extra, float* OutOff, float* OutRoom) const
{
	using PFAim24N::Tune;
	const float Dk = float(K.Pos.X - From.X);
	if (OutOff) *OutOff = 99.f;
	if (OutRoom) *OutRoom = 0.f;
	if (FMath::Abs(Dir.X) < 0.05 || Dk * Dir.X <= 0.12) return 1.f;   // the ball is past him already
	const float T = FMath::Abs(Dk) / FMath::Max(1.f, float(FMath::Abs(Dir.X)) * Spd * 0.94f), Yk = float(From.Y + Dir.Y * Dk / Dir.X), Off = FMath::Abs(Yk - float(K.Pos.Y));
	const float Kq = KeeperQ(Sh.Team), Mv = FMath::Clamp(float(K.Vel.Size()) / 4.f, 0.f, 1.f);
	static const float Body = Tune(TEXT("pfaimbody="), 1.02f), Gain = Tune(TEXT("pfaimgain="), 3.4f), Mid = Tune(TEXT("pfaimmid="), 0.97f), RateW = Tune(TEXT("pfaimrate="), 1.0f), Div = Tune(TEXT("pfaimdiv="), 0.36f), Far = Tune(TEXT("pfaimfar="), 1.3f);
	float Room = FMath::Lerp(Body + 0.28f * Kq, K.A.KeeperReach * 0.98f, FMath::Clamp((T - 0.5f * K.A.KeeperReact - 0.1f * Mv) / Div, 0.f, 1.f)) + FMath::Max(0.f, T - 0.55f) * 3.f;
	Room += KeeperSpread25(K, FMath::Abs(Dk));   // v0.25 gkangle25: close to the man he makes himself big
	if (K.Act == EPFAct::Dive) Room = K.Clip == TEXT("gk_smother") ? (K.ActT < 0.5f ? 0.9f : 0.6f) : 0.6f + (K.bRestAdded ? 0.28f * Reb25K() : 0.f);   // he is on the ground (v0.25 gkreb25: after his own parry he gets a hand or a leg out)
	if (OutOff) *OutOff = Off;
	if (OutRoom) *OutRoom = Room;
	static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("pfaimlog"));
	if (bLog) UE_LOG(LogPF, Display, TEXT("PFAIM24 %d v %d: keeper %.1f m away, T %.2f, across %.2f, room %.2f, speed %.1f act %d, q %.2f, sq %.2f kq %.2f, ball %.1f %.1f keeper %.1f %.1f"), Sh.Setup.Stats.Shooting, K.Setup.Stats.Keeping, FMath::Abs(Dk), T, Off, Room, K.Vel.Size(), int32(K.Act), Q, Sq, Kq, From.X, From.Y, K.Pos.X, K.Pos.Y);
	if (Off > Room + 0.75f) return 1.f;
	const float Pf = FMath::Clamp((Off - 0.3f) / FMath::Max(0.5f, Room - 0.3f), 0.f, 1.45f);   // just beyond his reach he may still get a foot or a fingertip to it
	float L = Gain * (Pf - Mid) + RateW * (Sq - Kq) + 1.4f * (Q - 0.6f) + 0.9f * Mv + (K.Act == EPFAct::Clip ? 0.4f : 0.f) + (Z > 1.6f && Off > 1.2f ? 0.35f : 0.f) + Extra;
	L -= Far * FMath::Clamp((T - 0.22f) / 0.3f, 0.f, 2.f);                    // from far out he sees it all the way
	return FMath::Clamp(1.f / (1.f + FMath::Exp(-L)), 0.02f, 0.93f);
}
