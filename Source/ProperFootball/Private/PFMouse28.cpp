// COUPE 98 v0.28 - FROM ABOVE (owner: "you can see the whole field and all the players. And you use your mouse, and as the game plays, the teams
// will play for you, but technically you can click a player and tell them where to pass. You can tell them when to shoot by hitting S. You can
// tell them to cross ... But your team will also play itself if you're not clicking or doing anything").
// The match is one the computer plays for both sides (Setup.bWatchOnly), seen in the view THE BOARD (PFView28). An order waits here until its man
// has the ball; then it is the next thing he does. Nothing in here runs unless Setup.MouseTeam is set, so no other match can feel it.
#include "PFFlow.h"
#include "PFGame.h"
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

void FPFMatch::MouseInput28(float Dt, FVector2D Mouse, bool bL, bool bR, TCHAR Key, bool bSlow)
{
	const int32 Tm = Setup.MouseTeam; FMouse28& O = Ms28; if (Tm < 0 || P.Num() < 22) return;
	O.bSlow = bSlow && Phase == EPFPhase::Play; O.NoteT = FMath::Max(0.f, O.NoteT - Dt);
	if (Phase != EPFPhase::Play)
	{
		// the ball is dead: what was asked for is over, and nobody can be told anything till it is in play
		O.Kind = 0; O.Sel = O.Hover = -1; O.HoldT = 0.f; for (float& T : O.RunT) T = 0.f; bPadThroughFixed = false;
		if (bL || bR || Key) MouseSay28(TEXT("WAIT FOR THE BALL")); return;
	}
	if (bPadThroughFixed && !(P.IsValidIndex(O.ThruBy) && P[O.ThruBy].Act == EPFAct::Clip && P[O.ThruBy].PendingKick == EPFKick::Through)) bPadThroughFixed = false;   // struck, or he was tackled in the wind-up
	if (O.Kind) { O.Age += Dt; if (O.Age > KickWait) { O.Kind = 0; ++O.Lost; MouseSay28(TEXT("HE NEVER GOT THE BALL")); } }
	if (P.IsValidIndex(O.Sel) && P[O.Sel].bSentOff) O.Sel = -1;
	const FVector2D G = GroundOf28(Mouse); const float Body = 32.f * DrawSpriteScale; float Bd = FMath::Max(26.f, Body * 1.1f); O.Hover = -1;
	for (const FPFPlayer& Q : P) if (Q.Team == Tm && !Q.bSentOff) { const float D = FVector2D::Distance(Mouse, ScreenOf28(Q.Pos) - FVector2D(0, Body)); if (D < Bd) { Bd = D; O.Hover = Q.Index; } }
	const int32 Who = MouseWho28(); auto Name = [&](int32 I) { return P[I].Setup.Name.ToUpper(); };
	auto Give = [&](int32 Kind, int32 From, int32 To, FVector2D At) { O.Kind = Kind; O.From = From; O.To = To; O.At = At; O.Age = 0.f; O.Sel = -1; O.HoldT = 0.f; ++O.Given; Sfx.Add(TEXT("whistle_short")); };
	if (bR)
	{
		if (O.Hover >= 0) { O.Sel = O.Hover; O.HoldT = 0.f; }
		else if (Who >= 0 && P[Who].bKeeper) MouseSay28(TEXT("THE KEEPER STAYS"));
		else if (Who >= 0) { O.RunAt[Who] = FVector2D(FMath::Clamp(G.X, -51.5f, 51.5f), FMath::Clamp(G.Y, -33.f, 33.f)); O.RunT[Who] = RunFor; ++O.Given; ++O.Done; MouseSay28(Name(Who) + TEXT(" RUNS")); O.Sel = -1; }
	}
	else if (bL)
	{
		if (O.Hover >= 0)
		{
			if (O.Hover == O.Sel) O.Sel = -1;
			else if (Who < 0 || Who == O.Hover) { O.Sel = O.Hover; O.HoldT = 0.f; }
			else { const int32 T = O.Hover; Give(1, Who, T, P[T].Pos); MouseSay28(Name(Who) + TEXT(" TO ") + Name(T)); }
		}
		else if (FMath::Abs(G.X) < 53.5f && FMath::Abs(G.Y) < 35.f && Who >= 0) { Give(2, Who, -1, FVector2D(FMath::Clamp(G.X, -51.5f, 51.5f), FMath::Clamp(G.Y, -33.f, 33.f))); MouseSay28(Name(Who) + TEXT(" INTO SPACE")); }
	}
	if ((Key == TEXT('s') || Key == TEXT('c')) && Who < 0) MouseSay28(TEXT("CLICK A MAN FIRST"));
	else if (Key == TEXT('s')) { Give(3, Who, -1, GoalCentre(Tm, true)); MouseSay28(Name(Who) + TEXT(" SHOOTS")); }
	else if (Key == TEXT('c')) { Give(4, Who, -1, GoalCentre(Tm, true) - FVector2D(AttackDir(Tm) * 8.f, 0)); MouseSay28(Name(Who) + TEXT(" CROSSES")); }
	else if (Key == TEXT('x')) { O.Kind = 0; O.Sel = -1; for (float& T : O.RunT) T = 0.f; MouseSay28(TEXT("AS YOU WERE")); }
	for (float& T : O.RunT) T = FMath::Max(0.f, T - (O.bSlow ? Dt * 0.25f : Dt));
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
		FVector2D At = O.At; int32 To = O.To; if (To >= 0 && !P[To].bSentOff) At = P[To].Pos + P[To].Vel * 0.5f; else To = -1;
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
		if (bOver) { StartClip(Pl, TEXT("lob"), EPFKick::Lob); Pl.KickTarget = To; Pl.KickPower = 0.8f; SetCross(Pl, At, FMath::Clamp((D - 12.f) / 26.f, 0.15f, 1.f), false); if (K <= 2) Pl.KickAim = At; }
		else if (K == 2) { StartClip(Pl, TEXT("pass"), EPFKick::Through); Pl.KickTarget = To; Pl.KickAim = At; Pl.KickPower = 0.7f; bPadThroughFixed = true; O.ThruBy = Pl.Index; PadThroughT = To >= 0 ? FMath::Max(0.6f, float(FVector2D::Distance(P[To].Pos, At)) / FMath::Max(5.f, P[To].A.MaxSpeed)) : 1.f; }
		else { StartClip(Pl, TEXT("pass"), EPFKick::Pass); Pl.KickTarget = To; Pl.KickAim = At; Pl.KickPower = 0.6f; }
		return true;
	}
	if (O.Sel == Pl.Index && !bHands && (O.HoldT += Rd) < KeepFor)
	{
		// picked and waiting for the word: he keeps it, away from whoever is nearest
		FVector2D W = N28(GoalCentre(Pl.Team, true) - Pl.Pos); for (const FPFPlayer& E : P) if (E.Team != Pl.Team && !E.bSentOff) { const FVector2D A = Pl.Pos - E.Pos; const float D = A.Size(); if (D < 6.f) W += N28(A) * (6.f - D) * 0.5f; }
		if (FMath::Abs(Pl.Pos.Y) > 31.f) W.Y = -FMath::Sign(Pl.Pos.Y) * 0.6f;
		Pl.Wish = N28(W) * 0.6f; Pl.bSprint = false; return true;
	}
	if (O.RunT[Pl.Index] > 0.f && !bHands && !Pl.bKeeper)
	{
		const FVector2D D = O.RunAt[Pl.Index] - Pl.Pos; if (D.Size() < 1.2f) { O.RunT[Pl.Index] = 0.f; return false; }
		Pl.Wish = N28(D); Pl.bSprint = D.Size() > 8.f; return true;   // sent somewhere with the ball at his feet
	}
	return false;
}

bool FPFMatch::MouseRun28(FPFPlayer& Pl, float Dt)
{
	FMouse28& O = Ms28; if (O.RunT[Pl.Index] <= 0.f || Pl.Act != EPFAct::None) return false;
	if (Ball.Owner < 0 && P.IsValidIndex(Ball.LastTouch) && Ball.LastTouch != Pl.Index && P[Ball.LastTouch].KickTarget == Pl.Index && FVector2D::Distance(FVector2D(Ball.Pos.X, Ball.Pos.Y), Pl.Pos) < 14.f) return false;   // it is coming to him: he meets it
	const FVector2D D = O.RunAt[Pl.Index] - Pl.Pos; const float L = D.Size();
	Pl.Wish = L > 0.8f ? N28(D) * FMath::Clamp(L / 2.f, 0.35f, 1.f) : FVector2D::ZeroVector; Pl.bSprint = L > 4.f;
	return true;
}

// ------------------------------------------------------------------------------------------------ the screen
void UPFFlow::MouseTick28(const FPFPadState& Pad, float Dt, FPFMatch& M)
{
	TCHAR K = 0; for (TCHAR T0 : Pad.Typed) if (const TCHAR T = FChar::ToLower(T0); T == TEXT('s') || T == TEXT('c') || T == TEXT('x')) K = T;
	APlayerController* Pc = WorldRef.IsValid() ? WorldRef->GetFirstPlayerController() : nullptr;
	bool bSlow = Pc && Pc->IsInputKeyDown(EKeys::SpaceBar); FVector2D Mp = Pad.Mouse; bool bL = Pad.pClick, bR = Pad.pRClick;
	// test: -pfmouseauto clicks for itself (a man, a spot, S, C, a run), so the orders can be filmed and counted
	static const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("pfmouseauto"));
	if (bAuto && M.Phase == EPFPhase::Play)
	{
		static float T = 0.f; static int32 N = 0; static FVector2D Pt(900, 500); T += Dt; const int32 Tm = M.Setup.MouseTeam; bL = bR = false; Mp = Pt;
		if (T > 1.3f && !M.Ms28.Kind)
		{
			T = 0.f; const int32 Who = M.MouseWho28(); ++N; int32 To = -1; for (int32 i = 0; i < 22; ++i) { const FPFPlayer& Q = M.P[(i + N * 5) % 22]; if (Q.Team == Tm && !Q.bKeeper && Q.Index != Who && (Who < 0 || FVector2D::Distance(Q.Pos, M.P[Who].Pos) < 26.f)) { To = Q.Index; break; } }
			const float Gd = Who >= 0 ? FVector2D::Distance(M.P[Who].Pos, FVector2D(M.AttackDir(Tm) * 52.5f, 0)) : 99.f;
			if (Who >= 0 && Gd < 24.f) K = N % 3 == 0 && FMath::Abs(M.P[Who].Pos.Y) > 14.f ? TEXT('c') : TEXT('s');
			else if (N % 5 == 3 && To >= 0) { Pt = M.ScreenOf28(M.P[To].Pos + FVector2D(M.AttackDir(Tm) * 12.f, 0)); Mp = Pt; bL = true; }
			else if (N % 5 == 4 && To >= 0) { M.Ms28.Sel = To; Pt = M.ScreenOf28(M.P[To].Pos + FVector2D(M.AttackDir(Tm) * 14.f, 4.f)); Mp = Pt; bR = true; }
			else if (To >= 0) { Pt = M.ScreenOf28(M.P[To].Pos) - FVector2D(0, 32.f * M.DrawSpriteScale); Mp = Pt; bL = true; }
		}
		static float Lg = 0.f; Lg += Dt; if (Lg > 10.f) { Lg = 0.f; UE_LOG(LogPF, Display, TEXT("PF28 mouse: %d orders, %d carried out, %d ran out; %.0f' %d-%d"), M.Ms28.Given, M.Ms28.Done, M.Ms28.Lost, M.MatchClock, M.Score[0], M.Score[1]); }
	}
	M.MouseInput28(Dt, Mp, bL, bR, K, bSlow);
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
		const int32 Who = M.MouseWho28();
		for (int32 i = 0; i < 22 && i < M.P.Num(); ++i) if (O.RunT[i] > 0.f) { Arrow(M.P[i].Pos, O.RunAt[i], Blue, true); Ring(O.RunAt[i], 0.8f, Blue, 2.f); }
		if (O.Hover >= 0 && O.Hover != Who) Ring(M.P[O.Hover].Pos, 1.5f, PFHex(0xFFFFFF, 0.8f), 2.5f);
		if (Who >= 0) { Ring(M.P[Who].Pos, 1.7f + 0.15f * FMath::Sin(Time * 8.f), O.Sel == Who ? Gold : Wht, O.Sel == Who ? 4.f : 3.f); if (!O.Kind && O.Sel == Who) Arrow(M.P[Who].Pos, O.Hover >= 0 && O.Hover != Who ? M.P[O.Hover].Pos : M.GroundOf28(DP(MouseU.X, MouseU.Y)), PFHex(0xFFD23C, 0.45f), true); }
		{   // the ball, found at a glance
			const FVector2D B = M.ScreenOf28(FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)); const float R = 11.f * Pr, By = float(M.Ball.Pos.Z) * 32.f * M.DrawSpriteScale;
			for (int32 k = 0; k < 2; ++k) { const FLinearColor Cc = k ? Wht : FLinearColor(0, 0, 0, 0.6f); FVector2D L = FVector2D::ZeroVector; for (int32 i = 0; i <= 16; ++i) { const float A = i * PI / 8.f; const FVector2D S = B + FVector2D(FMath::Cos(A) * R, FMath::Sin(A) * R - 3.f * Pr - By); if (i) { FCanvasLineItem I(L, S); I.SetColor(Cc); I.LineThickness = (k ? 2.f : 4.f) * Pr; C->DrawItem(I); } L = S; } }
		}
		if (O.Kind && M.P.IsValidIndex(O.From))
		{
			static const TCHAR* Kn[5] = { TEXT(""), TEXT("PASS"), TEXT("PASS"), TEXT("SHOOT"), TEXT("CROSS") }; const FVector2D To = M.P.IsValidIndex(O.To) ? M.P[O.To].Pos : O.At, Fs = M.ScreenOf28(M.P[O.From].Pos);
			Arrow(M.P[O.From].Pos, To, Gold, true); Ring(M.P[O.From].Pos, 1.9f, Gold, 4.f); if (O.To >= 0) Ring(To, 1.5f, Gold, 3.f);
			const float Bx = (Fs.X - OX) / MU, By = (Fs.Y - OY) / MU + 16.f; DBox(C, Bx - 52, By, 104, 30, PFHex(0x050A1E, 0.85f)); CTxV(C, Kn[O.Kind], Bx, By, 30, 24, Gold, EPFAlign::Center, true);
		}
	}
	// what the last order was, and the keys
	if (O.NoteT > 0.f) { const float A = FMath::Clamp(O.NoteT / 0.4f, 0.f, 1.f); CNine(C, TEXT("slot"), 660, 20, 600, 52, A); CTxV(C, O.Note, 960, 20, 52, 28, PFHex(0xFFE680, A), EPFAlign::Center, true, 560); }
	DBox(C, 336, 990, 1248, 78, PFHex(0x050A1E, 0.82f));   // between the two name plates
	if (O.bSlow) { CTxV(C, TEXT("SLOW MOTION"), 960, 990, 78, 40, Gold, EPFAlign::Center, true); return; }
	CTxV(C, TEXT("CLICK A TEAM-MATE OR THE GRASS: PASS        S: SHOOT        C: CROSS"), 960, 994, 36, 27, Wht, EPFAlign::Center, false, 1220);
	CTxV(C, TEXT("RIGHT CLICK A MAN: PICK HIM     RIGHT CLICK THE GRASS: RUN THERE     HOLD SPACE: SLOW     X: CANCEL"), 960, 1030, 32, 22, PFHex(0xB9C6EE), EPFAlign::Center, false, 1220);
}
