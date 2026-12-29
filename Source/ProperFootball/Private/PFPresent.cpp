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
#include "PFFrame25.h"
#include "PFMoves.h"
#include "PFAnim18.h"
#include "PFRun22.h"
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

	float KickLead(const FKickMap& K) { float E = 0.f; for (int32 i = 0; i < K.NPre; ++i) E += K.PreT[i]; return E; }   // when the ball leaves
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
	// v0.11.3: the character-1 keeper's round 4 dives (PK1). Each starts in his set stance with a big step off the right
	// foot (frames before Start are the step's first beats, skipped so the dive answers the shot in time), then flies
	// to Land. High: the arching dive (00) and the two-hand diving parry (01). Low: the collapse (00), the step-and-dive
	// catch the owner asked for (01, 27 frames) and the long low dive (02).
	static const FGround GroundsPK1[] = {
		{ TEXT("gk_dive_high_00"), 2, 10, 13 }, { TEXT("gk_dive_high_01"), 2, 9, 13 },
		{ TEXT("gk_dive_low_00"), 1, 6, 10 }, { TEXT("gk_dive_low_01"), 3, 14, 24 }, { TEXT("gk_dive_low_02"), 2, 8, 13 },
		// v0.11.4, round 5: the one-hand dives (top hand; stiff right arm) and the one-hand reflex stop. They end lying down
		// (GetUp = the frame count): he gets up with a get-up take
		{ TEXT("gk_dive_one_high_00"), 4, 19, 26 }, { TEXT("gk_dive_one_high_01"), 2, 18, 27 }, { TEXT("gk_dive_one_low_00"), 1, 10, 14 } };
	static const FGround Grounds[] = {
		{ TEXT("gk_dive_low"), 1, 8, 12 }, { TEXT("gk_dive_high_00"), 3, 10, 13 }, { TEXT("gk_dive_high_07"), 3, 9, 13 },
		{ TEXT("gk_dive_high_08"), 2, 10, 13 }, { TEXT("gk_dive_high_12"), 2, 10, 13 }, { TEXT("fall"), 0, 4, 8 } };
	const FGround* FindGround(FName Anim, const FPFSpriteSet& S)
	{
		if (S.Id == TEXT("PK1")) for (const FGround& G : GroundsPK1) if (Anim == FName(G.Anim)) return &G;
		// v0.14.1: the owner's approved dives carry their own take-off, landing and last frames (Tools/coupe/build_anims.py)
		if (S.bTakes) if (const FPFAnim* A = S.Anims.Find(Anim)) if (A->Ground[1] >= 0)
		{
			static FGround G[8]; static int32 Gi = 0; FGround& R = G[Gi++ & 7];
			R.Anim = nullptr; R.Start = A->Ground[0]; R.Land = A->Ground[1]; R.GetUp = FMath::Max(A->Ground[1] + 1, A->Ground[2]);
			return &R;
		}
		for (const FGround& G : Grounds) if (Anim == FName(G.Anim)) return &G;
		return nullptr;
	}
	// the rests: seconds down, getting up (the take's last frames), and settling (a stand pose) - Fable's table, owner "about 1 s"
	struct FRest { float Lie, GetUp, Stand; };
	// v0.10.3 (play test E04): a held dive lies on the ball 0.6 s, then gets up with the owner's get-up take over 0.55 s
	// (was 0.25 s of the dive take's last frames), then stands hugging it
	static const FRest DiveMissed = { 0.70f, 0.40f, 0.15f }, DiveParried = { 0.35f, 0.40f, 0.15f }   /* v0.11.4: the get-up was 0.25 s, too quick for a real one */, DiveHeld = { 0.20f, 0.42f, 0.10f } /* v0.11.4 (owner: "waits forever to get back up"): was 0.60, 0.55, 0.20 */, FallRest = { 0.80f, 0.40f, 0.10f };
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
	if (Pl.bKeeper) { const FName G = GkStandPose(Pl, S); if (!G.IsNone()) { bHandled = true; return G; } }   // v0.21.2: his saves and steps drawn for this camera (PFGkStand22.cpp)
	if (const FName T2 = Tackle23Pose(Pl, S); !T2.IsNone()) { bHandled = true; return T2; }   // v0.23: tackling, brought down, getting up
	if (const FName R2 = Run22Pose(Pl, S); !R2.IsNone()) { bHandled = true; return R2; }   // v0.21.3: pushing off, pulling up
	// v0.19.4: hopping a tackler's leg: his stride held in the air
	if (Pl.HopT > 0.f && Pl.Act == EPFAct::None) if (const FPFAnim* A = S.Anims.Find(TEXT("run"))) return Frame(TEXT("run"), FMath::Clamp(int32(FMath::Frac(Pl.Gait) * A->N), 0, A->N - 1));
	// the goal show: run off, then the approved celebration takes (each man his own); the beaten side's heads go down
	if (Pl.Act == EPFAct::Celebrate)
	{
		if (Pl.Clip == TEXT("celeb_slide") || Pl.Clip == TEXT("celeb_dive")) if (const FName C27 = Celeb27Pose(Pl, S); !C27.IsNone()) { bHandled = true; return C27; }   // v0.27
		if (Pl.Clip == TEXT("celeb_run") || (Pl.Clip == TEXT("celeb_wait") && Spd > 0.5f))
		{
			const FName N2 = PFRun22::Cycle(S, Spd > 6.5f && S.Anims.Contains(TEXT("sprint")) ? FName(TEXT("sprint")) : FName(TEXT("run")));
			if (const FPFAnim* A = S.Anims.Find(N2)) return Frame(N2, FMath::Min(A->N - 1, int32(FMath::Frac(Pl.Gait) * A->N)));
		}
		// v0.10.3 (E05): team-mates jogging over or back, and the beaten side walking back with their heads down
		if ((Pl.Clip == TEXT("celeb_jog") || Pl.Clip == TEXT("dejected_walk")) && Spd > 0.3f)
		{
			const TCHAR* Nm = Spd < 2.2f ? TEXT("walk") : TEXT("run");
			{ const FName N2 = PFRun22::Cycle(S, Nm); if (const FPFAnim* A = S.Anims.Find(N2)) return Frame(N2, FMath::Min(A->N - 1, int32(FMath::Frac(Pl.Gait) * A->N))); }
		}
		// v0.11.4: the beaten keeper's approved takes; the beaten outfielders, hands on knees (some just stand)
		if (Pl.Clip == TEXT("dejected") || Pl.Clip == TEXT("dejected_walk"))
		{
			FName Tk;
			// v0.17 -pfgkmoves: beaten, the drawn gkm_conceded (down on his knees, holding his head; held on its last frame)
			if (Pl.bKeeper && PFGkMoves::On()) { const FName GT = PFGkMoves::Take(S, TEXT("gk_conceded"), Pl.Index % 2 == 1); if (const FPFAnim* A = GT.IsNone() ? nullptr : S.Anims.Find(GT)) return Frame(GT, FMath::Clamp(int32(Pl.ActT / FMath::Max(0.05f, A->Dt)), 0, A->N - 1)); }
			if (Pl.bKeeper) { if (const FPFAnim* A = S.FindAnim(TEXT("gk_conceded"), Pl.Index + Pl.ActN, &Tk)) return Frame(Tk, FMath::Clamp(int32(Pl.ActT / FMath::Max(0.05f, A->Dt)), 0, A->N - 1)); }
			else if (Pl.Index % 3 && Pl.ActT > 0.f) { if (const FPFAnim* A = S.FindAnim(TEXT("tired"), Pl.Index, &Tk)) return Frame(Tk, int32(Pl.ActT / FMath::Max(0.05f, A->Dt)) % A->N); }
		}
		if (Pl.Clip == TEXT("dejected_walk")) { bHandled = true; return FName(TEXT("hands_on_head")); }
		if (Pl.Clip == TEXT("celeb_wait") || Pl.Clip == TEXT("celeb_jog"))
			if (const FPFAnim* A = S.Anims.Find(TEXT("idle"))) return Frame(TEXT("idle"), int32(FMath::Max(0.f, Pl.ActT + 2.f) / FMath::Max(0.05f, A->Dt)) % A->N);
		if (Pl.Clip == TEXT("celebrate"))
		{
			if (const FName C5 = Celeb27Stand(Pl, S); !C5.IsNone()) { bHandled = true; return C5; }   // v0.27
			FName Take;
			if (const FPFAnim* A = S.FindAnim(TEXT("celebrate"), Pl.Index + GoalCeleb, &Take))
			{
				// once through, then the last third again and again (the arms stay up; no drop back to a stand mid-party)
				const int32 I = int32(FMath::Max(0.f, Pl.ActT) / FMath::Max(0.05f, A->Dt));
				const int32 Loop0 = A->N * 2 / 3;
				if (A->bHoldLast) return Frame(Take, FMath::Min(I, A->N - 1));   // v0.17 owner: "needs to freeze on last frame"
				return Frame(Take, I < A->N ? I : Loop0 + (I - A->N) % FMath::Max(1, A->N - Loop0));
			}
		}
		return NAME_None;
	}
	// kicks: wind-up, contact held, follow-through at the take's pace
	const int32 Slot = WantSlot(Pl, S);
	// v0.23 headwait23: a first-time kick that still waits for the ball: he runs on to it (he was held in the first drawing of the kick)
	if (Pl.Act == EPFAct::Clip && Pl.Strike != 0 && Pl.StrikeWait > 0.04f && Spd > 1.5f && !Pl.bKeeper && PFRun23::HeadWait())
	{
		const FName N2 = PFRun22::Cycle(S, Spd > 6.5f && S.Anims.Contains(TEXT("sprint")) ? FName(TEXT("sprint")) : Spd > 3.2f ? FName(TEXT("run")) : FName(TEXT("jog")));
		if (const FPFAnim* A = S.Anims.Find(N2)) return Frame(N2, FMath::Min(A->N - 1, int32(FMath::Frac(Pl.Gait) * A->N)));
	}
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
					if (PFRun22::IsStrike(Take)) { bHandled = true; return PFRun22::Strike(S, Take, Pl.ActT * Pl.A.AnimRate, KickLead(*K), Spd < 1.f, bDone); }   // v0.21.3
					return Frame(Take, KickFrame(*K, *A, S.EvFor(Take, Slot), Pl.ActT * Pl.A.AnimRate, bDone));
				}
		}
	// ---- v0.11.4: approved takes that were in the atlas but never drawn
	// a skill move, for as long as he keeps the ball and does nothing else
	if (Pl.SkillT > 0.f && Ball.Owner == Pl.Index && (Pl.Act == EPFAct::None || (Pl.Act == EPFAct::Clip && Pl.Clip == TEXT("feint"))))
	{
		FName Tk;
		if (const FPFAnim* A = S.FindAnim(Pl.SkillAnim, Pl.Index + Pl.ActN, &Tk)) return Frame(Tk, Spread(0, A->N - 1, 1.f - Pl.SkillT / FMath::Max(0.1f, Pl.SkillLen)));
	}
	// v0.23 headwait23 (without the drawings of PFTackle23): a diving header, the header from its contact on, and then he runs on or stands.
	// The take it is named after was never drawn: one upright drawing slid along the grass for as long as a second and a half
	if (Pl.Act == EPFAct::Clip && Pl.Clip == TEXT("header_dive") && !Pl.bKeeper && PFRun23::HeadWait() && S.Anims.Contains(TEXT("shot22_head")))
	{
		bool bDone = false; const FName Hd = PFRun22::Strike(S, TEXT("shot22_head"), 0.10f + Pl.ActT * Pl.A.AnimRate, 0.10f, Spd < 1.f, bDone);
		if (!bDone) { bHandled = true; return Hd; }
		const FName N2 = Spd > 1.f ? PFRun22::Cycle(S, Spd > 3.2f ? FName(TEXT("run")) : FName(TEXT("jog"))) : FName(TEXT("idle"));
		if (const FPFAnim* A = S.Anims.Find(N2)) return Frame(N2, Spd > 1.f ? FMath::Min(A->N - 1, int32(FMath::Frac(Pl.Gait) * A->N)) : 0);
	}
	// on the grass after a diving header or an overhead kick; a keeper's punch (contact at 0.25 s), tip-over and standing parry
	if (Pl.Act == EPFAct::Clip && (Pl.Clip == TEXT("header_dive") || Pl.Clip == TEXT("bicycle")))
	{
		FName Tk;
		// v0.17: the overhead kick (volley_01, owner: "this is a bysicle kick"): from the crouch up to his feet over his head as
		// it meets the ball (MovePlayers strikes it BikeLead in), then down onto his back
		// v0.17 fix2 (coordinator: he must not pop back up standing): he lies there BikeLie, then gets up through a slide tackle's
		// own rise from its frame that lies the way he landed (BikeRise; the clip was made longer by as much)
		if (Pl.Clip == TEXT("bicycle")) if (const FPFAnim* A = S.FindAnim(Pl.Clip, Pl.Index, &Tk)) if (A->Ev > 3)
		{
			FName G; int32 F0 = 0;
			const float Rise = BikeRise(Pl, &G, &F0), Down = Pl.ActLen - Rise, Lie = BikeLie / FMath::Max(0.1f, Pl.A.AnimRate);
			const FPFAnim* GA = Rise > 0.f ? S.Anims.Find(G) : nullptr;
			if (GA && Pl.ActT >= Down) return Pl.ActT < Down + Lie ? Frame(Tk, A->N - 1) : Frame(G, Spread(F0, GA->N - 1, (Pl.ActT - Down - Lie) / FMath::Max(0.05f, Rise - Lie)));
			return Pl.ActT < BikeLead ? Frame(Tk, Spread(3, A->Ev, Pl.ActT / BikeLead)) : Frame(Tk, Spread(A->Ev, A->N - 1, (Pl.ActT - BikeLead) / FMath::Max(0.1f, (GA ? Down : Pl.ActLen) - BikeLead)));
		}
		if (const FPFAnim* A = S.FindAnim(Pl.Clip, Pl.Index, &Tk)) return Frame(Tk, Spread(Pl.Clip == TEXT("bicycle") ? 1 : 0, A->N - 1, Pl.ActT / FMath::Max(0.1f, Pl.ActLen)));
	}
	if (Pl.Act == EPFAct::Clip && Pl.Clip == TEXT("gk_punch"))
	{
		FName Tk;
		if (const FPFAnim* A = S.FindAnim(TEXT("gk_punch"), Pl.Index + Pl.ActN, &Tk))
			return Pl.ActT < 0.25f ? Frame(Tk, Spread(2, 6, Pl.ActT / 0.25f)) : Frame(Tk, Spread(7, A->N - 1, (Pl.ActT - 0.25f) / FMath::Max(0.1f, Pl.ActLen - 0.25f)));
	}
	if (Pl.Act == EPFAct::Dive && (Pl.Clip == TEXT("gk_tip") || Pl.Clip == TEXT("gk_parry")))
	{
		FName Tk;   // these start as his hand meets the ball
		// v0.17 anim-moves: a take drawn ending on the grass is followed by the get-up from the frame that matches how it ends
		// (the clip was made longer by as much: GkRiseTime); he no longer pops up into his ready stance
		const float Rise = GkRiseTime(Pl);
		if (const FPFAnim* A = S.FindAnim(Pl.Clip, Pl.Index + Pl.ActN, &Tk))
		{
			if (Rise > 0.f && Pl.ActT >= Pl.ActLen - Rise)
			{
				int32 F0 = 0;
				const FName G = GkGetupFor(S, S.Get(EPFDir::S, FPFSpriteSet::AnimFrame(Tk, A->N - 1)), &F0);
				if (const FPFAnim* GA = G.IsNone() ? nullptr : S.Anims.Find(G)) return Frame(G, Spread(F0, GA->N - 1, (Pl.ActT - (Pl.ActLen - Rise)) / Rise));
			}
			return Frame(Tk, Spread(Pl.Clip == TEXT("gk_tip") ? FMath::Max(0, A->Ev) : 0, A->N - 1, Pl.ActT / FMath::Max(0.1f, Pl.ActLen - Rise)));
		}
	}
	// v0.17 -pfgkmoves: the dive at the forward's feet drawn at last (gkm_smother): out toward the ball (the game's dive travel
	// carries him: the drawing's own travel was taken out of the atlas), down where he lands, then the get-up that starts
	// the way he lies (from its matching frame), with the ball or without it
	if (Pl.Act == EPFAct::Dive && Pl.Clip == TEXT("gk_smother") && Pl.bKeeper && PFGkMoves::On())
	{
		const float Sx = Proj.DirToScreen(Pl.DiveDir.IsNearlyZero() ? Pl.Facing : Pl.DiveDir).X;
		const FName Tk = PFGkMoves::Take(S, TEXT("gk_smother"), S.Id.Contains(TEXT("back")) ? Sx < 0.f : Sx > 0.f);
		if (const FPFAnim* A = Tk.IsNone() ? nullptr : S.Anims.Find(Tk))
		{
			const float T = Pl.ActT, Len = FMath::Max(0.5f, Pl.ActLen), Fl = 0.3f;
			const int32 Ev = FMath::Clamp(A->Ev >= 0 ? A->Ev : A->N / 2, 1, A->N - 1);
			int32 F0 = 0;
			const FName G = GkGetupFor(S, S.Get(EPFDir::S, FPFSpriteSet::AnimFrame(Tk, A->N - 1)), &F0);
			const FPFAnim* GA = G.IsNone() ? nullptr : S.Anims.Find(G);
			const float Rise = GA ? FMath::Min(0.15f + 0.45f * float(GA->N - 1 - F0) / float(FMath::Max(1, GA->N - 1)), Len - Fl - 0.1f) : 0.f;
			if (T < Fl) return Frame(Tk, Spread(0, Ev, T / Fl));
			if (!GA || T < Len - Rise) return Frame(Tk, Spread(Ev, A->N - 1, (T - Fl) / FMath::Max(0.05f, Len - Rise - Fl)));
			return Frame(G, Spread(F0, GA->N - 1, (T - (Len - Rise)) / FMath::Max(0.05f, Rise)));
		}
	}
	// the smother: with the ball won, down on it and up with it (takes 07 and 09, then the curled get-up); else a spread block
	// (the takes' run-up is skipped: he is at the man's feet already)
	if (Pl.Act == EPFAct::Dive && Pl.Clip == TEXT("gk_smother") && S.Anims.Contains(TEXT("gk_smother_09")))
	{
		const float T = Pl.ActT, Len = Pl.ActLen;
		if (Ball.Owner == Pl.Index && bKeeperHands)
		{
			const bool bA = Pl.ActN % 2 == 0;
			const FName Tk(bA ? TEXT("gk_smother_07") : TEXT("gk_smother_09"));
			const int32 F0 = bA ? 8 : 5, Lie = bA ? 11 : 8, N = S.Anims[Tk].N;
			const float Up0 = Len - 0.65f, Stand0 = Len - 0.1f;
			if (T < 0.22f) return Frame(Tk, Spread(F0, Lie, T / 0.22f));
			if (T < Up0) return Frame(Tk, Spread(Lie, N - 1, (T - 0.22f) / FMath::Max(0.05f, Up0 - 0.22f)));
			if (T < Stand0) if (const FPFAnim* GA = S.Anims.Find(TEXT("gk_getup_01"))) return Frame(TEXT("gk_getup_01"), Spread(0, GA->N - 1, (T - Up0) / (Stand0 - Up0)));
			if (const FPFAnim* C = S.Anims.Find(TEXT("gk_catch"))) return Frame(TEXT("gk_catch"), C->N - 1);
		}
		else
		{
			static const int32 Blocks[] = { 5, 0, 6, 1, 8, 2, 3, 4 };
			const int32 B = Blocks[(Pl.Index + Pl.ActN) % UE_ARRAY_COUNT(Blocks)];
			const FName Tk(*FString::Printf(TEXT("gk_smother_%02d"), B));
			if (const FPFAnim* A = S.Anims.Find(Tk))
			{
				if (B < 5) return Frame(Tk, Spread(0, A->N - 1, T / FMath::Max(0.1f, Len)));
				if (T < 0.15f) return Frame(Tk, Spread(7, 11, T / 0.15f));
				if (T < Len - 0.2f) return Frame(Tk, Spread(11, A->N - 1, (T - 0.15f) / FMath::Max(0.05f, Len - 0.35f)));
				return Frame(Tk, 11 - Spread(0, 4, (T - Len + 0.2f) / 0.2f));
			}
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
			const FPFAnim* A = bDive && Pl.bOneHand ? S.FindAnim(Pl.Clip.ToString().Contains(TEXT("high")) ? TEXT("gk_dive_one_high") : TEXT("gk_dive_one_low"), Pl.Index + Pl.ActN, &Take) : nullptr;
			// v0.16: the take KeeperAI picked for this dive (PickDiveTake: by height, reach and pace; never the same twice running)
			if (!A && bDive && !Pl.KickAnim.IsNone()) if (const FPFAnim* KA = S.Anims.Find(Pl.KickAnim)) { A = KA; Take = Pl.KickAnim; }
			if (!A) A = S.FindAnim(*AN, Seed, &Take);
			const FGround* G = A ? FindGround(Take, S) : nullptr;
			if (A && G)
			{
				const bool bHeld = bDive && Ball.Owner == Pl.Index && bKeeperHands;
				const FRest& R = !bDive ? FallRest : bHeld ? DiveHeld : Pl.bRestAdded ? DiveParried : DiveMissed;
				const float T = Pl.ActT, Len = Pl.ActLen, Fl = bDive ? PDiveFlight(Pl) : FallFlight;
				// v0.18 -pfgkgetball candidate: after a diving catch he gets up holding the ball (gk_getball: the candidate's take
				// that starts lying the way his dive ends), over GetBallRise (OnDiveTouch made the dive as much longer)
				const TArray<FName>* GBPool = bHeld && S.Id != TEXT("PK1") && !GkOldMotion() ? PFAnim18::GetBallPool(S, Pl.Clip.ToString().Contains(TEXT("high"))) : nullptr;
				const float RUp = GBPool ? PFAnim18::GetBallRise : R.GetUp;
				const float GetUp0 = Len - RUp - R.Stand, Stand0 = Len - R.Stand;
				if (T < Fl) return Frame(Take, Spread(G->Start, G->Land, T / Fl));
				if (T < GetUp0) return Frame(Take, Spread(G->Land, G->GetUp - 1, (T - Fl) / FMath::Max(0.05f, GetUp0 - Fl)));
				if (T < Stand0)
				{
					// v0.10.2: a keeper who missed it gets up with one of the owner's get-up takes (drawn front-on like the dive);
					// v0.10.3 (E04): so does one who held it (land, lie, get up, then stand with it)
					FName GT;
					if (bDive && A->Off22 >= 0)   // v0.21 gkdive22: up the way he lies, drawn for this side (with the ball at his chest if he has it)
					{
						GT = bHeld ? FName(TEXT("gk_getball22_a")) : (Pl.ActN & 1) ? FName(TEXT("gk_getup22_a")) : FName(TEXT("gk_getup22_b")); Pl.RiseDrop = 0.f; Pl.RiseOff = FVector2D::ZeroVector;
						if (const FPFAnim* GA = S.Anims.Find(GT))
						{
							const float Up = (T - GetUp0) / FMath::Max(0.05f, RUp);
							if (const FVector2D* Mt = GA->Meet22.Find(FName(*(Take.ToString() + (Proj.DirToScreen(Pl.DiveDir).X >= 0.f ? TEXT("_dr") : TEXT("_dl")))))) Pl.RiseOff = *Mt * (1.f - FMath::SmoothStep(0.f, 0.7f, Up));
							return Frame(GT, Spread(0, GA->N - 1, Up));
						}
					}
					if (GBPool)
					{
						const FName LieN = FPFSpriteSet::AnimFrame(Take, FMath::Max(0, G->GetUp - 1)), LieD(*(LieN.ToString() + TEXT("_dl")));
						const bool bD2 = Dive2Take(Pl) != nullptr && S.Has(LieD);
						int32 Fb = 0; static const bool bHe = PF::Ship(TEXT("heldend"));   // v0.19.5: from the frame that matches how he lies, his head at its end
						const FName GB = GkGetupFor(S, S.Get(EPFDir::S, bD2 ? LieD : LieN), bHe ? &Fb : nullptr, GBPool); Fb = FMath::Min(Fb, 5);
						if (const FPFAnim* GA = GB.IsNone() ? nullptr : S.Anims.Find(GB)) return Frame(GB, Spread(Fb, GA->N - 1, (T - GetUp0) / FMath::Max(0.05f, RUp)));
					}
					// v0.11.4, round 5: after a held ball or a collapse he rises from the curled lie, else from the flat one; after a
					// parried dive too (the character-1 dives end lying down)
					const bool bPK = S.Id == TEXT("PK1");
					// v0.17 anim-moves: the get-up that starts lying the way his dive ended (the four takes roll him over two
					// ways; by the player it was half the time the other way round: a snap of 47-60 texels as it began)
					// (a parried dive got up with its take's own last frames, which end on one knee in most front takes and
					// on the grass in others: the ready stance popped up out of them; now those get up with a get-up take too)
					const FPFFrame& End = S.Get(EPFDir::S, FPFSpriteSet::AnimFrame(Take, A->N - 1));
					if (bDive && !bPK && !GkOldMotion() && (!Pl.bRestAdded || (End.bRect && End.Px.Y < 72.f)))
					{
						int32 F0 = 0;   // (from the get-up frame that matches: some dives end already up on a knee)
						// v0.17 merge: a -pfgkdive2 dive with a ground path gets up from a get-up's first frame (each is drawn on the
						// landing's ground point, gkdive2_check.py M5; a later frame is not), picked against the frame he lies in
						const FName LieN = FPFSpriteSet::AnimFrame(Take, FMath::Max(0, G->GetUp - 1)), LieD(*(LieN.ToString() + TEXT("_dl")));
						const bool bD2 = Dive2Take(Pl) != nullptr && S.Has(LieD);
						static const bool bEnd = PF::Ship(TEXT("getup194"));   // v0.19.4: the head stays at its end (GkGetupFor), from the frame that matches
						Pl.RiseDrop = 0.f; float Dp = 0.f;
						GT = GkGetupFor(S, S.Get(EPFDir::S, bD2 ? LieD : LieN), bD2 && !bEnd ? nullptr : &F0, nullptr, bD2 && bEnd, &Dp);
						if (bD2 && bEnd) Pl.RiseDrop = Dp * (1.f - FMath::Clamp((T - GetUp0) / FMath::Max(0.05f, RUp * 0.7f), 0.f, 1.f));
						if (const FPFAnim* GA = GT.IsNone() ? nullptr : S.Anims.Find(GT)) return Frame(GT, Spread(F0, GA->N - 1, (T - GetUp0) / FMath::Max(0.05f, RUp)));
					}
					if (bDive && (!Pl.bRestAdded || bPK)) if (const FPFAnim* GA = S.FindAnim(TEXT("gk_getup"), bPK ? (bHeld || Take == TEXT("gk_dive_low_00") ? 1 : 0) : Pl.Index, &GT))
						return Frame(GT, Spread(0, GA->N - 1, (T - GetUp0) / FMath::Max(0.05f, RUp)));
					return Frame(Take, Spread(G->GetUp, A->N - 1, (T - GetUp0) / FMath::Max(0.05f, RUp)));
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
	// v0.11.4: a keeper reading a shot drops into his set stance and holds it
	if (Pl.bKeeper && Pl.SetT > 0.f && Spd < 2.5f)
	{
		FName Tk;
		if (const FPFAnim* A = S.FindAnim(TEXT("gk_set"), Pl.Index + Pl.ActN, &Tk)) return Frame(Tk, FMath::Min(A->N - 1, int32(Pl.SetT / 0.04f)));
	}
	// the pad's pass being held: the leg winds up with the bar (f02 after 0.08 s, f03 after 0.20 s)
	// v0.10.1: Ev-3 then Ev-2 of the direction drawn (the wind-up's first frame is Ev-2, so the release carries on from it)
	const bool bP22 = !Pl.bKeeper && PFRun22::Passes() && S.Anims.Contains(TEXT("shot22_pass"));   // v0.21.4: he keeps running while the bar fills; standing he draws his foot back
	if (bP22 && bPassCharging && ChargeOwner == Pl.Index && Ball.Owner == Pl.Index && Spd < 1.f && PassHoldT >= 0.08f) return Frame(TEXT("shot22_pass"), PassHoldT >= 0.20f ? 2 : 1);
	if (!bP22 && bPassCharging && ChargeOwner == Pl.Index && Ball.Owner == Pl.Index && Spd < 3.f && PassHoldT >= 0.08f)
		if (const FPFAnim* A = S.Anims.Find(TEXT("pass")))
		{
			if (S.bLegacy) return Frame(TEXT("pass"), FMath::Min(A->N - 1, PassHoldT >= 0.20f ? 3 : 2));
			if (S.DirOff(TEXT("pass"), Slot) <= KickMaxOff)
				return Frame(TEXT("pass"), FMath::Clamp(S.EvFor(TEXT("pass"), Slot) - (PassHoldT >= 0.20f ? 2 : 3), 0, A->N - 1));
		}
	// a kick's follow-through finishing while he stands or jogs; v0.10.1: at any speed for the first 0.15 s after the lock
	// (a passer on the move used to snap to the run cycle before his leg had swung)
	if (!Pl.PresClip.IsNone() && (Spd < 2.5f || (!S.bLegacy && (Pl.PresT - Pl.PresT0 < FollowAnySpeed || PFRun22::IsStrike(Pl.KickAnim)))) && !Pl.bCharging)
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
					if (PFRun22::IsStrike(Take)) { const FName F22 = PFRun22::Strike(S, Take, Pl.PresT, KickLead(*K), Spd < 1.f, bDone); if (!bDone) { bHandled = true; return F22; } }   // v0.21.3
					else {
					const int32 F = KickFrame(*K, *A, S.EvFor(Take, Slot), Pl.PresT, bDone);
					if (!bDone) return Frame(Take, F); }
				}
		}
	// v0.14.1: the owner's approved first touch, from its contact as the ball reaches him
	if (Pl.TouchT > 0.f && Ball.Owner == Pl.Index && Spd < 5.5f)
	{
		FName Tk;
		if (!Pl.bKeeper && PFRun22::Passes() && S.Anims.Contains(TEXT("shot22_trap"))) { const FName F22 = PFRun22::Trap(S, 0.8f - Pl.TouchT, Spd < 1.f); if (!F22.IsNone()) { bHandled = true; return F22; } }   // v0.21.4
		else if (const FPFAnim* A = S.FindAnim(TEXT("first_touch"), Pl.Index + Pl.ActN, &Tk)) return Frame(Tk, Spread(FMath::Max(0, S.EvFor(Tk, Slot)), A->N - 1, 1.f - Pl.TouchT / 0.8f));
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
		// v0.11.4: giving ground to him, he backpedals (drawn facing the man: Draw)
		if (Spd > 1.2f && FVector2D::DotProduct(Pl.Vel, P[Ball.Owner].Pos - Pl.Pos) < -0.5f * Spd * FVector2D::Distance(Pl.Pos, P[Ball.Owner].Pos))
			if (const FPFAnim* A = S.FindAnim(TEXT("backpedal"), Pl.Index, &Tk)) return Frame(Tk, FMath::Min(A->N - 1, int32(FMath::Frac(Pl.Gait) * A->N)));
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
	// v0.11.4: holding a man off with the ball at his feet; and, standing with the play far away, the approved idles: now and
	// then a breath (only when he faces the camera, as it is drawn), hands on knees late on, a keeper shouting at his back line
	if (Spd < 1.2f && !Pl.bKeeper && Ball.Owner == Pl.Index)
		for (const FPFPlayer& O : P)
			if (O.Team != Pl.Team && !O.bSentOff && FVector2D::DistSquared(O.Pos, Pl.Pos) < 1.8f * 1.8f)
			{
				FName Tk;
				if (const FPFAnim* A = S.FindAnim(TEXT("shield"), Pl.Index, &Tk)) return Frame(Tk, int32(Pl.PresT / FMath::Max(0.05f, A->Dt)) % A->N);
				break;
			}
	if (Spd < 0.35f && Phase == EPFPhase::Play && Ball.Owner != Pl.Index && P.IsValidIndex(Pl.Index))
	{
		FName Tk;
		const float BallD = FVector2D::Distance(Pl.Pos, PV2(Ball.Pos));
		auto Now = [&](const TCHAR* An, float Every, float For) -> const FPFAnim* { return FMath::Fmod(ReplayClock + Pl.Index * 2.3f, Every) < For ? S.FindAnim(An, Pl.Index, &Tk) : nullptr; };
		if (Pl.bKeeper) { if (BallD > 30.f) if (const FPFAnim* A = Now(TEXT("gk_shout"), 15.f, 1.3f)) return Frame(Tk, FMath::Min(A->N - 1, int32(FMath::Fmod(ReplayClock + Pl.Index * 2.3f, 15.f) / FMath::Max(0.05f, A->Dt)))); }
		else
		{
			if (MatchClock > 70.f && BallD > 25.f) if (const FPFAnim* A = Now(TEXT("tired"), 11.f, 3.4f)) return Frame(Tk, int32(ReplayClock / FMath::Max(0.05f, A->Dt)) % A->N);
			if (Slot <= 2 || Slot >= 22) if (const FPFAnim* A = Now(TEXT("idle_anim"), 6.f, 1.1f)) return Frame(Tk, FMath::Min(A->N - 1, int32(FMath::Fmod(ReplayClock + Pl.Index * 2.3f, 6.f) / FMath::Max(0.05f, A->Dt))));
		}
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
	static const FRest DiveHeldOld = { 0.60f, 0.25f, 0.20f };   // -pfoldatmos: v0.10.2's timing (the A/B sim stays exact)
	const FRest& R = bHeld ? (bOldAtmos ? DiveHeldOld : DiveHeld) : DiveParried;
	K.ActLen = FMath::Max(K.ActT, PDiveFlight(K)) + R.Lie + R.GetUp + R.Stand - (bHeld ? 0.f : 0.1f * Reb25K());   // v0.25 gkreb25: he lies a tenth of a second less after a parry
	// v0.18 -pfgkgetball candidate: his get-up with the ball takes GetBallRise (PresentPose), so the dive is as much longer
	if (bHeld && K.bKeeper && !GkOldMotion() && Sets.IsValidIndex(K.SpriteSet) && Sets[K.SpriteSet].Id != TEXT("PK1") && PFAnim18::GetBallPool(Sets[K.SpriteSet], K.Clip.ToString().Contains(TEXT("high")))) K.ActLen += FMath::Max(0.f, PFAnim18::GetBallRise - R.GetUp);
	K.bRestAdded = !bHeld;
	// v0.19.5 test only (-pfglovelog): at the save, how far the ball is drawn from his gloves, in sprite texels
	static const bool bGl = FParse::Param(FCommandLine::Get(), TEXT("pfglovelog"));
	if (bGl && K.bKeeper && Sets.IsValidIndex(K.SpriteSet))
	{
		bool bM = false; FName Ps; uint8 Sl = 0; const FPFSpriteSet& S = Sets[K.SpriteSet];
		if (GkDrawnFrame(K, bM, Ps, &Sl))
		{
			const float Tex = Proj.Az.Size() * HeightScale * PlayerHeightM / 64.f / FMath::Max(0.25f, S.Texels); FPFProjection Pv = Proj; Pv.Az *= HeightScale;
			const FVector2D Bo = (Pv.ToAtlas(Ball.Pos) - Proj.GroundToAtlas(GkDrawPos(K))) / Tex, Go = GkHoldAt(S, Ps, EPFDir(Sl), bM, &K) - FVector2D(0.f, DiveLiftNow(K));
			UE_LOG(LogPF, Display, TEXT("PFGLOVE %s %s side %d ball %.0f %.0f glove %.0f %.0f off %.0f z %.2f t %.2f lift %.0f meet %.2f %.2f at %.2f"), bHeld ? TEXT("held") : TEXT("parried"), *Ps.ToString(), Proj.DirToScreen(K.DiveDir).X >= 0 ? 1 : -1, Bo.X, Bo.Y, Go.X, Go.Y, FVector2D::Distance(Bo, Go), Ball.Pos.Z, K.ActT, K.DiveLift, K.DiveMeet.X, K.DiveMeet.Y, K.DiveMeetT);
		}
	}
	// v0.10.3 (fable_iss_advice_v3 P1.4): a diving save is an event - a beat's freeze; a parry keeps the crowd up while the
	// rebound is live, a catch gets a round of applause (and the crowd settles as he holds it)
	if (!bOldAtmos)
	{
		HitStop = FMath::Max(HitStop, 0.05f);
		if (bHeld) Sfx.Add(TEXT("crowd_clap")); else HeatSaveT = 2.f;
	}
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
		Pl.TouchT = FMath::Max(0.f, Pl.TouchT - Ds);
		if (Pl.Act != EPFAct::None || Ball.Owner == Pl.Index) Pl.TurnT = 0.f;
		else if (Pl.TurnT <= 0.f && S > 3.f && FVector2D::DotProduct(Pl.Facing, Pl.TurnRef) < -0.5f && Sets.IsValidIndex(Pl.SpriteSet)
			&& !bOldAnims && Sets[Pl.SpriteSet].FindAnim(TEXT("turn"), 0, nullptr))
		{ Pl.TurnT = TurnLen; Pl.TurnFrom = Pl.TurnRef; ++TurnCount; }
		// v0.11.4: turning back on himself with the ball is a drag-back or a cut (a feint's own take plays on)
		Pl.SkillT = Ball.Owner == Pl.Index ? FMath::Max(0.f, Pl.SkillT - Ds) : 0.f;
		if (Ball.Owner == Pl.Index && !Pl.bKeeper && Pl.Act == EPFAct::None && Pl.SkillT <= 0.f && Phase == EPFPhase::Play && FVector2D::DotProduct(Pl.Facing, Pl.TurnRef) < -0.5f)
		{
			Pl.SkillAnim = FMath::RoundToInt(ReplayClock) % 3 ? TEXT("skill_dragback") : TEXT("skill_cut");
			Pl.SkillLen = Pl.SkillT = 0.5f; Pl.bSkillTurn = true; Pl.TurnFrom = Pl.TurnRef;
		}
		Pl.SetT = Pl.bKeeper && Pl.ReactWait != 0.f && Pl.Act == EPFAct::None ? Pl.SetT + Ds : 0.f;
		if (Pl.bKeeper) GkStandTick(Pl, Ds); else { Run22Tick(Pl, Ds); Tackle23Tick(Pl, Ds); }   // v0.21.2, v0.21.3, v0.23
		Pl.bJog = !Pl.bKeeper && (Pl.bJog ? S < 4.9f : S < 4.3f);
		Pl.TurnRef = PSafeN(FMath::Lerp(Pl.TurnRef, Pl.Facing, 1.f - FMath::Exp(-Ds / 0.3f)), Pl.Facing);
		// v0.10.1 (P8): which locomotion take is drawn, with hysteresis so a man hovering at a threshold does not flip
		// between two takes every frame: walk/run at 2.2 m/s and dribble/run at 5.5 m/s +-0.3; sprint in at 0.90 of top
		// speed (sprint held), out at 0.80, and a sprint/run switch only after 0.25 s in the take
		{
			const uint8 B = Pl.LocoBand; const float Top = Pl.A.MaxSpeed;
			const bool bOwn = Ball.Owner == Pl.Index;
			uint8 NB;
			// v0.19.3: the pace he is drawn at follows his speed only once it has settled: a man who pulls up from a jog went
			// through a run, a walk and a stand in three or four frames, and one at a threshold went to and fro (the audit:
			// some 25 such flashes a minute for each man)
			static const bool bSmooth = PF::Ship(TEXT("smooth193"));
			if (bSmooth && !Pl.bKeeper)
			{
				const uint8 M = Pl.MoveSt;
				uint8 W;
				if (M == 0 ? S < 0.6f : S < 0.35f) W = 0;
				else if (M <= 1 ? S < 2.5f : S < 1.9f) W = 1;
				else if (bOwn && (M == 5 ? S < 5.8f : S < 5.2f)) W = 5;
				else if (Pl.bSprint && S > Top * (M == 4 ? 0.80f : 0.90f)) W = 4;
				else if (M <= 2 ? S < 5.f : S < 4.2f) W = 2;
				else W = 3;
				Pl.MoveT += Ds;
				if (W != Pl.MoveWant) { Pl.MoveWant = W; Pl.MoveWantT = 0.f; } else Pl.MoveWantT += Ds;
				if (M == 255 || Pl.Act != EPFAct::None) { Pl.MoveSt = W; Pl.MoveT = 9.f; }
				else if (W != M)
				{
					// off the mark at once once he is really going; a change of pace after it has held for a moment
					const bool bGo = M == 0 && S > 2.2f, bTouch = W == 5 || M == 5;
					const float Need = bGo ? 0.f : bTouch ? 0.05f : M >= 2 && W == 1 ? 0.14f : 0.1f;
					if (Pl.MoveWantT >= Need && (bGo || Pl.MoveT > 0.22f || (W == 0 && S < 0.1f && Pl.MoveT > 0.12f))) { Pl.MoveSt = W; Pl.MoveT = 0.f; }
				}
				static const uint8 BandOf[6] = { 0, 0, 1, 1, 2, 3 };
				NB = BandOf[Pl.MoveSt]; Pl.bJog = Pl.MoveSt == 2;
				if (NB != B) { Pl.LocoBand = NB; Pl.BandT = 0.f; } else Pl.BandT += Ds;
				continue;
			}
			if (B == 0 ? S < 2.5f : S < 1.9f) NB = 0;
			else if (bOwn && (B == 3 ? S < 5.8f : S < 5.2f)) NB = 3;
			else NB = (!Pl.bKeeper && Pl.bSprint && S > Top * (B == 2 ? 0.80f : 0.90f)) ? 2 : 1;
			if (B != 255 && NB != B && ((B == 1 && NB == 2) || (B == 2 && NB == 1)) && Pl.BandT < 0.25f) NB = B;
			if (NB != B) { Pl.LocoBand = NB; Pl.BandT = 0.f; }
			else Pl.BandT += Ds;
		}
	}
	TkOwner = Ball.Owner;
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
				CamCenter = Proj.ToAtlas(FVector(Gx + 8.f * In, 0.f, 0.f)); CamFocusS = CamCenter; CamVel = FVector2D::ZeroVector;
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
				static const float At[] = { 0.35f, 0.6f, 1.0f, 1.6f, 2.0f, 2.7f, 3.4f, 4.5f, 5.5f, 6.5f, 7.6f, 8.6f, 9.5f, 10.6f, 11.6f, 12.5f };   // v0.10.3: the longer replay
				for (int32 k = 0; k < UE_ARRAY_COUNT(At); ++k)
					if (GoalShotT < At[k] && PhaseT >= At[k]) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ps_goal_%02d_%02d.png"), NG, k), false, false);
				GoalShotT = PhaseT;
			}
			else if (GoalShotT >= 0.f) { GoalShotT = -1.f; ++NG; }
		}
	}
	// v0.11.4 test hook: -pfclipdrill=S plays a rare action every S seconds next to the ball, to look at its frames
	{
		static float Every = -1.f, Acc = 0.f; static int32 N = 0;
		if (Every < 0.f) { Every = 0.f; FParse::Value(FCommandLine::Get(), TEXT("pfclipdrill="), Every); }
		if (Every > 0.f && Phase == EPFPhase::Play && (Acc += Ds) > Every)
		{
			static const TCHAR* Cl[] = { TEXT("gk_punch"), TEXT("gk_tip"), TEXT("header_dive"), TEXT("bicycle"), TEXT("volley"), TEXT("gk_smother"), TEXT("gk_parry") };
			const FString Nm(Cl[N % UE_ARRAY_COUNT(Cl)]);
			const bool bK = Nm.StartsWith(TEXT("gk_"));
			int32 W = -1; for (const FPFPlayer& Q : P) if (Q.bKeeper == bK && Q.Act == EPFAct::None && Q.Index != Ball.Owner && Q.Index != Human && !Q.bSentOff) { W = Q.Index; break; }
			if (W >= 0)
			{
				Acc = 0.f; ++N; FPFPlayer& Q = P[W]; const FVector2D Was = Q.Pos;
				Q.Pos = PV2(Ball.Pos) + FVector2D(2.5f, 2.5f); Q.Vel = FVector2D::ZeroVector;
				StartClip(Q, FName(*Nm));
				if (bK && Nm != TEXT("gk_punch")) { Q.Act = EPFAct::Dive; Q.DiveDir = Nm == TEXT("gk_smother") ? FVector2D(0, 0.1f) : FVector2D::ZeroVector; }
				Q.NoTouch = 1.5f; (void)Was;
			}
		}
	}
	// v0.11.4 test hook: -pfactshots=N captures N of each rare event every 0.1 s (ps_act_<clip>_<n>_<frame>): the ball going
	// out, smothers, punches, tip-overs, parries, volleys, overhead kicks, diving headers and skill moves; -pffoulx=N starts
	// the pad side with N red crosses
	{
		static int32 Want = -1, Who = -1, Fr = 0; static float T = 0.f; static FString Nm; static TMap<FString, int32> Got;
		if (Want < 0) { Want = 0; FParse::Value(FCommandLine::Get(), TEXT("pfactshots="), Want); FParse::Value(FCommandLine::Get(), TEXT("pffoulx="), FoulX); }
		if (Want > 0)
		{
			static const TSet<FName> Rare = { TEXT("gk_smother"), TEXT("gk_punch"), TEXT("gk_tip"), TEXT("gk_parry"), TEXT("volley"), TEXT("bicycle"), TEXT("header_dive") };
			T -= Dt;
			auto Begin = [&](const FString& N, int32 W) { int32& G0 = Got.FindOrAdd(N); if (G0 >= Want) return; ++G0; Nm = FString::Printf(TEXT("%s_%d"), *N, G0); Who = W; Fr = 0; T = 0.f; };
			if (Who == -1)
			{
				if (Phase == EPFPhase::Out && PhaseT < 0.1f) Begin(Restart == EPFRestart::ThrowIn ? TEXT("outthrow") : Restart == EPFRestart::Corner ? TEXT("outcorner") : TEXT("outgoalkick"), -2);
				else if (Phase == EPFPhase::Play) for (const FPFPlayer& Q : P)
				{
					if (Q.Act != EPFAct::None && Q.ActT < 0.06f && Rare.Contains(Q.Clip)) { Begin(Q.Clip.ToString(), Q.Index); if (Who != -1) break; }
					if (Q.SkillT > 0.f && Q.SkillT > Q.SkillLen - 0.06f) { Begin(Q.SkillAnim.ToString(), Q.Index); if (Who != -1) break; }
				}
			}
			const bool bOutCap = Who == -2;
			if (Who != -1 && T <= 0.f)
			{
				FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ps_act_%s_%02d.png"), *Nm, Fr), false, false);
				T = bOutCap ? 0.5f : 0.08f;
				if (++Fr >= (bOutCap ? 16 : 14)) Who = -1;
			}
		}
	}
	// v0.17 anim-moves: a keeper's next take starts where the last one left him; an in-place take's planted foot holds
	const FSmoothDraw Between(*this);   // v0.25.1 smooth25: they hold a drawn foot, so they see him where he is drawn; and the recorder keeps him there
	for (FPFPlayer& Pl : P) { if (Pl.bKeeper) { GkSettle(Pl, Ds); GkGlovePre(Pl); GkDrawSettle(Pl, Ds); GkCatchBlend(Pl); } else BikeSettle(Pl, Ds); }   // v0.17 fix2: and the overhead kick's landing and get-up; the ball in his hands from take to take (v0.18: and into his gloves as he catches it)
	// the replay recorder: 40 snapshots a second of open play (and the first moments after the ball goes in)
	static const float RecHz = 40.f;
	static const int32 Cap = 250;   // v0.10.3: 6.25 s (the replay shows 5 s of build-up; was 170, 4.25 s)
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
		bInReplayDraw = true; SmoothReplay(true);
	}
	else bInReplayDraw = false;
	FSnap& Sn = Replay[ReplayIdx];
	Swap(P, Sn.P); Swap(Ball, Sn.Ball); Swap(bKeeperHands, Sn.bKeeperHands);
	if (!bIn) SmoothReplay(false);
	return true;
}

// ------------------------------------------------------------------------------------------------ the goal show
void FPFMatch::GoalStart(int32 ScoringTeam, bool bOwnGoal)
{
	GoalT = 0.f; GoalTeam = ScoringTeam; GoalHoldLogged = -1.f;
	GoalScoreWas[0] = Score[0]; GoalScoreWas[1] = Score[1]; GoalScoreWas[ScoringTeam]--;
	GoalScorer = (!bOwnGoal && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].Team == ScoringTeam) ? Ball.LastTouch : -1;
	GoalMinute = FMath::Max(1, FMath::CeilToInt(MatchClock));
	FString Sur = GoalScorer >= 0 ? P[GoalScorer].Setup.Name : FString(TEXT("OWN GOAL"));
	{ FString L, R; if (GoalScorer >= 0 && Sur.Split(TEXT(" "), &L, &R, ESearchCase::IgnoreCase, ESearchDir::FromEnd)) Sur = R; }
	GoalWho = FString::Printf(TEXT("%s  %s"), *MinuteLabel(), *Sur.ToUpper());   // v0.10.3 (E10): the HUD's minute tag reads the same
	// v0.10.3 (fable_iss_advice_v3 P1.5, ISS "Gomez 1 GOAL"): his surname and his tally under the letters
	if (GoalScorer >= 0) { const int32 G = ++P[GoalScorer].Goals; GoalTally = G == 1 ? Sur.ToUpper() + TEXT(" SCORES!") : FString::Printf(TEXT("%s  %d GOALS"), *Sur.ToUpper(), G); }
	else GoalTally = TEXT("OWN GOAL");
	GoalCeleb = int32(Score[0] * 7 + Score[1] * 13 + GoalMinute * 3);
	HitStop = FMath::Max(HitStop, 0.12f);   // real seconds: the net bulges, everything holds a beat
	bGoalSkippable = false; ReplayIdx = -1; FadeA = 0.f;
	for (FPFPlayer& Pl : P) { Pl.PresClip = NAME_None; Pl.PlantT = 0.f; }
	// v0.10.3 (play test E05: "for the whole 2 s after a goal the scorer and his team-mates stand still near the six-yard
	// box"): the run used to stop after 12 m (about 2 s, under the GOAL letters), only one or two mates reached him before
	// the replay, and everyone else froze. Now the scorer (or, for an own goal, the attacker nearest the ball) sprints to the
	// nearest corner flag, or to the near touchline in front of the crowd when the flag is far; the three nearest mates chase
	// and mob him; the rest of his side jog over or back; the beaten side holds its heads and then walks slowly back.
	CelebLead = GoalScorer;
	if (CelebLead < 0)
	{
		float Bd = 1e9f;
		for (const FPFPlayer& Q : P) if (Q.Team == ScoringTeam && !Q.bKeeper && !Q.bSentOff) { const float D = FVector2D::DistSquared(Q.Pos, PV2(Ball.Pos)); if (D < Bd) { Bd = D; CelebLead = Q.Index; } }
	}
	if (CelebLead >= 0)
	{
		FPFPlayer& S = P[CelebLead];
		const float Sy = FMath::Abs(S.Pos.Y) > 4.f ? FMath::Sign(S.Pos.Y) : -1.f;   // central: the near (camera) side
		const FVector2D Flag(FMath::Sign(S.Pos.X + 0.01f) * (PHalfLen - 2.5f), Sy * (PHalfWid - 2.5f));
		FVector2D To = Flag;
		if (FVector2D::Distance(Flag, S.Pos) > 28.f) To = FVector2D(S.Pos.X * 0.8f, -(PHalfWid - 2.f));   // far from the flag: to the crowd on the near touchline
		FVector2D Dir = PSafeN(To - S.Pos, FVector2D(0, -1));
		if (PF::Ship(TEXT("mob31")))   // v0.31: a long way from everybody he wheels round toward the two nearest of his, not away from them
		{
			float D1 = 1e9f, D2 = 1e9f; FVector2D M1 = S.Pos, M2 = S.Pos; for (const FPFPlayer& Q : P) if (Q.Team == ScoringTeam && Q.Index != CelebLead && !Q.bKeeper && !Q.bSentOff) { const float Dq = FVector2D::Distance(Q.Pos, S.Pos); if (Dq < D1) { D2 = D1; M2 = M1; D1 = Dq; M1 = Q.Pos; } else if (Dq < D2) { D2 = Dq; M2 = Q.Pos; } }
			if (D1 < 1e8f && D1 > 9.f) Dir = PSafeN(Dir * 0.5f + PSafeN((M1 + M2) * 0.5f - S.Pos, Dir), Dir);
		}
		static const bool bMob31 = PF::Ship(TEXT("mob31"));   // v0.31: a shorter run, and more of them after him: he was still alone when the replay came
		GoalRunTo = S.Pos + Dir * FMath::Min(bMob31 ? 15.f : 30.f, (float)FVector2D::Distance(To, S.Pos));
		GoalRunTo.X = FMath::Clamp(GoalRunTo.X, -PHalfLen + 1.5f, PHalfLen - 1.5f); GoalRunTo.Y = FMath::Clamp(GoalRunTo.Y, -PHalfWid + 1.5f, PHalfWid - 1.5f);
		S.Act = EPFAct::Celebrate; S.Clip = TEXT("celeb_run"); S.ActT = 0.f; S.ActLen = 99.f; S.PendingKick = EPFKick::None; S.bCharging = false;
		// v0.16: he sees it hit the net first (the camera holds on it, GoalNetHold), then wheels away
		if (!FParse::Param(FCommandLine::Get(), TEXT("pfoldgoalcut"))) { S.Clip = TEXT("celeb_wait"); S.ActT = -0.9f; }
		// the three nearest team-mates chase him and mob him; the others jog over (within 30 m) or head back to their half
		TArray<int32> Mates;
		for (const FPFPlayer& Q : P) if (Q.Team == ScoringTeam && Q.Index != CelebLead && !Q.bKeeper && !Q.bSentOff) Mates.Add(Q.Index);
		Mates.Sort([&](int32 A, int32 B) { return FVector2D::DistSquared(P[A].Pos, S.Pos) < FVector2D::DistSquared(P[B].Pos, S.Pos); });
		for (int32 k = 0; k < Mates.Num(); ++k)
		{
			FPFPlayer& Q = P[Mates[k]];
			Q.Act = EPFAct::Celebrate; Q.ActLen = 99.f; Q.PendingKick = EPFKick::None; Q.bCharging = false;
			if (k < (bMob31 ? 5 : 3)) { Q.Clip = TEXT("celeb_wait"); Q.ActT = -((bMob31 ? 0.05f + 0.08f * k : 0.25f + 0.2f * k)) - (FParse::Param(FCommandLine::Get(), TEXT("pfoldgoalcut")) ? 0.f : 0.9f); }
			else { Q.Clip = TEXT("celeb_jog"); Q.ActT = -(0.4f + 0.15f * (k % 4)); Q.bRestAdded = FVector2D::Distance(Q.Pos, S.Pos) < 30.f; }   // bRestAdded here: joins the group (else heads back)
		}
	}
	// the beaten side: the keeper (once up from his dive) and the outfielders hold their heads, staggered, then walk back slowly
	for (FPFPlayer& Q : P)
		if (Q.Team != ScoringTeam && !Q.bSentOff && Q.Act != EPFAct::Dive && Q.Act != EPFAct::Fall)
		{
			const float Near = FVector2D::Distance(Q.Pos, PV2(Ball.Pos));
			Q.Act = EPFAct::Celebrate; Q.Clip = TEXT("dejected"); Q.ActLen = 99.f; Q.PendingKick = EPFKick::None; Q.bCharging = false;
			Q.ActT = -(Q.Index % 4) * 0.12f - (Near > 25.f ? 0.6f : 0.f);   // a beat before the far ones react
			Q.Vel *= 0.3f;
		}
}

void FPFMatch::GoalScene(float Dt, const FPFPadInput& Pad)
{
	const float T0 = GoalT;
	GoalT = PhaseT;
	Highlight = FMath::Max(0.f, Highlight - Dt);
	if (PhaseT > (FParse::Param(FCommandLine::Get(), TEXT("pfoldgoalcut")) ? 1.5f : GoalNetHold)) bGoalSkippable = true;   // v0.16: never before the ball in the net has been seen
	// any button skips to the kick-off (after 1.5 s, so the press that scored can't)
	if (bGoalSkippable && PhaseT < GoalFade0 && (Pad.bPass || Pad.bShootPressed || Pad.bLob || Pad.bThrough || Pad.bSwitch)) { PhaseT = GoalFade0; GoalT = PhaseT; ReplayIdx = -1; }
	if (Quick35() && PhaseT > 3.f && PhaseT < GoalFade0) { PhaseT = GoalFade0; GoalT = PhaseT; ReplayIdx = -1; }   // v0.35: straight on
	// each letter lands with a little screen shake
	for (int32 i = 0; i < 4; ++i) { const float L = GoalLetters0 + 0.12f * i + 0.15f; if (T0 < L && GoalT >= L) { ShakeT = 0.f; ShakeAmp = 4.f; } }
	if (T0 < GoalScore0 + 0.3f && GoalT >= GoalScore0 + 0.3f) Sfx.Add(TEXT("crowd_goal"));   // the roar swells as the score ticks up
	BallPhysics(Dt);
	const FVector2D ScorerPos = P.IsValidIndex(CelebLead) ? P[CelebLead].Pos : PV2(Ball.Pos);
	// walking / jogging at Speed toward To (draws the locomotion takes: Gait advances with MovePlayers' cadence); true = there
	auto MoveTo = [&](FPFPlayer& Pl, FVector2D To, float Speed, float Stop) -> bool
	{
		const FVector2D D = To - Pl.Pos; const float Dist = D.Size();
		if (Dist < Stop) { Pl.Vel *= FMath::Exp(-Dt * 8.f); Pl.Pos += Pl.Vel * Dt; return true; }
		const FVector2D Dir = PSafeN(D);
		const float Want = Speed * FMath::Clamp(Dist / 1.5f, 0.3f, 1.f);
		const float Cur = Pl.Vel.Size();
		const float Sp = Cur < Want ? FMath::Min(Want, Cur + 12.f * Dt) : FMath::Max(Want, Cur - 10.f * Dt);
		Pl.Vel = Dir * Sp; Pl.Pos += Pl.Vel * Dt;
		Pl.Facing = PSafeN(FMath::Lerp(Pl.Facing, Dir, FMath::Min(1.f, Dt * 8.f)), Dir);
		const float Vr = Sp / HeightScale;
		Pl.Gait += (Sp < 2.2f ? 1.2f : FMath::Clamp(Vr / (0.8f + 0.44f * Vr), 1.3f, 1.95f)) * Dt;
		return false;
	};
	for (FPFPlayer& Pl : P)
	{
		if (Pl.bSentOff) continue;
		if (Pl.Act != EPFAct::Celebrate)
		{
			if (Pl.Act != EPFAct::None)
			{
				Pl.Vel *= FMath::Exp(-Dt * 6.f); Pl.Pos += Pl.Vel * Dt;
				Pl.ActT += Dt;
				if (Pl.ActT > Pl.ActLen)
				{
					OnActEnd(Pl); Pl.Act = EPFAct::None;
					// the beaten keeper (or a fallen defender), up from the ground, holds his head
					if (Pl.Team != GoalTeam) { Pl.Act = EPFAct::Celebrate; Pl.Clip = TEXT("dejected"); Pl.ActT = 0.f; Pl.ActLen = 99.f; }
				}
			}
			else if (Pl.bKeeper && Pl.Team == GoalTeam)
			{
				// the scorers' keeper walks back to his line, then turns to the play
				const FVector2D Line(-AttackDir(Pl.Team) * (PHalfLen - 1.5f), 0.f);
				if (MoveTo(Pl, Line, 1.6f, 1.f)) Pl.Facing = FVector2D(AttackDir(Pl.Team), 0);
			}
			else { Pl.Vel *= FMath::Exp(-Dt * 6.f); Pl.Pos += Pl.Vel * Dt; }
			continue;
		}
		Pl.ActT += Dt;
		const bool bLead = Pl.Index == CelebLead;
		if (Pl.Clip == TEXT("celeb_wait") && Pl.ActT >= 0.f) Pl.Clip = TEXT("celeb_run");
		if (Pl.Clip == TEXT("celeb_run"))
		{
			FVector2D To = GoalRunTo;
			if (!bLead)
			{
				// each chaser his own place round the scorer (a tight mob, under a metre), aimed a little ahead of him
				const float Ang = Pl.Index * 2.4f;
				const FVector2D Ahead = P.IsValidIndex(CelebLead) ? P[CelebLead].Vel * 0.35f : FVector2D::ZeroVector;
				To = ScorerPos + Ahead + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang) * 0.6f) * 0.9f;
			}
			const FVector2D D = To - Pl.Pos; const float Dist = D.Size();
			static const bool bMob31 = PF::Ship(TEXT("mob31")); const float Want = (bLead ? (bMob31 ? 6.4f : 7.6f) : bMob31 ? FMath::Clamp(8.4f + (Dist - 12.f) * 0.12f, 8.4f, 10.2f) : 8.4f) * FMath::Clamp(Dist / 2.f, 0.25f, 1.f);
			const bool bLeadDone = !P.IsValidIndex(CelebLead) || P[CelebLead].Clip == TEXT("celebrate") || ((P[CelebLead].Clip == TEXT("celeb_slide") || P[CelebLead].Clip == TEXT("celeb_dive")) && P[CelebLead].ActT > 0.9f);   // (v0.27: or he has come to rest on the grass)
			// v0.27: he comes in at a run and goes down on the grass (Celeb27: a slide or a dive), the others round him
			if (bLead && Pl.Vel.Size() > 4.f && (Dist < 3.2f || Pl.ActT > 3.6f) && Sets.IsValidIndex(Pl.SpriteSet) && Sets[Pl.SpriteSet].Anims.Contains(TEXT("tk23_slideup_R")))
				if (const int32 Ck = Celeb27()) { Pl.Clip = Ck == 1 ? TEXT("celeb_slide") : TEXT("celeb_dive"); Pl.ActT = 0.f; continue; }
			if ((bLead && (Dist < 0.5f || Pl.ActT > 4.3f)) || (!bLead && Dist < 0.6f && bLeadDone))
			{
				Pl.Clip = TEXT("celebrate"); Pl.ActT = bLead ? 0.f : 0.1f * (Pl.Index % 5);
				if (!bLead) Pl.Facing = PSafeN(ScorerPos - Pl.Pos, Pl.Facing);
				else Pl.Facing = FVector2D(0, -1);   // to the camera
				continue;
			}
			const FVector2D Dir = PSafeN(D);
			const float Cur = Pl.Vel.Size();
			const float Sp = FMath::Min(Want, Cur + 14.f * Dt);
			Pl.Vel = Dir * Sp; Pl.Pos += Pl.Vel * Dt; Pl.Facing = Dir;
			Pl.Gait += (Sp < 2.2f ? 1.2f : FMath::Clamp(Sp / 3.f, 1.3f, 2.3f)) * Dt;
		}
		else if (Pl.Clip == TEXT("celeb_slide") || Pl.Clip == TEXT("celeb_dive"))
		{
			Pl.Vel *= FMath::Exp(-Dt * (Pl.Clip == TEXT("celeb_slide") ? 2.3f : 3.6f)); Pl.Pos += Pl.Vel * Dt;
			Pl.Pos.X = FMath::Clamp((float)Pl.Pos.X, -PHalfLen - 1.f, PHalfLen + 1.f); Pl.Pos.Y = FMath::Clamp((float)Pl.Pos.Y, -PHalfWid - 1.f, PHalfWid + 1.f);
			if (Pl.ActT >= Celeb27Len(Pl.Clip)) { Pl.Clip = TEXT("celebrate"); Pl.ActT = 0.f; Pl.Facing = FVector2D(0, -1); }
		}
		else if (Pl.Clip == TEXT("celeb_jog"))
		{
			if (Pl.ActT < 0.f) { Pl.Vel *= FMath::Exp(-Dt * 6.f); Pl.Pos += Pl.Vel * Dt; continue; }
			if (Pl.bRestAdded)
			{
				// joins the group: jogs to 3-5 m from it, then celebrates facing it
				const float Ang = Pl.Index * 1.9f;
				const FVector2D To = ScorerPos + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang) * 0.7f) * (3.f + (Pl.Index % 3));
				if (MoveTo(Pl, To, 4.2f, 0.6f)) { Pl.Clip = TEXT("celebrate"); Pl.ActT = 0.15f * (Pl.Index % 4); Pl.Facing = PSafeN(ScorerPos - Pl.Pos, Pl.Facing); }
			}
			else
			{
				// too far to join: jogs back toward his own half
				const FVector2D To(-AttackDir(Pl.Team) * FMath::Clamp(FMath::Abs(Pl.Pos.X) * 0.5f, 6.f, 25.f), Pl.Pos.Y * 0.85f);
				MoveTo(Pl, To, 2.6f, 0.8f);
			}
		}
		else if (Pl.Clip == TEXT("dejected") || Pl.Clip == TEXT("dejected_walk"))
		{
			// the beaten side: hands on head for a moment (staggered), then a slow walk back toward halfway, stopping now and
			// then with his hands on his head again
			const float HoldFor = Pl.bKeeper ? 2.2f : 1.1f + 0.25f * (Pl.Index % 4);
			if (Pl.ActT < HoldFor) { Pl.Clip = TEXT("dejected"); Pl.Vel *= FMath::Exp(-Dt * 6.f); Pl.Pos += Pl.Vel * Dt; continue; }
			const bool bPause = FMath::Fmod(Pl.ActT - HoldFor + Pl.Index * 0.7f, 4.5f) > 3.4f;
			Pl.Clip = bPause ? TEXT("dejected") : TEXT("dejected_walk");
			const FVector2D To = Pl.bKeeper ? FVector2D(-AttackDir(Pl.Team) * (PHalfLen - 1.2f), 0.f)
				: FVector2D(-AttackDir(Pl.Team) * FMath::Clamp(FMath::Abs(Pl.Pos.X) * 0.45f, 8.f, 30.f), Pl.Pos.Y * 0.8f);
			if (bPause) { Pl.Vel *= FMath::Exp(-Dt * 8.f); Pl.Pos += Pl.Vel * Dt; }
			else if (MoveTo(Pl, To, Pl.bKeeper ? 1.0f : 1.25f, 0.8f)) Pl.Clip = TEXT("dejected");
		}
		else
		{
			Pl.Vel *= FMath::Exp(-Dt * 8.f); Pl.Pos += Pl.Vel * Dt;
			if (!bLead && Pl.Team == GoalTeam && P.IsValidIndex(CelebLead)) { Pl.Facing = PSafeN(ScorerPos - Pl.Pos, Pl.Facing); }
		}
	}
	// the mob keeps its shape round the scorer (no man standing inside him)
	if (P.IsValidIndex(CelebLead))
		for (FPFPlayer& A : P)
		{
			if (A.Index == CelebLead || A.Act != EPFAct::Celebrate || A.Team != GoalTeam || A.Clip != TEXT("celebrate")) continue;
			const FVector2D D = A.Pos - ScorerPos; const float L = D.Size();
			if (L < 0.6f) A.Pos = ScorerPos + PSafeN(D, FVector2D(FMath::Cos(A.Index * 2.4f), FMath::Sin(A.Index * 2.4f))) * 0.6f;
		}
	// the replay, from the recorder (drawn only; the sim never reads it). v0.10.3 (fable_iss_advice_v3 P1.5): the last
	// 5 s at 1x - the build-up, not just the finish - then the final 1.2 s again at 0.5x (was 2.4 s at 0.7x)
	ReplayIdx = -1;
	if (PhaseT >= GoalReplay0 && PhaseT < GoalFade0 && ReplayN > 4 && Replay.Num())
	{
		const int32 Cap = Replay.Num();
		auto At = [&](int32 i) -> FSnap& { return Replay[((ReplayHead - ReplayN + i) % Cap + Cap) % Cap]; };
		const float TEnd = At(ReplayN - 1).T, TStart = FMath::Max(At(0).T, TEnd - GoalReplayFull);
		const float U = PhaseT - GoalReplay0, Full = TEnd - TStart;
		const float Clock = U < Full ? TStart + U : FMath::Max(TStart, TEnd - GoalReplaySlow) + (U - Full) * GoalReplaySlowRate;
		if (Clock > TEnd) PhaseT = GoalFade0;
		else
		{
			int32 Best = 0;
			for (int32 i = 0; i < ReplayN; ++i) if (At(i).T <= Clock) Best = i;
			ReplayIdx = ((ReplayHead - ReplayN + Best) % Cap + Cap) % Cap;
			// v0.25.1 smooth25: and how far into the next one (the clock goes back for the slow part: no next one over that cut)
			ReplayNext = Best + 1 < ReplayN ? (ReplayIdx + 1) % Cap : -1;
			ReplayF = Best + 1 < ReplayN ? FMath::Clamp((Clock - At(Best).T) / FMath::Max(0.001f, At(Best + 1).T - At(Best).T), 0.f, 1.f) : 0.f;
		}
	}
	FadeA = PhaseT >= GoalFade0 ? FMath::Clamp((PhaseT - GoalFade0) / (GoalEnd - GoalFade0), 0.f, 1.f) : 0.f;
	if (PhaseT >= GoalEnd)
	{
		GoalT = -1.f; ReplayIdx = -1; ReplayN = 0; FadeA = 1.f;
		for (FPFPlayer& Pl : P) if (Pl.Act == EPFAct::Celebrate) { Pl.Act = EPFAct::None; Pl.Vel = FVector2D::ZeroVector; Pl.bRestAdded = false; }
		PlaceForKickoff(KickoffTeam);
		CamCenter = Proj.ToAtlas(FVector(Ball.Pos.X, Ball.Pos.Y, 0.f)); CamFocusS = CamCenter; CamVel = FVector2D::ZeroVector;
		// v0.10 bug pass: a goal in the half's added seconds used to cut to a kick-off that was taken and whistled up at once
		// (the half-time check runs on the first step of play); the whistle goes now, as the show ends
		if (HalfT >= HalfLenNow()) BlowHalf();   // v0.10.3: with the half's hidden added time
		else if (!bOldAtmos) HeatMidT = 30.f;     // v0.10.3 (P1.1): the crowd stays up (mid) for 30 s after the kick-off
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

float PFPresent::GoalSide31(const FPFMatch& M)
{
	static const bool b = PF::Ship(TEXT("goalword31")); static const bool b32 = PF::Ship(TEXT("goalword32")); if (!b || (!M.OnBoard29() && !(b32 && M.V28.N)) || !(M.GoalTeam == 0 || M.GoalTeam == 1)) return 0.f;
	const FVector2D A = M.ScreenOf28(FVector2D(-30, 0)), B = M.ScreenOf28(FVector2D(30, 0)); if (FMath::Abs(A.X - B.X) < FMath::Abs(A.Y - B.Y)) return 0.f;   // (up the pitch: the goals are above and below)
	return M.AttackSign(M.GoalTeam) * (B.X > A.X ? 1.f : -1.f) > 0.f ? -0.19f : 0.19f;
}

bool PFPresent::DrawGoalOverlay(UCanvas* C, const FPFMatch& M, float U, float& OutNameY)
{
	if (!C) return false;
	const float W = C->ClipX, H = C->ClipY, T = M.GoalT;
	const FLinearColor Gold(1.f, 0.82f, 0.16f), Orange(0.92f, 0.42f, 0.06f), Navy(0.03f, 0.06f, 0.3f, 0.9f), White(1.f, 1.f, 1.f), Blue(0.12f, 0.3f, 0.85f);
	bool bCard = false;
	if (M.InReplay())
	{
		// REPLAY, blinking at 2 Hz; v0.10.3 (play test E13): top-right, where the clock sits in play (the score stays top-left)
		if (FMath::Fmod(T, 0.5f) < 0.32f) PixelText(C, TEXT("REPLAY"), W - 40 * U - PixelTextWidth(TEXT("REPLAY"), 7 * U) * 0.5f, 40 * U, 7 * U, FLinearColor(0.85f, 0.85f, 0.88f), FLinearColor(0.35f, 0.35f, 0.4f), FLinearColor(0, 0, 0, 0.6f));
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
				const float Cx = W * (0.5f + GoalSide31(M)) - Total * 0.5f + i * Step + 2.5f * Px + Fly * (1.f + 0.25f * i);
				const float Cy = Y0 + 3.5f * Px;
				FLinearColor Face = bFlash ? White : Gold;
				// v0.10.3 (fable_iss_advice_v3 P1.5, ISS cycles the hue): the faces cycle gold - white - orange at 6 Hz
				if (!FPFMatch::bOldAtmos) { const FLinearColor Cyc[3] = { Gold, White, FLinearColor(1.f, 0.55f, 0.12f) }; Face = Cyc[(int32(T * 6.f) + i) % 3]; }
				const float Al = FMath::Clamp(A * 1.5f, 0.f, 1.f);
				PixelText(C, L[i], Cx, Cy - 3.5f * Px * Sy, Px, FLinearColor(Face.R, Face.G, Face.B, Al), FLinearColor(Orange.R, Orange.G, Orange.B, Al), FLinearColor(Navy.R, Navy.G, Navy.B, Navy.A * Al), Sx, Sy);
			}
		}
		// the score, the scorers' digit ticking up with a pop
		if (T >= FPFMatch::GoalScore0 && T < FPFMatch::GoalScoreEnd && M.GoalTeam >= 0)
		{
			// v0.10.3 (play test E06): the new score from the card's first frame (it showed the old one for 0.3 s, then ticked);
			// the scorers' digit still pops. (E11: "the big numerals sit over the goalmouth"): smaller (11% of the height, was
			// 16%), in the top band (12%, was 21%), and it fades after a second, so the celebration under it can be seen
			const bool bOld = FPFMatch::bOldAtmos;
			const float SPx = FMath::RoundToFloat(H * (bOld ? 0.16f : 0.11f) / 7.f);
			const bool bNew = !bOld || T >= FPFMatch::GoalScore0 + 0.3f;
			const int32 S0 = bNew ? M.Score[0] : M.GoalScoreWas[0], S1 = bNew ? M.Score[1] : M.GoalScoreWas[1];
			const float PopT = bOld ? FPFMatch::GoalScore0 + 0.3f : FPFMatch::GoalScore0 + 0.1f;
			const float Pop = (bNew && T >= PopT) ? 1.f + 0.4f * FMath::Clamp(1.f - (T - PopT) / 0.18f, 0.f, 1.f) : 1.f;
			const float Fade = bOld ? 1.f : FMath::Clamp(1.f - (T - FPFMatch::GoalScore0 - 1.2f) / 0.5f, 0.f, 1.f);
			const float In = FMath::Clamp((T - FPFMatch::GoalScore0) / 0.12f, 0.f, 1.f) * Fade;
			const float Yc = H * (bOld ? 0.21f : 0.12f);   // v0.10 bug fix: above the celebration (was 0.40, over the scorer)
			const FLinearColor Face(1, 1, 1, In), Side(Blue.R, Blue.G, Blue.B, In), Sh(0, 0, 0.1f, 0.7f * In);
			const float Gap = 9.f * SPx;
			PixelText(C, TEXT("-"), W * 0.5f + SPx * 0.5f, Yc - 3.5f * SPx, SPx, Face, Side, Sh);
			const float P0 = M.GoalTeam == 0 ? Pop : 1.f, P1 = M.GoalTeam == 1 ? Pop : 1.f;
			PixelText(C, FString::FromInt(S0), W * 0.5f - Gap, Yc - 3.5f * SPx * P0, SPx, Face, Side, Sh, P0, P0);
			PixelText(C, FString::FromInt(S1), W * 0.5f + Gap, Yc - 3.5f * SPx * P1, SPx, Face, Side, Sh, P1, P1);
			OutNameY = Yc + 5.f * SPx;
			bCard = Fade > 0.35f;   // the scorer's name goes with the card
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
	if (GKHoldFilm(Dt)) return true;   // v0.17 test hook -pfholdfilm (PFGkHold.cpp)
	if (GkCatchFilm(Dt)) return true;  // v0.18 test hook -pfcatchfilm (PFGkCatchFilm.cpp)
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
	if (Wait > 0.f) { Wait -= Dt; D.Pos = FVector2D::ZeroVector; D.Vel = FVector2D::ZeroVector; CamCenter = Proj.ToAtlas(FVector(0, 0, 0)); CamFocusS = CamCenter; CamVel = FVector2D::ZeroVector; PresentTick(Dt); return true; }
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
	CamCenter = Proj.ToAtlas(FVector(D.Pos.X, D.Pos.Y, 0)); CamFocusS = CamCenter; CamVel = FVector2D::ZeroVector;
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
	// v0.14.1 (owner: lean forward, strike, a little hop): a hard shot is struck with the hop takes
	// v0.16: the pad's finesse shot is a side-foot curler: the inside-foot pass takes (the power shot is the hop take above)
	if (PFRun22::Shots() && Sets.IsValidIndex(Pl.SpriteSet) && Sets[Pl.SpriteSet].Anims.Contains(TEXT("shot22_power")) && (Pl.Clip == TEXT("shot") || (Pl.Clip == TEXT("lob") && Pl.KickKind == EPFKick::Chip)))
	{
		// v0.21.3: a first-time shot snaps, a finesse shot or a chip is placed, the power shot swings right through; in between it goes by the man and the bar
		const bool bPad = Pl.Index == Human && !Setup.bWatchOnly;
		if (Pl.KickKind == EPFKick::Chip || (bPad && PadShotType == PS_Finesse)) return TEXT("shot22_place");
		if (Pl.Strike) return TEXT("shot22_snap");
		return Pl.KickPower >= 0.62f ? TEXT("shot22_power") : (Pl.Index + Pl.ActN) % 2 ? TEXT("shot22_place") : TEXT("shot22_snap");
	}
	if (!Pl.bKeeper && PFRun22::Passes() && Sets.IsValidIndex(Pl.SpriteSet) && Sets[Pl.SpriteSet].Anims.Contains(TEXT("shot22_pass")))
	{
		// v0.21.4: a pass is played with the side of the foot, a long one along the grass with a longer swing, a ball in the air is swept under
		if (Pl.Clip == TEXT("pass") && (Pl.KickKind == EPFKick::Pass || Pl.KickKind == EPFKick::Through)) return Dist > 24.f ? TEXT("shot22_place") : TEXT("shot22_pass");
		if (Pl.Clip == TEXT("lob")) return TEXT("shot22_long");
		if (Pl.Clip == TEXT("volley")) return TEXT("shot22_volley");
	}
	if (!Pl.bKeeper && Pl.Clip == TEXT("header") && PFRun22::Heads() && Sets.IsValidIndex(Pl.SpriteSet) && Sets[Pl.SpriteSet].Anims.Contains(TEXT("shot22_head"))) return TEXT("shot22_head");   // v0.21.5: up, back arched, the forehead through it
	if (Pl.Clip == TEXT("shot") && Pl.Index == Human && !Setup.bWatchOnly && PadShotType == PS_Finesse && !FParse::Param(FCommandLine::Get(), TEXT("pfoldshot"))) return TEXT("pass");
	if (Pl.Clip == TEXT("shot")) return Pl.KickPower >= 0.78f ? TEXT("shot_hard") : TEXT("-");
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
