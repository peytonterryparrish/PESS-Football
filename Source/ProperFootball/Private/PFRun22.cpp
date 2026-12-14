// v0.21.3: the new strides, strikes and the steps between standing and running, drawn by Tools/wc98/run22.py and shot22.py and
// packed into the outfield sheet player_run22 (Tools/coupe/run22_atlas.py).
//   run22     (-pfnorun22)     walk, jog, run, sprint and dribble with 24 drawings a cycle and no stop in the stride
//   shot22    (-pfnoshot22)    a shot is the power, the placed or the quick first-time strike, in all eight facings; he keeps running while
//                              the bar fills (he used to glide with one leg cocked) and runs on out of the follow-through in step
//   stopgo22  (-pfnostopgo22)  he pushes off into a run and digs his heels in to stop
//   head22    (-pfnohead22)    v0.21.5: the header in all eight facings: a step, knees, up with his back arched, the forehead through it,
//                              down into his stride; he goes up as the ball comes (the pad's side only with a button down)
//   pass22    (-pfnopass22)    v0.21.4: the side-foot pass, the long ball, the volley and the first touch drawn the same way
#include "PFRun22.h"
#include "PFMatch.h"
#include "PFMoves.h"
#include "PFCore.h"

namespace PFRun22
{
	bool Strides() { static const bool b = PF::Ship(TEXT("run22")); return b; }
	bool Shots() { static const bool b = PF::Ship(TEXT("shot22")); return b; }
	bool StopGo() { static const bool b = PF::Ship(TEXT("stopgo22")); return b; }
	bool Passes() { static const bool b = PF::Ship(TEXT("pass22")); return b; }
	bool Heads() { static const bool b = PF::Ship(TEXT("head22")); return b; }
	bool Any() { return Strides() || Shots() || StopGo() || Passes() || Heads(); }

	FName Cycle(const FPFSpriteSet& S, FName Nm)
	{
		if (!Strides()) return Nm;
		static const TMap<FName, FName> To = { { TEXT("walk"), TEXT("walk22") }, { TEXT("jog"), TEXT("jog22") }, { TEXT("run"), TEXT("run22") }, { TEXT("sprint"), TEXT("sprint22") }, { TEXT("dribble"), TEXT("dribble22") } };
		const FName* T = To.Find(Nm); return T && S.Anims.Contains(*T) ? *T : Nm;
	}

	bool IsStrike(FName Take) { return Take == TEXT("shot22_power") || Take == TEXT("shot22_place") || Take == TEXT("shot22_snap") || Take == TEXT("shot22_pass") || Take == TEXT("shot22_long") || Take == TEXT("shot22_volley") || Take == TEXT("shot22_head"); }

	// T: seconds into the kick (clip time), E: when the ball leaves. Drawing 5 is the strike; 9 he is down on the kicking foot; 12 is his
	// stride again. A man standing still goes from 9 into the last steps of the stop
	constexpr float Hold = 0.04f, Post = 0.045f;
	FName Strike(const FPFSpriteSet& S, FName Take, float T, float E, bool bStand, bool& bDone)
	{
		int32 F; const float Hd = E < 0.02f ? 0.08f : Hold;   // (a volley is struck on arrival: no wind-up, the strike a little longer)
		if (T < E && Take == TEXT("shot22_head")) F = 4;   // (he has gone up already: RiseT; his back is arched, then the forehead goes through it)
		else if (T < E) F = FMath::Clamp(int32((E < 0.1f ? 2.f : 0.f) + T / E * (E < 0.1f ? 3.f : 5.f)), 0, 4);
		else if (T - E < Hd) F = 5;
		else F = 6 + int32((T - E - Hd) / Post);
		if (bStand && F > 9 && S.Anims.Contains(TEXT("stop22")))
		{
			const int32 G = F - 6;   // 10 -> 4, the right foot flat on the grass and the left coming through
			if (G > 12) { bDone = true; return FPFSpriteSet::AnimFrame(TEXT("stop22"), 12); }
			return FPFSpriteSet::AnimFrame(TEXT("stop22"), G);
		}
		if (F > 12) { bDone = true; F = 12; }
		return FPFSpriteSet::AnimFrame(Take, F);
	}
	// the ball taken on the run or standing: T seconds since it reached him. Drawing 3 is the touch, 7 the first step after it
	FName Trap(const FPFSpriteSet& S, float T, bool bStand)
	{
		if (!Passes() || !S.Anims.Contains(TEXT("shot22_trap"))) return NAME_None;
		const int32 F = 3 + int32(T / (bStand ? 0.07f : 0.045f)); return F > (bStand ? 6 : 12) ? NAME_None : FPFSpriteSet::AnimFrame(TEXT("shot22_trap"), F);
	}
	// standing in open play. He used to hold one of four loops for as long as he stood, and two of them are a held gesture (a hand on the
	// brow, a leg stretched behind him). Near the ball he is on his toes now, the stance the stop ends in, with a breath now and then; far
	// from it he stands easy, and makes the gesture for a moment every quarter of a minute
	FName Stand(const FPFSpriteSet& S, int32 Idx, float Tm, bool bNear)
	{
		if (!StopGo() || !S.Anims.Contains(TEXT("stop22"))) return NAME_None;
		if (bNear) return FPFSpriteSet::AnimFrame(TEXT("stop22"), FMath::Fmod(Tm + Idx * 0.73f, 3.1f) < 2.5f ? 12 : 11);
		static const FName Easy[] = { TEXT("idle_00"), TEXT("idle_01") }, Gest[] = { TEXT("idle_02"), TEXT("idle_03") };
		const float G = FMath::Fmod(Tm + Idx * 5.3f, 16.f); const FName Tk = G < 1.5f ? Gest[Idx & 1] : Easy[(Idx >> 1) & 1];
		const FPFAnim* A = S.Anims.Find(Tk); return A ? FPFSpriteSet::AnimFrame(Tk, int32(Tm / FMath::Max(0.05f, A->Dt)) % A->N) : NAME_None;
	}
	float StrikeLen(float E) { return E + Hold + Post * 7.f; }
}

// per drawn frame (PresentTick, before the pace is chosen): the push-off, the stop, and the stride that carries on from a strike
void FPFMatch::Run22Tick(FPFPlayer& Pl, float Ds)
{
	if (Pl.bKeeper || !PFRun22::Any()) return;
	const float S = Pl.Vel.Size(), Want = Pl.Wish.Size();
	Pl.GoT = FMath::Max(0.f, Pl.GoT - Ds); Pl.StopT = FMath::Max(0.f, Pl.StopT - Ds);
	const bool bFree = Pl.Act == EPFAct::None, bBall = Ball.Owner == Pl.Index;
	if (PFRun22::StopGo())
	{
		// off the mark: standing a moment ago, wanting to run
		if (S < 0.6f) Pl.StillT = FMath::Min(1.f, Pl.StillT + Ds);
		if (bFree && !bBall && Pl.GoT <= 0.f && Pl.StillT > 0.15f && S > 1.0f && Want > 0.55f) { Pl.GoT = PFRun22::GoLen; Pl.StopT = 0.f; Pl.StillT = 0.f; }
		else if (S > 2.f) Pl.StillT = 0.f;
		// pulling up: he was running and wants to stand
		static const bool bSteady = PF::Ship(TEXT("steady24")); Pl.LowT = Want < 0.2f ? Pl.LowT + Ds : 0.f;   // (not for a moment without a way to go)
		if (bFree && !bBall && Pl.StopT <= 0.f && (!bSteady || Pl.LowT > 0.09f) && Pl.TopT > 4.2f && S < Pl.TopT * 0.72f && Want < 0.2f && S > 0.3f) { Pl.StopT = PFRun22::StopLen; Pl.GoT = 0.f; Pl.TopT = 0.f; }
		if (!bFree || bBall) Pl.GoT = Pl.StopT = 0.f;
		if (Want > 0.35f) Pl.StopT = 0.f;
		if (S < 0.6f || Want < 0.2f) Pl.GoT = 0.f;
		if (Pl.GoT > 0.f) Pl.Gait = FMath::FloorToFloat(Pl.Gait) + 0.95f;   // the last drawing of the push-off is this point of the stride
		if (Pl.StopT > 0.f) Pl.PlantT = 0.f;
	}
	Pl.TopT = Pl.StopT > 0.f ? 0.f : FMath::Max(S, Pl.TopT - Ds * 9.f);
	// a strike ends in the stride at .45 (the left foot about to land): the run goes on from there
	const bool bKick = (Pl.Act == EPFAct::Clip || (bFree && !Pl.PresClip.IsNone() && Pl.PresT < PFRun22::StrikeLen(0.12f))) && PFRun22::IsStrike(Pl.KickAnim) && !(Pl.StrikeWait > 0.04f && PFRun23::HeadWait());
	const bool bTrap = PFRun22::Passes() && bFree && bBall && Pl.TouchT > 0.8f - 0.43f && S >= 1.f && S < 5.5f;
	if (bKick || bTrap) Pl.Gait = FMath::FloorToFloat(Pl.Gait) + 0.45f;
	// v0.21.5: up for a header before the ball is there (drawing only). The pad's side goes up only with a button down, like every strike of its own
	if (!PFRun22::Heads()) return;
	Pl.RiseRest = FMath::Max(0.f, Pl.RiseRest - Ds);
	if (Pl.RiseT >= 0.f) { Pl.RiseT += Ds; if (!bFree || bBall || Ball.Owner >= 0 || Pl.RiseT > 0.44f) { if (bFree && PFRun23::HeadWait()) Pl.RiseRest = 0.7f; Pl.RiseT = -1.f; } }   // v0.23: one jump, not one after another
	else if (bFree && !(Pl.Index == Human && (bChestOn || ChestOwn24(Pl))) && Pl.RiseRest <= 0.f && Ball.Owner < 0 && Phase == EPFPhase::Play && Pl.NoTouch <= 0.f && Ball.Pos.Z > 0.9f && Ball.Pos.Z < 5.f && Ball.LastTouch != Pl.Index && FVector2D::DistSquared(Pl.Pos, FVector2D(Ball.Pos.X, Ball.Pos.Y)) < 64.f)
	{
		const bool bAuto = !HandsOff(Pl); float T = 99.f, Z = 0.f; FVector2D At;
		if ((bAuto || (Pl.Index == Human && PadAsks())) && StrikeArrival(Pl, T, Z, At, true) && T <= 0.24f && T > 0.05f && Z > (bAuto ? 1.6f : 1.15f) && Z < 2.6f) Pl.RiseT = 0.24f - T;
	}
}

FName FPFMatch::Run22Pose(const FPFPlayer& Pl, const FPFSpriteSet& S) const
{
	if (!Pl.bKeeper && Pl.RiseT >= 0.f && Pl.Act == EPFAct::None && S.Anims.Contains(TEXT("shot22_head")))
	{
		static const float At[] = { 0.045f, 0.09f, 0.135f, 0.25f, 0.30f, 0.35f, 0.40f }; int32 F = 1; for (float A : At) if (Pl.RiseT > A) ++F;   // knees, take-off, arch, arch, and (nobody met it) down again
		return FPFSpriteSet::AnimFrame(TEXT("shot22_head"), FMath::Min(F, 8));
	}
	if (Pl.bKeeper || !PFRun22::StopGo() || Pl.Act != EPFAct::None) return NAME_None;
	if (Pl.bTkMute) return NAME_None;   // v0.23: he has just pushed off, or pulled up, out of a tackle (PFTackle23)
	const TCHAR* Nm = Pl.StopT > 0.f ? TEXT("stop22") : Pl.GoT > 0.f ? TEXT("go22") : nullptr;
	if (!Nm || !S.Anims.Contains(Nm)) return NAME_None;
	const float U = Pl.StopT > 0.f ? 1.f - Pl.StopT / PFRun22::StopLen : 1.f - Pl.GoT / PFRun22::GoLen;
	const int32 F0 = Pl.StopT > 0.f ? 1 : 2;   // (he is already leaning into it when it starts)
	return FPFSpriteSet::AnimFrame(Nm, FMath::Clamp(F0 + int32(U * (13 - F0)), F0, 12));
}
