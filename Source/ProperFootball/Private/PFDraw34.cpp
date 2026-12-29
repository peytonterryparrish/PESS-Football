// BONJOUR FOOTBALL 98 v0.34 - DRAW THE BALL (owner: "every time a player gets the ball, we can draw a line and kick the ball, and then the game does the
// rest of the work until somebody gets the ball ... it slows down tremendously so that we can make a decision ... on defense, the game just plays itself
// out"). The mouse game, in the game's own close picture: one of yours has the ball and time all but stops; a line drawn with the left button is where the
// ball goes, bent as the line is bent; the game picks a pass, a ball over the top, a cross or a shot. A short line and he runs there with it.
// -pfnodraw34: the mouse game of v0.33. Nothing in here runs without a mouse side.
#include "PFFlow.h"
#include "PFGame.h"
#include "PFWorld.h"
#include "PFSprites.h"
#include "PFNation.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"

namespace
{
	FVector2D N34(FVector2D V, FVector2D D = FVector2D(1, 0)) { const float L = V.Size(); return L > 1e-4f ? V / L : D; }
	constexpr float SlowTo = 0.06f, ThinkFor = 20.f, ShortLine = 5.f, LongShot = 38.f;   // time's pace while you think; real seconds before he plays on by himself; metres: a line this short is a dribble; no shot from further out
}

// the man of yours who waits for a line: the one on the ball, or the one about to take a throw-in, a corner, a free kick, a goal kick, a penalty
int32 FPFMatch::DrawWho34() const
{
	const int32 Tm = Setup.MouseTeam; if (!Drawn34() || P.Num() < 22 || InReplay()) return -1;
	if (Phase == EPFPhase::Restart) return P.IsValidIndex(RestartTaker) && P[RestartTaker].Team == Tm && PhaseT > 0.5f ? RestartTaker : -1;
	if (Phase != EPFPhase::Play || !P.IsValidIndex(Ball.Owner)) return -1; const FPFPlayer& Q = P[Ball.Owner];
	return Q.Team == Tm && !(Q.Act == EPFAct::Clip && Q.PendingKick != EPFKick::None && !Q.bEventFired) && Q.Act != EPFAct::Fall && Q.Act != EPFAct::Slide ? Ball.Owner : -1;
}

// what a line means
FPFMatch::FPlan34 FPFMatch::Plan34(int32 Who) const
{
	FPlan34 R; const TArray<FVector2D>& L = Dr34.Pts; if (!P.IsValidIndex(Who) || !L.Num()) return R;
	const int32 Tm = Setup.MouseTeam, Ad = AttackDir(Tm); const FVector2D A = P[Who].Pos, E = L.Last(); const float D = FVector2D::Distance(A, E); R.At = E;
	const bool bHands = P[Who].bKeeper && bKeeperHands, bDead = Phase == EPFPhase::Restart;
	// into the goal: a shot, at the spot where the line goes in
	{
		const float Gx = Ad * 52.5f; float Yg = 99.f; if (GoalSpot29(E)) Yg = FMath::Clamp(float(E.Y), -3.4f, 3.4f);
		for (int32 i = 0; i < L.Num() && Yg > 90.f; ++i) { const FVector2D P0 = i ? L[i - 1] : A, P1 = L[i]; if ((P0.X - Gx) * (P1.X - Gx) <= 0.f && FMath::Abs(P1.X - P0.X) > 0.01f) { const float Y = P0.Y + (P1.Y - P0.Y) * (Gx - P0.X) / (P1.X - P0.X); if (FMath::Abs(Y) < 3.9f) Yg = Y; } }
		if (bDead && Restart == EPFRestart::Penalty) Yg = Yg < 90.f ? Yg : FMath::Clamp(float(E.Y), -3.4f, 3.4f);   // a penalty is always a shot
		if (Yg < 90.f && !bHands && FMath::Abs(A.X - Gx) < LongShot && !(bDead && (Restart == EPFRestart::ThrowIn || Restart == EPFRestart::GoalKick))) { R.Kind = 3; R.At = FVector2D(Gx, FMath::Clamp(Yg, -3.4f, 3.4f)); }
	}
	if (!R.Kind)
	{
		R.At = FVector2D(FMath::Clamp(E.X, -51., 51.), FMath::Clamp(E.Y, -33., 33.));
		// one of yours at the end of it: to him (his body stands up from his feet, so the pointer on his shirt counts as well)
		float Bd = 3.2f; for (const FPFPlayer& Q : P) if (Q.Team == Tm && Q.Index != Who && !Q.bSentOff) { float Ds = FVector2D::Distance(Q.Pos, E); if (Dr34.Hover == Q.Index) Ds = 0.f; if (Ds < Bd) { Bd = Ds; R.To = Q.Index; } }
		if (R.To >= 0) { R.Kind = 1; R.At = P[R.To].Pos; }
		else if (D < ShortLine && !bDead && !bHands) R.Kind = 5;
		else R.Kind = 2;
		R.bLoft = R.Kind != 5 && (Loft33(Who, R.At, R.To) || (bDead && Restart == EPFRestart::Corner && FVector2D::Distance(A, R.At) > 14.f));
		R.bCross = R.bLoft && FMath::Abs(A.Y) > 14.f && A.X * Ad > 24.f && R.At.X * Ad > 36.f && FMath::Abs(R.At.Y) < 16.f;
	}
	// the bend: how far the line leaves the straight way there, to its left (+) or right (-)
	if (R.Kind != 5 && Dr34.bFromMan && L.Num() > 3)
	{
		const FVector2D V = R.At - A, U = N34(V), Lf(-U.Y, U.X); const float Len = V.Size(); float B = 0.f; for (const FVector2D& Q : L) { const float S = FVector2D::DotProduct(Q - A, Lf), T = FVector2D::DotProduct(Q - A, U); if (T > 0.f && T < Len && FMath::Abs(S) > FMath::Abs(B)) B = S; }
		if (FMath::Abs(B) > FMath::Max(0.5f, 0.06f * Len)) R.Bend = FMath::Clamp(B, -0.22f * Len, 0.22f * Len);
	}
	return R;
}

// once a frame, in real time, before the match moves on
void FPFMatch::DrawInput34(float Dt, FVector2D Mouse, bool bL, bool bDown, bool bUp, bool bR, bool bRDown)
{
	FMouse28& O = Ms28; FDraw34& D = Dr34; const int32 Tm = Setup.MouseTeam; if (Tm < 0 || P.Num() < 22) return;
	O.NoteT = FMath::Max(0.f, O.NoteT - Dt); O.Sel = O.Grab = O.Foe = O.Hunt = -1; O.bDrag = O.bSlow = false; O.IdleT = 0.f;
	const bool bDead = Phase == EPFPhase::Restart; const int32 Who = DrawWho34();
	if (Phase != EPFPhase::Play && !bDead) { O.Kind = 0; D.bOn = false; D.Pts.Reset(); D.bAuto = false; D.By = -1; for (float& T : O.RunT) T = 0.f; }
	if (bPadThroughFixed && !(P.IsValidIndex(O.ThruBy) && P[O.ThruBy].Act == EPFAct::Clip && P[O.ThruBy].PendingKick == EPFKick::Through)) bPadThroughFixed = false;
	if (O.Kind) { O.Age += Dt; if (O.Age > 4.f || (!bDead && Ball.Owner >= 0 && Ball.Owner != O.From)) { O.Kind = 0; ++O.Lost; } }
	if (O.PassFrom >= 0) { O.PassT += Dt; if (Ball.Owner >= 0 && Ball.Owner != O.PassFrom) { if (P[Ball.Owner].Team == Tm) ++O.PassOk; O.PassFrom = -1; } else if (O.PassT > 6.f) O.PassFrom = -1; }
	if (Who != D.By) { if (Who >= 0) { D.bAuto = false; D.IdleT = 0.f; ++D.Turns; } D.By = Who; D.bOn = false; D.Pts.Reset(); if (O.Drib != Who) O.Drib = -1; }
	// how long the men sent somewhere still go there: the match's own time
	for (float& T : O.RunT) T = FMath::Max(0.f, T - Dt * D.K);
	// the man under the pointer
	const float Tall = 58.f * DrawSpriteScale; float Bo = Tall * 0.42f; D.Hover = -1;
	for (const FPFPlayer& Q : P) if (!Q.bSentOff && Q.Team == Tm && Q.Index != Who) { const FVector2D F = ScreenOf28(Q.Pos); const float Dd = FVector2D::Distance(Mouse, FVector2D(F.X, FMath::Clamp(Mouse.Y, F.Y - Tall * 0.9, F.Y))); if (Dd < Bo) { Bo = Dd; D.Hover = Q.Index; } }
	const FVector2D G = GroundOf28(Mouse);
	if (Who >= 0 && !O.Kind)
	{
		const bool bHands = P[Who].bKeeper && bKeeperHands;
		D.IdleT = bL || bDown || bR || bRDown ? 0.f : D.IdleT + Dt; if (D.IdleT > (Is35(MD_Score) ? 5.f : ThinkFor)) D.bAuto = true; if (bL) D.bAuto = false;
		if (bL)
		{
			D.bOn = true; D.Pts.Reset(); const FVector2D F = ScreenOf28(P[Who].Pos); D.bFromMan = FMath::Abs(Mouse.X - F.X) < Tall * 0.75f && Mouse.Y > F.Y - Tall * 1.2f && Mouse.Y < F.Y + Tall * 0.6f;
			if (!D.bFromMan) D.Pts.Add(G); O.Drib = -1; O.DribT = 0.f; O.RunT[Who] = 0.f;
		}
		else if (D.bOn && (bDown || bUp))
		{
			if (!D.bFromMan) { D.Pts.Reset(); D.Pts.Add(G); }   // begun somewhere else: straight there
			else if (!D.Pts.Num() ? FVector2D::Distance(G, P[Who].Pos) > 1.2f : FVector2D::Distance(G, D.Pts.Last()) > 0.35f) { D.Pts.Add(G); if (D.Pts.Num() > 220) D.Pts.RemoveAt(1, 1); }
		}
		if (bUp && D.bOn)
		{
			D.bOn = false; const FPlan34 R = Plan34(Who); auto Name = [&](int32 I) { return PFWorld::ShirtName(P[I].Setup.Name, P[I].Setup.Shirt).ToUpper(); };
			if (R.Kind == 5) { O.RunAt[Who] = R.At; O.RunT[Who] = 3.f; O.Mark[Who] = -1; O.Drib = Who; O.DribT = 0.f; ++O.Dribs; ++O.Given; }
			else if (R.Kind)
			{
				O.bFree = true; O.Kind = R.Kind; O.From = Who; O.To = R.To; O.At = R.At; O.Age = 0.f; O.bAim = R.Kind == 3; ++O.Given; D.Bend = R.Bend; D.BendBy = Who; O.Drib = -1; D.Last = R; D.LastFrom = P[Who].Pos; D.LastT = 0.f;
				MouseSay28(R.Kind == 3 ? Name(Who) + TEXT(" SHOOTS!") : R.bCross ? Name(Who) + TEXT(" CROSSES") : R.To >= 0 ? Name(Who) + TEXT(" TO ") + Name(R.To) : FString(R.bLoft ? TEXT("OVER THE TOP") : TEXT("INTO SPACE")));
				Sfx.Add(TEXT("ui_move"));
			}
			D.Pts.Reset();
		}
		// the right button leads him, for as long as it is held
		if ((bR || bRDown) && !D.bOn && !bDead && !bHands) { if (O.Drib != Who) { ++O.Dribs; ++O.Given; } O.RunAt[Who] = FVector2D(FMath::Clamp(G.X, -51., 51.), FMath::Clamp(G.Y, -33., 33.)); O.RunT[Who] = 1.f; O.Mark[Who] = -1; O.Drib = Who; O.DribT = 0.f; }
	}
	else { D.bOn = false; D.Pts.Reset(); }
	D.LastT += Dt; static float Ps[2] = {}; if (Phase == EPFPhase::Play && Ball.Owner >= 0) Ps[P[Ball.Owner].Team == Tm ? 0 : 1] += Dt * D.K; static float Pl = 0.f; if ((Pl += Dt) > 10.f) { Pl = 0.f; UE_LOG(LogPF, Display, TEXT("PF34 the ball: yours %.0f s, theirs %.0f s of the match's own time"), Ps[0], Ps[1]); }
	// time: next to nothing while it is yours to say, everything the moment you have said it
	const bool bRun = Who >= 0 && O.Drib == Who && O.RunT[Who] > 0.f, bThink = Who >= 0 && !bDead && !O.Kind && !D.bAuto && !bRun;
	const float Want = bThink || D.bOn ? (Is35(MD_Score) ? 0.10f : SlowTo) : 1.f; D.K += (Want - D.K) * (1.f - FMath::Exp(-Dt / (Want < D.K ? 0.11f : 0.05f))); if (FMath::Abs(D.K - Want) < 0.01f) D.K = Want; D.bThink = (bThink || (bDead && Who >= 0 && !D.bAuto)) && !O.Kind; if (bDead && !D.bOn) D.K = 1.f;
	if (D.bThink && !bDead) D.SlowT += Dt; else if (Phase == EPFPhase::Play) D.FastT += Dt;
	// the picture looks where the pointer looks, near the edges of the screen, and comes back when the ball is on its way
	const float Zm = FMath::Max(0.01f, Scr28.Zoom); const FVector2D S(Scr28.VC.X * 2., Scr28.VC.Y * 2.);
	if (D.bThink && S.X > 10.)
	{
		auto Edge = [](double V) { const float A = FMath::Abs(float(V)); return A > 0.74f ? FMath::Sign(float(V)) * FMath::Min(1.f, (A - 0.74f) / 0.22f) : 0.f; };
		const FVector2D F(Edge(Mouse.X / S.X * 2. - 1.), Mouse.Y > S.Y * 0.74f ? FMath::Min(1.f, float((Mouse.Y / S.Y - 0.74) / 0.16)) : Edge(Mouse.Y / S.Y * 2. - 1.));   // (sooner at the bottom: the radar and the names are there) D.Pan += F * (S.Y * 1.15f / Zm * Dt); D.Pan.X = FMath::Clamp(D.Pan.X, -S.X * 1.1 / Zm, S.X * 1.1 / Zm); D.Pan.Y = FMath::Clamp(D.Pan.Y, -S.Y * 1.1 / Zm, S.Y * 1.1 / Zm);
	}
	else D.Pan *= FMath::Exp(-Dt * 4.5f);
}

// the man with the ball does nothing you have not said: he keeps it, on the move, away from the nearest of theirs
bool FPFMatch::DrawHold34(FPFPlayer& Pl)
{
	if (!Drawn34() || Dr34.bAuto || Phase != EPFPhase::Play) return false;
	if (Pl.bKeeper) { Pl.Wish = FVector2D::ZeroVector; Pl.bSprint = false; return true; }
	FVector2D W = N34(GoalCentre(Pl.Team, true) - Pl.Pos); for (const FPFPlayer& E : P) if (E.Team != Pl.Team && !E.bSentOff) { const FVector2D A = Pl.Pos - E.Pos; const float D = A.Size(); if (D < 6.f) W += N34(A) * (6.f - D) * 0.5f; }
	if (FMath::Abs(Pl.Pos.Y) > 31.f) W.Y = -FMath::Sign(Pl.Pos.Y) * 0.6f; Pl.Wish = N34(W) * 0.6f; Pl.bSprint = false; return true;
}

// a dead ball played as drawn: true when it was a throw-in or a goal kick (the others are struck like any ball: MouseCarrier28)
bool FPFMatch::DrawRestart34(FPFPlayer& T, bool bFromRun)
{
	FMouse28& O = Ms28; if (!O.Kind) return false; const float D = FVector2D::Distance(O.At, T.Pos); O.From = T.Index;
	int32 To = O.To; if (To < 0) { float Bd = 1e9f; for (const FPFPlayer& Q : P) if (Q.Team == T.Team && Q.Index != T.Index && !Q.bKeeper && !Q.bSentOff) { const float Dd = FVector2D::Distance(Q.Pos, O.At); if (Dd < Bd) { Bd = Dd; To = Q.Index; } } if (To >= 0) { O.RunAt[To] = O.At; O.RunT[To] = 4.f; } }
	if (Restart == EPFRestart::ThrowIn)
	{
		const FVector2D At = T.Pos + (O.At - T.Pos).GetSafeNormal() * FMath::Min(D, 24.f);
		StartClip(T, TEXT("throwin"), EPFKick::Throw); T.Facing = N34(At - T.Pos, T.Facing); T.KickTarget = D <= 24.f ? To : -1; T.KickAim = At; T.KickPower = 0.5f; O.Kind = 0; ++O.Done; Dr34.BendBy = -1; return true;
	}
	if (Restart == EPFRestart::GoalKick && D > 26.f)
	{
		StartClip(T, bFromRun ? TEXT("goal_kick") : TEXT("lob"), EPFKick::Clear); T.KickAim = O.At; T.KickPower = 1.f; T.KickTarget = To; O.Kind = 0; ++O.Done; ++O.Lofts; return true;
	}
	return !MouseCarrier28(T, 1.f / 120.f) ? false : true;
}

// the ball leaves his foot: bent as the line was. It starts out to the side the line bulges to and comes back, so it still gets there
void FPFMatch::Bend34(const FPFPlayer& Pl)
{
	FDraw34& D = Dr34; if (D.BendBy != Pl.Index) return; const float B = D.Bend; D.BendBy = -1; D.Bend = 0.f; if (FMath::Abs(B) < 0.3f || Ball.Owner >= 0) return;
	const FVector2D V(Ball.Vel.X, Ball.Vel.Y); const float Sp = V.Size(), Len = FVector2D::Distance(D.Last.At, Pl.Pos); if (Sp < 4.f) return;
	const bool bAir = Ball.Vel.Z > 1.5f; const float T = FMath::Clamp(Len / Sp * (bAir ? 1.08f : 1.25f), 0.3f, 2.6f), A = FMath::Clamp(8.f * B / (T * T), -17.f, 17.f), Lv = FMath::Clamp(A * T * 0.5f * 0.86f, -Sp * 0.45f, Sp * 0.45f); const FVector2D U = V / Sp, Lf(-U.Y, U.X);
	const FVector2D N = N34(U * Sp + Lf * Lv) * Sp; Ball.Vel.X = N.X; Ball.Vel.Y = N.Y; Ball.Curl = -A; Ball.Guide = -1; ++D.Bent;
}

// ------------------------------------------------------------------------------------------------ the screen
void UPFFlow::DrawTick34(const FPFPadState& Pad, float Dt, FPFMatch& M)
{
	bool bCam = Pad.pBack; for (TCHAR T : Pad.Typed) if (FChar::ToLower(T) == TEXT('v')) bCam = true;
	static const TCHAR* Cn[3] = { TEXT("CLOSE"), TEXT("CLOSER"), TEXT("A STEP BACK") }; static const float Cz[3] = { 3.73f, 4.6f, 2.55f };
	if (bCam && !M.OpeningNow()) { Board29 = (Board29 + 1) % 3; Wheel34 = 1.f; SaveOptions(); M.MouseSay28(FString::Printf(TEXT("CAMERA %d OF 3: %s"), Board29 + 1, Cn[Board29])); PlaySfx(TEXT("ui_move"), 0.5f); }
	if (Pad.Wheel) Wheel34 = FMath::Clamp(Wheel34 * (Pad.Wheel > 0 ? 1.1f : 1.f / 1.1f), 0.7f, 1.4f);
	static float Zn = 0.f; const float Zw = Cz[FMath::Clamp(Board29, 0, 2)] * Wheel34; Zn = Zn <= 0.f ? Zw : Zn + (Zw - Zn) * (1.f - FMath::Exp(-Dt * 9.f)); if (FMath::Abs(Zn - Zw) < 0.01f) Zn = Zw;
	FPFMatch::CamZoom = Zn; FPFMatch::CamLead = 5.f; FPFMatch::CamBiasY = -0.12f; FPFMatch::CamSpeed = 1.15f; FPFMatch::bCamLock = false; FPFMatch::CamDead = 0.05f;
	if (M.ModeView35()) { const FPFView28& Vm = PFView28::Get(M.ModeView35()); static float Zs = 1.f; const float Zt = (Board29 == 1 ? 1.22f : Board29 == 2 ? 0.8f : 1.f) * Wheel34; Zs += (Zt - Zs) * (1.f - FMath::Exp(-Dt * 9.f)); FPFMatch::CamZoom = Zs; FPFMatch::CamLead = Vm.Lead; FPFMatch::CamBiasY = 0.f; FPFMatch::CamSpeed = Vm.Speed; }   // v0.35
	APlayerController* Pc = WorldRef.IsValid() ? WorldRef->GetFirstPlayerController() : nullptr;
	FVector2D Mp = Pad.Mouse; bool bL = Pad.pClick, bDown = Pad.bLMB, bUp = Pad.rClick, bR = Pad.pRClick, bRDown = Pc && Pc->IsInputKeyDown(EKeys::RightMouseButton);
	// test: -pfmouseauto draws the lines itself: to feet, into space, over the top, bent, short ones, at the goal. -pfmouseidle: nobody draws
	static const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("pfmouseauto")), bIdle = FParse::Param(FCommandLine::Get(), TEXT("pfmouseidle")), bHold = FParse::Param(FCommandLine::Get(), TEXT("pfdrawhold")); static FVector2D La(960, 540);
	if (bIdle) { bL = bDown = bUp = bR = bRDown = false; M.Dr34.bAuto = true; }
	if (bAuto)
	{
		static float T = 0.f; static int32 N = 0, St = 0; static FVector2D Ga, Gb; static float Bd = 0.f; bL = bDown = bUp = bR = bRDown = false; const int32 Who = M.DrawWho34(), Ad = M.AttackDir(FMath::Max(0, M.Setup.MouseTeam));
		if (Who < 0 || M.Ms28.Kind) { St = 0; T = 0.f; }
		else if (!St && !(M.Ms28.Drib == Who && M.Ms28.RunT[Who] > 0.f) && (T += Dt) > (bHold ? 30.f : 0.55f))
		{
			T = 0.f; St = 1; ++N; const FPFPlayer& W = M.P[Who]; Ga = W.Pos; Bd = 0.f; int32 To = -1; float Bs = -1e9f; const bool bDead = M.Phase == EPFPhase::Restart;
			for (const FPFPlayer& Q : M.P) if (Q.Team == W.Team && Q.Index != Who && !Q.bKeeper && !Q.bSentOff) { const float Ds = FVector2D::Distance(Q.Pos, W.Pos); if (Ds < 6.f || Ds > (N % 3 ? 26.f : 38.f)) continue; const float V = (Q.Pos.X - W.Pos.X) * Ad - 24.f * M.LaneRisk29(Who, Q.Pos, Q.Index) + (N % 3 ? 0.f : 0.6f * Ds); if (V > Bs) { Bs = V; To = Q.Index; } }
			const float Gd = FVector2D::Distance(W.Pos, FVector2D(Ad * 52.5f, 0));
			if (Gd < 23.f && !W.bKeeper && !(bDead && M.Restart == EPFRestart::ThrowIn) && !(bDead && M.Restart == EPFRestart::Corner)) { Gb = FVector2D(Ad * 53.2f, N & 1 ? 2.8f : -2.8f); Bd = N % 3 == 1 ? 1.6f : 0.f; }
			else if (!bDead && !W.bKeeper && N % 4 == 1) Gb = W.Pos + FVector2D(Ad * 4.2f, N & 1 ? 0.8f : -0.8f);
			else if (To >= 0) { Gb = M.P[To].Pos; if (N % 5 == 2) Gb.X = FMath::Clamp(Gb.X + Ad * 8.f, -50., 50.); if (N % 5 == 3) Bd = 3.f; }
			else Gb = W.Pos + FVector2D(Ad * 15.f, W.Pos.Y > 0 ? -8.f : 8.f);
		}
		if (St >= 1) { const int32 Ln = 30; const float F = FMath::Clamp(float(St - 1) / Ln, 0.f, 1.f); const FVector2D Un = (Gb - Ga).GetSafeNormal(), Lf(-Un.Y, Un.X); La = M.ScreenOf28(FMath::Lerp(Ga, Gb, double(F)) + Lf * (4.f * Bd * F * (1.f - F))); bL = St == 1; bDown = St <= Ln; bUp = St > Ln + 4; if (bUp) St = 0; else { bDown = true; ++St; } }
		// (his line from the screen's inside: a real hand waits for the picture to come along at the edge)
		Mp = La; MouseU = FVector2D((Mp.X - OX) / MU, (Mp.Y - OY) / MU);
	}
	else if (!bIdle && !bDown && !bL && M.Dr34.bOn) bUp = true;   // let go while the window was looking elsewhere
	static float Lg = 0.f; Lg += Dt; if (Lg > 10.f) { Lg = 0.f; UE_LOG(LogPF, Display, TEXT("PF34 draw: %d turns, %d lines, %d carried out, %d lost; passes %d, arrived %d; dribbles %d, lofted %d, bent %d, shots %d; slow %.0f s, running %.0f s; %.0f' %d-%d"), M.Dr34.Turns, M.Ms28.Given, M.Ms28.Done, M.Ms28.Lost, M.Ms28.PassTry, M.Ms28.PassOk, M.Ms28.Dribs, M.Ms28.Lofts, M.Dr34.Bent, M.Shots[FMath::Max(0, M.Setup.MouseTeam)], M.Dr34.SlowT, M.Dr34.FastT, M.MatchClock, M.Score[0], M.Score[1]); }
	for (TCHAR T : Pad.Typed) if (FChar::ToLower(T) == TEXT('h')) { bHelp31 = !bHelp31; PlaySfx(TEXT("ui_move"), 0.5f); }
	M.DrawInput34(Dt, Mp, bL, bDown, bUp, bR, bRDown);
}

void UPFFlow::DrawLines34(UCanvas* C, const FPFMatch& M)
{
	const FPFMatch::FDraw34& D = M.Dr34; const float Pr = C->ClipY / 1080.f; if (M.OpeningNow() || M.Phase == EPFPhase::Goal || M.InReplay()) return;
	const FLinearColor Gold = PFHex(0xFFD23C), Wht = FLinearColor::White, Red = PFHex(0xFF5A3C), Grn = PFHex(0x8CFF6E), Blk(0.f, 0.f, 0.02f, 0.7f);
	auto Ln = [&](FVector2D X, FVector2D Y, FLinearColor Cc, float W) { FCanvasLineItem I(X, Y); I.SetColor(Cc); I.LineThickness = W * Pr; I.BlendMode = SE_BLEND_Translucent; C->DrawItem(I); };
	auto Ring = [&](FVector2D G, float R, FLinearColor Col, float W) { for (int32 k = 0; k < 2; ++k) { FVector2D L = FVector2D::ZeroVector; for (int32 i = 0; i <= 32; ++i) { const float A = i * PI / 16.f; const FVector2D S = M.ScreenOf28(G + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R) + FVector2D(0, k ? 0.f : 2.f * Pr); if (i) Ln(L, S, k ? Col : Blk, k ? W : W + 2.f); L = S; } } };
	// the way the ball will go: dots along it, bent as it will bend, in the air when it goes over them, its shadow under it
	auto Way = [&](FVector2D A, const FPFMatch::FPlan34& R, FLinearColor Col, float Al)
	{
		const FVector2D V = R.At - A, Un = V.GetSafeNormal(), Lf(-Un.Y, Un.X); const float Len = V.Size(), Up = R.bLoft ? FMath::Clamp(Len * 0.17f, 2.f, 7.f) : R.Kind == 3 ? 1.1f : 0.f; const int32 N = FMath::Clamp(int32(Len * 0.9f), 6, 34); const float Pm = 52.f * M.DrawSpriteScale / 1.8f;
		auto At = [&](float T, bool bAir) { return M.ScreenOf28(A + V * T + Lf * (4.f * R.Bend * T * (1.f - T))) - FVector2D(0, bAir ? (R.Kind == 3 ? Up * T : 4.f * Up * T * (1.f - T)) * Pm * 0.6f : 0.f); };
		const float Ph = FMath::Fmod(Time * 1.6f, 1.f);
		for (int32 i = 0; i < N; ++i) { const float T = (i + Ph) / N; if (T < 0.03f) continue; if (Up > 1.5f) { const FVector2D S = At(T, false); DBox(C, (S.X - OX) / MU - 3, (S.Y - OY) / MU - 2, 6, 4, FLinearColor(0, 0, 0, 0.35f * Al)); } const FVector2D S = At(T, true); const float Q = 13.f; DBox(C, (S.X - OX) / MU - Q * 0.5f - 2, (S.Y - OY) / MU - Q * 0.5f - 2, Q + 4, Q + 4, FLinearColor(0, 0, 0, 0.55f * Al)); FLinearColor Cc = Col; Cc.A = Al; DBox(C, (S.X - OX) / MU - Q * 0.5f, (S.Y - OY) / MU - Q * 0.5f, Q, Q, Cc); }
		return At(1.f, true);
	};
	const int32 Who = M.DrawWho34(); const float Pu = 0.12f * FMath::Sin(Time * 7.f);
	if (Who >= 0 && D.bThink)
	{
		TArray<FVector2D, TInlineAllocator<12>> Put;
		// yours out of the picture: an arrow head at the edge with his number
		for (const FPFPlayer& Q : M.P) if (Q.Team == M.Setup.MouseTeam && Q.Index != Who && !Q.bKeeper && !Q.bSentOff && FVector2D::Distance(Q.Pos, M.P[Who].Pos) < 42.f)
		{
			const FVector2D S = M.ScreenOf28(Q.Pos); const float X = (S.X - OX) / MU, Y = (S.Y - OY) / MU, L = -OX / MU + 34.f, R = (C->ClipX - OX) / MU - 34.f; if (X > L - 20.f && X < R + 20.f && Y > 10.f && Y < 1090.f) continue;
			const float Ex = FMath::Clamp(X, L, R), Ey = FMath::Clamp(Y, 170.f, 880.f); bool bOn = false; for (const FVector2D& B : Put) if (FMath::Abs(B.X - Ex) < 46. && FMath::Abs(B.Y - Ey) < 38.) bOn = true; if (bOn || (Ey > 830.f && Ex > 600.f && Ex < 1320.f)) continue; Put.Add(FVector2D(Ex, Ey)); const FString No = FString::FromInt(Q.Setup.Number); DBox(C, Ex - 21, Ey - 17, 42, 34, PFHex(0x050A1E, 0.8f)); DBox(C, Ex - 21, Ey + 13, 42, 4, PFHex(0x3FA0FF)); CTxV(C, No, Ex, Ey - 17, 31, 25, Wht, EPFAlign::Center, true);
		}
		const FPFPlayer& W = M.P[Who];
		if (D.bOn && D.Pts.Num())
		{
			const FPFMatch::FPlan34 R = M.Plan34(Who); const FLinearColor Col = R.Kind == 3 ? Gold : R.Kind == 5 ? PFHex(0x7FC4FF) : [&]() -> FLinearColor { const float K = R.bLoft ? 0.25f : M.LaneRisk29(Who, R.At, R.To); return K < 0.5f ? FMath::Lerp(Grn, Gold, K * 2.f) : FMath::Lerp(Gold, Red, K * 2.f - 1.f); }();
			// the line as you drew it, like chalk
			FVector2D L = M.ScreenOf28(W.Pos); for (int32 k = 0; k < 2; ++k) { L = M.ScreenOf28(W.Pos); for (const FVector2D& Q : D.Pts) { const FVector2D S = M.ScreenOf28(Q); Ln(L, S, k ? FLinearColor(1.f, 1.f, 1.f, 0.9f) : FLinearColor(0.f, 0.f, 0.f, 0.5f), k ? 8.f : 14.f); L = S; } }
			FVector2D E = M.ScreenOf28(R.At); if (R.Kind != 5) E = Way(W.Pos, R, Col, 1.f);
			if (R.Kind == 3) { for (int32 k = 0; k < 2; ++k) { const float Z = (k ? 17.f : 20.f) * Pr; const FLinearColor Cc = k ? Red : Blk; Ln(E + FVector2D(-Z, -Z), E + FVector2D(Z, Z), Cc, k ? 6.f : 10.f); Ln(E + FVector2D(Z, -Z), E + FVector2D(-Z, Z), Cc, k ? 6.f : 10.f); } }
			else Ring(R.To >= 0 ? M.P[R.To].Pos : R.At, (R.To >= 0 ? 1.25f : 0.9f) + Pu, Col, 5.f);
			const TCHAR* Kn = R.Kind == 3 ? TEXT("SHOOT") : R.Kind == 5 ? TEXT("DRIBBLE") : R.bCross ? TEXT("CROSS") : R.bLoft ? TEXT("LOFTED") : R.To >= 0 ? TEXT("PASS") : TEXT("INTO SPACE");
			const float Bx = FMath::Clamp(float(E.X - OX) / MU, 120.f, 1800.f), By = FMath::Clamp(float(E.Y - OY) / MU + 24.f, 90.f, 860.f), Bw = 40.f + 17.f * FCString::Strlen(Kn); DBox(C, Bx - Bw * 0.5f - 2, By - 2, Bw + 4, 42, Col); DBox(C, Bx - Bw * 0.5f, By, Bw, 38, PFHex(0x050A1E, 0.94f)); CTxV(C, Kn, Bx, By, 38, 29, Col, EPFAlign::Center, true);
		}
		else if (D.Hover >= 0) Ring(M.P[D.Hover].Pos, 1.25f, Wht, 4.f);
		// one line of help, till he knows it
		if (!D.bOn && (Help31 < 40 || bHelp31))
		{
			const TCHAR* Hl = M.Phase == EPFPhase::Restart ? TEXT("DRAW WHERE THE BALL GOES") : TEXT("DRAW A LINE: THE BALL GOES THERE"); const float Bw = 640.f; DBox(C, 960 - Bw * 0.5f, 846, Bw, 46, PFHex(0x050A1E, 0.78f)); DBox(C, 960 - Bw * 0.5f, 889, Bw, 3, Gold); CTxV(C, Hl, 960, 846, 44, 31, Wht, EPFAlign::Center, true, Bw - 20);
			if (bHelp31) { DBox(C, 520, 796, 880, 44, PFHex(0x050A1E, 0.78f)); CTxV(C, TEXT("SHORT LINE OR RIGHT BUTTON: DRIBBLE     INTO THE GOAL: SHOOT     TAB: CAMERA     WHEEL: ZOOM"), 960, 796, 44, 23, PFHex(0xB9C6EE), EPFAlign::Center, false, 860); }
		}
	}
	else if (M.Ball.Owner < 0 && D.LastT < 3.f && D.Last.Kind && M.Phase == EPFPhase::Play && M.Ball.LastTeam == M.Setup.MouseTeam) { const FVector2D G = D.Last.To >= 0 && M.P.IsValidIndex(D.Last.To) ? M.P[D.Last.To].Pos : D.Last.At; if (D.Last.Kind != 3) Ring(G, 1.1f + Pu, PFHex(0xFFD23C, 0.8f), 4.f); }
	const FPFMatch::FMouse28& O = M.Ms28; if (O.NoteT > 0.f) { const float A = FMath::Clamp(O.NoteT / 0.4f, 0.f, 1.f), Bw = FMath::Min(700.f, 60.f + 18.f * O.Note.Len()); DBox(C, 960 - Bw * 0.5f, 92, Bw, 46, PFHex(0x050A1E, 0.8f * A)); CTxV(C, O.Note, 960, 92, 46, 30, PFHex(0xFFE680, A), EPFAlign::Center, true, Bw - 20); }
	if (M.Ms28.Given != HelpGiven31) { if (M.Ms28.Given > HelpGiven31) Help31 += M.Ms28.Given - HelpGiven31; HelpGiven31 = M.Ms28.Given; }
}

// the score, the clock and the two men as the old machines had them: big pixel letters with nothing round them
void UPFFlow::HudRetro34(UCanvas* C, const FPFMatch& M, const FString& Clock, const FString& Plus)
{
	const float X0 = -OX / FMath::Max(0.01f, MU), X1 = 1920.f - X0; const FLinearColor Wt = FLinearColor::White;
	auto Side = [&](const FPFTeamSetup& T, float X) { DBox(C, X - 3, 21, 102, 66, PFHex(0x050A1E, 0.85f)); const FVector2D F = DP(X, 24); BadgeFit(C, T.BadgePath, F.X, F.Y, 96 * MU, 60 * MU, Wt); CPx(C, T.Short, X + 48, 94, 2.f, EPFAlign::Center, true); };
	Side(M.Setup.Home, X0 + 44); Side(M.Setup.Away, X0 + 330); CPx(C, FString::Printf(TEXT("%d-%d"), M.Score[0], M.Score[1]), X0 + 237, 32, 3.5f, EPFAlign::Center, true);
	CPx(C, Clock.IsEmpty() ? FString(TEXT(" ")) : Clock, X1 - 44, 32, 3.5f, EPFAlign::Right, true); CPx(C, M.Half == 1 ? TEXT("1ST") : TEXT("2ND"), X1 - 44, 108, 2.f, EPFAlign::Right, false); if (!Plus.IsEmpty()) CPx(C, Plus, X1 - 140, 108, 2.f, EPFAlign::Right, false);
}
void UPFFlow::PlateRetro34(UCanvas* C, const FPFMatch& M, int32 Idx, bool bLeft)
{
	if (!M.P.IsValidIndex(Idx)) return; const FPFPlayer& Q = M.P[Idx]; const float X0 = -OX / FMath::Max(0.01f, MU), X1 = 1920.f - X0, W = 560.f, X = bLeft ? X0 + 60.f : X1 - 60.f - W; const FLinearColor Sc = M.SideColour(Q.Team);
	DBox(C, X, 936, W, 62, FLinearColor(0.09f, 0.20f, 0.55f, 0.55f)); DBox(C, X, 998, W, 4, FLinearColor(Sc.R, Sc.G, Sc.B, 0.95f));
	static const TCHAR* Rn[4] = { TEXT("GK"), TEXT("DF"), TEXT("MF"), TEXT("FW") }; const FString Nm = PFWorld::ShirtName(Q.Setup.Name, Q.Setup.Shirt).ToUpper(), Lo = FString::Printf(TEXT("%s  %d"), Rn[FMath::Clamp(int32(Q.Setup.Role), 0, 3)], Q.Setup.Number);
	CPx(C, Nm, bLeft ? X + 18 : X + W - 18, 946, 2.5f, bLeft ? EPFAlign::Left : EPFAlign::Right, true, W - 36); CPx(C, Lo, bLeft ? X + 18 : X + W - 18, 1012, 2.f, bLeft ? EPFAlign::Left : EPFAlign::Right, false);
}
