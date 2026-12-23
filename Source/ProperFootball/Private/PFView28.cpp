// COUPE 98 v0.28 - the fifteen views (PFView28.h): which way each looks, how close and how steep, and the projection a frame.
#include "PFView28.h"
#include "PFMatch.h"
#include "PFStadium3D.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "UnrealClient.h"

const FPFView28& PFView28::Get(int32 N)
{
	//   name                    what it is                                         aim yaw   S     K     D    man   cy    limits       lead speed eye
	static const FPFView28 V[All] = {
		{ TEXT("ATTACK UP THE SCREEN"), TEXT("BEHIND YOUR SIDE, HIGH UP"),             1,   0.f, 38.f, 0.54f, 62.f, 64.f, 0.62f, 44.f, 20.f,  5.f, 1.0f },
		{ TEXT("BEHIND THE GOAL"),      TEXT("LOW BEHIND YOUR SIDE, THE PITCH RUNS AWAY"), 1, 0.f, 42.f, 0.36f, 27.f, 66.f, 0.66f, 47.f, 24.f, 3.f, 1.0f },
		{ TEXT("STRAIGHT DOWN, UPFIELD"), TEXT("FROM THE ROOF, YOU ATTACK UP"),         1,   0.f, 27.f, 1.00f,  0.f, 50.f, 0.58f, 42.f, 18.f,  5.f, 1.0f },
		{ TEXT("STRAIGHT DOWN, WIDE"),  TEXT("FROM THE ROOF, SIDE TO SIDE"),           0,  90.f, 26.f, 1.00f,  0.f, 50.f, 0.50f, 30.f, 20.f,  0.f, 1.0f },
		{ TEXT("DIAGONAL"),             TEXT("THE PITCH AS A DIAMOND"),                0,  42.f, 40.f, 0.58f,  0.f, 62.f, 0.54f, 46.f, 28.f,  0.f, 1.0f },
		{ TEXT("CORNER FLAG"),          TEXT("FROM THE CORNER OF THE GROUND"),         0,  38.f, 36.f, 0.38f, 40.f, 60.f, 0.60f, 46.f, 28.f,  0.f, 1.0f },
		{ TEXT("THE OTHER SIDE"),       TEXT("FROM THE FAR STAND, EVERYTHING REVERSED"), 0, -96.f, 50.f, 0.50f, 0.f, 70.f, 0.52f, 44.f, 26.f,  0.f, 1.0f },
		{ TEXT("TOUCHLINE"),            TEXT("AS LOW AS THE BENCH SEES IT"),           0,  90.f, 52.f, 0.20f, 22.f, 78.f, 0.64f, 46.f, 24.f,  0.f, 1.1f },
		{ TEXT("SQUARE SIDE-ON"),       TEXT("FLAT AND SQUARE, NO SLANT"),             0,  90.f, 48.f, 0.46f,  0.f, 66.f, 0.52f, 36.f, 24.f,  0.f, 1.0f },
		{ TEXT("TV GANTRY"),            TEXT("REAL DEPTH, FROM THE ROOF OF THE STAND"), 0, 90.f, 32.f, 0.48f, 58.f, 50.f, 0.54f, 34.f, 18.f,  0.f, 0.9f },
		{ TEXT("BEHIND YOUR MAN"),      TEXT("FOLLOWS THE MAN ON THE BALL"),           3,   0.f, 58.f, 0.44f, 15.f, 86.f, 0.68f, 49.f, 32.f,  4.f, 1.0f },
		{ TEXT("FACE TO FACE"),         TEXT("YOU ATTACK TOWARD THE CAMERA"),          1, 180.f, 40.f, 0.44f, 32.f, 64.f, 0.44f, 44.f, 22.f,  4.f, 1.0f },
		{ TEXT("BLIMP"),                TEXT("NEARLY THE WHOLE PITCH, FROM THE AIR"),  0,  90.f, 19.f, 0.88f, 95.f, 38.f, 0.52f, 10.f,  6.f,  0.f, 0.7f },
		{ TEXT("WHOLE PITCH"),          TEXT("THE CAMERA NEVER MOVES"),                0,  90.f, 17.4f, 0.70f, 0.f, 42.f, 0.485f, 0.f,  0.f,  0.f, 1.0f },
		{ TEXT("HALFWAY LINE"),         TEXT("ONE CAMERA ON THE STAND, TURNING"),      2,  90.f, 34.f, 0.40f, 58.f, 52.f, 0.54f, 44.f, 24.f,  0.f, 0.9f, 0.f, -58.f, 23.f },
		{ TEXT("FROM ABOVE"),           TEXT("THE WHOLE PITCH, FLAT AND EVEN"),        0,  90.f, 17.2f, 0.72f, 0.f, 62.f, 0.475f, 0.f,  0.f,  0.f, 1.0f },
		{ TEXT("FROM THE STAND"),       TEXT("THE WHOLE PITCH, WITH DEPTH"),           0,  90.f, 13.5f, 0.74f, 150.f, 60.f, 0.43f, 0.f, 0.f,  0.f, 1.0f },
		{ TEXT("UP THE PITCH"),         TEXT("YOU ATTACK UP THE SCREEN"),              1,   0.f, 14.f, 0.50f, 150.f, 54.f, 0.355f, 0.f, 0.f,  0.f, 1.0f },
		{ TEXT("FROM THE CORNER"),      TEXT("THE WHOLE PITCH AT A SLANT"),            0,  71.f, 15.2f, 0.60f, 0.f, 62.f, 0.475f, 0.f,  0.f,  0.f, 1.0f },
		{ TEXT("STRAIGHT DOWN"),        TEXT("LIKE A COACH'S BOARD"),                  0,  90.f, 12.8f, 1.00f, 0.f, 56.f, 0.485f, 0.f,  0.f,  0.f, 1.0f },
	};
	return V[FMath::Clamp(N, 1, All) - 1];
}

int32 FPFMatch::ViewOpt = 0;

bool FPFMatch::ViewReset()
{
	if (!V28.N) return false;
	const FVector2D C = Proj.AtlasToGround(CamCenter), F = Proj.AtlasToGround(CamFocusS);
	Proj = ProjStd; V28 = FPFViewNow(); CamCenter = Proj.GroundToAtlas(C); CamFocusS = Proj.GroundToAtlas(F); CamVel = FVector2D::ZeroVector;
	return true;
}

// v0.29 which of the two drawings of a dive goes with the way he flies in a view. Both are drawn for the ordinary camera, whose goal lines run down to
// the right: the one to the right flies down the screen, the one to the left up it. In a view the one that has to be turned least is taken (as the
// drawing is shown there: the other way round when he would face his own net). OutAng: the way he flies on the screen, as shown in the drawing's own hand
bool FPFMatch::DiveRight29(const FPFPlayer& K, float* OutAng) const
{
	FVector2D D = Proj.DirToScreen(K.DiveDir).GetSafeNormal(); if (OutAng) *OutAng = 0.f;
	if (!V28.N || D.IsNearlyZero()) return D.X >= 0;
	if (GkMir29(K, FName(TEXT("gks_set")))) D.X = -D.X;
	if (OutAng) *OutAng = FMath::RadiansToDegrees(float(FMath::Atan2(D.Y, D.X)));
	return D.X * 0.82f + D.Y * 0.57f >= 0.f;
}

// v0.29: a keeper's stance and standing saves are drawn once, for the ordinary camera: from the front looking down and to the left, from behind
// looking up and to the right. Where the play is on the other side of him he is drawn the other way round, or he would face his own net.
bool FPFMatch::GkMir29(const FPFPlayer& K, FName Pose) const
{
	if (!V28.N || !K.bKeeper) return false; const FString S = Pose.ToString(); if (!S.StartsWith(TEXT("gks_")) && !S.StartsWith(TEXT("gk_ready")) && !S.StartsWith(TEXT("gk_set"))) return false;
	const float X = Proj.DirToScreen(FVector2D(AttackDir(K.Team), 0)).GetSafeNormal().X; return K.SpriteSet == K.SetBack ? X < -0.2f : X > 0.2f;
}

// where the ball is drawn on the screen, in any view
FVector2D FPFMatch::BallScreen29() const
{
	const FVector2D G(Ball.Pos.X, Ball.Pos.Y), F = (Proj.GroundToAtlas(G) - Scr28.TL) * Scr28.Zoom; const float K = Scr28.Persp > 0.f ? 1.f / FMath::Max(0.06f, 1.f - Scr28.Persp * float(F.Y - Scr28.VC.Y)) : 1.f;
	return ScreenOf28(G) + FVector2D(Proj.Az.X, Proj.Az.Y) * (Ball.Pos.Z * HeightScale * Scr28.Zoom * K);
}

// v0.29: the wheel comes nearer (up to twice), following the ball, as far as there is pitch to show
void FPFMatch::BoardTick29(float Dt)
{
	if (V28.N < PFView28::Mouse) { Bd29.Z = 1.f; Bd29.At = FVector2D::ZeroVector; return; }
	Bd29.Z += (Bd29.Want - Bd29.Z) * (1.f - FMath::Exp(-Dt * 9.f)); if (FMath::Abs(Bd29.Want - Bd29.Z) < 0.002f) Bd29.Z = Bd29.Want;
	const float Rm = 1.f - 1.f / FMath::Max(1.f, Bd29.Z); const FVector2D L(56.f * Rm, 38.f * Rm);
	const FVector2D T(FMath::Clamp(Ball.Pos.X, -L.X, L.X), FMath::Clamp(Ball.Pos.Y, -L.Y, L.Y));
	Bd29.At += (T - Bd29.At) * (1.f - FMath::Exp(-Dt * 2.4f)); Bd29.At.X = FMath::Clamp(Bd29.At.X, -L.X, L.X); Bd29.At.Y = FMath::Clamp(Bd29.At.Y, -L.Y, L.Y);
}

// once a frame before the camera moves: Proj is this view's from here on (or the game's own again)
void FPFMatch::ViewTick(float Dt)
{
	const int32 Want = OpeningNow() || !bStadium3D ? 0 : FMath::Clamp(ViewOpt, 0, PFView28::All);
	if (!Want) { ViewReset(); return; }
	if (!V28.N) ProjStd = Proj;
	const FPFView28& V = PFView28::Get(Want);
	const bool bNew = V28.N != Want;
	const FVector2D Cg = Proj.AtlasToGround(CamCenter), Fg = Proj.AtlasToGround(CamFocusS), Vg = Proj.ScreenDirToWorld(CamVel);
	const int32 Mine = Setup.MouseTeam >= 0 ? Setup.MouseTeam : Setup.Away.bHuman && !Setup.Home.bHuman ? 1 : 0;
	const float Up = AttackDir(Mine) > 0 ? 0.f : 180.f;
	float Yaw = V.Yaw, S = V.S, K = V.K, D = V.D, Man = V.Man; bool bCut = bNew;
	if (V.Aim == 1) Yaw += Up;
	else if (V.Aim == 3)
	{
		// behind the man on the ball (or yours): it leans up to 32 degrees the way he runs, slowly, so the stick keeps its meaning
		const int32 Who = P.IsValidIndex(Human) && !Setup.bWatchOnly ? Human : Ball.Owner;
		float Lean = 0.f;
		if (P.IsValidIndex(Who) && Phase == EPFPhase::Play && P[Who].Vel.Size() > 2.f) Lean = FMath::Clamp(float(FMath::FindDeltaAngleDegrees(Up, FMath::RadiansToDegrees(FMath::Atan2(P[Who].Vel.Y, P[Who].Vel.X)))), -60.f, 60.f) * 0.55f;
		if (bNew || FMath::Abs(FMath::FindDeltaAngleDegrees(V28.Yaw, Up)) > 60.f) { V28.Yaw = Up; bCut = true; }
		const float Now = FMath::FindDeltaAngleDegrees(Up, V28.Yaw);
		Yaw = Up + Now + (Lean - Now) * (1.f - FMath::Exp(-Dt * 1.3f));
	}
	else if (V.Aim == 2)
	{
		const FVector2D E(V.EyeX, V.EyeY), To = Cg - E; const float Dn = FMath::Max(12.f, float(To.Size()));
		S = V.S * V.D / Dn; D = Dn; K = V.EyeZ / Dn; Man = V.Man * S / V.S; Yaw = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
	}
	if (!bNew && V.Aim == 1 && FMath::Abs(FMath::FindDeltaAngleDegrees(V28.Yaw, Yaw)) > 90.f) bCut = true;   // the sides have changed ends
	const float A = FMath::DegreesToRadians(Yaw); const FVector2D H(FMath::Cos(A), FMath::Sin(A)), R(H.Y, -H.X);
	Proj.Ax = FVector2D(R.X, -H.X * K) * S; Proj.Ay = FVector2D(R.Y, -H.Y * K) * S;
	Proj.Az = FVector2D(0.f, -Man / PlayerHeightM / HeightScale);
	V28.N = Want; V28.H = H; V28.Yaw = Yaw; V28.Cy = V.Cy; V28.Persp = D > 0.f ? 1.f / (S * K * D) : 0.f;
	V28.bTurn = V.Aim == 3 ? Up > 90.f : H.Y < -0.3f || (H.Y < 0.3f && H.X < 0.f);   // (BEHIND YOUR MAN leans: the ground stays the way he attacks)
	CamCenter = Proj.GroundToAtlas(Cg); CamFocusS = Proj.GroundToAtlas(Fg); CamVel = Proj.DirToScreen(Vg);
	if (bCut) { CamCenter = Proj.ToAtlas(FVector(Ball.Pos.X, Ball.Pos.Y, 0.f)); ViewClamp(CamCenter); CamFocusS = CamCenter; CamVel = FVector2D::ZeroVector; }
}

// test: -pfviewboard plays on fast to three moments (midfield, the box, a corner), holds each and photographs it in every view (vb_<moment>_<view>.png)
int32 FPFMatch::BoardView = -1;
float FPFMatch::BoardStep28(float Dt)
{
	static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("pfviewboard")); if (!bOn) return 1.f;
	static int32 Mo = 0, Vw = -1, Fr = 0; static bool bSeen[3] = {}; static int32 V0 = -1, V1 = PFView28::Num - 1; if (V0 < 0) { V0 = 0; FParse::Value(FCommandLine::Get(), TEXT("pfvb0="), V0); FParse::Value(FCommandLine::Get(), TEXT("pfvb1="), V1); }
	if (Vw < 0)
	{
		if (OpeningNow() || HalfT < 4.f) return OpeningNow() ? 1.f : 4.f;
		const float X = Ball.Pos.X, Y = FMath::Abs(Ball.Pos.Y); const bool bOw = P.IsValidIndex(Ball.Owner) && !P[Ball.Owner].bKeeper;
		int32 M = -1;
		if (Phase == EPFPhase::Play && bOw && FMath::Abs(X) < 14.f && Y < 14.f) M = 0;
		else if (Phase == EPFPhase::Play && bOw && X * AttackDir(P[Ball.Owner].Team) > 37.f && Y < 17.f) M = 1;
		else if (Phase == EPFPhase::Restart && Restart == EPFRestart::Corner && PhaseT > 0.5f) M = 2;
		if (M < 0 || bSeen[M]) return Phase == EPFPhase::Goal ? 3.f : 5.f;
		bSeen[M] = true; Mo = M; Vw = V0; Fr = 0; UE_LOG(LogPF, Display, TEXT("PF28 board: moment %d at %.1f, ball %.1f %.1f"), M, MatchClock, X, Ball.Pos.Y);
	}
	BoardView = Vw;
	if (++Fr == 45) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("vb_%d_%02d.png"), Mo, Vw), true, false);
	if (Fr > 47) { Fr = 0; if (++Vw > V1) { Vw = -1; if (bSeen[0] && bSeen[1] && bSeen[2]) FPlatformMisc::RequestExit(false); } }
	return 0.f;
}

// the follow's target kept where this view has something to show
void FPFMatch::ViewClamp(FVector2D& Target) const
{
	if (!V28.N) return;
	const FPFView28& V = PFView28::Get(V28.N);
	FVector2D G = Proj.AtlasToGround(Target);
	G.X = FMath::Clamp(G.X, -V.LimX, V.LimX); G.Y = FMath::Clamp(G.Y, -V.LimY, V.LimY);
	Target = Proj.GroundToAtlas(G);
}

FString PFFanSheet(const FString& HomeSlug, const FString& AwaySlug, FPFStadium3D& St);

// the stands of a view: built the first time it is looked through (Part 0 the sky and the ground, 1 what is behind the men, 2 what is in front)
void FPFMatch::ViewStands(UCanvas* C, const FPFProjection& Pv, const FVector2D& TL, float Zoom, float ManScale, int32 Part, const FPFCrowdView& Crowd)
{
	const FPFView28& V = PFView28::Get(V28.N);
	const float Turn = V28.bTurn ? -1.f : 1.f, SW = C->ClipX, SH = C->ClipY;
	if (!StadiumV || StadiumV->ViewKey() != V28.N)
	{
		if (!StadiumV) StadiumV = MakeShared<FPFStadium3D>(Stadium3D);
		// built for the view's middle: a view that turns keeps what it was built with
		const float A = V.Aim == 3 || V.Aim == 1 ? 0.f : FMath::DegreesToRadians(V28.bTurn && V.Aim != 2 ? V.Yaw + 180.f : V.Aim == 2 ? 90.f : V.Yaw);
		const FVector2D H(FMath::Cos(A), FMath::Sin(A)), R(H.Y, -H.X);
		FPFProjection Pm = Pv; Pm.Ax = FVector2D(R.X, -H.X * V.K) * V.S; Pm.Ay = FVector2D(R.Y, -H.Y * V.K) * V.S;
		const FVector Eye = V.Aim == 2 ? FVector(V.EyeX, V.EyeY, V.EyeZ) : FVector(-H.X * V.D, -H.Y * V.D, V.K * V.D);
		StadiumV->BuildView(V28.N, H, V.D > 0.f, Eye, Pm, PFFanSheet(Setup.Home.ClubSlug.IsEmpty() ? Setup.StadiumSlug : Setup.Home.ClubSlug, Setup.Away.ClubSlug, *StadiumV), Setup.Home.Kit.Shirt, Setup.Home.Kit.Trim, Setup.Stage, GetTypeHash(Setup.Venue.IsEmpty() ? Setup.StadiumSlug : Setup.Venue));
	}
	FPFStadium3D::FViewDraw D;
	D.Ax = Pv.Ax * (Turn * Zoom); D.Ay = Pv.Ay * (Turn * Zoom); D.Az = Pv.Az.Y * Zoom; D.Persp = V28.Persp / Zoom;
	D.C = FVector2D(SW * 0.5f, SH * V28.Cy); D.At = Pv.AtlasToGround(TL + D.C / Zoom) * Turn;
	if (Part == 0)
	{
		const bool bN = Setup.Stage.StartsWith(TEXT("Floodlit")), bS = Setup.Stage == TEXT("Sunset");
		const FLinearColor Earth = FLinearColor::FromSRGBColor(bN ? FColor(20, 22, 28) : bS ? FColor(74, 66, 60) : FColor(84, 90, 86));
		auto Fill = [&](float Y0, float Y1, const FLinearColor& Col) { FCanvasTileItem T(FVector2D(0, Y0), GWhiteTexture, FVector2D(SW, Y1 - Y0), Col); T.BlendMode = SE_BLEND_Opaque; C->DrawItem(T); };
		Fill(0.f, SH, Earth);
		if (D.Persp > 0.f)
		{
			// the sky, in steps as the pictures of the time had it
			const float Hz = FMath::RoundToFloat(D.C.Y - 1.f / D.Persp);
			const FColor Top = bN ? FColor(8, 10, 26) : bS ? FColor(74, 82, 138) : FColor(58, 122, 206), Low = bN ? FColor(30, 36, 66) : bS ? FColor(250, 176, 112) : FColor(176, 214, 240);
			const int32 N = 14; for (int32 i = 0; i < N && Hz > 0.f; ++i) { const float A = float(i) / (N - 1); Fill(FMath::RoundToFloat(Hz * i / N), FMath::RoundToFloat(Hz * (i + 1) / N), FLinearColor::FromSRGBColor(FColor(uint8(FMath::Lerp(float(Top.R), float(Low.R), A)), uint8(FMath::Lerp(float(Top.G), float(Low.G), A)), uint8(FMath::Lerp(float(Top.B), float(Low.B), A))))); }
		}
	}
	FPFCrowdView Cv = Crowd; Cv.GoalX *= Turn; Cv.BallG *= Turn;
	StadiumV->DrawView(C, Part, D, ManScale, Cv);
}
