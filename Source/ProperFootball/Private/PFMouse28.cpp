// COUPE 98 v0.28 - FROM ABOVE (owner: "you can see the whole field and all the players. And you use your mouse, and as the game plays, the teams
// will play for you, but technically you can click a player and tell them where to pass. You can tell them when to shoot by hitting S. You can
// tell them to cross ... But your team will also play itself if you're not clicking or doing anything").
// The match is one the computer plays for both sides (Setup.bWatchOnly), seen in the view THE BOARD (PFView28). An order waits here until its man
// has the ball; then it is the next thing he does. Nothing in here runs unless Setup.MouseTeam is set, so no other match can feel it.
#include "PFFlow.h"
#include "PFGame.h"
#include "PFView28.h"
#include "PFWorld.h"
#include "PFNation.h"
#include "PFSprites.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"

namespace
{
	FVector2D N28(FVector2D V, FVector2D D = FVector2D(1, 0)) { const float L = V.Size(); return L > 1e-4f ? V / L : D; }
	constexpr float KickWait = 14.f, RunFor = 7.f, KeepFor = 3.5f;   // real seconds an order waits; a man goes where he was sent; a picked man keeps the ball for you
}

FVector2D FPFMatch::ScreenOf28(FVector2D G) const
{
	FVector2D S = (Proj.GroundToAtlas(G) - Scr28.TL) * Scr28.Zoom;
	if (Scr28.Persp > 0.f) S = Scr28.VC + (S - Scr28.VC) / FMath::Max(0.06f, 1.f - Scr28.Persp * float(S.Y - Scr28.VC.Y));
	return S;
}
FVector2D FPFMatch::GroundOf28(FVector2D S) const
{
	if (Scr28.Persp > 0.f) S = Scr28.VC + (S - Scr28.VC) / FMath::Max(0.03f, 1.f + Scr28.Persp * float(S.Y - Scr28.VC.Y));
	return Proj.AtlasToGround(S / FMath::Max(0.01f, Scr28.Zoom) + Scr28.TL);
}

// whom a click or a key speaks to: the man picked, else the one of yours with the ball
int32 FPFMatch::MouseWho28() const
{
	if (P.IsValidIndex(Ms28.Sel)) return Ms28.Sel;
	if (P.IsValidIndex(Ball.Owner) && P[Ball.Owner].Team == Setup.MouseTeam) return Ball.Owner;
	if (Ball.Owner < 0 && P.IsValidIndex(Ball.LastTouch) && P[Ball.LastTouch].Team == Setup.MouseTeam && P.IsValidIndex(P[Ball.LastTouch].KickTarget) && P[P[Ball.LastTouch].KickTarget].Team == Setup.MouseTeam) return P[Ball.LastTouch].KickTarget;   // it is on its way to him
	return -1;
}
void FPFMatch::MouseSay28(const FString& S) { Ms28.Note = S; Ms28.NoteT = 2.2f; }

// how likely one of theirs gets to a ball played along the ground there: 0 clear .. 1 theirs
float FPFMatch::LaneRisk29(int32 From, FVector2D To, int32 Rec) const
{
	if (!P.IsValidIndex(From)) return 0.f; const FVector2D A = P[From].Pos; const float D = FMath::Max(0.1f, float(FVector2D::Distance(A, To))); const FVector2D L = (To - A) / D; float Worst = -9.f;
	for (const FPFPlayer& E : P)
	{
		if (E.Team == P[From].Team || E.bSentOff) continue; const FVector2D Rr = E.Pos - A; const float Al = FVector2D::DotProduct(Rr, L); if (Al < 0.8f) continue;
		const float At = FMath::Min(Al, D), Off = float(FVector2D::Distance(E.Pos, A + L * At)), T = At / 15.f; Worst = FMath::Max(Worst, FMath::Max(0.f, T - 0.25f) * 5.5f + 0.9f - Off);
	}
	if (!P.IsValidIndex(Rec)) { float O1 = 1e9f, T1 = 1e9f; for (const FPFPlayer& Q : P) if (!Q.bSentOff && Q.Index != From) { float& B = Q.Team == P[From].Team ? O1 : T1; B = FMath::Min(B, float(FVector2D::Distance(Q.Pos, To))); } Worst = FMath::Max(Worst, (O1 - T1) * 0.5f); }
	return FMath::Clamp((Worst + 1.6f) / 2.6f, 0.f, 1.f);
}
bool FPFMatch::GoalSpot29(FVector2D G) const { const float X = G.X * AttackDir(FMath::Max(0, Setup.MouseTeam)); return X > 50.5f && X < 58.f && FMath::Abs(G.Y) < 5.5f; }
// which of yours gets there first: not the keeper, not the man on the ball, and rather one who has not been sent somewhere already
int32 FPFMatch::Nearest29(FVector2D G) const
{
	int32 B = -1; float Bd = 1e9f;
	for (const FPFPlayer& Q : P) if (Q.Team == Setup.MouseTeam && !Q.bKeeper && !Q.bSentOff && Q.Index != Ball.Owner && Q.Act != EPFAct::Fall) { const float D = FVector2D::Distance(Q.Pos + Q.Vel * 0.4f, G) / FMath::Max(4.f, Q.A.MaxSpeed) + (Ms28.RunT[Q.Index] > 1.f && FVector2D::Distance(Ms28.RunAt[Q.Index], G) > 6.f ? 0.7f : 0.f); if (D < Bd) { Bd = D; B = Q.Index; } }
	return B;
}

void FPFMatch::MouseInput28(float Dt, FVector2D Mouse, bool bL, bool bR, TCHAR Key, bool bSlow, bool bUp)
{
	const int32 Tm = Setup.MouseTeam; FMouse28& O = Ms28; if (Tm < 0 || P.Num() < 22) return;
	O.NoteT = FMath::Max(0.f, O.NoteT - Dt); O.IdleT = bL || bR || Key || bUp ? 0.f : O.IdleT + Dt;
	// 1 2 3: how the side goes about it, on top of the tactics it has; said at any time
	if (Key >= TEXT('1') && Key <= TEXT('3')) { static const TCHAR* Mn[3] = { TEXT("SIT BACK AND DEFEND"), TEXT("PLAY AS USUAL"), TEXT("EVERYBODY FORWARD") }; O.Mood = Key - TEXT('1'); MouseSay28(Mn[O.Mood]); Key = 0; }
	if (O.Mood != 1)
	{
		const int32 Was = O.Mood; O.Mood = 1; FPFTactics T = TacOf(Tm); O.Mood = Was; const int32 K = Was == 2 ? 1 : -1;
		auto St = [&](uint8& V, int32 D) { V = uint8(FMath::Clamp(int32(V) + D, 0, 4)); }; St(T.Line, K); St(T.Press, K); St(T.Bodies, 2 * K); St(T.Tempo, K); O.MoodT = T;
	}
	const bool bDead = Phase == EPFPhase::Restart;   // v0.29: at a throw-in, a corner or a free kick the men can still be sent and told whom to watch; it is only the ball that waits
	if (bDead) { O.Kind = 0; O.PassFrom = -1; bPadThroughFixed = false; }
	else if (Phase != EPFPhase::Play)
	{
		// between the halves, after a goal: what was asked for is over
		O.bSlow = false; O.Kind = 0; O.Sel = O.Hover = O.Foe = O.Grab = O.Hunt = -1; O.bDrag = false; O.HoldT = O.HuntT = 0.f; O.PassFrom = -1; for (float& T : O.RunT) T = 0.f; bPadThroughFixed = false;
		if (bL || bR || Key) MouseSay28(TEXT("WAIT FOR THE BALL")); return;
	}
	if (bPadThroughFixed && !(P.IsValidIndex(O.ThruBy) && P[O.ThruBy].Act == EPFAct::Clip && P[O.ThruBy].PendingKick == EPFKick::Through)) bPadThroughFixed = false;   // struck, or he was tackled in the wind-up
	if (O.Kind) { O.Age += Dt; if (O.Age > KickWait) { O.Kind = 0; ++O.Lost; MouseSay28(TEXT("HE NEVER GOT THE BALL")); } }
	// an order is for whoever of yours has the ball (unless you picked the man yourself): another one gets it, it is his; they win it, it is over
	if (O.Kind && O.bFree && Ball.Owner >= 0 && Ball.Owner != O.From) { if (P[Ball.Owner].Team != Tm) { O.Kind = 0; ++O.Lost; } else if (Ball.Owner == O.To) O.Kind = 0; else O.From = Ball.Owner; }
	if (P.IsValidIndex(O.Sel) && P[O.Sel].bSentOff) O.Sel = -1;
	if (O.PassFrom >= 0) { O.PassT += Dt; if (Ball.Owner >= 0 && Ball.Owner != O.PassFrom) { if (P[Ball.Owner].Team == Tm) ++O.PassOk; O.PassFrom = -1; } else if (O.PassT > 6.f) O.PassFrom = -1; }
	if (Ball.Owner != O.OwnBy) { O.OwnBy = Ball.Owner; O.OwnT = 0.f; } else O.OwnT += O.bSlow ? Dt * 0.25f : Dt;
	const FVector2D G = GroundOf28(Mouse), Gc(FMath::Clamp(G.X, -51.5f, 51.5f), FMath::Clamp(G.Y, -33.f, 33.f)); const float Tall = 58.f * DrawSpriteScale, Reach = FMath::Max(24.f, Tall * 0.62f);
	// the man under the pointer: anywhere on his body, with room round him; between two the nearer
	float Bo = Reach, Bf = Reach * 0.8f; O.Hover = O.Foe = -1;
	for (const FPFPlayer& Q : P) if (!Q.bSentOff)
	{
		const FVector2D F = ScreenOf28(Q.Pos); const FVector2D Near(F.X, FMath::Clamp(Mouse.Y, F.Y - Tall * 0.85, F.Y)); const float D = FVector2D::Distance(Mouse, Near);
		if (Q.Team == Tm) { if (D < Bo) { Bo = D; O.Hover = Q.Index; } } else if (D < Bf) { Bf = D; O.Foe = Q.Index; }
	}
	if (O.Hover >= 0) O.Foe = -1;
	const bool bOurs = !bDead && ((Ball.Owner >= 0 && P[Ball.Owner].Team == Tm) || (Ball.Owner < 0 && MouseWho28() >= 0 && O.Sel < 0));
	const int32 Who = bDead ? -1 : MouseWho28(); auto Name = [&](int32 I) { return P[I].Setup.Name.ToUpper(); };
	auto Give = [&](int32 Kind, int32 From, int32 To, FVector2D At) { O.bFree = From != O.Sel; O.Kind = Kind; O.From = From; O.To = To; O.At = At; O.Age = 0.f; O.Sel = -1; O.HoldT = 0.f; ++O.Given; Sfx.Add(TEXT("ui_move")); };
	auto Send = [&](int32 I, FVector2D At)
	{
		if (I < 0) return; if (P[I].bKeeper) { MouseSay28(TEXT("THE KEEPER STAYS")); return; }
		O.RunAt[I] = At; O.RunT[I] = RunFor; O.Mark[I] = -1; ++O.Given; ++O.Done; ++O.Runs; MouseSay28(Name(I) + (I == Ball.Owner ? TEXT(" TAKES IT THERE") : TEXT(" GOES THERE"))); O.Sel = -1; Sfx.Add(TEXT("ui_move"));
	};
	auto Close = [&](int32 F)   // one of theirs: the nearest of yours goes to him, and at the ball when he has it
	{
		const int32 I = P.IsValidIndex(O.Sel) && !P[O.Sel].bKeeper && O.Sel != Ball.Owner ? O.Sel : Nearest29(P[F].Pos); if (I < 0) return;
		O.RunAt[I] = P[F].Pos; O.RunT[I] = 9.f; for (int32& Mk : O.Mark) if (Mk == F) Mk = -1; O.Mark[I] = F; ++O.Given; ++O.Done; ++O.Runs; O.Sel = -1; MouseSay28(Name(I) + (Ball.Owner == F ? TEXT(" GOES FOR THE BALL") : TEXT(" STAYS WITH ") + Name(F))); Sfx.Add(TEXT("ui_move"));
		if (Ball.Owner == F) { O.Hunt = I; O.HuntT = 5.f; }
	};
	auto Man = [&](int32 T)   // a click on one of yours
	{
		if (T == O.Sel) O.Sel = -1;
		else if (P.IsValidIndex(O.Sel) && O.Sel != Ball.Owner) { O.Sel = T; O.HoldT = 0.f; MouseSay28(Name(T) + (T == Ball.Owner ? TEXT(" KEEPS IT") : TEXT(": CLICK WHERE HE GOES"))); }   // the one picked has no ball to give: this one instead
		else if (Who < 0 || Who == T || (!bOurs && O.Sel < 0)) { O.Sel = T; O.HoldT = 0.f; MouseSay28(Name(T) + (T == Ball.Owner ? TEXT(" KEEPS IT") : TEXT(": CLICK WHERE HE GOES"))); }
		else { Give(1, Who, T, P[T].Pos); MouseSay28(Name(Who) + TEXT(" TO ") + Name(T)); }
	};
	// taken hold of, and pulled: the match slows down till you let go
	if (O.Grab >= 0 && !O.bDrag && FVector2D::Distance(Mouse, O.GrabAt) > FMath::Max(16.f, Tall * 0.4f)) O.bDrag = true;
	O.bSlow = bSlow || O.bDrag;
	if (O.Grab >= 0 && P[O.Grab].bSentOff) { O.Grab = -1; O.bDrag = false; }
	if (O.bDrag) O.IdleT = 0.f;
	if (bR)
	{
		if (O.bDrag || O.Grab >= 0) { O.Grab = -1; O.bDrag = false; }   // let go of him again
		else if (O.Hover >= 0) { O.Sel = O.Hover == O.Sel ? -1 : O.Hover; O.HoldT = 0.f; if (O.Sel >= 0) MouseSay28(Name(O.Sel) + (O.Sel == Ball.Owner ? TEXT(" KEEPS IT") : TEXT(": CLICK WHERE HE GOES"))); }
		else if (O.Foe >= 0) Close(O.Foe);
		else Send(P.IsValidIndex(O.Sel) ? O.Sel : Nearest29(Gc), Gc);
	}
	else if (bL)
	{
		if (O.Hover >= 0) { O.Grab = O.Hover; O.GrabAt = Mouse; O.bDrag = false; }
		else if (GoalSpot29(G) && Who >= 0 && FVector2D::Distance(P[Who].Pos, GoalCentre(Tm, true)) > 42.f) MouseSay28(TEXT("TOO FAR TO SHOOT"));
		else if (GoalSpot29(G) && Who >= 0) { Give(3, Who, -1, GoalCentre(Tm, true)); MouseSay28(Name(Who) + TEXT(" SHOOTS")); }
		else if (O.Foe >= 0 && !bOurs) Close(O.Foe);
		else if (FMath::Abs(G.X) < 56.f && FMath::Abs(G.Y) < 37.f)
		{
			if (P.IsValidIndex(O.Sel) && O.Sel != Ball.Owner) Send(O.Sel, Gc);
			else if (bOurs && Who >= 0) { Give(2, Who, -1, Gc); MouseSay28(Name(Who) + TEXT(" INTO SPACE")); }
			else Send(Nearest29(Gc), Gc);
		}
	}
	if (bUp && O.Grab >= 0) { const int32 I = O.Grab; const bool bD = O.bDrag; O.Grab = -1; O.bDrag = false; if (bD) Send(I, Gc); else Man(I); }
	if ((Key == TEXT('s') || Key == TEXT('c')) && Who < 0) MouseSay28(bDead ? TEXT("WAIT FOR THE BALL") : TEXT("WIN THE BALL FIRST"));
	else if (Key == TEXT('s') && FVector2D::Distance(P[Who].Pos, GoalCentre(Tm, true)) > 42.f) MouseSay28(TEXT("TOO FAR TO SHOOT"));
	else if (Key == TEXT('s')) { Give(3, Who, -1, GoalCentre(Tm, true)); MouseSay28(Name(Who) + TEXT(" SHOOTS")); }
	else if (Key == TEXT('c')) { Give(4, Who, -1, GoalCentre(Tm, true) - FVector2D(AttackDir(Tm) * 8.f, 0)); MouseSay28(Name(Who) + TEXT(" CROSSES")); }
	else if (Key == TEXT('x')) { O.Kind = 0; O.Sel = O.Hunt = -1; O.HuntT = 0.f; for (float& T : O.RunT) T = 0.f; MouseSay28(TEXT("AS YOU WERE")); }
	const float Rt = O.bSlow ? Dt * 0.25f : Dt; O.HuntT = FMath::Max(0.f, O.HuntT - Rt); if (!bDead) for (float& T : O.RunT) T = FMath::Max(0.f, T - Rt);   // (sent while the ball is dead: the time runs from the kick)
}

// the man with the ball: true when an order (or the wait for one) has him, not his own head
bool FPFMatch::MouseCarrier28(FPFPlayer& Pl, float Dt)
{
	FMouse28& O = Ms28; if (Phase != EPFPhase::Play) return false;
	const bool bHands = Pl.bKeeper && bKeeperHands; const float Rd = Dt / FMath::Max(0.1f, GameSpeed);
	if (Pl.Act != EPFAct::None && !(Pl.Act == EPFAct::Clip && Pl.PendingKick == EPFKick::None)) return false;
	if (O.Kind && O.From == Pl.Index)
	{
		const int32 K = O.Kind; const int32 Ad = AttackDir(Pl.Team); const FVector2D Goal = GoalCentre(Pl.Team, true);
		O.Kind = 0; ++O.Done; O.RunT[Pl.Index] = 0.f;
		FVector2D At = O.At; int32 To = O.To; if (To >= 0 && !P[To].bSentOff) At = P[To].Pos + P[To].Vel * FMath::Clamp(float(FVector2D::Distance(P[To].Pos, Pl.Pos)) / 22.f, 0.25f, 0.9f); else To = -1;   // v0.29: as far ahead of him as the ball needs time to get there
		if (K <= 2) { ++O.PassTry; O.PassFrom = Pl.Index; O.PassT = 0.f; }
		if (K <= 2 && To < 0)
		{
			// into space: the man who gets there soonest is sent after it
			float Bd = 1e9f; for (const FPFPlayer& Q : P) if (Q.Team == Pl.Team && !Q.bKeeper && !Q.bSentOff && Q.Index != Pl.Index) { const float D = FVector2D::Distance(Q.Pos + Q.Vel * 0.5f, At); if (D < Bd) { Bd = D; To = Q.Index; } }
			if (To >= 0) { O.RunAt[To] = At; O.RunT[To] = 5.f; }
		}
		if (bHands)
		{
			const bool bFar = K >= 3 || FVector2D::Distance(At, Pl.Pos) > 30.f;
			StartClip(Pl, bFar ? TEXT("gk_punt") : TEXT("gk_throw"), bFar ? EPFKick::Punt : EPFKick::Throw); Pl.KickTarget = K >= 3 ? -1 : To; Pl.KickAim = K >= 3 ? Pl.Pos + FVector2D(Ad * 50.f, 0) : At; Pl.KickPower = bFar ? 1.f : 0.6f;
			return true;
		}
		if (K == 3)
		{
			float KY = 0.f; for (const FPFPlayer& Q : P) if (Q.bKeeper && Q.Team != Pl.Team && !Q.bSentOff) KY = Q.Pos.Y;
			const float Side = Rng.Unit() < 0.55f + 0.4f * Pl.Setup.Stats.Shooting / 100.f ? (KY > 0 ? -1.f : 1.f) : (KY > 0 ? 1.f : -1.f);
			StartClip(Pl, TEXT("shot"), EPFKick::Shot); Pl.KickAim = Goal + FVector2D(0, Side * Rng.Range(1.6f, 3.1f)); Pl.KickPower = FMath::Clamp(0.55f + float(FVector2D::Distance(Goal, Pl.Pos)) / 60.f, 0.6f, 1.f); Pl.KickTarget = -1;
			return true;
		}
		if (K == 4)
		{
			// the most open man in the box, else the spot itself
			float Bs = -1e9f; for (const FPFPlayer& Q : P)
			{
				if (Q.Team != Pl.Team || Q.Index == Pl.Index || Q.bKeeper || Q.bSentOff || Q.Pos.X * Ad < 34.f || FMath::Abs(Q.Pos.Y) > 19.f) continue;
				float Op = 6.f; for (const FPFPlayer& E : P) if (E.Team != Pl.Team && !E.bSentOff) Op = FMath::Min(Op, (float)FVector2D::Distance(E.Pos, Q.Pos)); if (Op > Bs) { Bs = Op; To = Q.Index; At = Q.Pos + Q.Vel * 0.8f; }
			}
		}
		const float D = FVector2D::Distance(At, Pl.Pos); bool bOver = K == 4 || D > 34.f;
		if (!bOver && K == 1) for (const FPFPlayer& E : P)   // somebody stands in the line of it: over him
		{
			if (E.Team == Pl.Team || E.bSentOff) continue; const FVector2D L = N28(At - Pl.Pos), R = E.Pos - Pl.Pos; const float Al = FVector2D::DotProduct(R, L);
			if (D > 12.f && Al > 2.f && Al < D - 2.f && FMath::Abs(FVector2D::CrossProduct(L, R)) < 1.1f) bOver = true;
		}
		// v0.29: he plays it and goes: a midfielder or forward who has given it runs on past his man for the ball back
		if (K == 1 && !Pl.bKeeper && Pl.Setup.Role != EPFRole::DEF && Pl.Pos.X * Ad < 40.f)
		{
			const float Ln = FMath::Max(FMath::Max(SecondLastX(1 - Pl.Team, Ad), float(Ball.Pos.X) * Ad), 0.f) - 0.8f, X = FMath::Min(float(Pl.Pos.X) * Ad + 13.f, FMath::Min(Ln, 46.f));
			if (X > Pl.Pos.X * Ad + 3.f) { O.RunAt[Pl.Index] = FVector2D(X * Ad, FMath::Clamp(Pl.Pos.Y + (At.Y > Pl.Pos.Y ? -2.f : 2.f), -32.f, 32.f)); O.RunT[Pl.Index] = 3.2f; O.Mark[Pl.Index] = -1; }
		}
		if (bOver) { StartClip(Pl, TEXT("lob"), EPFKick::Lob); Pl.KickTarget = To; Pl.KickPower = 0.8f; SetCross(Pl, At, FMath::Clamp((D - 12.f) / 26.f, 0.15f, 1.f), false); if (K <= 2) Pl.KickAim = At; }
		else if (K == 2) { StartClip(Pl, TEXT("pass"), EPFKick::Through); Pl.KickTarget = To; Pl.KickAim = At; Pl.KickPower = 0.7f; bPadThroughFixed = true; O.ThruBy = Pl.Index; PadThroughT = To >= 0 ? FMath::Max(0.6f, float(FVector2D::Distance(P[To].Pos, At)) / FMath::Max(5.f, P[To].A.MaxSpeed)) : 1.f; }
		else { StartClip(Pl, TEXT("pass"), EPFKick::Pass); Pl.KickTarget = To; Pl.KickAim = At; Pl.KickPower = 0.6f; }
		return true;
	}
	if (O.RunT[Pl.Index] > 0.f && O.Mark[Pl.Index] < 0 && !bHands && !Pl.bKeeper)
	{
		const FVector2D D = O.RunAt[Pl.Index] - Pl.Pos; if (D.Size() < 1.2f) { O.RunT[Pl.Index] = 0.f; return false; }
		Pl.Wish = N28(D); Pl.bSprint = D.Size() > 8.f; return true;   // sent somewhere with the ball at his feet
	}
	// picked and waiting for the word; and (v0.29) while the mouse is busy anybody who gets it with room round him carries it a moment before he makes
	// up his own mind, so there is time to say something. Pressed, near their goal, or with nobody at the mouse, he plays as he would
	float Nd = 99.f; for (const FPFPlayer& E : P) if (E.Team != Pl.Team && !E.bSentOff) Nd = FMath::Min(Nd, float(FVector2D::Distance(E.Pos, Pl.Pos)));
	const bool bPicked = O.Sel == Pl.Index && (O.HoldT += Rd) < KeepFor;
	const bool bWait = (O.bSlow || O.IdleT < 2.5f) && O.OwnT < 1.3f && Nd > 3.f && Pl.Pos.X * AttackDir(Pl.Team) < 30.f;
	if (!bHands && !Pl.bKeeper && (bPicked || bWait))
	{
		FVector2D W = N28(GoalCentre(Pl.Team, true) - Pl.Pos); for (const FPFPlayer& E : P) if (E.Team != Pl.Team && !E.bSentOff) { const FVector2D A = Pl.Pos - E.Pos; const float D = A.Size(); if (D < 6.f) W += N28(A) * (6.f - D) * 0.5f; }
		if (FMath::Abs(Pl.Pos.Y) > 31.f) W.Y = -FMath::Sign(Pl.Pos.Y) * 0.6f;
		Pl.Wish = N28(W) * 0.6f; Pl.bSprint = false; return true;
	}
	return false;
}

bool FPFMatch::MouseRun28(FPFPlayer& Pl, float Dt)
{
	FMouse28& O = Ms28; if (O.RunT[Pl.Index] <= 0.f || Pl.Act != EPFAct::None) return false;
	if (Ball.Owner < 0 && P.IsValidIndex(Ball.LastTouch) && Ball.LastTouch != Pl.Index && P[Ball.LastTouch].KickTarget == Pl.Index && FVector2D::Distance(FVector2D(Ball.Pos.X, Ball.Pos.Y), Pl.Pos) < 14.f) return false;   // it is coming to him: he meets it
	if (const int32 F = O.Mark[Pl.Index]; P.IsValidIndex(F))   // v0.29: told to stay with one of theirs: between him and your goal, a pace off; he has the ball: at him
	{
		if (Ball.Owner >= 0 && P[Ball.Owner].Team == Pl.Team) { O.Mark[Pl.Index] = -1; O.RunT[Pl.Index] = 0.f; return false; }
		if (Ball.Owner == F) { O.Hunt = Pl.Index; O.HuntT = 1.f; return false; }
		O.RunAt[Pl.Index] = P[F].Pos + P[F].Vel * 0.3f + N28(GoalCentre(Pl.Team, false) - P[F].Pos) * 1.8f;
	}
	const FVector2D D = O.RunAt[Pl.Index] - Pl.Pos; const float L = D.Size();
	Pl.Wish = L > 0.8f ? N28(D) * FMath::Clamp(L / 2.f, 0.35f, 1.f) : FVector2D::ZeroVector; Pl.bSprint = L > 4.f;
	return true;
}

// ------------------------------------------------------------------------------------------------ the screen
void UPFFlow::BoardStep29(int32 D)
{
	Board29 = (Board29 + D + PFView28::Boards) % PFView28::Boards; ViewCheck(); SaveOptions();
	if (MatchActor) MatchActor->Match.MouseSay28(FString::Printf(TEXT("CAMERA %d OF %d: %s"), Board29 + 1, PFView28::Boards, PFView28::Get(PFView28::Mouse + Board29).Name));
}

void UPFFlow::MouseTick28(const FPFPadState& Pad, float Dt, FPFMatch& M)
{
	TCHAR K = 0; bool bCam = Pad.pBack; for (TCHAR T0 : Pad.Typed) { const TCHAR T = FChar::ToLower(T0); if (T == TEXT('s') || T == TEXT('c') || T == TEXT('x') || (T >= TEXT('1') && T <= TEXT('3'))) K = T; if (T == TEXT('v')) bCam = true; }
	if (bCam && !M.OpeningNow()) { BoardStep29(1); PlaySfx(TEXT("ui_move"), 0.5f); }
	if (Pad.Wheel) M.Bd29.Want = FMath::Clamp(M.Bd29.Want * (Pad.Wheel > 0 ? 1.18f : 1.f / 1.18f), 1.f, 2.2f); if (M.Bd29.Want < 1.03f) M.Bd29.Want = 1.f;
	APlayerController* Pc = WorldRef.IsValid() ? WorldRef->GetFirstPlayerController() : nullptr;
	bool bSlow = Pc && Pc->IsInputKeyDown(EKeys::SpaceBar); FVector2D Mp = Pad.Mouse; bool bL = Pad.pClick, bR = Pad.pRClick, bUp = Pad.rClick; if (Pad.bMouse) M.Ms28.IdleT = 0.f;
	// test: -pfmouseauto works the mouse itself (passes, balls into space, men pulled, men sent, theirs closed down, S, C), so the orders can be
	// filmed and counted. -pfmouseidle: nobody at the mouse, the side plays itself (what the orders are measured against)
	static const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("pfmouseauto")); static float ZTest = -1.f; if (ZTest < 0.f) { ZTest = 0.f; FParse::Value(FCommandLine::Get(), TEXT("pfboardzoom="), ZTest); } if (ZTest > 1.f) M.Bd29.Want = ZTest;
	static FVector2D LastAuto(900, 500);
	if (bAuto && M.Phase == EPFPhase::Play)
	{
		static float T = 0.f; static int32 N = 0, St = 0; static FVector2D Pt(900, 500), Pe(900, 500); T += Dt; const int32 Tm = M.Setup.MouseTeam, Ad = M.AttackDir(Tm); bL = bR = bUp = false; M.Ms28.IdleT = 0.f;
		if (St == 1) { bUp = true; St = 0; }                                                             // a click let go
		else if (St >= 2) { Pt = FMath::Lerp(Pt, Pe, 0.2); if (++St > 26) { Pt = Pe; bUp = true; St = 0; T = 0.f; } }   // a man pulled
		else if (T > 1.1f && !M.Ms28.Kind)
		{
			T = 0.f; const int32 Who = M.MouseWho28(); const bool bBall = M.Ball.Owner >= 0 && M.P[M.Ball.Owner].Team == Tm; ++N; int32 To = -1; float Bs = -1e9f;
			auto Feet = [&](int32 i) { return M.ScreenOf28(M.P[i].Pos) - FVector2D(0, 24.f * M.DrawSpriteScale); };
			if (Who >= 0) for (const FPFPlayer& Q : M.P) if (Q.Team == Tm && !Q.bKeeper && !Q.bSentOff && Q.Index != Who) { const float D = FVector2D::Distance(Q.Pos, M.P[Who].Pos); if (D < 6.f || D > 30.f) continue; const float V = (Q.Pos.X - M.P[Who].Pos.X) * Ad - 26.f * M.LaneRisk29(Who, Q.Pos, Q.Index); if (V > Bs) { Bs = V; To = Q.Index; } }
			const float Gd = Who >= 0 ? FVector2D::Distance(M.P[Who].Pos, FVector2D(Ad * 52.5f, 0)) : 99.f;
			if (!bBall) { if (M.Ball.Owner >= 0) { Pt = Feet(M.Ball.Owner); (N & 1 ? bL : bR) = true; St = 1; } else if (N % 3 == 0) { Pt = M.ScreenOf28(FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)); bR = true; } }
			else if (Gd < 24.f && N % 2) { if (FMath::Abs(M.P[Who].Pos.Y) > 14.f) K = TEXT('c'); else { Pt = M.ScreenOf28(FVector2D(Ad * 52.5f, 0)); bL = true; St = 1; } }
			else if (N % 6 == 3 && To >= 0) { Pt = M.ScreenOf28(FVector2D(FMath::Clamp(M.P[To].Pos.X + Ad * 9.f, -50., 50.), M.P[To].Pos.Y)); bL = true; St = 1; }
			else if (N % 6 == 4 && To >= 0) { Pt = Feet(To); Pe = M.ScreenOf28(FVector2D(FMath::Clamp(M.P[To].Pos.X + Ad * 12.f, -50., 50.), M.P[To].Pos.Y + 4.f)); bL = true; St = 2; }
			else if (To >= 0) { Pt = Feet(To); bL = true; St = 1; }
		}
		LastAuto = Pt;
	}
	if (bAuto) { Mp = LastAuto; MouseU = FVector2D((Mp.X - OX) / MU, (Mp.Y - OY) / MU); }
	static float Lg = 0.f; Lg += Dt; if (Lg > 10.f) { Lg = 0.f; UE_LOG(LogPF, Display, TEXT("PF28 mouse: %d orders, %d carried out, %d ran out; passes %d, arrived %d; men sent %d; %.0f' %d-%d"), M.Ms28.Given, M.Ms28.Done, M.Ms28.Lost, M.Ms28.PassTry, M.Ms28.PassOk, M.Ms28.Runs, M.MatchClock, M.Score[0], M.Score[1]); }
	if (!bAuto && !Pad.bLMB && !bL && M.Ms28.Grab >= 0) bUp = true;   // let go while the window was looking elsewhere
	for (TCHAR T : Pad.Typed) if (FChar::ToLower(T) == TEXT('h')) { bHelp31 = !bHelp31; PlaySfx(TEXT("ui_move"), 0.5f); }
	M.MouseInput28(Dt, Mp, bL, bR, K, bSlow, bUp);
	if (M.Ms28.Given != HelpGiven31) { const int32 Was = Help31; if (M.Ms28.Given > HelpGiven31) Help31 += M.Ms28.Given - HelpGiven31; HelpGiven31 = M.Ms28.Given; if (Was < 25 && Help31 >= 25) SaveOptions(); }
}

void UPFFlow::MouseDraw28(UCanvas* C, const FPFMatch& M)
{
	const FPFMatch::FMouse28& O = M.Ms28; const FLinearColor Gold = PFHex(0xFFD23C), Blue = PFHex(0x7FC4FF), Wht = FLinearColor::White; const float Pr = C->ClipY / 1080.f;
	if (M.Phase == EPFPhase::Play && !M.OpeningNow())
	{
		auto Ring = [&](FVector2D G, float R, FLinearColor Col, float W)
		{
			FVector2D L = FVector2D::ZeroVector; for (int32 i = 0; i <= 28; ++i) { const float A = i * 2.f * PI / 28.f; const FVector2D S = M.ScreenOf28(G + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R); if (i) { FCanvasLineItem I(L, S); I.SetColor(Col); I.LineThickness = W * Pr; C->DrawItem(I); } L = S; }
		};
		auto Arrow = [&](FVector2D A, FVector2D B, FLinearColor Col, bool bDash)
		{
			const FVector2D S = M.ScreenOf28(A), E = M.ScreenOf28(B), D = (E - S).GetSafeNormal(), Q(-D.Y, D.X); const float Len = FVector2D::Distance(S, E); if (Len < 8.f) return;
			auto Ln = [&](FVector2D X, FVector2D Y, FLinearColor Cc, float W) { FCanvasLineItem I(X, Y); I.SetColor(Cc); I.LineThickness = W * Pr; C->DrawItem(I); };
			for (int32 k = 0; k < 2; ++k)
			{
				const FVector2D Of = k ? FVector2D::ZeroVector : FVector2D(0, 2.f * Pr); const FLinearColor Cc = k ? Col : FLinearColor(0, 0, 0, 0.55f); const float St = bDash ? 16.f * Pr : Len, Off = bDash ? FMath::Fmod(Time * 40.f * Pr, St) : 0.f;
				for (float T = -Off; T < Len - 12.f * Pr; T += St) { const float T0 = FMath::Max(0.f, T), T1 = FMath::Min(Len - 12.f * Pr, T + St * (bDash ? 0.6f : 1.f)); if (T1 > T0) Ln(S + D * T0 + Of, S + D * T1 + Of, Cc, 4.f); }
				Ln(E + Of, E - D * 18.f * Pr + Q * 9.f * Pr + Of, Cc, 4.f); Ln(E + Of, E - D * 18.f * Pr - Q * 9.f * Pr + Of, Cc, 4.f);
			}
		};
		// his name and number, small, under his feet
		TArray<FVector4f, TInlineAllocator<6>> Tags;   // v0.31: two name plates never lie on each other: the later one goes under the first
		auto Tag = [&](int32 I, FLinearColor Col)
		{
			const FPFPlayer& Q = M.P[I]; const FVector2D S = M.ScreenOf28(Q.Pos); const float Bx = (S.X - OX) / MU; float By = (S.Y - OY) / MU + 13.f; const FString Tx = FString::Printf(TEXT("%s  %d"), *Q.Setup.Name.ToUpper(), Q.Setup.Stats.Overall(Q.bKeeper));
			const float Wt = FMath::Min(210.f, 26.f + 11.5f * Tx.Len()); for (int32 k = 0; k < Tags.Num(); ++k) for (const FVector4f& R : Tags) if (FMath::Abs(Bx - R.X) < (Wt + R.Z) * 0.5f + 2.f && FMath::Abs(By - R.Y) < 26.f) By = R.Y + 27.f; Tags.Add(FVector4f(Bx, By, Wt, 0.f));
			DBox(C, Bx - Wt * 0.5f, By, Wt, 25, PFHex(0x050A1E, 0.80f)); CTxV(C, Tx, Bx, By, 25, 20, Col, EPFAlign::Center, false, Wt - 8.f);
		};
		const int32 Who = M.MouseWho28(); const FVector2D Mg = M.GroundOf28(DP(MouseU.X, MouseU.Y)); const bool bBusy = O.IdleT < 5.f, bOurs = M.Ball.Owner >= 0 && M.P[M.Ball.Owner].Team == M.Setup.MouseTeam; const FLinearColor Red = PFHex(0xFF6A4A), Grn = PFHex(0x7CF07C);
		auto RiskCol = [&](float R) { FLinearColor X = R < 0.5f ? FMath::Lerp(Grn, Gold, R * 2.f) : FMath::Lerp(Gold, Red, R * 2.f - 1.f); X.A = 0.9f; return X; };
		for (int32 i = 0; i < 22 && i < M.P.Num(); ++i) if (O.RunT[i] > 0.f && !(O.bDrag && i == O.Grab))
		{
			FLinearColor Cc = O.Mark[i] >= 0 ? Red : Blue; Cc.A = FMath::Clamp(O.RunT[i], 0.2f, 0.85f); const FVector2D At = O.Mark[i] >= 0 && M.P.IsValidIndex(O.Mark[i]) ? M.P[O.Mark[i]].Pos : O.RunAt[i];
			if (FVector2D::Distance(M.P[i].Pos, At) > 2.5f) { Arrow(M.P[i].Pos, At, Cc, true); Ring(At, O.Mark[i] >= 0 ? 1.4f : 0.7f, Cc, 2.f); }
		}
		if (O.bDrag && M.P.IsValidIndex(O.Grab)) { Arrow(M.P[O.Grab].Pos, Mg, Gold, false); Ring(M.P[O.Grab].Pos, 1.6f, Gold, 4.f); Ring(Mg, 1.0f, Gold, 3.f); Tag(O.Grab, Gold); }
		else
		{
			// before the click: where the ball would go, green when the way is clear, red when one of theirs is in it
			if (bBusy && bOurs && Who >= 0 && !O.Kind && (O.Sel < 0 || O.Sel == Who) && O.Hover != Who)
			{
				if (M.GoalSpot29(Mg)) { Arrow(M.P[Who].Pos, Mg, Gold, false); Tag(Who, Gold); }
				else if (O.Hover >= 0) { const FLinearColor Rc = RiskCol(M.LaneRisk29(Who, M.P[O.Hover].Pos, O.Hover)); Arrow(M.P[Who].Pos, M.P[O.Hover].Pos, Rc, false); Ring(M.P[O.Hover].Pos, 1.5f, Rc, 3.5f); }
				else if (FMath::Abs(Mg.X) < 53.f && FMath::Abs(Mg.Y) < 34.5f) { FLinearColor Rc = RiskCol(M.LaneRisk29(Who, Mg)); Rc.A = 0.5f; Arrow(M.P[Who].Pos, Mg, Rc, true); }
			}
			else if (bBusy && O.Hover >= 0) Ring(M.P[O.Hover].Pos, 1.5f, Wht, 3.f);
			else if (bBusy && O.Sel < 0 && O.Foe < 0 && !bOurs && FMath::Abs(Mg.X) < 53.f && FMath::Abs(Mg.Y) < 34.5f) { const int32 I = M.Nearest29(Mg); if (I >= 0) { Ring(M.P[I].Pos, 1.4f, PFHex(0x7FC4FF, 0.8f), 2.5f); Arrow(M.P[I].Pos, Mg, PFHex(0x7FC4FF, 0.35f), true); } }
			if (bBusy && O.Foe >= 0 && !bOurs) { Ring(M.P[O.Foe].Pos, 1.5f, Red, 3.5f); const int32 I = O.Sel >= 0 ? O.Sel : M.Nearest29(M.P[O.Foe].Pos); if (I >= 0) Arrow(M.P[I].Pos, M.P[O.Foe].Pos, PFHex(0xFF6A4A, 0.6f), true); Tag(O.Foe, Red); }
			if (O.Sel >= 0 && O.Sel != M.Ball.Owner) { Ring(M.P[O.Sel].Pos, 1.7f + 0.15f * FMath::Sin(Time * 8.f), Gold, 4.f); if (O.Hover < 0) Arrow(M.P[O.Sel].Pos, Mg, PFHex(0xFFD23C, 0.5f), true); Tag(O.Sel, Gold); }
			if (Who >= 0 && Who != O.Sel) Ring(M.P[Who].Pos, 1.6f, Wht, 3.f); else if (Who >= 0 && Who == M.Ball.Owner) Ring(M.P[Who].Pos, 1.7f + 0.15f * FMath::Sin(Time * 8.f), Gold, 4.f);
			if (bBusy && O.Hover >= 0 && O.Hover != O.Sel) Tag(O.Hover, Wht);
			if (M.Ball.Owner >= 0 && M.Ball.Owner != O.Hover && M.Ball.Owner != O.Sel && M.Ball.Owner != O.Foe && !(O.Kind && O.From == M.Ball.Owner)) Tag(M.Ball.Owner, M.P[M.Ball.Owner].Team == M.Setup.MouseTeam ? Wht : PFHex(0xFFC0B0));
		}
		{   // the ball, found at a glance
			const FVector2D Bs = M.bBallDrawn30 ? M.BallDrawn30 : M.BallScreen29(); const float R = 13.f * Pr;
			// v0.30 trail30: a ball struck hard leaves a streak, so it is not lost from up here
			static const bool bTr = PF::Ship(TEXT("trail30")); static FVector2D Tr[14]; static double Tt[14]; static int32 Tn = 0; const double Nw = FPlatformTime::Seconds(); bool bHard = M.Ball.Owner < 0 && M.Ball.Vel.Size() > 15.f;
			for (const FPFPlayer& Kp : M.P) if (Kp.bKeeper && FVector2D::Distance(Kp.Pos, FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)) < 5.f) bHard = false;   // v0.31: a hard white bar over the diving keeper
			if (bTr && bHard) { if (!Tn || FVector2D::Distance(Tr[(Tn - 1) % 14], Bs) > 5.f * Pr) { if (Tn && FVector2D::Distance(Tr[(Tn - 1) % 14], Bs) > 160.f * Pr) Tn = 0; Tr[Tn % 14] = Bs; Tt[Tn % 14] = Nw; ++Tn; } } else if (!bHard) Tn = 0;
			for (int32 k = FMath::Max(1, Tn - 13); k < Tn; ++k) { const float A = FMath::Clamp(1.f - float(Nw - Tt[k % 14]) / 0.3f, 0.f, 1.f) * float(k - (Tn - 14)) / 14.f; if (A <= 0.f) continue; FCanvasLineItem I(Tr[(k - 1) % 14], Tr[k % 14]); I.SetColor(FLinearColor(1.f, 1.f, 0.9f, 0.55f * A)); I.LineThickness = (1.5f + 4.f * A) * Pr; I.BlendMode = SE_BLEND_Translucent; C->DrawItem(I); }
			for (int32 k = 0; k < 2; ++k) { const FLinearColor Cc = k ? Wht : FLinearColor(0, 0, 0, 0.6f); FVector2D L = FVector2D::ZeroVector; for (int32 i = 0; i <= 16; ++i) { const float A = i * PI / 8.f; const FVector2D S = Bs + FVector2D(FMath::Cos(A) * R, FMath::Sin(A) * R); if (i) { FCanvasLineItem I(L, S); I.SetColor(Cc); I.LineThickness = (k ? 2.f : 4.f) * Pr; C->DrawItem(I); } L = S; } }
		}
		if (O.Kind && M.P.IsValidIndex(O.From))
		{
			static const TCHAR* Kn[5] = { TEXT(""), TEXT("PASS"), TEXT("PASS"), TEXT("SHOOT"), TEXT("CROSS") }; const FVector2D To = M.P.IsValidIndex(O.To) ? M.P[O.To].Pos : O.At, Fs = M.ScreenOf28(M.P[O.From].Pos);
			Arrow(M.P[O.From].Pos, To, Gold, true); Ring(M.P[O.From].Pos, 1.9f, Gold, 4.f); if (O.To >= 0) Ring(To, 1.5f, Gold, 3.f);
			const float Bx = (Fs.X - OX) / MU, By = (Fs.Y - OY) / MU + 16.f; DBox(C, Bx - 52, By, 104, 30, PFHex(0x050A1E, 0.85f)); CTxV(C, Kn[O.Kind], Bx, By, 30, 24, Gold, EPFAlign::Center, true);
		}
	}
	// what the last order was, and the keys
	if (O.NoteT > 0.f) { const float A = FMath::Clamp(O.NoteT / 0.4f, 0.f, 1.f); DBox(C, 660, 20, 600, 52, PFHex(0x050A1E, 0.88f * A)); CNine(C, TEXT("slot"), 660, 20, 600, 52, A); CTxV(C, O.Note, 960, 20, 52, 28, PFHex(0xFFE680, A), EPFAlign::Center, true, 560); }
	if (M.OpeningNow()) return;   // v0.31: nothing to click yet
	if (M.Phase == EPFPhase::Goal) return;   // v0.30: nothing to click while they celebrate
	// v0.31: 25 orders in, he knows them: one small line is left (H: all of it again). A man picked, or pulled, still says what to do next
	static const bool bSm31 = PF::Ship(TEXT("help31"));
	if (bSm31 && Help31 >= 25 && !bHelp31 && !O.bSlow && !(O.Sel >= 0 && O.Sel != M.Ball.Owner))
	{
		static const TCHAR* Ms[3] = { TEXT("1 DEFEND"), TEXT("2 NORMAL"), TEXT("3 ATTACK") }; DBox(C, 730, 1034, 460, 32, PFHex(0x050A1E, 0.62f));
		for (int32 i = 0; i < 3; ++i) CTxV(C, Ms[i], 800 + i * 116, 1034, 32, 20, i == FMath::Clamp(O.Mood, 0, 2) ? Gold : PFHex(0x8F9CC8), EPFAlign::Center, i == O.Mood);
		CTxV(C, TEXT("H HELP"), 1144, 1034, 32, 20, PFHex(0xB9C6EE), EPFAlign::Center); return;
	}
	DBox(C, 336, 990, 1248, 78, PFHex(0x050A1E, 0.82f));   // between the two name plates
	if (O.bSlow) { CTxV(C, O.bDrag ? TEXT("LET GO WHERE HE IS TO RUN") : TEXT("SLOW MOTION"), 960, 990, 78, 40, Gold, EPFAlign::Center, true); return; }
	const bool bHave = M.Ball.Owner >= 0 && M.P[M.Ball.Owner].Team == M.Setup.MouseTeam; static const TCHAR* Mn[3] = { TEXT("DEFEND"), TEXT("NORMAL"), TEXT("ATTACK") };
	if (O.Sel >= 0 && O.Sel != M.Ball.Owner) CTxV(C, TEXT("CLICK WHERE HE IS TO GO, OR ONE OF THEIRS FOR HIM TO STAY WITH"), 960, 994, 36, 27, Gold, EPFAlign::Center, false, 1220);
	else CTxV(C, bHave ? TEXT("CLICK: THE BALL GOES THERE      CLICK THE GOAL: SHOOT      C: CROSS") : TEXT("CLICK THE GRASS: A MAN GOES THERE      CLICK ONE OF THEIRS: CLOSE HIM DOWN"), 960, 994, 36, 27, Wht, EPFAlign::Center, false, 1220);
	CTxV(C, FString::Printf(TEXT("PULL A MAN: HE RUNS     SPACE: SLOW     1 2 3: %s     WHEEL: CLOSER     TAB: CAMERA     X: CANCEL"), Mn[FMath::Clamp(O.Mood, 0, 2)]), 960, 1030, 32, 22, PFHex(0xB9C6EE), EPFAlign::Center, false, 1220);
}
