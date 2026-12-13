// Proper Football v0.21.2 - the keeper on his feet (switch gkstand22, off with -pfnogkstand22).
//
// Owner: "real goalkeeping moves ... moves like a real, traditional goalkeeper". The moves drawn for this camera
// (Tools/wc98/gk_stand22.py, packed by Tools/coupe/gk23_atlas.py) and when each is drawn:
//   gks_set            the drop into his set stance as a shot or a man comes at him, and its small bounce while he waits
//   gks_shufl / r      quick side steps along his line, his chest to the ball (he used to walk sideways)
//   gks_low            down on one knee, the ball scooped off the grass to his chest and up with it
//   gks_chest          the ball taken in his stomach, both arms round it
//   gks_over           up for a high one with both hands, then down with it to his chest
//   gks_tipl / r, gks_punch, gks_parryl / r, gks_spread (a man through on him: as big as he can make himself)
// A save begins before the ball gets there: its run of drawings up to the contact is played against the time the ball
// still needs, so his hands arrive with it; what follows is played from that moment (HoldT, or the clip's own clock).
// Drawing only: what he saves and how is decided where it always was.
#include "PFRun22.h"
#include "PFMatch.h"
#include "PFMoves.h"
#include "PFCore.h"

namespace
{
	bool On22() { static const bool b = PF::Ship(TEXT("gkstand22")); return b; }
	// (made on first use: a name made before the engine has started stops the packaged game at its start)
	struct FNm { const FName Set{ TEXT("gks_set") }, Chest{ TEXT("gks_chest") }, Over{ TEXT("gks_over") }, Low{ TEXT("gks_low") }, Punch{ TEXT("gks_punch") }, Spread{ TEXT("gks_spread") }, TipL{ TEXT("gks_tipl") }, TipR{ TEXT("gks_tipr") }, ParL{ TEXT("gks_parryl") }, ParR{ TEXT("gks_parryr") }, ShL{ TEXT("gks_shufl") }, ShR{ TEXT("gks_shufr") }; };
	const FNm& Nm() { static const FNm N; return N; }
	const float Lead22 = 0.30f, After22 = 0.62f;   // seconds of a save drawn before the ball is there, and after it is in his hands
	bool Standing22(const FPFPlayer& Pl) { return Pl.Act == EPFAct::None || Pl.Act == EPFAct::Clip || (Pl.Act == EPFAct::Dive && Pl.DiveDir.IsNearlyZero()); }
}

// each tick: what is coming at him and when, the stance he is in, and his side steps
void FPFMatch::GkStandTick(FPFPlayer& K, float Ds)
{
	if (!On22() || !K.bKeeper || !Sets.IsValidIndex(K.SpriteSet) || !Sets[K.SpriteSet].Anims.Contains(Nm().Set)) return;
	const bool bMine = Ball.Owner == K.Index && bKeeperHands;
	const FVector2D B2(Ball.Pos.X, Ball.Pos.Y);
	// the ball on its way to him
	float T = 9.f, Z = 0.f, Best = 1e9f; FVector At = Ball.Pos;
	if (Ball.Owner < 0 && Standing22(K) && K.NoTouch <= 0.f && Phase == EPFPhase::Play && InOwnBox(K.Team, K.Pos) && !(Ball.LastTouch == K.Index))
	{
		const int32 Nk = FMath::Min(PathPos.Num(), int32(Lead22 / PathDt) + 3);
		for (int32 k = 0; k < Nk; ++k)
		{
			const float D = FVector2D::Distance(FVector2D(PathPos[k].X, PathPos[k].Y), K.Pos);
			if (D < Best) { Best = D; T = k * PathDt; At = PathPos[k]; }
			if (D < 0.42f) break;
		}
		const bool bShot = Ball.LastKind == int32(EPFKick::Shot) || Ball.LastKind == int32(EPFKick::Volley) || Ball.LastKind == int32(EPFKick::Header);
		const bool bPast = bShot && Ball.bBeatsKeeper && Ball.LastTeam != K.Team;
		if (Best > (bShot ? 0.62f : 0.95f) || At.Z > 2.9f || bPast) T = 9.f;
		Z = At.Z;
	}
	if (T <= Lead22)
	{
		if (K.StTake.IsNone() || K.StT > 0.f)   // picked once for a ball, as it comes into reach
		{
			const float Sx = Proj.DirToScreen(FVector2D(At.X, At.Y) - K.Pos).X; K.bStR = Sx >= 0.f;
			K.StTake = Z < 0.55f ? Nm().Low : Z < 1.5f ? Nm().Chest : Ball.Vel.Size() > 14.f ? (Sx < 0.f ? Nm().TipL : Nm().TipR) : Nm().Over;
		}
		K.StLead = FMath::Min(T, K.StLead > 0.f && K.StT <= 0.f ? K.StLead : 9.f); K.StT = 0.f;
	}
	else if (!bMine) { K.StT += Ds; if (K.StT > 0.35f && K.Act == EPFAct::None) { K.StTake = NAME_None; K.StLead = -1.f; } }
	if (bMine && HoldT > After22 && K.Act == EPFAct::None) { K.StTake = NAME_None; K.StLead = -1.f; }
	if (K.Act == EPFAct::Dive && !K.DiveDir.IsNearlyZero()) { K.StTake = NAME_None; K.StLead = -1.f; }
	// his set stance: the ball near enough to be struck at him, or a shot on its way
	const FVector2D Goal = GoalCentre(K.Team, false);
	const float Spd = K.Vel.Size(), DBall = FVector2D::Distance(B2, Goal);
	const bool bTheirs = Ball.Owner >= 0 ? P[Ball.Owner].Team != K.Team : Ball.LastTeam != K.Team;
	const bool bWant = K.Act == EPFAct::None && !bMine && Phase == EPFPhase::Play && InOwnBox(K.Team, K.Pos) && (K.SetT > 0.f || (DBall < (K.StSet > 0.f ? 30.f : 26.f) && bTheirs)) && Spd < (K.StSet > 0.f ? 2.9f : 2.5f);
	const float Dn = K.SetT > 0.f ? 0.036f : 0.052f;
	// v0.23 headwait23: walking the way he faces he walks (he slid along in his set stance, 3.5 m in 2.7 s after a corner was cleared)
	const bool bWalks = PFRun23::HeadWait() && K.SetT <= 0.f && Spd > (K.StSet > 0.f ? 0.9f : 0.6f) && FVector2D::DotProduct(K.Vel, K.Facing) >= 0.72f * Spd;
	K.StSet = bWant && !bWalks ? FMath::Min(6.f, K.StSet + Ds / Dn) : K.Act == EPFAct::None && !bMine && Spd < 2.9f ? FMath::Max(0.f, K.StSet - Ds / 0.045f) : 0.f;
	K.StBob = K.StSet >= 6.f ? K.StBob + Ds : 0.f;
	// side steps: going across the way he faces (or back to his line), a little behind his speed so one stray step does not start them
	const FVector2D Dir = Spd > 0.05f ? K.Vel / Spd : FVector2D::ZeroVector;
	const bool bSide = K.Act == EPFAct::None && !bMine && K.StSet > 0.f && Spd > (K.ShufT > 0.f ? 0.22f : 0.4f) && FVector2D::DotProduct(Dir, K.Facing) < 0.72f;
	if (bSide)
	{
		const bool bR = Proj.DirToScreen(K.Vel).X >= 0.f;
		if (K.ShufT <= 0.f) { K.ShufPh = 0.f; K.bShufR = bR; } else if (bR != K.bShufR) { K.bShufR = bR; K.ShufPh = 1.f - K.ShufPh; }
		K.ShufT += Ds; K.ShufPh = FMath::Frac(K.ShufPh + FMath::Clamp(Spd / 0.8f, 1.1f, 3.4f) * Ds);
	}
	else if (K.ShufT > 0.f)   // he finishes the step he is on
	{
		const float Was = K.ShufPh; K.ShufPh += 2.6f * Ds;
		if (K.Act != EPFAct::None || bMine || Spd > 2.9f || K.ShufPh >= 1.f || Was < 0.12f) { K.ShufT = 0.f; K.ShufPh = 0.f; }
	}
}

// the drawing for now, or none (then everything is drawn as before)
FName FPFMatch::GkStandPose(const FPFPlayer& K, const FPFSpriteSet& S) const
{
	if (!On22() || !K.bKeeper || !S.Anims.Contains(Nm().Set) || K.Act == EPFAct::Celebrate || !Standing22(K) && K.Clip != FName(TEXT("gk_smother"))) return NAME_None;
	auto F = [&](FName T, float I) { const FPFAnim* A = S.Anims.Find(T); return A ? FPFSpriteSet::AnimFrame(T, FMath::Clamp(int32(I), 0, A->N - 1)) : FName(NAME_None); };
	auto Ev = [&](FName T) { const FPFAnim* A = S.Anims.Find(T); return A ? float(FMath::Max(1, A->Ev)) : 4.f; };
	const bool bMine = Ball.Owner == K.Index && bKeeperHands;
	const FName C = K.Act != EPFAct::None ? K.Clip : FName(NAME_None);
	static const FName CTip(TEXT("gk_tip")), CPar(TEXT("gk_parry")), CPun(TEXT("gk_punch")), CCat(TEXT("gk_catch")), CHi(TEXT("gk_catch_high")), CPick(TEXT("gk_pickup")), CSm(TEXT("gk_smother"));
	const float Len = FMath::Max(0.1f, K.ActLen), U = FMath::Clamp(K.ActT / Len, 0.f, 1.f);
	// after the contact: off the drawing of it, quick at first, then up into his stance
	auto On = [&](FName T, float V) { const float E = Ev(T); return F(T, E + (12.99f - E) * FMath::Clamp(V, 0.f, 1.f)); };
	if (C == CTip || C == CPar)
	{
		const FName T = C == CTip ? (K.bStR ? Nm().TipR : Nm().TipL) : (K.bStR ? Nm().ParR : Nm().ParL);
		const float E = Ev(T), Hold = C == CTip ? 0.2f : 0.12f;   // (the game turns the ball a metre before it is at his hand: at full stretch until it has gone by)
		return K.ActT < 0.05f ? F(T, E - 1.f) : K.ActT < Hold ? F(T, E) : On(T, (K.ActT - Hold) / FMath::Clamp(Len - Hold, 0.1f, 0.5f));   // (back on his guard in half a second, however long the game keeps him from the next ball)
	}
	if (C == CPun) return K.ActT < 0.25f ? F(Nm().Punch, 1.f + (Ev(Nm().Punch) - 1.f) * K.ActT / 0.25f) : On(Nm().Punch, (K.ActT - 0.25f) / FMath::Max(0.1f, Len - 0.25f));
	if (C == CSm)   // down at a man's feet: the ball smothered is drawn as before (PresentPose), the block is the spread
	{
		if (bMine || K.ActT < 0.f) return NAME_None;
		const float E = Ev(Nm().Spread), T = K.ActT;
		return T < 0.16f ? F(Nm().Spread, 1.f + (E - 1.f) * T / 0.16f) : T < Len - 0.24f ? F(Nm().Spread, E + 4.f * (T - 0.16f) / FMath::Max(0.05f, Len - 0.4f)) : F(Nm().Spread, 8.f + 4.99f * (T - Len + 0.24f) / 0.24f);
	}
	const bool bCatch = C == CCat || C == CHi || C == CPick;
	if (bMine && HoldT < After22 && (bCatch || (C.IsNone() && K.Vel.Size() < 0.35f && !K.StTake.IsNone())))
	{
		FName T = K.StTake; if (T == Nm().TipL || T == Nm().TipR || T.IsNone()) T = C == CHi ? Nm().Over : C == CPick ? Nm().Low : T.IsNone() ? Nm().Chest : Nm().Over;
		return On(T, HoldT / After22);
	}
	if (bMine) return bCatch && K.Vel.Size() < 0.35f ? F(K.StTake.IsNone() ? (C == CHi ? Nm().Over : C == CPick ? Nm().Low : Nm().Chest) : K.StTake == Nm().TipL || K.StTake == Nm().TipR ? Nm().Over : K.StTake, 12.f) : FName(NAME_None);
	// on its way to him
	if (!K.StTake.IsNone() && K.StT < 0.12f && K.StLead >= 0.f && (C.IsNone() || bCatch))
	{
		const float E = Ev(K.StTake); return F(K.StTake, FMath::Max(1.f, E * (1.f - K.StLead / Lead22)));
	}
	if (bCatch && Ball.Owner != K.Index) return F(C == CHi ? Nm().Over : C == CPick ? Nm().Low : Nm().Chest, K.StTake.IsNone() ? FMath::Min(Ev(Nm().Chest), K.ActT / 0.05f) : Ev(Nm().Chest) + 8.f * U);
	if (!C.IsNone() || K.Act != EPFAct::None) return NAME_None;
	if (K.ShufT > 0.f) return F(K.bShufR ? Nm().ShR : Nm().ShL, K.ShufPh * 12.f);
	if (K.StSet > 0.2f)
	{
		if (K.StSet < 6.f) return F(Nm().Set, K.StSet);
		const float B = FMath::Fmod(K.StBob, K.SetT > 0.f ? 0.5f : 2.2f);   // still, with two light bounces now and then; on his toes as it is struck
		return F(Nm().Set, B < 0.5f ? 6.f + B / 0.5f * 6.f : 12.f);
	}
	return NAME_None;
}
