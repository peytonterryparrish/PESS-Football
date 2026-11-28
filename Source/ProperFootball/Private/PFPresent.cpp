// Proper Football v0.10 - presentation: how the players look between and around their actions, and the goal show.
//
// Owner (v0.9.9 notes): "after an action ends, they need to rest for half a second or a second, and then have an
// animation getting back up, or a transition animation ... so things don't look extremely choppy"; "the shooting
// animation, I can't even tell if there's a shooting animation"; "celebration cutscenes ... saying GOAL when we score".
// Design: fable_iss_advice_v2 sections 2 (readable kicks), 4 (rests), 5 (keeper with the ball) and 7 (goal show).
//
// Everything here is data-driven so the transition takes the lead is generating slot in by name: a body that has an
// approved animation called in a table below plays it; one that has not falls back to the frames there are today.
#include "PFPresent.h"
#include "PFMatch.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "CanvasItem.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"

namespace PFPresentNS
{
	constexpr float PHalfLen = 52.5f, PHalfWid = 34.f;
	inline FVector2D PV2(const FVector& V) { return FVector2D(V.X, V.Y); }
	inline FVector2D PSafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	inline float PDiveFlight(const FPFPlayer& Pl) { return Pl.Clip.ToString().Contains(TEXT("high")) ? 0.45f : 0.29f; }   // = DiveFlightFor (PFMatch.cpp)

	// ---- kicks (section 2): wind-up frames, the contact frame held, then the rest of the take at its own pace.
	// Pre/PreT: the wind-up, seconds each (clip time); they must add up to the clip's event time in PFClips (the ball
	// leaves on contact; checked once at start-up). Hold: the contact frame (the take's Ev). PostDt: each later frame.
	// The follow-through keeps drawing after the clip's lock ends (FPFPlayer::PresClip) while he stands or jogs.
	// v0.10.1 (fable_sprite_diagnosis P3): Pre frames are offsets from the take's contact frame Ev (per drawn direction,
	// FPFSpriteSet::EvFor), so the frames before the ball leaves are the back swing and the ball leaves on the strike; never
	// below Ev-3 (the standing lead-in of the takes is skipped). Atlases without per-direction contact frames (the v0.10.0
	// copy, -pfbodyab) keep the v0.10.0 table with absolute frames (bAbs), so the A/B's B side plays as it did.
	struct FKickMap { const TCHAR* Clip; const TCHAR* Action; int32 NPre; int32 Pre[4]; float PreT[4]; float Hold; float PostDt; bool bAbs; };
	static const FKickMap Kicks[] = {
		{ TEXT("pass"),   TEXT("pass"),   2, { -2, -1 },     { 0.03f, 0.03f },        0.07f, 0.07f, false },   // back swing 0.06 s, strike held 0.07
		{ TEXT("shot"),   TEXT("shot"),   3, { -3, -2, -1 }, { 0.04f, 0.04f, 0.04f }, 0.08f, 0.07f, false },   // back swing 0.12 s (the charge held Ev-3)
		{ TEXT("lob"),    TEXT("shot"),   2, { -2, -1 },     { 0.03f, 0.03f },        0.07f, 0.08f, false },
		{ TEXT("volley"), TEXT("volley"), 0, { 0 },          { 0.f },                 0.08f, 0.08f, false },   // struck on arrival (no time for a wind-up)
		{ TEXT("header"), TEXT("header"), 3, { -3, -2, -1 }, { 0.03f, 0.03f, 0.04f }, 0.10f, 0.07f, false },
	};
	static const FKickMap OldKicks[] = {   // v0.10.0, for legacy atlases
		{ TEXT("pass"),   TEXT("pass"),   2, { 3, 4 },    { 0.03f, 0.03f },        0.07f, 0.07f, true },
		{ TEXT("shot"),   TEXT("shot"),   2, { 3, 4 },    { 0.06f, 0.06f },        0.08f, 0.07f, true },
		{ TEXT("lob"),    TEXT("shot"),   2, { 3, 4 },    { 0.03f, 0.03f },        0.07f, 0.08f, true },
		{ TEXT("volley"), TEXT("volley"), 0, { 0 },       { 0.f },                 0.08f, 0.08f, true },
		{ TEXT("header"), TEXT("header"), 3, { 1, 2, 3 }, { 0.03f, 0.03f, 0.04f }, 0.10f, 0.07f, true },
	};
	const FKickMap* FindKick(FName Clip, bool bLegacy = false)
	{
		for (const FKickMap& K : (bLegacy ? OldKicks : Kicks)) if (Clip == FName(K.Clip)) return &K;
		return nullptr;
	}
	constexpr int32 KickMaxOff = 60;        // a kick drawn more than this many degrees off its facing uses the 8-direction poses
	constexpr float FollowAnySpeed = 0.15f; // the follow-through draws at any speed this long after the lock ends

	int32 KickFrame(const FKickMap& K, const FPFAnim& A, int32 EvIn, float T, bool& bDone)
	{
		const int32 Ev = EvIn >= 0 ? FMath::Min(EvIn, A.N - 1) : A.Ev >= 0 ? FMath::Min(A.Ev, A.N - 1) : A.N / 2;
		float Acc = 0.f;
		for (int32 i = 0; i < K.NPre; ++i)
		{
			Acc += K.PreT[i];
			if (T < Acc) return K.bAbs ? FMath::Clamp(K.Pre[i], 0, Ev) : FMath::Clamp(Ev + K.Pre[i], FMath::Max(0, Ev - 3), Ev);
		}
		const float U = T - Acc;
		if (U < K.Hold) return Ev;
		const int32 F = Ev + 1 + int32((U - K.Hold) / FMath::Max(0.03f, K.PostDt));
		if (F >= A.N) { bDone = true; return A.N - 1; }
		return F;
	}

	// ---- going to ground and getting up (section 4). Start..Land plays over the flight; Land..GetUp-1 is the time down
	// (the rest); GetUp..N-1 is the get-up; then a settle pose. Frame numbers are per approved take.
	struct FGround { const TCHAR* Anim; int32 Start, Land, GetUp; };
	static const FGround Grounds[] = {
		{ TEXT("gk_dive_low"), 1, 8, 12 }, { TEXT("gk_dive_high_00"), 3, 10, 13 }, { TEXT("gk_dive_high_07"), 3, 9, 13 },
		{ TEXT("gk_dive_high_08"), 2, 10, 13 }, { TEXT("gk_dive_high_12"), 2, 10, 13 }, { TEXT("fall"), 0, 4, 8 } };
	const FGround* FindGround(FName Anim) { for (const FGround& G : Grounds) if (Anim == FName(G.Anim)) return &G; return nullptr; }
	// the rests: seconds down, getting up (the take's last frames), and settling (a stand pose) - Fable's table, owner "about 1 s"
	struct FRest { float Lie, GetUp, Stand; };
	static const FRest DiveMissed = { 0.70f, 0.40f, 0.15f }, DiveParried = { 0.35f, 0.25f, 0.15f }, DiveHeld = { 0.60f, 0.25f, 0.20f }, FallRest = { 0.80f, 0.40f, 0.10f };
	static constexpr float FallFlight = 0.25f;
	static constexpr float TurnLen = 0.45f;   // v0.10.2: the approved turn-back take, played over this long
	static constexpr float SlideRestAt = 0.44f, SlideRest = 0.25f;   // a missed slide lies flat this much longer (clip time)

	// ---- transitions between locomotion and actions: a dedicated approved take first (when the lead's round lands), else
	// the still that exists today
	struct FTrans { const TCHAR* When; const TCHAR* Anims[2]; const TCHAR* Still; float T; };
	static const FTrans Trans[] = {
		{ TEXT("stop"),  { TEXT("stop"), TEXT("trans_stop") }, TEXT("turn_plant"), 0.50f },   // a fast run brakes to a stand (v0.10.2: the approved stop takes over 0.5 s)
		{ TEXT("carry"), { TEXT("gk_hold_walk"), TEXT("gk_carry") }, TEXT("gk_hold_ball"), 0.f },   // a keeper walking with the ball (v0.10.2: approved)
	};
	const FTrans& FindTrans(const TCHAR* When) { for (const FTrans& T : Trans) if (FCString::Strcmp(T.When, When) == 0) return T; return Trans[0]; }

	int32 Spread(int32 F0, int32 F1, float U) { return F1 <= F0 ? F0 : FMath::Clamp(F0 + int32(FMath::Clamp(U, 0.f, 0.999f) * (F1 - F0 + 1)), F0, F1); }

	void CheckTables()
	{
		static bool bDone = false;
		if (bDone) return;
		bDone = true;
		for (const FKickMap& K : Kicks)
		{
			const FPFClip& C = PFClips::Get(K.Clip);
			float Ev = 0.f; for (int32 i = 0; i < C.EventIndex && i < C.Times.Num(); ++i) Ev += C.Times[i];
			float Pre = 0.f; for (int32 i = 0; i < K.NPre; ++i) Pre += K.PreT[i];
			if (FMath::Abs(Ev - Pre) > 0.005f) UE_LOG(LogPF, Warning, TEXT("PF present: the %s wind-up (%.3f s) does not meet the clip's contact (%.3f s)"), K.Clip, Pre, Ev);
		}
	}
}
using namespace PFPresentNS;

// ------------------------------------------------------------------------------------------------ poses
FName FPFMatch::PresentPose(const FPFPlayer& Pl, const FPFSpriteSet& S, bool& bHandled) const
{
	bHandled = false;
	CheckTables();
	const float Spd = Pl.Vel.Size();
	auto Frame = [&](FName Anim, int32 I) { bHandled = true; return FPFSpriteSet::AnimFrame(Anim, I); };
	// the goal show: run off, then the approved celebration takes (each man his own); the beaten side's heads go down
	if (Pl.Act == EPFAct::Celebrate)
	{
		if (Pl.Clip == TEXT("celeb_run") || (Pl.Clip == TEXT("celeb_wait") && Spd > 0.5f))
			if (const FPFAnim* A = S.Anims.Find(Spd > 6.5f && S.Anims.Contains(TEXT("sprint")) ? TEXT("sprint") : TEXT("run")))
				return Frame(Spd > 6.5f && S.Anims.Contains(TEXT("sprint")) ? FName(TEXT("sprint")) : FName(TEXT("run")), FMath::Min(A->N - 1, int32(FMath::Frac(Pl.Gait) * A->N)));
		if (Pl.Clip == TEXT("celeb_wait"))
			if (const FPFAnim* A = S.Anims.Find(TEXT("idle"))) return Frame(TEXT("idle"), int32(FMath::Max(0.f, Pl.ActT + 2.f) / FMath::Max(0.05f, A->Dt)) % A->N);
		if (Pl.Clip == TEXT("celebrate"))
		{
			FName Take;
			if (const FPFAnim* A = S.FindAnim(TEXT("celebrate"), Pl.Index + GoalCeleb, &Take))
			{
				// once through, then the last third again and again (the arms stay up; no drop back to a stand mid-party)
				const int32 I = int32(FMath::Max(0.f, Pl.ActT) / FMath::Max(0.05f, A->Dt));
				const int32 Loop0 = A->N * 2 / 3;
				return Frame(Take, I < A->N ? I : Loop0 + (I - A->N) % FMath::Max(1, A->N - Loop0));
			}
		}
		return NAME_None;
	}
	// kicks: wind-up, contact held, follow-through at the take's pace
	const int32 Slot = WantSlot(Pl, S);
	if (Pl.Act == EPFAct::Clip)
		if (const FKickMap* K = FindKick(Pl.Clip, S.bLegacy))
		{
			FName Take;
			const FPFAnim* A = nullptr;
			if (!Pl.KickAnim.IsNone() && Pl.KickAnim != TEXT("-")) { A = S.FindAnim(Pl.KickAnim, Pl.Index, &Take); if (A && S.DirOff(Take, Slot) > KickMaxOff) A = nullptr; }
			if (!A) A = S.FindAnim(K->Action, Pl.Index, &Take);
			if (A)
				if (S.DirOff(Take, Slot) <= KickMaxOff)   // else PoseFor draws the clip's 8-direction poses
				{
					bool bDone = false;
					return Frame(Take, KickFrame(*K, *A, S.EvFor(Take, Slot), Pl.ActT * Pl.A.AnimRate, bDone));
				}
		}
	// a keeper's dive and an outfielder's fall: flight, down, get-up, settle
	if ((Pl.Act == EPFAct::Dive && !Pl.DiveDir.IsNearlyZero()) || Pl.Act == EPFAct::Fall)
	{
		const bool bDive = Pl.Act == EPFAct::Dive;
		static const TMap<FName, FName> GroundAnim = { { TEXT("gk_dive_low_R"), TEXT("gk_dive_low") }, { TEXT("gk_dive_low_L"), TEXT("gk_dive_low") },
			{ TEXT("gk_dive_high_R"), TEXT("gk_dive_high") }, { TEXT("gk_dive_high_L"), TEXT("gk_dive_high") }, { TEXT("fall"), TEXT("fall") } };
		if (const FName* AN = GroundAnim.Find(Pl.Clip))
		{
			const int32 Seed = bDive ? int32(FMath::Abs(Pl.DiveDir.X * 977.f + Pl.DiveDir.Y * 613.f)) + Pl.Index : Pl.Index;   // = PoseFor's take
			FName Take;
			const FPFAnim* A = S.FindAnim(*AN, Seed, &Take);
			const FGround* G = A ? FindGround(Take) : nullptr;
			if (A && G)
			{
				const bool bHeld = bDive && Ball.Owner == Pl.Index && bKeeperHands;
				const FRest& R = !bDive ? FallRest : bHeld ? DiveHeld : Pl.bRestAdded ? DiveParried : DiveMissed;
				const float T = Pl.ActT, Len = Pl.ActLen, Fl = bDive ? PDiveFlight(Pl) : FallFlight;
				const float GetUp0 = Len - R.GetUp - R.Stand, Stand0 = Len - R.Stand;
				if (T < Fl) return Frame(Take, Spread(G->Start, G->Land, T / Fl));
				if (T < GetUp0) return Frame(Take, Spread(G->Land, G->GetUp - 1, (T - Fl) / FMath::Max(0.05f, GetUp0 - Fl)));
				if (T < Stand0)
				{
					// v0.10.2: a keeper who missed it gets up with one of the owner's get-up takes (drawn front-on like the dive)
					FName GT;
					if (bDive && !bHeld && !Pl.bRestAdded) if (const FPFAnim* GA = S.FindAnim(TEXT("gk_getup"), Pl.Index, &GT))
						return Frame(GT, Spread(0, GA->N - 1, (T - GetUp0) / FMath::Max(0.05f, R.GetUp)));
					return Frame(Take, Spread(G->GetUp, A->N - 1, (T - GetUp0) / FMath::Max(0.05f, R.GetUp)));
				}
				// settle: a keeper with the ball hugs it (the catch take's last frame), else his ready stance; a fallen man stands
				if (bHeld) if (const FPFAnim* C = S.Anims.Find(TEXT("gk_catch"))) return Frame(TEXT("gk_catch"), C->N - 1);
				if (bDive && S.Anims.Contains(TEXT("gk_ready"))) return Frame(TEXT("gk_ready"), 0);
				if (S.Anims.Contains(TEXT("idle"))) return Frame(TEXT("idle"), 0);
			}
		}
	}
	// a missed slide lies flat a little longer (the clip's time is held at the end of the flat slide)
	if (Pl.Act == EPFAct::Slide && Pl.bRestAdded)
	{
		const FPFClip& C = PFClips::Get(Pl.Clip);
		float Tc = Pl.ActT * Pl.A.AnimRate;
		Tc = Tc < SlideRestAt ? Tc : Tc < SlideRestAt + SlideRest ? SlideRestAt - 0.01f : Tc - SlideRest;
		bHandled = true;
		return C.At(Tc);
	}
	if (Pl.Act != EPFAct::None) return NAME_None;
	// ---- between actions
	// a keeper with the ball in his hands: hugged at the chest the first moments, then the hold; walking, the carry
	if (Pl.bKeeper && Ball.Owner == Pl.Index && bKeeperHands)
	{
		const FTrans& Tr = FindTrans(TEXT("carry"));
		if (Spd > 0.35f)
		{
			for (const TCHAR* An : Tr.Anims) { FName Tk; if (An) if (const FPFAnim* A = S.FindAnim(An, Pl.Index, &Tk)) return Frame(Tk, FMath::Min(A->N - 1, int32(FMath::Frac(Pl.Gait) * A->N))); }
			bHandled = true; return FName(Tr.Still);
		}
		if (HoldT < 0.6f) if (const FPFAnim* C = S.Anims.Find(TEXT("gk_catch"))) return Frame(TEXT("gk_catch"), C->N - 1);
		bHandled = true; return FName(Tr.Still);
	}
	// the pad's pass being held: the leg winds up with the bar (f02 after 0.08 s, f03 after 0.20 s)
	// v0.10.1: Ev-3 then Ev-2 of the direction drawn (the wind-up's first frame is Ev-2, so the release carries on from it)
	if (bPassCharging && ChargeOwner == Pl.Index && Ball.Owner == Pl.Index && Spd < 3.f && PassHoldT >= 0.08f)
		if (const FPFAnim* A = S.Anims.Find(TEXT("pass")))
		{
			if (S.bLegacy) return Frame(TEXT("pass"), FMath::Min(A->N - 1, PassHoldT >= 0.20f ? 3 : 2));
			if (S.DirOff(TEXT("pass"), Slot) <= KickMaxOff)
				return Frame(TEXT("pass"), FMath::Clamp(S.EvFor(TEXT("pass"), Slot) - (PassHoldT >= 0.20f ? 2 : 3), 0, A->N - 1));
		}
	// a kick's follow-through finishing while he stands or jogs; v0.10.1: at any speed for the first 0.15 s after the lock
	// (a passer on the move used to snap to the run cycle before his leg had swung)
	if (!Pl.PresClip.IsNone() && (Spd < 2.5f || (!S.bLegacy && Pl.PresT - Pl.PresT0 < FollowAnySpeed)) && !Pl.bCharging)
		if (const FKickMap* K = FindKick(Pl.PresClip, S.bLegacy))
		{
			FName Take;
			const FPFAnim* A = nullptr;
			if (!Pl.KickAnim.IsNone() && Pl.KickAnim != TEXT("-")) { A = S.FindAnim(Pl.KickAnim, Pl.Index, &Take); if (A && S.DirOff(Take, Slot) > KickMaxOff) A = nullptr; }
			if (!A) A = S.FindAnim(K->Action, Pl.Index, &Take);
			if (A)
				if (S.DirOff(Take, Slot) <= KickMaxOff)
				{
					bool bDone = false;
					const int32 F = KickFrame(*K, *A, S.EvFor(Take, Slot), Pl.PresT, bDone);
					if (!bDone) return Frame(Take, F);
				}
		}
	// v0.10.2: turning back on himself at speed (the approved turn take, drawn from the way he was running: Draw)
	if (Pl.TurnT > 0.f)
	{
		FName Tk;
		if (const FPFAnim* A = S.FindAnim(TEXT("turn"), Pl.Index, &Tk)) return Frame(Tk, Spread(0, A->N - 1, 1.f - Pl.TurnT / TurnLen));
	}
	// v0.10.2: a defender jockeying the man on the ball (side-on, on his toes) when he is close and not running flat out
	if (!Pl.bKeeper && Ball.Owner >= 0 && Ball.Owner != Pl.Index && P[Ball.Owner].Team != Pl.Team && Spd < 4.f && !P[Ball.Owner].bKeeper
		&& FVector2D::Distance(Pl.Pos, P[Ball.Owner].Pos) < 4.5f)
	{
		FName Tk;
		if (const FPFAnim* A = S.FindAnim(TEXT("jockey"), Pl.Index, &Tk)) return Frame(Tk, int32(Pl.PresT / FMath::Max(0.05f, A->Dt)) % A->N);
	}
	// a fast run braking to a stand: the plant
	if (Pl.PlantT > 0.f && Spd < 2.2f)
	{
		const FTrans& Tr = FindTrans(TEXT("stop"));
		for (const TCHAR* An : Tr.Anims)
		{
			FName Tk;
			if (An) if (const FPFAnim* A = S.FindAnim(An, Pl.Index, &Tk)) return Frame(Tk, Spread(0, A->N - 1, 1.f - Pl.PlantT / FMath::Max(0.01f, Tr.T)));
		}
		if (S.Has(Tr.Still)) { bHandled = true; return FName(Tr.Still); }
	}
	return NAME_None;
}

// ------------------------------------------------------------------------------------------------ rests
void FPFMatch::OnActEnd(FPFPlayer& Pl)
{
	// the follow-through keeps drawing from where the clip's lock ended
	if (Pl.Act == EPFAct::Clip) { Pl.PresClip = Pl.Clip; Pl.PresT = Pl.ActT * Pl.A.AnimRate; Pl.PresT0 = Pl.PresT; }
	else Pl.PresClip = NAME_None;
	Pl.bRestAdded = false;
}

void FPFMatch::OnDiveTouch(FPFPlayer& K, bool bHeld)
{
	// held: down on the ball 0.60, kneel 0.25, stand hugging it 0.20; parried: down 0.35, scramble 0.25, up 0.15
	// (missed: the clip's own length, 0.70 down and a 0.55 get-up after the flight)
	const FRest& R = bHeld ? DiveHeld : DiveParried;
	K.ActLen = FMath::Max(K.ActT, PDiveFlight(K)) + R.Lie + R.GetUp + R.Stand;
	K.bRestAdded = !bHeld;
}

// ------------------------------------------------------------------------------------------------ per drawn frame
void FPFMatch::PresentTick(float Dt)
{
	const float Ds = Dt * GameSpeed;
	for (FPFPlayer& Pl : P)
	{
		const float S = Pl.Vel.Size();
		Pl.PresT += Ds * Pl.A.AnimRate;
		Pl.PlantT = FMath::Max(0.f, Pl.PlantT - Ds);
		// v0.10.2: his recent top speed decays (8 m/s each second), so a stop spread over a few frames still reads as a stop
		if (Pl.Act == EPFAct::None && Pl.PrevSpeed > 5.f && S < 1.2f && Ball.Owner != Pl.Index && Pl.PlantT <= 0.f) { Pl.PlantT = FindTrans(TEXT("stop")).T; Pl.PrevSpeed = S; }
		if (Pl.Act != EPFAct::None) Pl.PlantT = 0.f;
		Pl.PrevSpeed = FMath::Max(S, Pl.PrevSpeed - Ds * 8.f);
		// v0.10.2: a turn back on himself at pace (his facing swung past 120 degrees from where he was heading ~0.3 s ago)
		Pl.TurnT = FMath::Max(0.f, Pl.TurnT - Ds);
		if (Pl.Act != EPFAct::None || Ball.Owner == Pl.Index) Pl.TurnT = 0.f;
		else if (Pl.TurnT <= 0.f && S > 3.f && FVector2D::DotProduct(Pl.Facing, Pl.TurnRef) < -0.5f && Sets.IsValidIndex(Pl.SpriteSet)
			&& !bOldAnims && Sets[Pl.SpriteSet].FindAnim(TEXT("turn"), 0, nullptr))
		{ Pl.TurnT = TurnLen; Pl.TurnFrom = Pl.TurnRef; ++TurnCount; }
		Pl.TurnRef = PSafeN(FMath::Lerp(Pl.TurnRef, Pl.Facing, 1.f - FMath::Exp(-Ds / 0.3f)), Pl.Facing);
		// v0.10.1 (P8): which locomotion take is drawn, with hysteresis so a man hovering at a threshold does not flip
		// between two takes every frame: walk/run at 2.2 m/s and dribble/run at 5.5 m/s +-0.3; sprint in at 0.90 of top
		// speed (sprint held), out at 0.80, and a sprint/run switch only after 0.25 s in the take
		{
			const uint8 B = Pl.LocoBand; const float Top = Pl.A.MaxSpeed;
			const bool bOwn = Ball.Owner == Pl.Index;
			uint8 NB;
			if (B == 0 ? S < 2.5f : S < 1.9f) NB = 0;
			else if (bOwn && (B == 3 ? S < 5.8f : S < 5.2f)) NB = 3;
			else NB = (!Pl.bKeeper && Pl.bSprint && S > Top * (B == 2 ? 0.80f : 0.90f)) ? 2 : 1;
			if (B != 255 && NB != B && ((B == 1 && NB == 2) || (B == 2 && NB == 1)) && Pl.BandT < 0.25f) NB = B;
			if (NB != B) { Pl.LocoBand = NB; Pl.BandT = 0.f; }
			else Pl.BandT += Ds;
		}
	}
	if (Phase != EPFPhase::Goal) { GoalT = -1.f; ReplayIdx = -1; FadeA = FMath::Max(0.f, FadeA - Dt * 4.f); }
	// test hook: -pfkeeperdrill=S every S seconds of open play a shot from the edge of the box at a corner of the home goal
	// (dives, catches, parries and goals on demand for -pfpresshots captures)
	{
		static float Every = -1.f, Acc = 0.f; static int32 N = 0;
		if (Every < 0.f) { Every = 0.f; FParse::Value(FCommandLine::Get(), TEXT("pfkeeperdrill="), Every); }
		if (Every > 0.f && Phase == EPFPhase::Play)
		{
			Acc += Ds;
			bool bBusy = false; for (const FPFPlayer& K : P) if (K.bKeeper && K.Act != EPFAct::None) bBusy = true;
			if (Acc > Every && !bBusy && !KeeperHolding())
			{
				Acc = 0.f; ++N;
				int32 Shooter = -1; for (const FPFPlayer& Q : P) if (Q.Team == 1 && !Q.bKeeper && !Q.bSentOff) { Shooter = Q.Index; break; }
				const float Gx = GoalCentre(0, false).X, In = Gx < 0.f ? 1.f : -1.f, Sy = (N % 2 ? 1.f : -1.f) * (8.f + (N % 3) * 3.f);
				const FVector From(Gx + 17.f * In, Sy, 0.25f);
				const FVector To(Gx, (N % 2 ? -1.f : 1.f) * (1.6f + (N % 4) * 0.55f), (N % 3 == 0) ? 1.9f : 0.4f);
				const float Spd = 17.f + (N % 3) * 3.f, Tt = FVector::Dist(From, To) / Spd;
				FVector V = (To - From) / Tt; V.Z = (To.Z - From.Z) / Tt + 0.5f * 13.f * Tt;
				if (P.IsValidIndex(Shooter)) { P[Shooter].Pos = FVector2D(From.X + 0.6f * In, From.Y); P[Shooter].Vel = FVector2D::ZeroVector; }
				Ball.Owner = -1; Ball.Pos = From; Ball.Vel = V; Ball.LastKind = int32(EPFKick::Shot); Ball.LastTeam = 1; Ball.LastTouch = Shooter; Ball.bBeatsKeeper = N % 2 == 0; Ball.Guide = -1;   // every other one beats him (a missed dive, a goal)
				CamCenter = Proj.ToAtlas(FVector(Gx + 8.f * In, 0.f, 0.f));
			}
		}
	}
	// test hook: -pfpresshots=N captures N keeper dives (a frame every 0.1 s from take-off to standing, then two of him
	// walking / holding) and N goal shows (letters, score, run, celebration, replay) as ps_dive_* / ps_goal_* png
	{
		static int32 Want = -1, ND = 0, NG = 0, DiveK = -1, Fr = 0; static float FrT = 0.f, GoalShotT = -1.f;
		if (Want < 0) { Want = 0; FParse::Value(FCommandLine::Get(), TEXT("pfpresshots="), Want); }
		if (Want > 0)
		{
			FrT -= Dt;
			if (DiveK < 0 && ND < Want && Phase == EPFPhase::Play)
				for (const FPFPlayer& K : P) if (K.bKeeper && K.Act == EPFAct::Dive && !K.DiveDir.IsNearlyZero() && K.ActT < 0.1f) { DiveK = K.Index; Fr = 0; FrT = 0.f; break; }
			if (DiveK >= 0 && FrT <= 0.f)
			{
				const FPFPlayer& K = P[DiveK];
				FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ps_dive_%02d_%02d_%s.png"), ND, Fr, (Ball.Owner == DiveK && bKeeperHands) ? TEXT("held") : TEXT("free")), false, false);
				++Fr; FrT = K.Act == EPFAct::Dive ? 0.1f : 0.35f;
				if (K.Act != EPFAct::Dive && (Fr > 24 || !(Ball.Owner == DiveK && bKeeperHands) || K.Act == EPFAct::Clip)) { DiveK = -1; ++ND; }
				if (Fr > 40) { DiveK = -1; ++ND; }
			}
			// kicks: a burst every 0.04 s from the first frame of a pass or shot clip (ps_kick_<n>_<k>_<clip>)
			{
				static int32 NK = 0, KK = -1, KF = 0; static float KT = 0.f; static FName KC;
				KT -= Dt;
				if (KK < 0 && NK < Want * 2 && Phase == EPFPhase::Play && DiveK < 0)
					for (const FPFPlayer& Q : P)
						if (Q.Act == EPFAct::Clip && Q.ActT < 0.03f && (Q.Clip == TEXT("shot") || Q.Clip == TEXT("pass")) && (NK % 2 == 0) == (Q.Clip == TEXT("shot"))) { KK = Q.Index; KF = 0; KT = 0.f; KC = Q.Clip; break; }
				if (KK >= 0 && KT <= 0.f)
				{
					FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ps_kick_%02d_%02d_%s.png"), NK, KF, *KC.ToString()), false, false);
					KT = 0.04f;
					if (++KF >= 18) { KK = -1; ++NK; }
				}
			}
			if (Phase == EPFPhase::Goal && NG < Want)
			{
				static const float At[] = { 0.35f, 0.6f, 1.0f, 1.6f, 2.0f, 2.7f, 3.4f, 4.5f, 5.5f, 6.5f, 7.6f, 8.6f, 9.5f };
				for (int32 k = 0; k < UE_ARRAY_COUNT(At); ++k)
					if (GoalShotT < At[k] && PhaseT >= At[k]) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ps_goal_%02d_%02d.png"), NG, k), false, false);
				GoalShotT = PhaseT;
			}
			else if (GoalShotT >= 0.f) { GoalShotT = -1.f; ++NG; }
		}
	}
	// the replay recorder: 40 snapshots a second of open play (and the first moments after the ball goes in)
	static const float RecHz = 40.f;
	static const int32 Cap = 170;
	ReplayClock += Ds;
	const bool bRec = Phase == EPFPhase::Play || (Phase == EPFPhase::Goal && PhaseT < 0.6f);
	if (!bRec) { if (Phase != EPFPhase::Goal) ReplayN = 0; return; }
	if (HeadScreen.Num() == 0) return;   // never drawn (sim and feel tests): nothing to replay
	RecAcc -= Ds;
	if (RecAcc > 0.f) return;
	RecAcc = 1.f / RecHz;
	if (Replay.Num() < Cap) Replay.SetNum(Cap);
	FSnap& Sn = Replay[ReplayHead];
	Sn.P = P; Sn.Ball = Ball; Sn.bKeeperHands = bKeeperHands; Sn.T = ReplayClock;
	ReplayHead = (ReplayHead + 1) % Cap; ReplayN = FMath::Min(ReplayN + 1, Cap);
}

bool FPFMatch::DrawReplaySwap(bool bIn)
{
	if (bIn)
	{
		if (bInReplayDraw || !Replay.IsValidIndex(ReplayIdx)) return false;
		bInReplayDraw = true;
	}
	else bInReplayDraw = false;
	FSnap& Sn = Replay[ReplayIdx];
	Swap(P, Sn.P); Swap(Ball, Sn.Ball); Swap(bKeeperHands, Sn.bKeeperHands);
	return true;
}

// ------------------------------------------------------------------------------------------------ the goal show
void FPFMatch::GoalStart(int32 ScoringTeam, bool bOwnGoal)
{
	GoalT = 0.f; GoalTeam = ScoringTeam;
	GoalScoreWas[0] = Score[0]; GoalScoreWas[1] = Score[1]; GoalScoreWas[ScoringTeam]--;
	GoalScorer = (!bOwnGoal && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].Team == ScoringTeam) ? Ball.LastTouch : -1;
	GoalMinute = FMath::Max(1, FMath::CeilToInt(MatchClock));
	FString Sur = GoalScorer >= 0 ? P[GoalScorer].Setup.Name : FString(TEXT("OWN GOAL"));
	{ FString L, R; if (GoalScorer >= 0 && Sur.Split(TEXT(" "), &L, &R, ESearchCase::IgnoreCase, ESearchDir::FromEnd)) Sur = R; }
	GoalWho = FString::Printf(TEXT("%d'  %s"), GoalMinute, *Sur.ToUpper());
	GoalCeleb = int32(Score[0] * 7 + Score[1] * 13 + GoalMinute * 3);
	HitStop = FMath::Max(HitStop, 0.12f);   // real seconds: the net bulges, everything holds a beat
	bGoalSkippable = false; ReplayIdx = -1; FadeA = 0.f;
	for (FPFPlayer& Pl : P) { Pl.PresClip = NAME_None; Pl.PlantT = 0.f; }
	// the scorer runs off toward the near corner of the pitch (12 m or so), arms up, and celebrates there
	if (GoalScorer >= 0)
	{
		FPFPlayer& S = P[GoalScorer];
		const FVector2D Corner(FMath::Sign(S.Pos.X) * (PHalfLen - 2.f), -(PHalfWid - 2.f));   // the touchline nearer the camera
		const FVector2D Dir = PSafeN(Corner - S.Pos, FVector2D(0, -1));
		GoalRunTo = S.Pos + Dir * FMath::Min(12.f, (float)FVector2D::Distance(Corner, S.Pos));
		GoalRunTo.X = FMath::Clamp(GoalRunTo.X, -PHalfLen + 1.f, PHalfLen - 1.f); GoalRunTo.Y = FMath::Clamp(GoalRunTo.Y, -PHalfWid + 1.f, PHalfWid - 1.f);
		S.Act = EPFAct::Celebrate; S.Clip = TEXT("celeb_run"); S.ActT = 0.f; S.ActLen = 99.f; S.PendingKick = EPFKick::None; S.bCharging = false;
		// the four nearest team-mates chase him and gather round
		TArray<int32> Mates;
		for (const FPFPlayer& Q : P) if (Q.Team == ScoringTeam && Q.Index != GoalScorer && !Q.bKeeper && !Q.bSentOff) Mates.Add(Q.Index);
		Mates.Sort([&](int32 A, int32 B) { return FVector2D::DistSquared(P[A].Pos, S.Pos) < FVector2D::DistSquared(P[B].Pos, S.Pos); });
		for (int32 k = 0; k < Mates.Num() && k < 4; ++k)
		{
			FPFPlayer& Q = P[Mates[k]];
			Q.Act = EPFAct::Celebrate; Q.Clip = TEXT("celeb_wait"); Q.ActT = -(0.35f + 0.2f * k); Q.ActLen = 99.f; Q.PendingKick = EPFKick::None; Q.bCharging = false;
		}
	}
	// the beaten side: the keeper and the two nearest defenders hold their heads
	TArray<int32> Beat;
	for (const FPFPlayer& Q : P) if (Q.Team != ScoringTeam && !Q.bSentOff && !Q.bKeeper) Beat.Add(Q.Index);
	Beat.Sort([&](int32 A, int32 B) { return FVector2D::DistSquared(P[A].Pos, PV2(Ball.Pos)) < FVector2D::DistSquared(P[B].Pos, PV2(Ball.Pos)); });
	for (FPFPlayer& Q : P)
		if (Q.Team != ScoringTeam && !Q.bSentOff && Q.Act != EPFAct::Dive && Q.Act != EPFAct::Fall && (Q.bKeeper || (Beat.Num() > 0 && Q.Index == Beat[0]) || (Beat.Num() > 1 && Q.Index == Beat[1])))   // a beaten keeper stays down first
		{ Q.Act = EPFAct::Celebrate; Q.Clip = TEXT("dejected"); Q.ActT = 0.f; Q.ActLen = 99.f; Q.Vel = FVector2D::ZeroVector; Q.PendingKick = EPFKick::None; }
}

void FPFMatch::GoalScene(float Dt, const FPFPadInput& Pad)
{
	const float T0 = GoalT;
	GoalT = PhaseT;
	Highlight = FMath::Max(0.f, Highlight - Dt);
	if (PhaseT > 1.5f) bGoalSkippable = true;
	// any button skips to the kick-off (after 1.5 s, so the press that scored can't)
	if (bGoalSkippable && PhaseT < GoalFade0 && (Pad.bPass || Pad.bShootPressed || Pad.bLob || Pad.bThrough || Pad.bSwitch)) { PhaseT = GoalFade0; GoalT = PhaseT; ReplayIdx = -1; }
	// each letter lands with a little screen shake
	for (int32 i = 0; i < 4; ++i) { const float L = GoalLetters0 + 0.12f * i + 0.15f; if (T0 < L && GoalT >= L) { ShakeT = 0.f; ShakeAmp = 4.f; } }
	if (T0 < GoalScore0 + 0.3f && GoalT >= GoalScore0 + 0.3f) Sfx.Add(TEXT("crowd_goal"));   // the roar swells as the score ticks up
	BallPhysics(Dt);
	const FVector2D ScorerPos = P.IsValidIndex(GoalScorer) ? P[GoalScorer].Pos : PV2(Ball.Pos);
	for (FPFPlayer& Pl : P)
	{
		if (Pl.bSentOff) continue;
		if (Pl.Act != EPFAct::Celebrate)
		{
			Pl.Vel *= FMath::Exp(-Dt * 6.f); Pl.Pos += Pl.Vel * Dt;
			if (Pl.Act != EPFAct::None)
			{
				Pl.ActT += Dt;
				if (Pl.ActT > Pl.ActLen)
				{
					OnActEnd(Pl); Pl.Act = EPFAct::None;
					// the beaten keeper, up from his dive, holds his head
					if (Pl.bKeeper && Pl.Team != GoalTeam) { Pl.Act = EPFAct::Celebrate; Pl.Clip = TEXT("dejected"); Pl.ActT = 0.f; Pl.ActLen = 99.f; }
				}
			}
			continue;
		}
		Pl.ActT += Dt;
		const bool bScorer = Pl.Index == GoalScorer;
		if (Pl.Clip == TEXT("celeb_wait") && Pl.ActT >= 0.f) Pl.Clip = TEXT("celeb_run");
		if (Pl.Clip == TEXT("celeb_run"))
		{
			FVector2D To = GoalRunTo;
			if (!bScorer)
			{
				const float Ang = Pl.Index * 2.4f;   // each mate his own place round the scorer
				To = ScorerPos + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang) * 0.6f) * 1.1f;
			}
			const FVector2D D = To - Pl.Pos; const float Dist = D.Size();
			const float Want = (bScorer ? 6.2f : 7.f) * FMath::Clamp(Dist / 2.f, 0.25f, 1.f);
			if ((bScorer && (Dist < 0.5f || Pl.ActT > 2.8f)) || (!bScorer && Dist < 0.45f))
			{
				Pl.Clip = TEXT("celebrate"); Pl.ActT = bScorer ? 0.f : 0.1f * (Pl.Index % 5);
				if (!bScorer) Pl.Facing = PSafeN(ScorerPos - Pl.Pos, Pl.Facing);
				else Pl.Facing = FVector2D(0, -1);   // to the camera
				continue;
			}
			const FVector2D Dir = PSafeN(D);
			const float Cur = Pl.Vel.Size();
			const float Sp = FMath::Min(Want, Cur + 14.f * Dt);
			Pl.Vel = Dir * Sp; Pl.Pos += Pl.Vel * Dt; Pl.Facing = Dir;
			Pl.Gait += (Sp < 2.2f ? 1.2f : FMath::Clamp(Sp / 3.f, 1.3f, 2.3f)) * Dt;
		}
		else
		{
			Pl.Vel *= FMath::Exp(-Dt * 8.f); Pl.Pos += Pl.Vel * Dt;
			if (!bScorer && Pl.Team == GoalTeam && P.IsValidIndex(GoalScorer)) { Pl.Facing = PSafeN(ScorerPos - Pl.Pos, Pl.Facing); }
		}
	}
	// the replay: the last 2.4 s of play at 0.7x, from the recorder (drawn only; the sim never reads it)
	ReplayIdx = -1;
	if (PhaseT >= GoalReplay0 && PhaseT < GoalFade0 && ReplayN > 4 && Replay.Num())
	{
		const int32 Cap = Replay.Num();
		auto At = [&](int32 i) -> FSnap& { return Replay[((ReplayHead - ReplayN + i) % Cap + Cap) % Cap]; };
		const float TEnd = At(ReplayN - 1).T, TStart = FMath::Max(At(0).T, TEnd - 2.4f);
		const float Clock = TStart + (PhaseT - GoalReplay0) * 0.7f;
		if (Clock > TEnd) PhaseT = GoalFade0;
		else
		{
			int32 Best = 0;
			for (int32 i = 0; i < ReplayN; ++i) if (At(i).T <= Clock) Best = i;
			ReplayIdx = ((ReplayHead - ReplayN + Best) % Cap + Cap) % Cap;
		}
	}
	FadeA = PhaseT >= GoalFade0 ? FMath::Clamp((PhaseT - GoalFade0) / (GoalEnd - GoalFade0), 0.f, 1.f) : 0.f;
	if (PhaseT >= GoalEnd)
	{
		GoalT = -1.f; ReplayIdx = -1; ReplayN = 0; FadeA = 1.f;
		for (FPFPlayer& Pl : P) if (Pl.Act == EPFAct::Celebrate) { Pl.Act = EPFAct::None; Pl.Vel = FVector2D::ZeroVector; }
		PlaceForKickoff(KickoffTeam);
		CamCenter = Proj.ToAtlas(FVector(Ball.Pos.X, Ball.Pos.Y, 0.f));
		// v0.10 bug pass: a goal in the half's added seconds used to cut to a kick-off that was taken and whistled up at once
		// (the half-time check runs on the first step of play); the whistle goes now, as the show ends
		if (HalfT >= Setup.HalfSeconds)
		{
			if (Half == 1) { Phase = EPFPhase::HalfTime; PhaseT = 0; SetBanner(TEXT("HALF TIME"), 3.f); Sfx.Add(TEXT("whistle_long")); }
			else { Phase = EPFPhase::FullTime; PhaseT = 0; SetBanner(TEXT("FULL TIME"), 3.f); Sfx.Add(TEXT("whistle_three")); }
		}
	}
}

// ------------------------------------------------------------------------------------------------ the HUD's part
namespace PFPresentNS
{
	// 5 x 7 chunky font (our own)
	struct FGlyph { TCHAR Ch; const char* Rows[7]; };
	static const FGlyph Glyphs[] = {
		{ 'G', { ".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".###." } },
		{ 'O', { ".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###." } },
		{ 'A', { ".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#" } },
		{ 'L', { "#....", "#....", "#....", "#....", "#....", "#....", "#####" } },
		{ 'R', { "####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#" } },
		{ 'E', { "#####", "#....", "#....", "####.", "#....", "#....", "#####" } },
		{ 'P', { "####.", "#...#", "#...#", "####.", "#....", "#....", "#...." } },
		{ 'Y', { "#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.." } },
		{ '!', { ".##..", ".##..", ".##..", ".##..", ".##..", ".....", ".##.." } },
		{ '-', { ".....", ".....", ".....", "####.", ".....", ".....", "....." } },
		{ '0', { ".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###." } },
		{ '1', { "..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###." } },
		{ '2', { ".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####" } },
		{ '3', { "#####", "...#.", "..#..", "...#.", "....#", "#...#", ".###." } },
		{ '4', { "...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#." } },
		{ '5', { "#####", "#....", "####.", "....#", "....#", "#...#", ".###." } },
		{ '6', { "..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###." } },
		{ '7', { "#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..." } },
		{ '8', { ".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###." } },
		{ '9', { ".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.." } } };
	const FGlyph* FindGlyph(TCHAR Ch) { for (const FGlyph& G : Glyphs) if (G.Ch == Ch) return &G; return nullptr; }

	void PRect(UCanvas* C, float X, float Y, float W, float H, FLinearColor Col)
	{
		FCanvasTileItem It(FVector2D(FMath::RoundToFloat(X), FMath::RoundToFloat(Y)), GWhiteTexture, FVector2D(FMath::Max(1.f, FMath::RoundToFloat(W)), FMath::Max(1.f, FMath::RoundToFloat(H))), Col);
		It.BlendMode = SE_BLEND_Translucent;
		C->DrawItem(It);
	}

	// one glyph, top-left at X, Y; layers: dark shadow, the orange side (a block 3D look), the face
	void Glyph(UCanvas* C, const FGlyph& G, float X, float Y, float Px, float Sx, float Sy, FLinearColor Face, FLinearColor Side, FLinearColor Shadow)
	{
		const float Cw = Px * Sx, Ch = Px * Sy;
		const float Dd = FMath::Max(2.f, Px * 0.3f);
		for (int32 Layer = 0; Layer < 3; ++Layer)
		{
			const FLinearColor Col = Layer == 0 ? Shadow : Layer == 1 ? Side : Face;
			const FVector2D Off = Layer == 0 ? FVector2D(Dd * 2.f, Dd * 2.f) : Layer == 1 ? FVector2D(Dd, Dd) : FVector2D::ZeroVector;
			if (Col.A <= 0.f) continue;
			for (int32 r = 0; r < 7; ++r)
				for (int32 c = 0; c < 5; ++c)
					if (G.Rows[r][c] == '#') PRect(C, X + c * Cw + Off.X, Y + r * Ch + Off.Y, Cw + 0.5f, Ch + 0.5f, Col);
		}
	}
}

float PFPresent::PixelTextWidth(const FString& S, float Px)
{
	float W = 0.f;
	for (TCHAR Ch : S) W += (Ch == ' ' ? 3.f : 6.f) * Px;
	return FMath::Max(0.f, W - Px);
}

void PFPresent::PixelText(UCanvas* C, const FString& S, float CX, float Y, float Px, FLinearColor Face, FLinearColor Side, FLinearColor Shadow, float ScaleX, float ScaleY)
{
	float X = CX - PixelTextWidth(S, Px) * ScaleX * 0.5f;
	for (TCHAR Ch : S)
	{
		if (Ch == ' ') { X += 3.f * Px * ScaleX; continue; }
		if (const FGlyph* G = FindGlyph(FChar::ToUpper(Ch))) Glyph(C, *G, X, Y, Px, ScaleX, ScaleY, Face, Side, Shadow);
		X += 6.f * Px * ScaleX;
	}
}

bool PFPresent::DrawGoalOverlay(UCanvas* C, const FPFMatch& M, float U, float& OutNameY)
{
	if (!C) return false;
	const float W = C->ClipX, H = C->ClipY, T = M.GoalT;
	const FLinearColor Gold(1.f, 0.82f, 0.16f), Orange(0.92f, 0.42f, 0.06f), Navy(0.03f, 0.06f, 0.3f, 0.9f), White(1.f, 1.f, 1.f), Blue(0.12f, 0.3f, 0.85f);
	bool bCard = false;
	if (M.InReplay())
	{
		// REPLAY, top-left, blinking at 2 Hz
		if (FMath::Fmod(T, 0.5f) < 0.32f) PixelText(C, TEXT("REPLAY"), 40 * U + PixelTextWidth(TEXT("REPLAY"), 7 * U) * 0.5f, 40 * U, 7 * U, FLinearColor(0.85f, 0.85f, 0.88f), FLinearColor(0.35f, 0.35f, 0.4f), FLinearColor(0, 0, 0, 0.6f));
	}
	else if (T >= 0.f)
	{
		// G-O-A-L: each letter drops in from 3x size 0.12 s apart, a squash as it lands; it flashes white twice and flies off
		static const TCHAR* L[] = { TEXT("G"), TEXT("O"), TEXT("A"), TEXT("L") };
		const float Px = FMath::RoundToFloat(H * 0.22f / 7.f);
		const float Step = 6.f * Px, Total = 4.f * Step - Px;
		// v0.10 bug fix: the letters and the score card stood in the middle of the screen, right where the celebration
		// camera puts the scorer and his team-mates (the card's dash covered them); both now sit in the upper part
		const float Y0 = H * 0.25f - 3.5f * Px;
		if (T >= FPFMatch::GoalLetters0 && T < FPFMatch::GoalLettersEnd)
		{
			const bool bFlash = (T > 1.90f && T < 1.97f) || (T > 2.04f && T < 2.11f);
			const float Fly = T > 2.11f ? FMath::Square((T - 2.11f) / (FPFMatch::GoalLettersEnd - 2.11f)) * (W * 0.75f) : 0.f;
			for (int32 i = 0; i < 4; ++i)
			{
				const float A = (T - FPFMatch::GoalLetters0 - 0.12f * i) / 0.15f;
				if (A < 0.f) continue;
				float Sc = A < 1.f ? 3.f - 2.f * FMath::Sin(A * HALF_PI) : 1.f;
				float Sx = Sc, Sy = Sc;
				if (A >= 1.f && A < 1.35f) { Sx = 1.15f; Sy = 0.85f; }   // squash on landing
				const float Cx = W * 0.5f - Total * 0.5f + i * Step + 2.5f * Px + Fly * (1.f + 0.25f * i);
				const float Cy = Y0 + 3.5f * Px;
				const FLinearColor Face = bFlash ? White : Gold;
				const float Al = FMath::Clamp(A * 1.5f, 0.f, 1.f);
				PixelText(C, L[i], Cx, Cy - 3.5f * Px * Sy, Px, FLinearColor(Face.R, Face.G, Face.B, Al), FLinearColor(Orange.R, Orange.G, Orange.B, Al), FLinearColor(Navy.R, Navy.G, Navy.B, Navy.A * Al), Sx, Sy);
			}
		}
		// the score, the scorers' digit ticking up with a pop
		if (T >= FPFMatch::GoalScore0 && T < FPFMatch::GoalScoreEnd && M.GoalTeam >= 0)
		{
			const float SPx = FMath::RoundToFloat(H * 0.16f / 7.f);
			const bool bNew = T >= FPFMatch::GoalScore0 + 0.3f;
			const int32 S0 = bNew ? M.Score[0] : M.GoalScoreWas[0], S1 = bNew ? M.Score[1] : M.GoalScoreWas[1];
			const float Pop = bNew ? 1.f + 0.4f * FMath::Clamp(1.f - (T - FPFMatch::GoalScore0 - 0.3f) / 0.18f, 0.f, 1.f) : 1.f;
			const float In = FMath::Clamp((T - FPFMatch::GoalScore0) / 0.12f, 0.f, 1.f);
			const float Yc = H * 0.21f;   // v0.10 bug fix: above the celebration (was 0.40, over the scorer)
			const FLinearColor Face(1, 1, 1, In), Side(Blue.R, Blue.G, Blue.B, In), Sh(0, 0, 0.1f, 0.7f * In);
			const float Gap = 9.f * SPx;
			PixelText(C, TEXT("-"), W * 0.5f + SPx * 0.5f, Yc - 3.5f * SPx, SPx, Face, Side, Sh);
			const float P0 = M.GoalTeam == 0 ? Pop : 1.f, P1 = M.GoalTeam == 1 ? Pop : 1.f;
			PixelText(C, FString::FromInt(S0), W * 0.5f - Gap, Yc - 3.5f * SPx * P0, SPx, Face, Side, Sh, P0, P0);
			PixelText(C, FString::FromInt(S1), W * 0.5f + Gap, Yc - 3.5f * SPx * P1, SPx, Face, Side, Sh, P1, P1);
			OutNameY = Yc + 5.f * SPx;
			bCard = true;
		}
	}
	if (M.FadeA > 0.f) PRect(C, 0, 0, W, H, FLinearColor(0, 0, 0, FMath::Clamp(M.FadeA, 0.f, 1.f)));
	return bCard;
}

// ------------------------------------------------------------------------------------------------ v0.10.1 sprite helpers
int32 FPFMatch::WantSlot(const FPFPlayer& Pl, const FPFSpriteSet& S) const
{
	// = Draw: the facing's slot, or the view drawn last frame while the facing is within 12 degrees past half-way to the next
	int32 Sl = int32(ScreenDir(Pl.Facing));
	if (Pl.DrawDir < 24)
	{
		const FVector2D Sd = Proj.DirToScreen(Pl.Facing);
		const float A = FMath::RadiansToDegrees(FMath::Atan2(Sd.X, Sd.Y));
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(Pl.DrawDir * 15.f, A)) < S.DirStep * 0.5f + 12.f) Sl = Pl.DrawDir;
	}
	return Sl;
}

// test hook: -pfanimdrill puts one player through a fixed routine on an empty pitch (identical on every run, so the sprite
// A/B compares like with like): in each of the 12 drawn facings a walk, run, sprint and dribble, then a running pass and a
// charged shot facing east, south-east, south and north. Each part is captured as its own burst (rec_<part>_<frame>.png,
// 12 fps; Tools/pipeline/rec_gifs.py), and every ball release is logged with the frame drawn and the take's strike frame
// (PFDRILL lines). -pfbody=N01_v100 draws it with the v0.10.0 atlas. Quits when done.
bool FPFMatch::AnimDrill(float Dt)
{
	static int32 On = -1;
	if (On < 0) On = FParse::Param(FCommandLine::Get(), TEXT("pfanimdrill")) ? 1 : 0;
	if (!On || P.Num() < 2) return false;
	struct FSeg { int32 Ang; bool bKicks; };
	static TArray<FSeg> Segs;
	static int32 Seg = -1, Fr = 0, Who = -1, Stage = 0; static float T = 0.f, Shot = 0.f, Wait = 2.0f, StrikeAt = -1.f;
	if (Segs.Num() == 0)
	{
		for (int32 a = 0; a < 360; a += 30) Segs.Add({ a, false });
		for (int32 a : { 90, 45, 0, 180 }) Segs.Add({ a, true });
	}
	// a world direction drawn at screen angle Ang (0 = down the screen, 90 = right)
	auto WorldFor = [this](float Ang) -> FVector2D
	{
		FVector2D Best(1, 0); float BestD = 1e9f;
		for (int32 i = 0; i < 1440; ++i)
		{
			const float R = FMath::DegreesToRadians(i * 0.25f); const FVector2D W(FMath::Cos(R), FMath::Sin(R));
			const FVector2D Sd = Proj.DirToScreen(W);
			const float D = FMath::Abs(FMath::FindDeltaAngleDegrees(FMath::RadiansToDegrees(FMath::Atan2(Sd.X, Sd.Y)), Ang));
			if (D < BestD) { BestD = D; Best = W; }
		}
		return Best;
	};
	if (Who < 0)
	{
		for (const FPFPlayer& Q : P) if (!Q.bKeeper && Q.Team == 0) { Who = Q.Index; break; }
		Phase = EPFPhase::Play; SetBanner(TEXT(""), 0);
	}
	FPFPlayer& D = P[Who];
	for (FPFPlayer& Q : P)
		if (Q.Index != Who) { Q.Pos = FVector2D(-45.f + (Q.Index % 11) * 1.5f, Q.Team ? 31.f : -31.f); Q.Vel = FVector2D::ZeroVector; Q.Act = EPFAct::None; Q.Wish = FVector2D::ZeroVector; }
	if (Wait > 0.f) { Wait -= Dt; D.Pos = FVector2D::ZeroVector; D.Vel = FVector2D::ZeroVector; CamCenter = Proj.ToAtlas(FVector(0, 0, 0)); PresentTick(Dt); return true; }
	if (Seg >= Segs.Num()) { static float Q = 0.f; Q += Dt; if (Q > 1.f) FPlatformMisc::RequestExit(false); return true; }
	// fixed time per captured frame (identical footage whatever the frame rate), the script stepped at 120 Hz
	const float Step = 1.f / 16.f, Ds = Step * GameSpeed;
	const int32 NS = FMath::Max(1, FMath::RoundToInt(Ds * 120.f)); const float H = Ds / NS;
	for (int32 s = 0; s < NS; ++s)
	{
		if (Seg < 0 || Stage == 9)
		{
			if (Seg >= 0 && s > 0) break;   // a new part starts on a new captured frame
			++Seg; T = 0.f; Fr = 0; Stage = 0; Shot = 0.f;
			if (Seg >= Segs.Num()) return true;
			D.Pos = FVector2D::ZeroVector; D.Vel = FVector2D::ZeroVector; D.Act = EPFAct::None; D.PresClip = NAME_None; D.bCharging = false; D.LocoBand = 255;
			D.Facing = WorldFor(float(Segs[Seg].Ang)); D.DrawDir = 255;
			UE_LOG(LogPF, Display, TEXT("PFDRILL seg %d %s facing %d"), Seg, Segs[Seg].bKicks ? TEXT("kicks") : TEXT("loco"), Segs[Seg].Ang);
		}
		const FSeg& G = Segs[Seg];
		const FVector2D F = WorldFor(float(G.Ang));
		T += H;
		float Want = 0.f; bool bBall = false; D.bSprint = false;
		if (!G.bKicks)
		{
			// walk 0.7 s, run 0.9 s, sprint 1.1 s, dribble 1.2 s, then a stop
			if (T < 0.7f) Want = 1.5f;
			else if (T < 1.6f) Want = D.A.MaxSpeed * 0.75f;
			else if (T < 2.7f) { Want = D.A.MaxSpeed * D.A.SprintMul; D.bSprint = true; }
			else if (T < 3.9f) { Want = 4.0f; bBall = true; }
			else if (T < 4.3f) Want = 0.f;
			else Stage = 9;
		}
		else
		{
			// dribble 0.9 s, a running pass, jog on, take the ball again, charge 0.35 s, a running shot, stop
			if (Stage == 0) { Want = 3.5f; bBall = true; if (T > 0.9f) { Stage = 1; StartClip(D, TEXT("pass"), EPFKick::None); StrikeAt = -1.f; } }
			else if (Stage == 1) { Want = 2.8f; bBall = !D.bEventFired; if (D.Act == EPFAct::None && T > 2.0f) Stage = 2; }
			else if (Stage == 2) { Want = 3.0f; bBall = true; if (T > 2.6f) { Stage = 3; D.bCharging = true; } }
			else if (Stage == 3) { Want = 2.5f; bBall = true; if (T > 2.95f) { D.bCharging = false; Stage = 4; StartClip(D, TEXT("shot"), EPFKick::None); StrikeAt = -1.f; } }
			else if (Stage == 4) { Want = 1.8f; bBall = !D.bEventFired; if (D.Act == EPFAct::None) { Stage = 5; Shot = T; } }
			else if (Stage == 5) { Want = 0.f; if (T > Shot + 0.6f) Stage = 9; }
		}
		D.Facing = F;
		D.Vel = F * Want;
		D.Pos += D.Vel * H;
		if (Want > 0.35f) { const float Vr = Want / HeightScale; D.Gait += (Want < 2.2f ? 1.2f : FMath::Clamp(Vr / (0.8f + 0.44f * Vr), 1.3f, 1.95f)) * H; }
		// the clip: the ball leaves on the clip's event (as MovePlayers), the follow-through after the lock (OnActEnd)
		if (D.Act == EPFAct::Clip)
		{
			D.ActT += H;
			const FPFClip& C = PFClips::Get(D.Clip);
			int32 Idx = 0; C.At(D.ActT * D.A.AnimRate, &Idx);
			const FPFSpriteSet& S = Sets[D.SpriteSet];
			FName Take; const FKickMap* K = FindKick(D.Clip, S.bLegacy); const FPFAnim* A = K ? S.FindAnim(K->Action, D.Index, &Take) : nullptr;
			const int32 Sl = WantSlot(D, S);
			const FName Pose = PoseFor(D);
			// the strike frame: the take's contact frame for this direction (or, for the 8-direction fallback, the clip's strike pose)
			const int32 Ev = A ? (S.bLegacy ? A->Ev : S.EvFor(Take, Sl)) : -1;
			const bool bStrike = (A && Pose == FPFSpriteSet::AnimFrame(Take, Ev)) || Pose.ToString().Contains(TEXT("strike"));
			if (bStrike && StrikeAt < 0.f) StrikeAt = D.ActT * D.A.AnimRate;
			if (!D.bEventFired && C.EventIndex >= 0 && Idx >= C.EventIndex)
			{
				D.bEventFired = true;
				const float Rel = D.ActT * D.A.AnimRate;
				UE_LOG(LogPF, Display, TEXT("PFDRILL release %s facing %d slot %d off %d: pose %s, strike frame %s, ball leaves at %.3f s, strike first drawn at %s s"),
					*D.Clip.ToString(), G.Ang, Sl, A ? S.DirOff(Take, Sl) : -1, *Pose.ToString(), A ? *FPFSpriteSet::AnimFrame(Take, Ev).ToString() : TEXT("-"), Rel,
					StrikeAt >= 0.f ? *FString::Printf(TEXT("%.3f"), StrikeAt) : TEXT("(not yet)"));
				Ball.Owner = -1; Ball.Vel = FVector(F * (D.Clip == TEXT("shot") ? 22.f : 13.f), D.Clip == TEXT("shot") ? 1.5f : 0.f);
			}
			if (D.bEventFired && StrikeAt >= 0.f && StrikeAt > 0.f && Stage < 9)
			{
				static FName Logged; static float LoggedAt = -1.f;
				if (Logged != D.Clip || LoggedAt != StrikeAt) { Logged = D.Clip; LoggedAt = StrikeAt; UE_LOG(LogPF, Display, TEXT("PFDRILL strike %s first drawn at %.3f s"), *D.Clip.ToString(), StrikeAt); }
			}
			if (D.ActT >= D.ActLen) { OnActEnd(D); D.Act = EPFAct::None; }
		}
		if (bBall) { Ball.Owner = Who; Ball.Pos = FVector(D.Pos + F * 0.55f, 0.11f); Ball.Vel = FVector(D.Vel, 0); Ball.Roll += Want * H; }
		else if (Ball.Owner == Who) Ball.Owner = -1;
		if (Ball.Owner < 0)
		{
			Ball.Pos += Ball.Vel * H; Ball.Vel.Z -= 13.f * H;
			if (Ball.Pos.Z < 0.11f) { Ball.Pos.Z = 0.11f; Ball.Vel.Z = 0.f; }
			Ball.Vel.X *= FMath::Exp(-H * 0.8f); Ball.Vel.Y *= FMath::Exp(-H * 0.8f); Ball.Roll += FVector2D(Ball.Vel.X, Ball.Vel.Y).Size() * H;
		}
	}
	PresentTick(Step);
	CamCenter = Proj.ToAtlas(FVector(D.Pos.X, D.Pos.Y, 0));
	// capture: every frame, one burst per part (rec_<part>_<frame>.png, 16 per drill second at x1 game speed)
	if (Seg < Segs.Num()) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("rec_%03d_%03d.png"), Seg, Fr++), false, false);
	return true;
}

// ------------------------------------------------------------------------------------------------ v0.10.2 round 3 picks
// which of the owner's kick takes a clip draws: a pass by its kind and length, a lofted ball as the corner, the cross or a
// long pass. The clip keeps its timing (the ball leaves on its event); only the frames change. "-" = the clip's own take.
FName FPFMatch::ChooseKickAnim(const FPFPlayer& Pl) const
{
	const FVector2D To = Pl.KickTarget >= 0 && P.IsValidIndex(Pl.KickTarget) ? P[Pl.KickTarget].Pos : Pl.KickAim;
	const float Dist = FVector2D::Distance(To, Pl.Pos);
	if (Pl.Clip == TEXT("pass"))
	{
		if (Pl.KickKind == EPFKick::Through) return TEXT("through_ball");
		if (Pl.KickKind == EPFKick::Pass) return Dist > 22.f ? TEXT("pass_long") : TEXT("pass_short");
	}
	if (Pl.Clip == TEXT("lob"))
	{
		if (Restart == EPFRestart::Corner && RestartTaker == Pl.Index) return TEXT("corner");
		if (Pl.CrossPeak >= 0.f || (Pl.KickKind == EPFKick::Lob && FMath::Abs(Pl.Pos.Y) > PHalfWid - 16.f && FMath::Abs(To.X) > PHalfLen - 18.f)) return TEXT("cross");
		if (Pl.KickKind == EPFKick::Lob || Pl.KickKind == EPFKick::Clear) return TEXT("pass_long");
	}
	return TEXT("-");
}

void FPFMatch::BlockReact(const FPFPlayer& Sh, FVector2D Aim)
{
	const FVector2D Dir = PSafeN(Aim - Sh.Pos);
	int32 Done = 0;
	for (FPFPlayer& D : P)
	{
		if (Done >= 2) break;
		if (D.Team == Sh.Team || D.bKeeper || D.bSentOff || D.Act != EPFAct::None) continue;
		const FVector2D R = D.Pos - Sh.Pos;
		const float Along = FVector2D::DotProduct(R, Dir), Off = FMath::Abs(R.X * Dir.Y - R.Y * Dir.X);
		if (Along < 1.f || Along > 9.f || Off > 2.2f) continue;
		D.Facing = PSafeN(-R, D.Facing);   // he turns to the shot as he throws his leg across
		StartClip(D, TEXT("block")); ++Done;
	}
}
