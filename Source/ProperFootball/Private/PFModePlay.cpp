// BONJOUR FOOTBALL 98 v0.35 - the seven game modes on the pitch: the hands (one button, the goal to aim at, the plan drawn with the mouse) and what is
// drawn over the match: bars, odds, the ten chances, the cut scenes of SUPER STRIKERS
#include "PFModes.h"
#include "PFFlow.h"
#include "PFGame.h"
#include "PFNation.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Misc/CommandLine.h"

namespace
{
	constexpr float Gx0 = 460.f, Gx1 = 1460.f, Gy0 = 300.f, Gy1 = 760.f;   // the goal you aim at, design units: 7.32 m by 2.44 m
	FVector2D Goal2(float Y, float Z) { return FVector2D(FMath::Lerp(Gx0, Gx1, (Y + 3.66f) / 7.32f), Gy1 - (Gy1 - Gy0) * Z / 2.44f); }
	struct FMv { const TCHAR* Name; uint32 A, B; };
	const FMv SpMove[8] = { { TEXT("DRAGON VOLLEY"), 0xFF4A1C, 0xFFC93C }, { TEXT("THUNDER CANNON"), 0x3D8BFF, 0xE8F6FF }, { TEXT("BLIZZARD CURVE"), 0x5CE0FF, 0xFFFFFF }, { TEXT("PHANTOM DRIVE"), 0x9A4DFF, 0xFFB0FF }, { TEXT("METEOR STRIKE"), 0xFF7A1C, 0xFFF0A0 }, { TEXT("TORNADO SHOT"), 0x2FD08A, 0xEAFFD0 }, { TEXT("EAGLE ARROW"), 0xFFD21C, 0xFFFFFF }, { TEXT("TRIPLE MIRAGE"), 0xFF3D9A, 0xFFE0F0 } };
	const TCHAR* const SaveNm[5] = { TEXT("IRON WALL"), TEXT("TIGER CLAW"), TEXT("CYCLONE CATCH"), TEXT("STONE FISTS"), TEXT("SKY LOCK") };
	float Ez(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
	bool ClickP() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("pfmodeclick")); return b; }   // test: a pointer that is moved and pressed as a hand would
	bool AutoP() { static const bool b = FCString::Stristr(FCommandLine::Get(), TEXT("-pfmodetest=")) != nullptr; return b; }
}

bool UPFModes::MatchTick(const FPFPadState& Pad, float Dt, FPFMatch& M)
{
	UPFFlow* Fl = F(); MouseG = M.GroundOf28(Pad.Mouse); if (!M.Is35(FPFMatch::MD_Arcade) && !M.Is35(FPFMatch::MD_Pro)) Fl->MouseShow = Pad.bPadUsed ? 0.f : 4.f;
	if (M.Is35(FPFMatch::MD_Top)) { TopTick(Pad, Dt, M); return M.M35.bAim || M.M35.bGuess || M.M35.Atk != 0; }
	if (M.Is35(FPFMatch::MD_Tac)) { TacTick(Pad, Dt, M); return true; }
	if (M.Is35(FPFMatch::MD_Tsu) && M.M35.Cut.Kind) { if (Pad.pA || Pad.pClick) { if (M.M35.Cut.T > 2.6f && M.M35.Cut.T < 4.2f) { ++M.M35.Cut.Mash; Fl->PlaySfx(TEXT("ui_move"), 0.4f); } } if (AutoP() && FMath::RandRange(0, 9) == 0) ++M.M35.Cut.Mash; }
	return false;
}

// the pad and the keys as this mode reads them
void UPFModes::MatchPad(const FPFPadState& Pad, float Dt, FPFMatch& M, FPFPadInput& In)
{
	if (AutoP() && M.Setup.MouseTeam < 0) { if (M.M35.Cut.Kind) In = FPFPadInput(); if (M.Is35(FPFMatch::MD_Tsu) && M.Ball.Owner == M.Human && M.M35.Spirit[0] > 60.f) M.TsuShot35(M.Human); if (M.Is35(FPFMatch::MD_Pro)) M.ProCall35(); return; }
	const bool bArc = M.Is35(FPFMatch::MD_Arcade), bTsu = M.Is35(FPFMatch::MD_Tsu), bPro = M.Is35(FPFMatch::MD_Pro); if (!bArc && !bTsu && !bPro) return; if (M.M35.Cut.Kind) { In = FPFPadInput(); bHold = bShooting = false; return; }
	const int32 H = M.Human; if (!M.P.IsValidIndex(H)) return; const bool bBall = M.Ball.Owner == H, bOurs = M.Ball.Owner >= 0 && M.P[M.Ball.Owner].Team == M.P[H].Team, bComing = M.Ball.Owner < 0 && M.Ball.LastTeam == M.P[H].Team && M.P.IsValidIndex(M.Ball.LastTouch) && M.P[M.Ball.LastTouch].KickTarget == H;
	if (bPro)
	{
		if (Pad.pA && !bBall && bOurs) { M.ProCall35(); In.bPass = In.bPassHeld = false; }
		// (nothing at your feet and nobody of yours has it: the button that shoots slides)
		return;
	}
	// ---- one button. Down: nothing yet. Up again soon: a pass. Still down: the shot fills, and goes when you let go
	const bool bFree = M.Phase == EPFPhase::Play && (bBall || bComing || bShooting); In.bSprint = true; In.bPass = In.bPassHeld = false;
	if (M.Phase != EPFPhase::Play) { In.bPass = Pad.pA; In.bPassHeld = Pad.bA; bHold = bShooting = false; HoldT = 0.f; }
	else if (bFree)
	{
		if (Pad.pA) { bHold = true; bShooting = false; HoldT = 0.f; }
		if (bHold && Pad.bA)
		{
			HoldT += Dt; const float Dg = FVector2D::Distance(M.P[H].Pos, M.GoalCentre(M.P[H].Team, true));
			if (HoldT > 0.15f && !bShooting) { bShooting = true; if (Dg < 36.f) In.bShootPressed = true; else In.bLob = true; bPadAim = Dg < 36.f; }
			if (bShooting) { if (bPadAim) In.bShootHeld = true; else In.bLobHeld = true; }
		}
		else if (bHold) { if (!bShooting) { In.bPass = true; } else if (bPadAim) In.bShootReleased = true; bHold = bShooting = false; }
	}
	else { if (Pad.pA && !bOurs) { In.bShootPressed = true; In.bShootReleased = true; } bHold = bShooting = false; }
	if (bTsu)
	{
		if (Pad.pY) { if (bBall) M.TsuShot35(H); In.bThrough = In.bThroughHeld = false; }
		if (Pad.pRB) { if (bBall) M.TsuDribble35(H); else M.TsuTackle35(H); In.bFinesseMod = false; }
	}
}

// ------------------------------------------------------------------------------------------------ 5. TOP GOAL
void UPFModes::TopTick(const FPFPadState& PadIn, float Dt, FPFMatch& M)
{
	FPFPadState Pad = PadIn; if (ClickP() && M.M35.bAim) { const FVector2D V = Goal2((M.M35.Seq & 1) ? 2.6f : -2.6f, 1.2f); Pad.Mouse = F()->DP(FMath::Lerp(960., V.X, FMath::Min(1., AimT * 1.4)), V.Y); Pad.pClick = AimT > 0.9f; }
	FPFMatch::FMode35& D = M.M35; UPFFlow* Fl = F(); AimT += Dt; const FVector2D Mu((Pad.Mouse.X - Fl->OX) / Fl->MU, (Pad.Mouse.Y - Fl->OY) / Fl->MU); TCHAR Key = 0; for (TCHAR K : Pad.Typed) Key = FChar::ToLower(K);
	if (D.bGuess)
	{
		// how it looks from here: their attack comes down the screen, so your keeper's left hand is on the right
		int32 G = -1; if (Pad.pClick) G = Mu.X < 700.f ? 0 : Mu.X > 1220.f ? 2 : 1; if (Pad.pLeft || Key == TEXT('a')) G = 0; if (Pad.pRight || Key == TEXT('d')) G = 2; if (Pad.pA || Pad.pUp || Key == TEXT('w')) G = 1; if (AutoP() && D.GuessT < 1.4f) G = FMath::RandRange(0, 2);
		if (G >= 0) { const bool bFlip = M.Proj.DirToScreen(FVector2D(0, 1)).X < 0.; D.Guess = G == 1 ? 1 : bFlip ? 2 - G : G; D.bGuess = false; D.bGuessed = true; Fl->PlaySfx(TEXT("ui_select"), 0.6f); } return;
	}
	if (D.Atk != M.Mine35()) return; const int32 Who = M.DrawWho34();
	if (D.bAim)
	{
		if (M.Ball.Owner != D.ShotBy || Pad.pB || Pad.pRClick) { D.bAim = false; return; } static FVector2D Lm(0, 0); if ((Mu - Lm).Size() > 2.f) { bPadAim = false; Lm = Mu; } if (Pad.Move.SizeSquared() > 0.05f) bPadAim = true;
		if (bPadAim) { AimX = FMath::Clamp(AimX + float(Pad.Move.X) * Dt * 5.f, -3.5f, 3.5f); AimZ = FMath::Clamp(AimZ - float(Pad.Move.Y) * Dt * 2.6f, 0.15f, 2.35f); }
		else { AimX = FMath::Clamp(float((Mu.X - Gx0) / (Gx1 - Gx0)) * 7.32f - 3.66f, -3.55f, 3.55f); AimZ = FMath::Clamp(float((Gy1 - Mu.Y) / (Gy1 - Gy0)) * 2.44f, 0.12f, 2.38f); }
		if (AutoP() && !ClickP()) { AimX = (D.Seq & 1) ? 2.8f : -2.8f; AimZ = 1.f; }
		const bool bFlip = M.Proj.DirToScreen(FVector2D(0, 1)).X < 0.; D.ShotY = bFlip ? -AimX : AimX; D.ShotZ = AimZ; D.ShotP = M.ShotOdds35(D.ShotBy, D.ShotY, D.ShotZ);
		if ((AimT > 0.15f && (Pad.pClick || Pad.pA || Key == TEXT('s'))) || AimT > 8.f || (AutoP() && !ClickP() && AimT > 1.2f))
		{ D.bAim = false; D.bShotSet = true; FPFMatch::FMouse28& O = M.Ms28; O.Kind = 3; O.From = D.ShotBy; O.To = -1; O.At = FVector2D(M.GoalCentre(M.Mine35(), true).X, D.ShotY); O.Age = 0.f; O.bAim = true; ++O.Given; M.Dr34.Bend = 0.f; M.Dr34.BendBy = -1; M.Dr34.bAuto = false; Fl->PlaySfx(TEXT("ui_select"), 0.6f); }
		return;
	}
	const bool bAsk = Key == TEXT('s') || Pad.pB || Pad.pX || (AutoP() && M.M35.SeqT > 0.8f && FVector2D::Distance(M.P[FMath::Max(0, Who)].Pos, M.GoalCentre(M.Mine35(), true)) < 24.f);
	if (bAsk && Who >= 0 && !M.Ms28.Kind && !D.Res && !M.P[Who].bKeeper)
	{ if (FVector2D::Distance(M.P[Who].Pos, M.GoalCentre(M.Mine35(), true)) > 38.f) M.Say35(TEXT("TOO FAR OUT"), 1.f); else { D.bAim = true; D.ShotBy = Who; AimT = 0.f; AimX = 0.f; AimZ = 0.9f; bPadAim = false; } }
}

void UPFModes::TopDraw(UCanvas* C, const FPFMatch& M)
{
	UPFFlow* Fl = F(); const FPFMatch::FMode35& D = M.M35; const int32 N = D.Order.Num(); const float W = 46.f, X0 = 960.f - N * W * 0.5f;
	Fl->DBox(C, X0 - 12, 16, N * W + 24, 62, PFHex(0x050A1E, 0.82f));
	for (int32 i = 0; i < N; ++i) { const bool bM = D.Order[i] == M.Mine35(); const int32 R = D.Mark[i]; const float X = X0 + i * W + 4; if (i == D.Seq) Fl->DBox(C, X - 4, 20, W, 54, PFHex(0xFFD23C)); Fl->DBox(C, X, 24, W - 8, 46, bM ? PFHex(0x2458C8) : PFHex(0xA8322A)); if (R) Fl->CTxV(C, R == 1 ? TEXT("G") : TEXT("X"), X + 19, 24, 46, 38, R == 1 ? PFHex(0x8CFF6E) : PFHex(0xFFFFFF, 0.55f), EPFAlign::Center, true); }
	if (D.bGuess)
	{
		Fl->DBox(C, 0, 380, 1920, 330, PFHex(0x050A1E, 0.55f)); Fl->CPx(C, TEXT("WHICH WAY DOES YOUR KEEPER GO?"), 960, 410, 3.f, EPFAlign::Center, false, 1700); static const TCHAR* Nm[3] = { TEXT("LEFT"), TEXT("STAY"), TEXT("RIGHT") }, *Ky[3] = { TEXT("A"), TEXT("W"), TEXT("D") };
		for (int32 i = 0; i < 3; ++i) { const float X = 330.f + i * 440.f; const bool bH = Fl->MouseU.X > X - 10.f && Fl->MouseU.X < X + 390.f; Fl->CNine(C, bH ? TEXT("btn_sel") : TEXT("btn"), X, 500, 380, 110); Fl->CTxV(C, FString::Printf(TEXT("%s   %s"), Ky[i], Nm[i]), X + 190, 500, 110, 52, FLinearColor::White, EPFAlign::Center, true); } Bar(C, 460, 650, 1000, 18, D.GuessT / 2.6f, PFHex(0xFFD23C)); return;
	}
	if (D.bAim)
	{
		const FPFPlayer& S = M.P[D.ShotBy]; Fl->Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x050A1E, 0.62f)); Fl->DBox(C, Gx0 - 260, Gy1, 1520, 90, PFHex(0x2F8A3C)); for (int32 k = 0; k < 6; ++k) if (k & 1) Fl->DBox(C, Gx0 - 260 + k * 253, Gy1, 253, 90, PFHex(0x38993F));
		Fl->DBox(C, Gx0, Gy0, Gx1 - Gx0, Gy1 - Gy0, PFHex(0x0C1C3C, 0.9f)); for (int32 k = 1; k < 25; ++k) Fl->DBox(C, Gx0 + k * 40, Gy0, 2, Gy1 - Gy0, FLinearColor(1, 1, 1, 0.16f)); for (int32 k = 1; k < 12; ++k) Fl->DBox(C, Gx0, Gy0 + k * 39, Gx1 - Gx0, 2, FLinearColor(1, 1, 1, 0.16f));
		Fl->DBox(C, Gx0 - 18, Gy0 - 18, Gx1 - Gx0 + 36, 18, FLinearColor::White); Fl->DBox(C, Gx0 - 18, Gy0 - 18, 18, Gy1 - Gy0 + 18, FLinearColor::White); Fl->DBox(C, Gx1, Gy0 - 18, 18, Gy1 - Gy0 + 18, FLinearColor::White);
		for (const FPFPlayer& K : M.P) if (K.bKeeper && K.Team != S.Team) { const bool bFlip = M.Proj.DirToScreen(FVector2D(0, 1)).X < 0.; BigMan(C, K.Team ? M.Setup.Away : M.Setup.Home, K.Setup, FMath::Frac(AimT * 0.9f) < 0.25f ? 1 : 0, Goal2(FMath::Clamp(float(bFlip ? -K.Pos.Y : K.Pos.Y), -2.f, 2.f), 0).X + 14.f * FMath::Sin(AimT * 2.f), Gy1 + 14, 1.45f, true); }
		const FLinearColor Cc = D.ShotP > 0.6f ? PFHex(0x8CFF6E) : D.ShotP > 0.35f ? PFHex(0xFFD23C) : PFHex(0xFF6A4A); const FVector2D A = Goal2(AimX, AimZ); const float R = 46.f + 5.f * FMath::Sin(AimT * 7.f);
		for (int32 q = 0; q < 4; ++q) { const float Sx = q & 1 ? 1.f : -1.f, Sy = q & 2 ? 1.f : -1.f; Fl->DBox(C, A.X + (Sx > 0 ? R - 26 : -R), A.Y + Sy * R - 4, 26, 8, Cc); Fl->DBox(C, A.X + Sx * R - 4, A.Y + (Sy > 0 ? R - 26 : -R), 8, 26, Cc); } Fl->DTex(C, TEXT("GameData/UI/c98/px/ball.png"), A.X - 22, A.Y - 22, 44, 44);
		Fl->CPx(C, M.Man35(D.ShotBy), 960, 120, 4.f, EPFAlign::Center, true, 1500); Fl->CPx(C, FString::Printf(TEXT("%d%%"), FMath::RoundToInt(D.ShotP * 100.f)), 960, 196, 4.f, EPFAlign::Center); Fl->CTxV(C, TEXT("CLICK, OR SPACE: SHOOT      RIGHT CLICK: BACK"), 960, 880, 50, 32, FLinearColor::White, EPFAlign::Center); return;
	}
	if (D.Seq < N && D.Atk == M.Mine35() && M.Dr34.bThink && !D.Res) { Fl->DBox(C, 1560, 150, 330, 60, PFHex(0x050A1E, 0.82f)); Fl->DBox(C, 1560, 207, 330, 4, PFHex(0xFFD23C)); Fl->CTxV(C, TEXT("S:  SHOOT"), 1725, 150, 58, 40, PFHex(0xFFD23C), EPFAlign::Center, true); }
}

// ------------------------------------------------------------------------------------------------ 6. TACTICIAN
void UPFModes::TacTick(const FPFPadState& PadIn, float Dt, FPFMatch& M)
{
	FPFPadState Pad = PadIn; if (ClickP() && M.M35.bPlan)
	{
		static int32 Fr = 0; static FVector2D A, B; if (SkipT < 0.02f) Fr = 0; ++Fr; const int32 Cr = M.TacFrom35(); const float H = 30.f * M.DrawSpriteScale; auto Body = [&](int32 I) { return M.ScreenOf28(M.P[I].Pos) - FVector2D(0, H); };
		if (Fr == 20 || Fr == 80 || Fr == 140) { A = Cr >= 0 ? Body(Cr) : FVector2D(900, 500); B = A + FVector2D(90, 0); int32 Tg = -1; float Bs = -1e9f; for (const FPFPlayer& Q : M.P) if (Q.Team == 0 && !Q.bKeeper && Q.Index != Cr && Cr >= 0) { const float V = M.PassOdds35(Cr, Q.Pos, Q.Index) * 20.f + float(Q.Pos.X - M.P[Cr].Pos.X) * M.AttackDir(0); const FVector2D S = Body(Q.Index); if (V > Bs && S.X > 40 && S.X < 1560 && S.Y > 150 && S.Y < 1000) { Bs = V; Tg = Q.Index; } } if (Tg >= 0) B = Body(Tg); if (Cr >= 0 && FVector2D::Distance(M.P[Cr].Pos, M.GoalCentre(0, true)) < 30.f) B = M.ScreenOf28(M.GoalCentre(0, true) + FVector2D(M.AttackDir(0) * 0.8f, 1.5f)); if (Cr < 0) for (const FPFPlayer& Q : M.P) if (Q.Index == M.Ball.Owner) A = B = Body(Q.Index); Pad.pClick = Pad.bLMB = true; Pad.Mouse = A; }
		else if (Fr % 60 > 20 && Fr % 60 < 50 && Fr < 180) { Pad.bLMB = true; Pad.Mouse = FMath::Lerp(A, B, FMath::Min(1.f, (Fr % 60 - 20) / 24.f)); } else if (Fr % 60 == 50 && Fr < 180) { Pad.rClick = true; Pad.Mouse = B; } else { Pad.Mouse = B; if (Fr == 200) Pad.pA = true; }
		MouseG = M.GroundOf28(Pad.Mouse); F()->MouseU = FVector2D((Pad.Mouse.X - F()->OX) / F()->MU, (Pad.Mouse.Y - F()->OY) / F()->MU);
	}
	FPFMatch::FMode35& D = M.M35; FPFMatch::FMouse28& O = M.Ms28; UPFFlow* Fl = F(); if (!D.bPlan) { DragFrom = -1; SkipT = 0.f; return; } SkipT += Dt; const int32 Mn = M.Mine35(); const float Tall = 58.f * M.DrawSpriteScale;
	auto Under = [&](int32 Team, int32 Not) { int32 B = -1; float Bd = Tall * 0.8f; for (const FPFPlayer& Q : M.P) if (Q.Team == Team && Q.Index != Not && !Q.bSentOff) { const FVector2D S = M.ScreenOf28(Q.Pos); const float Ds = FVector2D::Distance(Pad.Mouse, FVector2D(S.X, FMath::Clamp(Pad.Mouse.Y, S.Y - Tall * 0.9, S.Y))); if (Ds < Bd) { Bd = Ds; B = Q.Index; } } return B; };
	auto Land = [&](int32 I) { FVector2D A = M.P[I].Pos; for (const FPFMatch::FStep35& S : D.Plan) if (S.Kind == 5 && S.From == I) A = S.At; else if (S.Kind == 2 && S.To == I) A = S.At; return A; };
	const FVector2D G(FMath::Clamp(MouseG.X, -51.5, 51.5), FMath::Clamp(MouseG.Y, -33., 33.)); const int32 Cur = M.TacFrom35(); DragAt = MouseG; O.Hover = Under(Mn, -1); O.Foe = Under(1 - Mn, -1);
	bool bGo = Pad.pA && SkipT > 0.2f; if (AutoP() && !ClickP() && SkipT > 0.5f)
	{
		// the test's own coach: a pass to the best odds going forward, a shot when near
		if (Cur >= 0 && !M.P[Cur].bKeeper) { const FVector2D Gl = M.GoalCentre(Mn, true); FPFMatch::FStep35 S; S.From = Cur; if (FVector2D::Distance(M.P[Cur].Pos, Gl) < 24.f) { S.Kind = 3; S.At = FVector2D(Gl.X, D.Turn & 1 ? 2.6f : -2.6f); S.Z = 0.8f; } else { float Bs = 0.1f; for (const FPFPlayer& Q : M.P) if (Q.Team == Mn && !Q.bKeeper && Q.Index != Cur) { const float V = M.PassOdds35(Cur, Q.Pos, Q.Index) + 0.012f * float(Q.Pos.X - M.P[Cur].Pos.X) * M.AttackDir(Mn); if (V > Bs && FVector2D::Distance(Q.Pos, M.P[Cur].Pos) < 32.f) { Bs = V; S.To = Q.Index; } } S.Kind = S.To >= 0 ? 1 : 5; S.At = S.To >= 0 ? M.P[S.To].Pos : M.P[Cur].Pos + FVector2D(M.AttackDir(Mn) * 8.f, 0); } D.Plan.Add(S); }
		else if (Cur >= 0) { FPFMatch::FStep35 S; S.From = Cur; S.Kind = 1; float Bd = 1e9f; for (const FPFPlayer& Q : M.P) if (Q.Team == Mn && !Q.bKeeper) { const float V = FVector2D::Distance(Q.Pos, M.P[Cur].Pos); if (V > 8.f && V < Bd) { Bd = V; S.To = Q.Index; } } S.At = S.To >= 0 ? M.P[S.To].Pos : FVector2D::ZeroVector; D.Plan.Add(S); } bGo = true;
	}
	if (Pad.pClick && Fl->MouseU.X > 1600.f && Fl->MouseU.Y > 880.f) { bGo = true; DragFrom = -1; }
	else if (Pad.pClick) DragFrom = Under(Mn, -1) >= 0 ? (Cur >= 0 && FVector2D::Distance(Pad.Mouse, M.ScreenOf28(Land(Cur)) - FVector2D(0, Tall * 0.4)) < Tall ? Cur : Under(Mn, -1)) : Cur >= 0 && FVector2D::Distance(MouseG, Land(Cur)) < 3.f ? Cur : -1;
	if ((Pad.pRClick || Pad.pBackspace || Pad.pB) && DragFrom < 0) { if (D.Plan.Num()) D.Plan.Pop(); else for (float& Rt : O.RunT) Rt = 0.f; Fl->PlaySfx(TEXT("ui_back"), 0.5f); }
	if (Pad.pClick && DragFrom < 0 && Cur < 0 && O.Foe >= 0) { const int32 N = M.NearestToBall(Mn, true); int32 B = N; float Bd = 1e9f; for (const FPFPlayer& Q : M.P) if (Q.Team == Mn && !Q.bKeeper && O.RunT[Q.Index] <= 0.f) { const float V = FVector2D::Distance(Q.Pos, M.P[O.Foe].Pos); if (V < Bd) { Bd = V; B = Q.Index; } } if (B >= 0) { if (O.Foe == M.Ball.Owner) { O.Hunt = B; O.HuntT = 4.f; } else { O.Mark[B] = O.Foe; O.RunT[B] = 4.f; O.RunAt[B] = M.P[O.Foe].Pos; } M.Say35(M.Man35(B) + (O.Foe == M.Ball.Owner ? TEXT(" PRESSES") : TEXT(" MARKS HIM")), 1.2f); } }
	if (Pad.rClick && DragFrom >= 0)
	{
		const int32 I = DragFrom, To = Under(Mn, I); DragFrom = -1; const float L = FVector2D::Distance(G, Land(I));
		if (I == Cur && D.Plan.Num() < 5)
		{
			FPFMatch::FStep35 S; S.From = I; S.At = G; const float Ax = M.GoalCentre(Mn, true).X; const bool bGoal = M.GoalSpot29(MouseG);
			if (bGoal && FMath::Abs(Land(I).X - Ax) < 36.f) { S.Kind = 3; S.At = FVector2D(Ax, FMath::Clamp(float(MouseG.Y), -3.2f, 3.2f)); S.Z = 0.7f; S.P = M.ShotOdds35(I, S.At.Y, S.Z); }
			else if (bGoal) M.Say35(TEXT("TOO FAR TO SHOOT"), 1.2f); else if (To >= 0) { S.Kind = 1; S.To = To; S.At = Land(To); S.P = M.PassOdds35(I, S.At, To); }
			else if (L > 1.5f && L < 12.f && !M.P[I].bKeeper) { S.Kind = 5; float Nd = 9.f; for (const FPFPlayer& E : M.P) if (E.Team != Mn) Nd = FMath::Min(Nd, float(FVector2D::Distance(E.Pos, G))); S.P = FMath::Clamp(0.45f + Nd * 0.09f, 0.3f, 0.97f); }
			else if (L >= 12.f) { S.Kind = 2; float Bd = 1e9f; for (const FPFPlayer& Q : M.P) if (Q.Team == Mn && !Q.bKeeper && Q.Index != I) { const float V = FVector2D::Distance(O.RunT[Q.Index] > 0.f ? O.RunAt[Q.Index] : Q.Pos, G); if (V < Bd) { Bd = V; S.To = Q.Index; } } S.P = M.PassOdds35(I, G, S.To); }
			if (S.Kind) { D.Plan.Add(S); Fl->PlaySfx(TEXT("ui_select"), 0.5f); }
		}
		else if (I != Cur && L > 1.5f) { O.Mark[I] = -1; O.RunAt[I] = G; O.RunT[I] = 4.f; Fl->PlaySfx(TEXT("ui_move"), 0.6f); }
	}
	if (bGo) { M.TacGo35(); DragFrom = -1; }
}

void UPFModes::TacDraw(UCanvas* C, const FPFMatch& M)
{
	UPFFlow* Fl = F(); const FPFMatch::FMode35& D = M.M35; const FPFMatch::FMouse28& O = M.Ms28; const FLinearColor Gd = PFHex(0xFFD23C), Bl = PFHex(0x7FC4FF), Wh = FLinearColor::White; const int32 Mn = M.Mine35();
	auto Arrow = [&](FVector2D A, FVector2D B, FLinearColor Col, bool bDash) { const FVector2D S = M.ScreenOf28(A), E = M.ScreenOf28(B), U = (E - S).GetSafeNormal(), L(-U.Y, U.X); const float Pr = C->ClipY / 1080.f, Ln = (E - S).Size(); if (Ln < 4.f) return; if (bDash) for (float t = 0.f; t < Ln; t += 26.f * Pr) LineU(C, S + U * t, S + U * FMath::Min(Ln, t + 15.f * Pr), Col, 5.f); else { LineU(C, S, E, FLinearColor(0, 0, 0, 0.6f), 11.f); LineU(C, S, E, Col, 6.f); } LineU(C, E, E - U * 22.f * Pr + L * 13.f * Pr, Col, 6.f); LineU(C, E, E - U * 22.f * Pr - L * 13.f * Pr, Col, 6.f); };
	auto Tag = [&](FVector2D G, const FString& S, FLinearColor Col) { const FVector2D Q = M.ScreenOf28(G); const float X = (Q.X - Fl->OX) / Fl->MU, Y = (Q.Y - Fl->OY) / Fl->MU, W = 22.f + 19.f * S.Len(); Fl->DBox(C, X - W * 0.5f, Y - 21, W, 42, PFHex(0x050A1E, 0.9f)); Fl->DBox(C, X - W * 0.5f, Y + 18, W, 4, Col); Fl->CTxV(C, S, X, Y - 21, 40, 32, Col, EPFAlign::Center, true); };
	auto Pc = [](float P) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(P * 100.f)); }; auto Pcol = [&](float P) { return P > 0.75f ? PFHex(0x8CFF6E) : P > 0.45f ? Gd : PFHex(0xFF6A4A); };
	for (int32 i = 0; i < 22; ++i) if (M.P[i].Team == Mn && O.RunT[i] > 0.f && O.Drib != i && (D.bPlan || O.Mark[i] < 0) && M.Phase == EPFPhase::Play) Arrow(M.P[i].Pos, O.RunAt[i], Bl, true);
	TMap<int32, FVector2D> At; auto Pos = [&](int32 I) { const FVector2D* V = At.Find(I); return V ? *V : M.P[I].Pos; }; float All = 1.f;
	for (int32 k = 0; k < D.Plan.Num(); ++k) { const FPFMatch::FStep35& S = D.Plan[k]; if (!M.P.IsValidIndex(S.From)) continue; const FVector2D A = Pos(S.From); const FLinearColor Cc = S.Kind == 3 ? PFHex(0xFF5A3C) : S.Kind == 5 ? Bl : Gd; Arrow(A, S.At, Cc, S.Kind == 5); All *= S.P; if (D.bPlan) Tag((A + S.At) * 0.5, FString::Printf(TEXT("%d  %s"), k + 1, *Pc(S.P)), Pcol(S.P)); if (S.Kind == 5) At.Add(S.From, S.At); else if (S.To >= 0) At.Add(S.To, S.At); }
	Fl->DBox(C, 660, 16, 600, 50, PFHex(0x050A1E, 0.82f)); Fl->CTxV(C, FString::Printf(TEXT("TURN %d     %s"), D.Turn + 1, D.bPlan ? TEXT("YOUR PLAN") : TEXT("PLAYING")), 960, 16, 50, 34, D.bPlan ? Gd : Wh, EPFAlign::Center, true);
	if (!D.bPlan) return; const int32 Cur = M.TacFrom35();
	if (Cur >= 0) { const FVector2D Q = M.ScreenOf28(Pos(Cur)); const float R = (34.f + 4.f * FMath::Sin(Fl->Time * 7.f)) * C->ClipY / 1080.f; FVector2D L; for (int32 i = 0; i <= 24; ++i) { const float A = i * PI / 12.f; const FVector2D S = Q + FVector2D(FMath::Cos(A) * R * 1.5f, FMath::Sin(A) * R * 0.6f); if (i) LineU(C, L, S, Gd, 5.f); L = S; } }
	if (M.P.IsValidIndex(DragFrom))
	{
		const bool bC = DragFrom == Cur; const FVector2D A = bC ? Pos(Cur) : M.P[DragFrom].Pos; const int32 To = O.Hover != DragFrom ? O.Hover : -1; FVector2D B = DragAt; float P = -1.f; FString K = TEXT("RUN"); if (bC) { if (M.GoalSpot29(B)) { K = TEXT("SHOT"); P = M.ShotOdds35(Cur, FMath::Clamp(float(B.Y), -3.2f, 3.2f), 0.7f); } else if (To >= 0) { B = Pos(To); K = TEXT("PASS"); P = M.PassOdds35(Cur, B, To); } else if (FVector2D::Distance(A, B) < 12.f) K = TEXT("DRIBBLE"); else { K = TEXT("INTO SPACE"); P = M.PassOdds35(Cur, B, -1); } }
		Arrow(A, B, Wh, !bC || K == TEXT("DRIBBLE")); Tag(B + FVector2D(0, 2.4), P >= 0.f ? K + TEXT(" ") + Pc(P) : K, P >= 0.f ? Pcol(P) : Bl);
	}
	else if (const int32 Hv = O.Hover >= 0 ? O.Hover : O.Foe; Hv >= 0)
	{
		const FPFPlayer& Q = M.P[Hv]; const FPFStats& S = Q.Setup.Stats; Fl->DBox(C, 40, 700, 430, 200, PFHex(0x050A1E, 0.88f)); Fl->DBox(C, 40, 700, 430, 5, Q.Team == Mn ? Bl : PFHex(0xFF6A4A)); Fl->CTxV(C, FString::Printf(TEXT("%d  %s"), Q.Setup.Number, *M.Man35(Hv)), 60, 712, 44, 36, Wh, EPFAlign::Left, true, 390); const TCHAR* Nm[4] = { TEXT("PASS"), TEXT("SHOT"), TEXT("PACE"), TEXT("TACKLE") }; const int32 V[4] = { S.Passing, S.Shooting, S.Pace, S.Tackling }; for (int32 k = 0; k < 4; ++k) { Fl->CTxV(C, Nm[k], 60, 762 + k * 32, 30, 25, PFHex(0xA9B0D0)); Bar(C, 190, 770 + k * 32, 200, 14, V[k] / 100.f, Gd); Fl->CTxV(C, FString::FromInt(V[k]), 452, 762 + k * 32, 30, 27, Wh, EPFAlign::Right, true); }
	}
	const bool bG = Fl->MouseU.X > 1600.f && Fl->MouseU.Y > 880.f; Fl->CNine(C, bG ? TEXT("btn_sel") : TEXT("btn"), 1610, 890, 280, 110); Fl->CTxV(C, TEXT("GO!"), 1750, 890, 80, 64, Wh, EPFAlign::Center, true); Fl->CTxV(C, TEXT("SPACE"), 1750, 962, 30, 22, PFHex(0xC6CCE4), EPFAlign::Center);
	if (D.Plan.Num()) { Fl->DBox(C, 1610, 826, 280, 54, PFHex(0x050A1E, 0.88f)); Fl->CTxV(C, TEXT("ALL OF IT  ") + Pc(All), 1750, 826, 54, 32, Pcol(All), EPFAlign::Center, true); }
	const TCHAR* Hp = Cur >= 0 ? (D.Plan.Num() ? TEXT("KEEP DRAWING FROM THE NEXT MAN, OR PRESS GO") : TEXT("DRAG FROM THE MAN IN THE GOLD RING. DRAG THE OTHERS TO SEND THEM RUNNING")) : D.Plan.Num() ? TEXT("PRESS GO") : TEXT("THEY HAVE IT: CLICK ONE OF THEM TO PRESS OR MARK HIM, OR DRAG YOUR MEN. THEN GO"); Fl->DBox(C, 480, 76, 960, 42, PFHex(0x050A1E, 0.75f)); Fl->CTxV(C, Hp, 960, 76, 42, 25, Wh, EPFAlign::Center, false, 930);
}

// ------------------------------------------------------------------------------------------------ 7. SUPER STRIKERS
void UPFModes::TsuDraw(UCanvas* C, const FPFMatch& M)
{
	UPFFlow* Fl = F(); const FPFMatch::FMode35& D = M.M35; static const uint32 Oc[5] = { 0x3FE0FF, 0xFF5A2C, 0xFFE03C, 0xB0F0FF, 0x7CF07C }; static const TCHAR* Ol[5] = { TEXT("S"), TEXT("P"), TEXT("*"), TEXT("I"), TEXT("G") };
	if (D.Cut.Kind) { CutDraw(C, M); return; }
	for (const FPFMatch::FOrb35& O : D.Orbs) { const FVector2D S = M.ScreenOf28(O.At); const float X = (S.X - Fl->OX) / Fl->MU, Y = (S.Y - Fl->OY) / Fl->MU - 34.f - 9.f * FMath::Abs(FMath::Sin(Fl->Time * 3.f + O.At.X)), R = 26.f + 3.f * FMath::Sin(Fl->Time * 6.f), A = O.T > 14.f && FMath::Fmod(O.T, 0.3f) < 0.12f ? 0.3f : 1.f; if (X < -60 || X > 1980) continue; Fl->DBox(C, X - 24, Y + 32, 48, 8, FLinearColor(0, 0, 0, 0.35f)); for (int32 k = 3; k > 0; --k) Fl->DBox(C, X - R - k * 7, Y - R - k * 7, 2 * R + k * 14, 2 * R + k * 14, PFHex(Oc[O.Kind], 0.14f * A)); Fl->DBox(C, X - R, Y - R, 2 * R, 2 * R, PFHex(0x050A1E, A)); Fl->DBox(C, X - R + 4, Y - R + 4, 2 * R - 8, 2 * R - 8, PFHex(Oc[O.Kind], A)); Fl->CTxV(C, Ol[O.Kind], X, Y - R, 2 * R, 40, PFHex(0x050A1E, A), EPFAlign::Center, true); }
	// spirit and guts, yours on the left, theirs on the right, under the score and the clock
	for (int32 t = 0; t < 2; ++t) { const float X = t ? 1460.f : 40.f, W = 420.f; const float Sp = D.Spirit[t] / 100.f; const bool bF = Sp >= 0.5f && FMath::Fmod(Fl->Time, 0.4f) < 0.2f; Fl->CTxV(C, TEXT("SPIRIT"), X, 150, 26, 23, FLinearColor::White, EPFAlign::Left, true); Bar(C, X + 100, 154, W - 100, 18, Sp, bF ? PFHex(0xFFFFFF) : PFHex(0xFFC020)); Fl->DBox(C, X + 100 + (W - 100) * 0.5f, 150, 3, 26, FLinearColor::White); Fl->CTxV(C, TEXT("KEEPER"), X, 184, 26, 23, FLinearColor::White, EPFAlign::Left, true); Bar(C, X + 100, 188, W - 100, 14, D.Guts[t] / 100.f, D.Guts[t] > 45.f ? PFHex(0x58D878) : PFHex(0xFF5A3C));
		float Bx = X + 100; const float Tl[3] = { D.Haste[t], D.Power[t], D.Ice[t] }; for (int32 k = 0; k < 3; ++k) if (Tl[k] > 0.f) { Fl->CTxV(C, k == 0 ? TEXT("SPEED") : k == 1 ? TEXT("POWER") : TEXT("FROZEN"), Bx, 212, 26, 22, PFHex(Oc[k == 2 ? 3 : k]), EPFAlign::Left, true); Bx += 100; } }
	if (M.P.IsValidIndex(M.Human) && M.Ball.Owner == M.Human && D.Spirit[M.P[M.Human].Team] >= 50.f && FVector2D::Distance(M.P[M.Human].Pos, M.AttackGoal(M.P[M.Human].Team)) < 45.f) { const float Pu = 0.6f + 0.4f * FMath::Sin(Fl->Time * 9.f); Fl->DBox(C, 740, 830, 440, 56, PFHex(0x050A1E, 0.85f)); Fl->CTxV(C, Fl->bPadLast ? TEXT("Y:  SPECIAL SHOT!") : TEXT("I:  SPECIAL SHOT!"), 960, 830, 56, 40, PFHex(0xFFD23C, Pu), EPFAlign::Center, true); }
}

void UPFModes::CutDraw(UCanvas* C, const FPFMatch& M)
{
	UPFFlow* Fl = F(); const FPFMatch::FCut35& Q = M.M35.Cut; const float Tm = Q.T; if (!M.P.IsValidIndex(Q.By) || !M.P.IsValidIndex(Q.Kp)) return; const FPFPlayer& S = M.P[Q.By]; const FPFPlayer& K = M.P[Q.Kp]; const FPFTeamSetup& Ts = S.Team ? M.Setup.Away : M.Setup.Home; const FPFTeamSetup& Tk = K.Team ? M.Setup.Away : M.Setup.Home; const FMv& Mv = SpMove[Q.Move & 7]; const FLinearColor Ca = PFHex(Mv.A), Cb = PFHex(Mv.B);
	const FVector2D Shk(Tm > 1.5f && Tm < 1.8f ? 16.f * FMath::Sin(Tm * 90.f) : Tm > 4.2f && Tm < 4.6f ? 20.f * FMath::Sin(Tm * 80.f) : 0.f, 0.f);
	auto Dark = [&](FLinearColor A, float K2) { return FLinearColor(A.R * K2, A.G * K2, A.B * K2, 1.f); };
	Fl->Box(C, 0, 0, C->ClipX, C->ClipY, Dark(Ca, 0.10f)); for (int32 k = 0; k < 9; ++k) Fl->DBox(C, -200, 120.f * k, 2320, 60, Dark(Ca, 0.14f));
	// rays out of a point, turning slowly; or lines rushing past
	auto Rays = [&](FVector2D O, float Spin, float A) { for (int32 k = 0; k < 26; ++k) { const float A0 = k * 2.f * PI / 26.f + Spin, W = 0.045f + 0.03f * FMath::Sin(k * 5.1f + Tm * 9.f); Tri(C, O, O + FVector2D(FMath::Cos(A0 - W), FMath::Sin(A0 - W)) * 1700.f, O + FVector2D(FMath::Cos(A0 + W), FMath::Sin(A0 + W)) * 1700.f, FLinearColor(k & 1 ? Ca.R : Cb.R, k & 1 ? Ca.G : Cb.G, k & 1 ? Ca.B : Cb.B, A)); } };
	auto Rush = [&](float Sp, float A) { for (int32 k = 0; k < 34; ++k) { const float Y = FMath::Frac(k * 0.6180f) * 1080.f, L = 300.f + 700.f * FMath::Frac(k * 0.37f), X = 2200.f - FMath::Fmod(Tm * Sp * (0.7f + 0.6f * FMath::Frac(k * 0.73f)) + k * 331.f, 2900.f), H = 3.f + 9.f * FMath::Frac(k * 0.51f); Tri(C, FVector2D(X, Y - H), FVector2D(X, Y + H), FVector2D(X + L, Y), FLinearColor(Cb.R, Cb.G, Cb.B, A)); } };
	auto Aura = [&](FVector2D O, float R, float A) { for (int32 k = 0; k < 30; ++k) { const float An = k * 2.f * PI / 30.f + Tm * 1.4f, R1 = R * (1.25f + 0.35f * FMath::Sin(Tm * 17.f + k * 2.3f)); Tri(C, O + FVector2D(FMath::Cos(An - 0.12f), FMath::Sin(An - 0.12f)) * R, O + FVector2D(FMath::Cos(An + 0.12f), FMath::Sin(An + 0.12f)) * R, O + FVector2D(FMath::Cos(An), FMath::Sin(An)) * R1, FLinearColor(k & 1 ? Ca.R : Cb.R, k & 1 ? Ca.G : Cb.G, k & 1 ? Ca.B : Cb.B, A)); } };
	auto Ball = [&](FVector2D O, float Sz, float A = 1.f) { Fl->DTex(C, TEXT("GameData/UI/c98/px/ball.png"), O.X - Sz * 0.5f, O.Y - Sz * 0.5f, Sz, Sz, FLinearColor(1, 1, 1, A)); };
	auto Name = [&](const FString& Big, const FString& Small, bool bRight) { const float In = Ez((Tm < 2.9f ? Tm - 0.35f : Tm - 3.0f) * 5.f), X = bRight ? 1920.f - 1180.f * In : -1180.f + 1180.f * In, Y = 800.f; Tri(C, FVector2D(X - 60, Y), FVector2D(X + 1240, Y), FVector2D(X + 1180, Y + 170), PFHex(0x050A1E, 0.92f)); Tri(C, FVector2D(X - 60, Y), FVector2D(X + 1180, Y + 170), FVector2D(X - 120, Y + 170), PFHex(0x050A1E, 0.92f)); Fl->CPx(C, Big, X + 560, Y + 28, 5.f, EPFAlign::Center, false, 1080); Fl->CTxV(C, Small, X + 540, Y + 122, 40, 32, FLinearColor::White, EPFAlign::Center, true, 1000); };
	auto Portrait = [&](const FPFPlayer& P, float X, float W, FLinearColor Col) { Fl->DBox(C, X - 10, 170, W + 20, 560, Col); Fl->DBox(C, X - 4, 176, W + 8, 548, PFHex(0x050A1E)); Face(C, P.Setup.Portrait, X, 180, W, 540); };
	if (Tm < 1.5f)
	{
		// he sees the goal, gathers himself, and goes
		Rays(FVector2D(620, 560), Tm * 0.7f, 0.42f); const int32 Ps = Tm < 0.75f ? 0 : Tm < 1.f ? 1 : Tm < 1.25f ? 2 : 3; const float Z = 1.55f + 0.35f * Ez(Tm / 1.5f); if (Tm < 0.75f) Aura(FVector2D(620, 600), 270.f + 60.f * Tm, 0.55f); BigMan(C, Ts, S.Setup, Ps, 620 + 120 * Ez((Tm - 0.7f) * 1.4f), 1010, Z, false); if (Tm >= 0.75f) { Aura(FVector2D(900, 940), 60, 0.9f); Ball(FVector2D(900, 940), 110); }
		const float In = Ez((Tm - 0.1f) * 5.f); Portrait(S, 1920.f - 660.f * In, 480, Ca); Name(Mv.Name, M.Man35(Q.By) + TEXT("  -  ") + Ts.Name.ToUpper(), false);
	}
	else if (Tm < 2.9f)
	{
		const float U = (Tm - 1.5f) / 1.4f; Rush(5200.f, 0.55f); FVector2D O(560 + 420 * U + Shk.X, 560 + 40 * FMath::Sin(Tm * 11.f)); const float Sz = 260.f + 240.f * U; for (int32 k = 1; k < 7; ++k) { const FVector2D B = O - FVector2D(k * 105.f, -k * 6.f * FMath::Sin(Tm * 20.f + k)); Fl->DBox(C, B.X - (Sz * 0.42f - k * 16), B.Y - (Sz * 0.42f - k * 16), 2 * (Sz * 0.42f - k * 16), 2 * (Sz * 0.42f - k * 16), FLinearColor(k & 1 ? Ca.R : Cb.R, k & 1 ? Ca.G : Cb.G, k & 1 ? Ca.B : Cb.B, 0.42f - k * 0.05f)); }
		Aura(O, Sz * 0.5f, 0.85f); if (Q.Move == 7) { Ball(O + FVector2D(-60, -230), Sz * 0.8f, 0.75f); Ball(O + FVector2D(-60, 230), Sz * 0.8f, 0.75f); } Ball(O, Sz); if (U < 0.1f) Fl->Box(C, 0, 0, C->ClipX, C->ClipY, FLinearColor(1, 1, 1, 1.f - U * 10.f));
	}
	else
	{
		const bool bEnd = Tm > 4.2f; const FVector2D Kf(960, 960); Rays(FVector2D(960, 560), -Tm * 0.5f, 0.32f); Fl->DBox(C, 330, 210, 1260, 20, FLinearColor::White); Fl->DBox(C, 330, 210, 20, 750, FLinearColor::White); Fl->DBox(C, 1570, 210, 20, 750, FLinearColor::White); for (int32 k = 1; k < 25; ++k) Fl->DBox(C, 350 + k * 50 + (bEnd && Q.bGoal ? 22.f * FMath::Sin(k * 0.4f + Tm * 9.f) * FMath::Exp(-(Tm - 4.2f) * 1.5f) : 0.f), 230, 3, 730, FLinearColor(1, 1, 1, 0.2f)); for (int32 k = 1; k < 14; ++k) Fl->DBox(C, 350, 230 + k * 52, 1220, 3, FLinearColor(1, 1, 1, 0.2f)); Fl->DBox(C, -100, 960, 2120, 200, PFHex(0x2F8A3C));
		if (!bEnd) { const float U = (Tm - 2.9f) / 1.3f; BigMan(C, Tk, K.Setup, U < 0.5f ? 0 : 1, 960 - 60 * U, 960, 2.3f, true); const float Sz = 90.f + 170.f * Ez(U); const FVector2D O(1500 - 330 * U, 300 + 150 * U); for (int32 k = 1; k < 6; ++k) Tri(C, O + FVector2D(k * 26.f, -k * 30.f - Sz * 0.4f), O + FVector2D(k * 60.f + Sz * 0.3f, -k * 4.f), O + FVector2D(330 + k * 50.f, -210 - k * 24.f), FLinearColor(k & 1 ? Ca.R : Cb.R, k & 1 ? Ca.G : Cb.G, k & 1 ? Ca.B : Cb.B, 0.5f)); Aura(O, Sz * 0.5f, 0.8f); Ball(O, Sz); }
		else if (Q.bGoal) { const float U = Tm - 4.2f; Ball(FVector2D(960, 470 + 30 * FMath::Sin(U * 14.f) * FMath::Exp(-U * 2.f)), 230); Aura(FVector2D(960, 470), 130, 0.7f * FMath::Exp(-U)); BigMan(C, Tk, K.Setup, U < 0.6f ? 3 : 4, 960 + 330 * Ez(U * 1.6f) + Shk.X, 960 - 130 * FMath::Sin(FMath::Min(1.f, U * 1.6f) * PI), 1.9f, true); }
		else { const float U = Tm - 4.2f; BigMan(C, Tk, K.Setup, 5, 960 + Shk.X, 960, 1.9f, true); Aura(FVector2D(960, 330), 90, 0.6f * FMath::Exp(-U)); Ball(FVector2D(960, 330), 130); }
		if (bEnd && Tm < 4.35f) Fl->Box(C, 0, 0, C->ClipX, C->ClipY, FLinearColor(1, 1, 1, 1.f - (Tm - 4.2f) / 0.15f));
		const float Gv = Tm < 4.2f ? Q.G0 : FMath::Lerp(Q.G0, Q.G1, Ez((Tm - 4.2f) * 1.6f)); Fl->CTxV(C, FString::Printf(TEXT("%s'S GUTS"), *M.Man35(Q.Kp)), 960, 56, 44, 36, FLinearColor::White, EPFAlign::Center, true); Bar(C, 460, 108, 1000, 34, Gv / 100.f, Gv > 45.f ? PFHex(0x58D878) : PFHex(0xFF5A3C));
		if (!bEnd) { const float Pu = 1.f + 0.12f * FMath::Sin(Tm * 26.f); Fl->CPx(C, Fl->bPadLast ? TEXT("MASH A!") : TEXT("MASH SPACE!"), 960, 850, 5.f * Pu, EPFAlign::Center, Q.Mash & 1); Bar(C, 660, 962, 600, 26, Q.Mash / 15.f, Cb); Fl->CTxV(C, Q.bMine ? TEXT("DRIVE IT IN") : TEXT("HELP YOUR KEEPER"), 960, 1000, 40, 32, FLinearColor::White, EPFAlign::Center, true); }
		else { const float Pp = 1.f + 0.7f * FMath::Exp(-(Tm - 4.2f) * 7.f); if (Q.bGoal) Fl->CPx(C, TEXT("GOOOAL!"), 960, 700, 8.f * Pp, EPFAlign::Center); else { Fl->CPx(C, TEXT("SAVED!"), 960, 660, 7.f * Pp, EPFAlign::Center, true); Fl->CPx(C, SaveNm[Q.Save % 5], 960, 830, 4.f, EPFAlign::Center, false, 1300); } }
	}
	Fl->Box(C, 0, 0, C->ClipX, Fl->OY + 26 * Fl->MU, FLinearColor::Black); Fl->Box(C, 0, C->ClipY - Fl->OY - 26 * Fl->MU, C->ClipX, Fl->OY + 26 * Fl->MU, FLinearColor::Black); if (Tm > 5.75f) Fl->Box(C, 0, 0, C->ClipX, C->ClipY, FLinearColor(1, 1, 1, (Tm - 5.75f) * 4.f));
}

// ------------------------------------------------------------------------------------------------ 2. BE A PRO
void UPFModes::ProDraw(UCanvas* C, const FPFMatch& M)
{
	UPFFlow* Fl = F(); const int32 Me = M.ProIdx35(); if (Me < 0) return; const FPFMatch::FMode35& D = M.M35; Fl->DBox(C, 1560, 150, 330, 96, PFHex(0x050A1E, 0.8f)); Fl->CTxV(C, TEXT("YOUR MATCH"), 1580, 156, 32, 25, PFHex(0xA9B0D0)); Fl->CTxV(C, FString::Printf(TEXT("%.1f"), D.Rating), 1870, 154, 88, 62, D.Rating >= 7.f ? PFHex(0x8CFF6E) : D.Rating >= 5.5f ? PFHex(0xFFD23C) : PFHex(0xFF6A4A), EPFAlign::Right, true); Fl->CTxV(C, FString::Printf(TEXT("G %d   A %d"), D.MyGoals, D.MyAssists), 1580, 194, 40, 34, FLinearColor::White, EPFAlign::Left, true);
	if (M.Phase != EPFPhase::Play) return;
	// where the ball is, when it is out of the picture
	const FVector2D S = M.BallScreen29(); const float X = (S.X - Fl->OX) / Fl->MU, Y = (S.Y - Fl->OY) / Fl->MU; if (X < 20 || X > 1900 || Y < 20 || Y > 1060) { const FVector2D V = (FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y) - M.P[Me].Pos), Sd = M.Proj.DirToScreen(V).GetSafeNormal(), O(960 + Sd.X * 780, 520 + Sd.Y * 340), L(-Sd.Y, Sd.X); Tri(C, O + Sd * 46, O - Sd * 10 + L * 30, O - Sd * 10 - L * 30, PFHex(0xFFD23C)); Fl->DTex(C, TEXT("GameData/UI/c98/px/ball.png"), O.X - Sd.X * 40 - 20, O.Y - Sd.Y * 40 - 20, 40, 40); Fl->CTxV(C, FString::Printf(TEXT("%d M"), FMath::RoundToInt(V.Size())), O.X - Sd.X * 92, O.Y - Sd.Y * 70 - 16, 32, 27, FLinearColor::White, EPFAlign::Center, true); }
	if (M.Ball.Owner >= 0 && M.Ball.Owner != Me && M.P[M.Ball.Owner].Team == M.P[Me].Team) { Fl->DBox(C, 760, 850, 400, 44, PFHex(0x050A1E, 0.75f)); Fl->CTxV(C, Fl->bPadLast ? TEXT("A:  CALL FOR IT") : TEXT("SPACE:  CALL FOR IT"), 960, 850, 44, 30, FLinearColor::White, EPFAlign::Center, true); }
}

void UPFModes::MatchDraw(UCanvas* C, const FPFMatch& M)
{
	UPFFlow* Fl = F(); const FPFMatch::FMode35& D = M.M35; if (M.InReplay() || M.Phase == EPFPhase::FullTime) return;
	if (M.Is35(FPFMatch::MD_Top)) TopDraw(C, M); else if (M.Is35(FPFMatch::MD_Tac)) TacDraw(C, M); else if (M.Is35(FPFMatch::MD_Tsu)) { TsuDraw(C, M); if (D.Cut.Kind) return; } else if (M.Is35(FPFMatch::MD_Pro)) ProDraw(C, M);
	if (M.Is35(FPFMatch::MD_Score) && M.Phase == EPFPhase::Play)
	{
		const float L = FMath::Max(0.f, M.Setup.HalfSeconds - M.HalfT); if (L < 10.5f || M.M35.bGolden) Fl->CPx(C, M.M35.bGolden ? FString(TEXT("NEXT GOAL WINS")) : FString::FromInt(FMath::CeilToInt(L)), 960, 100, M.M35.bGolden ? 3.f : 5.f, EPFAlign::Center);
		if (M.Dr34.bThink && !M.Dr34.bOn) Bar(C, 760, 900, 400, 16, 1.f - M.Dr34.IdleT / 5.f, M.Dr34.IdleT > 3.2f ? PFHex(0xFF5A3C) : PFHex(0x8CFF6E));
	}
	if (M.Is35(FPFMatch::MD_Arcade))
	{
		if (D.Fire >= 0) for (const FPFPlayer& P : M.P) if (P.Team == D.Fire && !P.bKeeper) { const FVector2D S = M.ScreenOf28(P.Pos); const float X = (S.X - Fl->OX) / Fl->MU, Y = (S.Y - Fl->OY) / Fl->MU; for (int32 k = 0; k < 5; ++k) { const float A = Fl->Time * 9.f + k * 1.7f + P.Index, H = 26.f + 18.f * FMath::Abs(FMath::Sin(A)), Xx = X - 26 + k * 13; Tri(C, FVector2D(Xx - 9, Y + 6), FVector2D(Xx + 9, Y + 6), FVector2D(Xx + 4 * FMath::Sin(A * 0.7f), Y + 6 - H), k & 1 ? PFHex(0xFFC020, 0.75f) : PFHex(0xFF5A1C, 0.75f)); } }
		if (D.Fire >= 0) { Fl->CPx(C, TEXT("ON FIRE"), 960, 24, 3.f, EPFAlign::Center); Bar(C, 810, 84, 300, 14, D.FireT / 26.f, PFHex(0xFF7A1C)); }
	}
	if (D.SayT > 0.f && !D.Say.IsEmpty() && !D.bAim && !D.bGuess) { const float A = FMath::Clamp(D.SayT / 0.25f, 0.f, 1.f), W = FMath::Min(1500.f, 120.f + 38.f * D.Say.Len()); Fl->DBox(C, 960 - W * 0.5f, 236, W, 78, PFHex(0x050A1E, 0.8f * A)); Fl->DBox(C, 960 - W * 0.5f, 310, W, 5, PFHex(0xFFD23C, A)); Fl->CPx(C, D.Say, 960, 250, 3.f, EPFAlign::Center, true, W - 40, A); }
}

// ------------------------------------------------------------------------------------------------ test: every mode plays by itself (nothing is saved)
// a whole match in no time, nothing drawn: what the numbers of a mode come to
static void Stat35(UPFModes& Mo, UPFFlow& Fl, int32 Mode, int32 N)
{
	int32 W = 0, D = 0, Gf = 0, Ga = 0, Sf = 0, Sa = 0; float Real = 0.f, Pos = 0.f; FString Each;
	for (int32 k = 0; k < N; ++k)
	{
		Mo.Mode = Mode; if (Mode == 2) Mo.TestPro(); else Mo.StartTour(); if (!Fl.MatchActor) return; FPFMatch& M = Fl.MatchActor->Match; M.bAutoPad = true; float T = 0.f, Th = 0.f, Tm[5] = {}, Gain = 0.f, X0 = 0.f; const float Dt = 1.f / 60.f; const bool bMsLog = M.Setup.MouseTeam >= 0;
		while (!M.bFinished && T < 900.f)
		{
			T += Dt; FPFPadState Pad; FPFPadInput In; const bool bMs = M.Setup.MouseTeam >= 0, bOwn = Mo.MatchTick(Pad, Dt, M); if (bMs && !bOwn)
			{
				M.DrawInput34(Dt, FVector2D(-999, -999), false, false, false, false, false); const int32 Who = M.DrawWho34(); if (Who < 0 || M.Ms28.Kind) Th = 0.f;
				else if ((Th += Dt) > 0.9f && !(M.Ms28.Drib == Who && M.Ms28.RunT[Who] > 0.f))
				{
					Th = 0.f; const FPFPlayer& Q = M.P[Who]; const FVector2D Gl = M.AttackGoal(Q.Team); const int32 Ad = M.AttackSign(Q.Team); FPFMatch::FMouse28& O = M.Ms28; const float Dg = FVector2D::Distance(Q.Pos, Gl);
					if (Dg < 24.f && !Q.bKeeper) { const float Y = FMath::FRandRange(-3.1f, 3.1f); O.Kind = 3; O.At = FVector2D(Gl.X, Y); O.To = -1; O.bAim = true; }
					else { float Bs = -1e9f; O.To = -1; for (const FPFPlayer& R : M.P) if (R.Team == Q.Team && R.Index != Who && !R.bKeeper) { const float Ds = FVector2D::Distance(R.Pos, Q.Pos); if (Ds < 6.f || Ds > 32.f) continue; const float V = (R.Pos.X - Q.Pos.X) * Ad - 24.f * M.LaneRisk29(Who, R.Pos, R.Index); if (V > Bs) { Bs = V; O.To = R.Index; } } O.Kind = O.To >= 0 ? 1 : 2; O.At = O.To >= 0 ? M.P[O.To].Pos : Q.Pos + FVector2D(Ad * 14.f, 0.f);  if (Bs < 7.f && M.Is35(FPFMatch::MD_Score)) { int32 Rn = -1; float Bf = 4.f; for (const FPFPlayer& R : M.P) if (R.Team == Q.Team && R.Index != Who && !R.bKeeper) { const float Fw = (R.Pos.X - Q.Pos.X) * Ad, Ds = FVector2D::Distance(R.Pos, Q.Pos); if (Ds < 30.f && Fw > Bf) { Bf = Fw; Rn = R.Index; } } if (Rn >= 0) { O.Kind = 2; O.To = -1; O.At = FVector2D(FMath::Clamp(M.P[Rn].Pos.X + Ad * 8.f, -46., 46.), M.P[Rn].Pos.Y * 0.8); O.RunAt[Rn] = O.At; O.RunT[Rn] = 5.f; } } }
					O.From = Who; O.Age = 0.f; ++O.Given;
				}
			}
			Mo.MatchPad(Pad, Dt, M, In); M.Tick(Dt, In); M.Sfx.Reset();
			{ const int32 Ow = M.Ball.Owner; Tm[M.Phase == EPFPhase::Goal ? 4 : M.Phase != EPFPhase::Play ? 3 : Ow < 0 ? 2 : M.P[Ow].Team] += Dt; if (Ow >= 0 && M.P[Ow].Team == 0) { const float X = M.P[Ow].Pos.X; if (FMath::Abs(X - X0) < 40.f) Gain += X - X0; X0 = X; } else if (Ow >= 0) X0 = M.P[Ow].Pos.X; }
		}
		if (bMsLog) UE_LOG(LogPF, Display, TEXT("PF35 one: %d-%d turns %d given %d passes %d ok %d dribbles %d lofts %d; seconds: mine %.0f theirs %.0f loose %.0f dead %.0f goal %.0f; metres gained a turn %.1f"), M.Score[0], M.Score[1], M.Dr34.Turns, M.Ms28.Given, M.Ms28.PassTry, M.Ms28.PassOk, M.Ms28.Dribs, M.Ms28.Lofts, Tm[0], Tm[1], Tm[2], Tm[3], Tm[4], Gain / FMath::Max(1, M.Dr34.Turns));
		W += M.Score[0] > M.Score[1]; D += M.Score[0] == M.Score[1]; Gf += M.Score[0]; Ga += M.Score[1]; Sf += M.Shots[0]; Sa += M.Shots[1]; Real += T; Pos += M.PossT[0] / FMath::Max(1.f, M.PossT[0] + M.PossT[1]); Each += FString::Printf(TEXT(" %d-%d"), M.Score[0], M.Score[1]);
	}
	UE_LOG(LogPF, Display, TEXT("PF35 stat mode %d: %d matches, won %d drawn %d; goals %.1f - %.1f, shots %.1f - %.1f, ball %.0f%%, %.0f s each;%s"), Mode, N, W, D, float(Gf) / N, float(Ga) / N, float(Sf) / N, float(Sa) / N, 100.f * Pos / N, Real / N, *Each);
}
void UPFModes::TestPro() { Pro.bOn = false; ProBegin(); ProPlay(false); }

void UPFModes::Test(const FString& What)
{
	bNoSave = true; Load(); UPFFlow* Fl = F(); Fl->Go(EPFScreen::Modes); Enter(); FString W = What; int32 Nat = 8; FParse::Value(FCommandLine::Get(), TEXT("pfmodenat="), Nat); int32 St = 2; FParse::Value(FCommandLine::Get(), TEXT("pfmodestage="), St); for (FTour& O : Tour) { O.Nat = Nat; O.Stage = FMath::Clamp(St, 0, 6); }
	if (W == TEXT("save"))   // everything written, forgotten and read again must be the same (its own -userdir)
	{
		bNoSave = false; Tour[4].Nat = 11; Tour[4].Stage = 5; Tour[4].Cups = 2; Tour[4].GF = 31; ProName = TEXT("LE GRAND"); ProRole = 2; ProNat = 3; Legacy = 37; Up[2] = 3; ProBegin(); Pro.Perks = { 7, 1, 1 }; Pro.Game = 4; Pro.Cups = 1; ProDeal(); Screen = EPFModeScreen::ProPerk; const TArray<int32> Of = Offer; Save(); Mode = 3; MgrBegin(9); MgrScout(0); Mg.Kids[0].Seen = 2; MgrScout(1); for (int32 k = 0; k < 9; ++k) { MgrNextMatch(); MgrKick(); while (!bMgEnd) MgrMinute(); MgrFinish(); } MgrSave(); const FMgr Was = Mg; const FPro Pw = Pro; const int32 Lg = Legacy;
		for (FTour& O : Tour) O = FTour(); Pro = FPro(); Mg = FMgr(); Legacy = 0; Up = { 0, 0, 0, 0, 0, 0 }; Offer = { -1, -1, -1 }; ProName = TEXT("X"); bLoaded = false; Load(); int32 Bad = 0; auto Ck = [&](bool b, const TCHAR* N) { if (!b) { ++Bad; UE_LOG(LogPF, Error, TEXT("PF35 save FAIL %s"), N); } };
		Ck(Tour[4].Nat == 11 && Tour[4].Stage == 5 && Tour[4].Cups == 2 && Tour[4].GF == 31, TEXT("ladder")); Ck(Legacy == Lg && Up[2] == 3, TEXT("legacy")); Ck(Pro.bOn && Pro.Name == TEXT("LE GRAND") && Pro.Perks == Pw.Perks && Pro.Game == 4 && Pro.S.Shooting == Pw.S.Shooting && Pro.S.Pace == Pw.S.Pace && Pro.Role == 2, TEXT("pro")); Ck(Offer == Of, TEXT("cards")); Ck(Mg.bOn == Was.bOn && Mg.Year == Was.Year && Mg.Trust == Was.Trust && Mg.Stage == Was.Stage && Mg.QP == Was.QP && Mg.W == Was.W && Mg.Rate == Was.Rate && Mg.News.Num() == Was.News.Num(), TEXT("manager")); Ck(Mg.Men.Num() == Was.Men.Num() && Mg.Kids.Num() == Was.Kids.Num(), TEXT("squad")); for (int32 i = 0; i < Mg.Men.Num() && i < Was.Men.Num(); ++i) Ck(Mg.Men[i].Name == Was.Men[i].Name && Mg.Men[i].Ovr == Was.Men[i].Ovr && Mg.Men[i].bXI == Was.Men[i].bXI && Mg.Men[i].Caps == Was.Men[i].Caps, TEXT("man"));
		UE_LOG(LogPF, Display, TEXT("PF35 save test: %d failed; %s, %d men, %d matches"), Bad, *Pro.Name, Mg.Men.Num(), Mg.P); FPlatformMisc::RequestExit(false); return;
	}
	if (W.StartsWith(TEXT("stat"))) { int32 N = 6; FParse::Value(FCommandLine::Get(), TEXT("pfmoden="), N); Stat35(*this, *Fl, FCString::Atoi(*W.Mid(4)), N); FPlatformMisc::RequestExit(false); return; }
	const int32 M = FCString::Atoi(*W); if (W == TEXT("pick")) { FParse::Value(FCommandLine::Get(), TEXT("pfmodesel="), Sel); return; }
	if (W.StartsWith(TEXT("tour"))) { Mode = FCString::Atoi(*W.Mid(4)); Go(EPFModeScreen::Tour); return; } if (W == TEXT("nation")) { Mode = 1; Go(EPFModeScreen::Nation, 8); return; } if (W == TEXT("result")) { Mode = 4; LastRes = 1; LastFor = 3; LastAg = 1; Go(EPFModeScreen::Result); return; }
	if (W.StartsWith(TEXT("pro"))) { Mode = 2; Pro.bOn = false; if (W == TEXT("pronew")) { Go(EPFModeScreen::ProNew); return; } ProBegin(); if (W == TEXT("properk")) { ProDeal(); Go(EPFModeScreen::ProPerk); } else if (W == TEXT("proover")) { Earned = 9; Go(EPFModeScreen::ProOver); } else if (W != TEXT("prohub")) ProPlay(false); return; }
	if (W.StartsWith(TEXT("mgr"))) { Mode = 3; Mg.bOn = false; MgrBegin(Nat); if (W == TEXT("mgrsquad")) Go(EPFModeScreen::MgrSquad); else if (W == TEXT("mgrscout")) { MgrScout(0); Go(EPFModeScreen::MgrScout); } else if (W == TEXT("mgrmatch")) { MgrNextMatch(); MgrKick(); } else if (W == TEXT("mgrsim")) { for (int32 k = 0; k < 400 && Mg.bOn; ++k) { MgrTrain(); if (k % 2 == 0) MgrScout(0); MgrAuto(); MgrNextMatch(); MgrKick(); while (!bMgEnd) MgrMinute(); MgrFinish(); if (Screen == EPFModeScreen::MgrOver) break; if (k % 20 == 0) UE_LOG(LogPF, Display, TEXT("PF35 manager %d: rating %d trust %d cups %d finals %d played %d won %d"), Mg.Year, MgrOvr(), Mg.Trust, Mg.Cups, Mg.Finals, Mg.P, Mg.W); } UE_LOG(LogPF, Display, TEXT("PF35 manager end %d: trust %d cups %d finals %d played %d won %d drawn %d lost %d men %d"), Mg.Year, Mg.Trust, Mg.Cups, Mg.Finals, Mg.P, Mg.W, Mg.D, Mg.L, Mg.Men.Num()); FPlatformMisc::RequestExit(false); } return; }
	if (M == 2) { Mode = 2; Pro.bOn = false; ProBegin(); ProPlay(false); return; } Mode = M; StartTour();
	if (Fl->MatchActor && Fl->MatchActor->Match.Setup.MouseTeam < 0) Fl->MatchActor->Match.bAutoPad = true;
}
