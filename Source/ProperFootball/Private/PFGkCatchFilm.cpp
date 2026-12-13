// Proper Football v0.18 match-keepers - test only: -pfcatchfilm films diving catches in the match engine for the owner's
// board (the ball in his gloves through the dive, the get-up and the hold).
//
// For the keeper drawn from the front (the far goal) and the one drawn from behind (the near goal): a soft low shot 1.5 m
// to each side of him, struck from 14 m; the match engine does the rest (KeeperAI reads it and dives, MovePlayers' save
// holds it, the get-up, the hold). Everyone else stands still. The keeper is made a 99 handler for the film so he holds it
// (a 60 spills a third of them). Frames as -pfholdfilm's (ghold_<scene>_<A|B>_<frame>.png, PFHOLD log lines), so
// Tools/pipeline/gkhold_gifs.py makes the films: run with -pfmatch -pfwatch, off screen (Tools/ue/gkhold_film.sh's line
// with -pfcatchfilm in place of -pfholdfilm). -pfnogkgloves films v0.17's held ball for the before.
#include "PFMatch.h"
#include "PFMoves.h"
#include "PFSprites.h"
#include "PFCore.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"

namespace PFGkCatchFilmN
{
	constexpr float RG = 13.f;
	float FrameDt() { static const float F = [] { float R = FParse::Param(FCommandLine::Get(), TEXT("pfstandfilm")) ? 30.f : 15.f; FParse::Value(FCommandLine::Get(), TEXT("pffilmfps="), R); return 1.f / R; }(); return F; }   // (not at file scope: the packaged game has no command line yet when those are made)
	struct FCatchScene { int32 View = 0; float Side = 1.f; float W = -1.f, Z = 0.4f, Spd = 0.f;  int32 Kind = 0; };   // v0.19.3 -pfsavefilm: W across, Z high, at Spd (a shot he reads: PFOnBall.cpp)
}

// -pfmovefilm (with -pfmatch -pfwatch -pfnopad, off screen; the film hands the man to the pad): the free movement. The pad's man with the ball, the stick swept round a
// full circle in 4 s at full tilt, then again at half tilt; everyone else stands still. A fixed camera: free movement runs
// a round circle, -pfnofreemove (v0.17's 30-degree steps) a twelve-sided one. Frames and log lines as -pfcatchfilm's.
bool FPFMatch::FreeMoveFilm(float Dt)
{
	using namespace PFGkCatchFilmN;
	static int32 On = -1;
	if (On < 0) On = FParse::Param(FCommandLine::Get(), TEXT("pfmovefilm")) ? 1 : FParse::Param(FCommandLine::Get(), TEXT("pfstancefilm")) ? 2 : 0;
	if (!On || P.Num() < 22) return false;
	static int32 Fr = 0, Parity = 0, Who = -1;
	static float T = 0.f, Wait = 5.f, Z0 = 1.f;
	static bool bStarted = false, bDone = false;
	static FVector2D CamA, CamB;
	static TArray<FVector2D> Hold;
	if (Wait > 0.f) { Wait -= Dt; if (On == 1) Phase = EPFPhase::Play; PresentTick(Dt); return true; }
	if (bDone) { static float Q = 0.f; Q += Dt; if (Q > 1.5f) FPlatformMisc::RequestExit(false); return true; }
	// -pfstancefilm: the kick-off wait (everyone in place, nobody moving) for 3 s; -pfnosetstance films v0.17's stances
	if (On == 2)
	{
		if (Parity == 1)
		{
			CamZoom = Z0 * 2.f; CamCenter = CamB; CamFocusS = CamB; CamVel = FVector2D::ZeroVector;
			FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ghold_00_B_%03d.png"), Fr), false, false);
			Parity = 0; ++Fr;
			return true;
		}
		if (!bStarted)
		{
			bStarted = true; Z0 = CamZoom;
			TestRestart(EPFRestart::Kickoff, 0, FVector2D::ZeroVector);
			Phase = EPFPhase::PreKick; PhaseT = 0.f; SetBanner(TEXT(""), 0);
			for (FPFPlayer& Q : P) { Q.Act = EPFAct::None; Q.Vel = FVector2D::ZeroVector; Q.PresClip = NAME_None; Q.DrawDir = 255; }
			CamA = Proj.ToAtlas(FVector(0.f, 0.f, 0.f)); CamB = Proj.ToAtlas(FVector(-3.f, 0.f, 0.9f));
			UE_LOG(LogPF, Display, TEXT("PFHOLD 1 scenes, variant %s"), PFStance::On() ? TEXT("planted") : TEXT("own"));
			UE_LOG(LogPF, Display, TEXT("PFHOLD scene 0 | view top | kind kickoff | variant %s | keeper 0"), PFStance::On() ? TEXT("planted") : TEXT("own"));
		}
		T += FrameDt(); MatchClock += FrameDt() / 60.f;
		for (FPFPlayer& Q : P) Q.Vel = FVector2D::ZeroVector;
		Phase = EPFPhase::PreKick;
		PresentTick(FrameDt() / GameSpeed);
		CamZoom = Z0; CamCenter = CamA; CamFocusS = CamA; CamVel = FVector2D::ZeroVector;
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ghold_00_A_%03d.png"), Fr), false, false);
		Parity = 1;
		if (T >= 3.f) { bDone = true; UE_LOG(LogPF, Display, TEXT("PFHOLD scene 0 frames %d"), Fr + 1); }
		return true;
	}
	if (Parity == 1)
	{
		CamZoom = Z0 * 1.6f; CamCenter = CamB; CamFocusS = CamB; CamVel = FVector2D::ZeroVector;
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ghold_00_B_%03d.png"), Fr), false, false);
		Parity = 0; ++Fr;
		return true;
	}
	if (!bStarted)
	{
		bStarted = true; Z0 = CamZoom;
		for (const FPFPlayer& Q : P) if (!Q.bKeeper && Q.Team == 0) { Who = Q.Index; break; }
		for (FPFPlayer& Q : P) { Q.Act = EPFAct::None; Q.Vel = FVector2D::ZeroVector; Q.PresClip = NAME_None; Q.DrawDir = 255; }
		FPFPlayer& H = P[Who];
		H.Pos = FVector2D(-4.f, -4.f); H.Facing = FVector2D(1, 0);
		Hold.SetNum(P.Num());
		for (FPFPlayer& Q : P) { if (Q.Index != Who && FVector2D::Distance(Q.Pos, FVector2D(-4.f, 0.f)) < 14.f) Q.Pos.Y += Q.Pos.Y < 0.f ? -14.f : 14.f; Hold[Q.Index] = Q.Pos; }
		Setup.bWatchOnly = false; Human = Who; Ball = FPFBall(); Ball.Owner = Who; Ball.LastTouch = Who; Ball.LastTeam = H.Team; Ball.Pos = FVector(H.Pos + FVector2D(0.4f, 0.f), 0.11f);
		Phase = EPFPhase::Play; PhaseT = 5.f; SetBanner(TEXT(""), 0);
		CamA = Proj.ToAtlas(FVector(-4.f, 0.f, 0.f)); CamB = CamA;
		UE_LOG(LogPF, Display, TEXT("PFHOLD 1 scenes, variant %s"), PFFreeMove::On() ? TEXT("free") : TEXT("twelve"));
		UE_LOG(LogPF, Display, TEXT("PFHOLD scene 0 | view top | kind circle | variant %s | keeper %d"), PFFreeMove::On() ? TEXT("free") : TEXT("twelve"), Who);
		T = 0.f;
	}
	const int32 NS = 8; const float Hs = FrameDt() / NS;
	for (int32 s = 0; s < NS; ++s)
	{
		T += Hs;
		// the stick: from straight up the screen round clockwise, 4 s a circle; full tilt, then half
		const float A = T / 4.f * 2.f * PI;
		FPFPadInput In; In.Move = FVector2D(FMath::Sin(A), -FMath::Cos(A)) * (T < 4.f ? 1.f : 0.5f);
		Step(Hs, In);
		Phase = EPFPhase::Play;
		for (FPFPlayer& Q : P) if (Q.Index != Who) { Q.Pos = Hold[Q.Index]; Q.Vel = FVector2D::ZeroVector; Q.Wish = FVector2D::ZeroVector; Q.Act = EPFAct::None; }
		if (Ball.Owner != Who) UE_LOG(LogPF, Display, TEXT("PFHOLD the ball got away at %.2f s"), T);
		MatchClock += Hs / 60.f;
	}
	PresentTick(FrameDt() / GameSpeed); SaveTagT = FMath::Max(0.f, SaveTagT - FrameDt());   // the match tick runs it down; the film steps alone
	CamZoom = Z0; CamCenter = CamA; CamFocusS = CamA; CamVel = FVector2D::ZeroVector;
	FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ghold_00_A_%03d.png"), Fr), false, false);
	Parity = 1;
	if (T >= 8.2f) { bDone = true; UE_LOG(LogPF, Display, TEXT("PFHOLD scene 0 frames %d"), Fr + 1); }
	return true;
}

// -pfrunfilm (v0.21.3, test only): one man of the pad's side on a scripted stick, both cameras on him. Scene 0 without the ball: off the mark,
// sprint, pull up, run, walk, turn round; scenes 1-8: he runs with the ball along each of the eight screen directions and strikes it (the
// bar filled on the run: driven, then placed with RB held); 9-16: a shot from standing, 17-24 the ball struck first time as it comes to him;
// 25-40 (v0.21.4) he takes a rolling ball on the run and plays it on (a pass, a long ball), 41-48 a ball dropping to him at hip height struck on the volley
bool FPFMatch::RunFilm22(float Dt)
{
	using namespace PFGkCatchFilmN;
	static int32 On = -1; if (On < 0) On = FParse::Param(FCommandLine::Get(), TEXT("pfrunfilm")) ? 1 : 0;
	if (!On || P.Num() < 22) return false;
	static int32 Fr = 0, Parity = 0, Who = -1, Sc = -1, Last = 24; static float T = 0.f, Wait = 5.f, Z0 = 1.f, End = 0.f, Zb = 2.2f; static bool bStarted = false, bHeld = false; static TArray<FVector2D> Hold;
	if (Wait > 0.f) { Wait -= Dt; Phase = EPFPhase::Play; PresentTick(Dt); return true; }
	if (Sc > Last) { static float Q = 0.f; Q += Dt; if (Q > 1.5f) FPlatformMisc::RequestExit(false); return true; }
	if (!bStarted) { bStarted = true; Z0 = CamZoom; int32 F = 0, N = 25; FParse::Value(FCommandLine::Get(), TEXT("pfrunfrom="), F); FParse::Value(FCommandLine::Get(), TEXT("pfruncount="), N); FParse::Value(FCommandLine::Get(), TEXT("pfrunzoom="), Zb); Sc = F - 1; Last = F + N - 1; T = 99.f; }
	const FVector2D Mid(-4.f, 0.f);
	if (T > End)
	{
		++Sc; T = 0.f; Fr = 0; bHeld = false; if (Sc > Last) return true;
		for (const FPFPlayer& Q : P) if (!Q.bKeeper && Q.Team == 0) { Who = Q.Index; break; }
		for (FPFPlayer& Q : P) { Q.Act = EPFAct::None; Q.Vel = FVector2D::ZeroVector; Q.PresClip = NAME_None; Q.DrawDir = Q.LookDir = 255; Q.PendingKick = EPFKick::None; Q.bCharging = false; Q.NoTouch = 0.f; Q.KickAnim = NAME_None; Q.Strike = 0; Q.GoT = Q.StopT = Q.StillT = Q.TopT = 0.f; }
		if (Hold.Num() == 0) { Hold.SetNum(P.Num()); for (FPFPlayer& Q : P) { if (Q.Index != Who && FVector2D::Distance(Q.Pos, Mid) < 22.f) Q.Pos.Y = Q.Pos.Y < 0.f ? -27.f - Q.Index % 5 : 27.f + Q.Index % 5; Hold[Q.Index] = Q.Pos; } }
		Setup.bWatchOnly = false; Setup.Home.bHuman = true; Phase = EPFPhase::Play; PhaseT = 5.f; SetBanner(TEXT(""), 0); GoalT = -1.f; Highlight = 0.f; bPreShot = bPreShotHeld = false; BufPass = BufLob = BufThrough = BufShoot = 0.f;
		FPFPlayer& H = P[Who]; Human = Who; H.Pos = Mid; H.Facing = FVector2D(1, 0); Ball = FPFBall(); Ball.Pos = FVector(-40.f, 30.f, 0.11f);
		End = Sc == 0 ? 8.6f : Sc <= 8 ? 1.9f : Sc <= 16 ? 1.6f : Sc <= 24 ? 1.7f : Sc <= 40 ? 2.3f : 1.7f;
		if (Sc > 0)
		{
			// the way on the grass that the screen shows as direction k (0 down the screen, then anticlockwise by 45 degrees)
			const int32 k = (Sc - 1) % 8; const float A = k * PI / 4.f; const FVector2D Want(FMath::Sin(A), FMath::Cos(A)); float Best = -2.f; FVector2D Dir(1, 0);
			for (int32 d = 0; d < 72; ++d) { const FVector2D W(FMath::Cos(d * PI / 36.f), FMath::Sin(d * PI / 36.f)); const float C0 = FVector2D::DotProduct(Proj.DirToScreen(W).GetSafeNormal(), Want); if (C0 > Best) { Best = C0; Dir = W; } }
			H.Facing = Dir; if (Sc <= 8 || (Sc > 24 && Sc <= 40)) H.Pos = Mid - Dir * 4.f;
			if (Sc <= 16) { Ball.Owner = Who; Ball.LastTouch = Who; Ball.LastTeam = H.Team; Ball.Pos = FVector(H.Pos + Dir * 0.5f, 0.11f); }
			else { Ball.Pos = FVector(H.Pos + Dir * 9.f + FVector2D(-Dir.Y, Dir.X) * 3.f, 0.11f); Ball.Vel = FVector((H.Pos + Dir * 0.4f - FVector2D(Ball.Pos.X, Ball.Pos.Y)).GetSafeNormal() * 12.f, 0.f); Ball.LastTeam = H.Team; Ball.LastTouch = Who == 1 ? 2 : 1; Ball.LastKind = int32(EPFKick::Pass);
				if (Sc > 24 && Sc <= 40) { Ball.Pos = FVector(H.Pos + Dir * 10.f, 0.11f); Ball.Vel = FVector(-Dir * 8.f, 0.f); }
				if (Sc > 40) { const FVector2D Fr0 = H.Pos + Dir * 7.f + FVector2D(-Dir.Y, Dir.X) * 7.f; const float Tf = Sc > 48 ? 0.95f : 0.6f; Ball.Pos = FVector(Fr0, 0.3f); Ball.Vel = FVector((H.Pos + Dir * 0.5f - Fr0) / Tf, ((Sc > 48 ? 1.95f : 0.8f) - 0.3f) / Tf + 0.5f * 13.f * Tf); Ball.LastKind = int32(EPFKick::Lob); } }
		}
		UE_LOG(LogPF, Display, TEXT("PFHOLD scene %d | run film"), Sc);
	}
	FPFPlayer& H = P[Who];
	if (Parity == 1) { CamZoom = Z0 * Zb; CamCenter = CamFocusS = Proj.ToAtlas(FVector(H.Pos.X, H.Pos.Y, 0.9f)); CamVel = FVector2D::ZeroVector; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ghold_%02d_B_%03d.png"), Sc, Fr), false, false); Parity = 0; ++Fr; return true; }
	const int32 NS = 8; const float Hs = FrameDt() / NS;
	for (int32 s = 0; s < NS; ++s)
	{
		T += Hs; FPFPadInput In; const FVector2D Ds = Proj.DirToScreen(H.Facing).GetSafeNormal();
		static FVector2D Way(1, 0); if (T <= Hs * 1.5f) Way = Ds;
		if (Sc == 0)
		{
			struct FLeg { float To; FVector2D M; bool bSp; }; static const FLeg L[] = { { .6f, { 0, 0 }, false }, { 2.1f, { 1, .25f }, true }, { 3.1f, { 0, 0 }, false }, { 4.3f, { -.8f, .6f }, false }, { 5.1f, { 0, 0 }, false }, { 6.1f, { .42f, 0 }, false }, { 7.3f, { 0, -1 }, false }, { 8.6f, { .2f, 1 }, false } };
			for (const FLeg& Q : L) if (T < Q.To) { In.Move = Q.M; In.bSprint = Q.bSp; break; }
		}
		else
		{
			const float On0 = Sc <= 8 ? 0.7f : Sc <= 16 ? 0.3f : Sc <= 24 ? 0.15f : Sc <= 40 ? 1.25f : 0.3f, Off = On0 + (Sc > 24 && Sc <= 40 ? 0.14f : Sc % 2 ? 0.42f : 0.2f);
			if (Sc <= 8 || (Sc > 24 && Sc <= 40)) In.Move = Way * (Sc > 24 ? 0.75f : 1.f);   // (he keeps running as he strikes)
			const bool bDown = T > On0 && T < Off;
			if (Sc > 24 && Sc <= 40) { const bool bLob = (Sc % 2 == 0) != (Sc > 32); (bLob ? In.bLob : In.bPass) = bDown && !bHeld; (bLob ? In.bLobHeld : In.bPassHeld) = bDown; bHeld = bDown; }
			else {
			In.bFinesseMod = Sc % 2 == 0; In.bShootPressed = bDown && !bHeld; In.bShootHeld = bDown; In.bShootReleased = !bDown && bHeld; bHeld = bDown; }
		}
		Step(Hs, In); Phase = EPFPhase::Play; Human = Who;
		for (FPFPlayer& Q : P) if (Q.Index != Who) { Q.Pos = Hold[Q.Index]; Q.Vel = FVector2D::ZeroVector; Q.Wish = FVector2D::ZeroVector; Q.Act = EPFAct::None; }
		MatchClock += Hs / 60.f;
	}
	PresentTick(FrameDt() / GameSpeed); AtmosTime += FrameDt();   // (he turns by this clock)
	CamZoom = Z0; CamCenter = CamFocusS = Proj.ToAtlas(FVector(Mid.X, Mid.Y, 0.f)); CamVel = FVector2D::ZeroVector; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ghold_%02d_A_%03d.png"), Sc, Fr), false, false);
	Parity = 1; return true;
}

bool FPFMatch::GkCatchFilm(float Dt)
{
	using namespace PFGkCatchFilmN;
	if (TackleFilm(Dt) || RunFilm22(Dt) || Film24(Dt)) return true;
	if (FreeMoveFilm(Dt)) return true;
	static int32 On = -1;
	static const bool bSave = FParse::Param(FCommandLine::Get(), TEXT("pfsavefilm"));
	static const bool bStand = FParse::Param(FCommandLine::Get(), TEXT("pfstandfilm"));   // v0.21.2: the saves on his feet, with real balls (PFGkStand22.cpp)
	if (On < 0) On = bSave || bStand || FParse::Param(FCommandLine::Get(), TEXT("pfcatchfilm")) ? 1 : 0;
	if (!On || P.Num() < 22) return false;
	static TArray<FCatchScene> Scenes;
	static int32 Sc = -1, Fr = 0, Parity = 0, Who = -1, Sh = -1;
	static float T = 0.f, Wait = 5.f, Z0 = 1.f, TEnd = 6.f, Wide = -1.f;
	if (Wide < 0.f && !FParse::Value(FCommandLine::Get(), TEXT("pfcatchside="), Wide)) Wide = 1.5f;   // how far to his side the shot goes (m)
	static bool bStarted = false, bShot = false, bLogged = false;
	static FVector2D CamA, CamB;
	static TArray<FVector2D> Hold;
	if (Scenes.Num() == 0)
	{
		if (bStand)   // kinds: 0 a shot at him, 1 a lob dropping on him, 2 the same with a man at his shoulder, 3 the ball carried across in front of him, 4 carried at him
		{
			for (int32 View = 0; View < 2; ++View) { Scenes.Add({ View, 1.f, 0.15f, 0.11f, 13.f }); Scenes.Add({ View, 1.f, 0.2f, 1.0f, 18.f }); Scenes.Add({ View, 1.f, 0.3f, 2.1f, 12.5f, 1 }); Scenes.Add({ View, 1.f, 0.35f, 2.25f, 25.f }); Scenes.Add({ View, -1.f, 0.35f, 2.25f, 25.f });
				Scenes.Add({ View, 1.f, 0.35f, 1.0f, 31.f }); Scenes.Add({ View, -1.f, 0.35f, 1.0f, 31.f }); Scenes.Add({ View, 1.f, 0.3f, 2.1f, 12.5f, 2 }); Scenes.Add({ View, 1.f, 0.f, 0.f, 0.f, 3 }); Scenes.Add({ View, 1.f, 0.f, 0.f, 0.f, 4 }); Scenes.Add({ View, -1.f, 0.f, 0.f, 0.f, 4 }); }
			int32 A = 0, N = 99; FParse::Value(FCommandLine::Get(), TEXT("pfstandfrom="), A); FParse::Value(FCommandLine::Get(), TEXT("pfstandcount="), N);
			TArray<FCatchScene> Cut; for (int32 i = A; i < FMath::Min(Scenes.Num(), A + N); ++i) Cut.Add(Scenes[i]); Scenes = Cut;
		}
		else if (bSave) for (int32 View = 0; View < 2; ++View) for (float Sd : { 1.f, -1.f }) { Scenes.Add({ View, Sd, 3.0f, 1.95f, 25.f }); Scenes.Add({ View, Sd, 3.2f, 0.4f, 26.f }); Scenes.Add({ View, Sd, 2.3f, 2.1f, 22.f }); Scenes.Add({ View, Sd, 2.2f, 1.0f, 27.f }); }
		else for (int32 View = 0; View < 2; ++View) { Scenes.Add({ View, 1.f }); Scenes.Add({ View, -1.f }); }
		Z0 = CamZoom; Phase = EPFPhase::Play; SetBanner(TEXT(""), 0);
		UE_LOG(LogPF, Display, TEXT("PFHOLD %d scenes, variant %s"), Scenes.Num(), PFGkCatch::On() ? TEXT("gloves") : TEXT("v017"));
	}
	if (Wait > 0.f) { Wait -= Dt; Phase = EPFPhase::Play; PresentTick(Dt); return true; }
	if (Sc >= Scenes.Num()) { static float Q = 0.f; Q += Dt; if (Q > 1.5f) FPlatformMisc::RequestExit(false); return true; }
	if (Parity == 1)
	{
		CamZoom = Z0 * 2.2f; CamCenter = CamB; CamFocusS = CamB; CamVel = FVector2D::ZeroVector;
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ghold_%02d_B_%03d.png"), Sc, Fr), false, false);
		Parity = 0; ++Fr;
		return true;
	}
	if (!bStarted || T > TEnd)
	{
		if (bStarted) UE_LOG(LogPF, Display, TEXT("PFHOLD scene %d frames %d"), Sc, Fr);
		++Sc; bStarted = true;
		if (Sc >= Scenes.Num()) return true;
		const FCatchScene& Z = Scenes[Sc];
		Who = -1;
		for (const FPFPlayer& Q : P) if (Q.bKeeper && Q.SetFront >= 0 && Q.SpriteSet == (Z.View ? Q.SetBack : Q.SetFront)) { Who = Q.Index; break; }
		if (Who < 0) { UE_LOG(LogPF, Warning, TEXT("PFHOLD scene %d: no keeper drawn %s"), Sc, Z.View ? TEXT("from behind") : TEXT("from the front")); T = 99.f; TEnd = 0.f; return true; }
		Sh = -1;
		for (const FPFPlayer& Q : P) if (!Q.bKeeper && Q.Team != P[Who].Team) { Sh = Q.Index; break; }
		for (FPFPlayer& Q : P)
		{
			Q.Act = EPFAct::None; Q.Vel = FVector2D::ZeroVector; Q.Wish = FVector2D::ZeroVector; Q.PresClip = NAME_None; Q.bCharging = false; Q.PendingKick = EPFKick::None;
			Q.SetT = 0.f; Q.ReactWait = 0.f; Q.TurnT = 0.f; Q.SkillT = 0.f; Q.TouchT = 0.f; Q.DrawDir = 255; Q.KickAnim = NAME_None; Q.DiveDir = FVector2D::ZeroVector; Q.bRestAdded = false; Q.NoTouch = 0.f;
			Q.GkPin = Q.GkLinePin = Q.GkBallBlend = FVector2D::ZeroVector; Q.GkLastF = nullptr; Q.bGkBallHad = false; Q.GkLineHold = 0.f;
		}
		bKeeperHands = false; HoldT = 0.f; Ball = FPFBall(); Dust.Reset(); GoalT = -1.f; Highlight = 0.f; SetBanner(TEXT(""), 0); SaveTagT = 0.f; Phase = EPFPhase::Play; PhaseT = 5.f;
		FPFPlayer& K = P[Who];
		K.Setup.Stats.Keeping = bStand ? (Z.Spd > 28.f ? 20 : 99) : bSave ? 85 : 99; K.Setup.Stats.Reactions = bSave ? 85 : 99; K.AIThink = 0.f; LastDiveTake[K.Team & 1] = NAME_None;
		const float Gx = GoalCentre(K.Team, false).X, In = Gx < 0.f ? 1.f : -1.f;
		K.Pos = FVector2D(Gx + In * 0.8f, 0.f); K.Facing = FVector2D(In, 0.f);
		P[Sh].Pos = FVector2D(Gx + In * (bSave ? 18.f : 14.f), -Z.Side * 2.f); P[Sh].Facing = FVector2D(-In, 0.f);
		// the others where they stand now, held there (only the two men in the scene move); none in the keeper's way
		Hold.SetNum(P.Num());
		for (FPFPlayer& Q : P)
		{
			if (Q.Index != Who && Q.Index != Sh && FMath::Abs(Q.Pos.X - Gx) < 22.f) Q.Pos.X = Gx + In * (24.f + (Q.Index % 5) * 3.f);
			Hold[Q.Index] = Q.Pos;
		}
		if (bStand && Z.Kind == 3) Hold[Sh] = P[Sh].Pos = FVector2D(Gx + In * 19.f, -9.f);
		if (bStand && Z.Kind == 4) Hold[Sh] = P[Sh].Pos = FVector2D(Gx + In * 13.f, Z.Side * 2.f);
		if (bStand && Z.Kind == 2) for (FPFPlayer& Q : P) if (!Q.bKeeper && Q.Index != Sh && Q.Team == P[Sh].Team) { Hold[Q.Index] = Q.Pos = K.Pos + FVector2D(In * 1.6f, 1.3f); break; }
		Ball.Pos = FVector(P[Sh].Pos + FVector2D(-In * 0.6f, 0.f), 0.11f); Ball.Owner = Sh; Ball.LastTouch = Sh; Ball.LastTeam = P[Sh].Team;
		T = -0.6f; Fr = 0; Parity = 0; bShot = false; bLogged = false; TEnd = bStand ? (Z.Kind == 3 ? 4.2f : 2.5f) : 4.6f;
		// fixed cameras: A the match camera's framing, B 2.2 times closer, on where he dives
		const FVector2D C(Gx + In * 1.2f, Z.Side * Wide * 0.8f);
		CamA = Proj.ToAtlas(FVector(C + FVector2D(In * 6.f, 0.f), 0.f));
		CamB = Proj.ToAtlas(FVector(C.X, C.Y, 0.7f));
		UE_LOG(LogPF, Display, TEXT("PFHOLD scene %d | view %s | kind dive%s | variant %s | keeper %d"), Sc, Z.View ? TEXT("back") : TEXT("front"),
			Proj.DirToScreen(FVector2D(0.f, Z.Side)).X >= 0.f ? TEXT("right") : TEXT("left"), PFGkCatch::On() ? TEXT("gloves") : TEXT("v017"), Who);
	}
	const FCatchScene& Z = Scenes[Sc];
	FPFPlayer& K = P[Who];
	const float Gx = GoalCentre(K.Team, false).X;
	const int32 NS = 8; const float H = FrameDt() / NS;
	for (int32 s = 0; s < NS; ++s)
	{
		const float Tp = T; T += H;
		if (bStand && Z.Kind >= 3)   // carried: across his goal and back, or straight at him
		{
			FVector2D& Hp = Hold[Sh]; const float In = Gx < 0.f ? 1.f : -1.f;
			const FVector2D Go = Z.Kind == 3 ? FVector2D(0.f, T < 2.1f ? 1.4f : -1.4f) : (K.Pos - Hp).GetSafeNormal();
			if (Ball.Owner == Sh && (Z.Kind == 3 || FVector2D::Distance(Hp, K.Pos) > 0.9f)) { Hp += Go * 5.f * H; P[Sh].Facing = Go; P[Sh].Pos = Hp; Ball.Pos = FVector(Hp + Go * 0.6f, 0.11f); Ball.Vel = FVector(Go * 5.f, 0.f); }
			(void)In;
		}
		if (Tp < 0.f && T >= 0.f && !bShot && Z.Kind < 3)
		{
			// a soft low one, 1.5 m (-pfcatchside=) to his side, 1.0 s in the air
			bShot = true;
			const FVector From = Ball.Pos, To(Gx, Z.Side * (Z.W > 0.f ? Z.W : Wide), Z.Z);
			const float Tt = Z.Spd > 0.f ? float(FVector::Distance(From, To)) / Z.Spd : 1.0f;
			FVector V = (To - From) / Tt; V.Z = (To.Z - From.Z) / Tt + 0.5f * RG * Tt;
			Ball.Owner = -1; Ball.Vel = V; Ball.LastKind = Z.Kind ? int32(EPFKick::Lob) : int32(EPFKick::Shot); Ball.LastTeam = P[Sh].Team; Ball.LastTouch = Sh; Ball.bBeatsKeeper = false; Ball.bSaved = bSave; Ball.Spin = 0.f; Ball.Curl = 0.f;
			P[Sh].NoTouch = 9.f;
		}
		if (T < 0.f && Z.Kind < 3) { Ball.Pos = FVector(P[Sh].Pos + FVector2D((Gx < 0.f ? -1.f : 1.f) * 0.6f, 0.f), 0.11f); Ball.Vel = FVector::ZeroVector; }
		Step(H, FPFPadInput());
		Phase = EPFPhase::Play;
		for (FPFPlayer& Q : P) if (Q.Index != Who) { Q.Pos = Hold[Q.Index]; Q.Vel = FVector2D::ZeroVector; Q.Wish = FVector2D::ZeroVector; if (Q.Act != EPFAct::Clip) Q.Act = EPFAct::None; }
		if (K.AIThink < 2.f && bKeeperHands && Ball.Owner == Who) K.AIThink = 2.f;   // he keeps it for the film (no throw out)
		if (!bLogged && bKeeperHands && Ball.Owner == Who)
		{
			bLogged = true;
			UE_LOG(LogPF, Display, TEXT("PFHOLD scene %d: caught at %.2f s, %s"), Sc, T, K.Act == EPFAct::Dive && !K.DiveDir.IsNearlyZero() ? TEXT("diving") : TEXT("standing"));
		}
		MatchClock += H / 60.f;
	}
	PresentTick(FrameDt() / GameSpeed); SaveTagT = FMath::Max(0.f, SaveTagT - FrameDt());   // the match tick runs it down; the film steps alone
	CamZoom = Z0; CamCenter = CamA; CamFocusS = CamA; CamVel = FVector2D::ZeroVector;
	FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ghold_%02d_A_%03d.png"), Sc, Fr), false, false);
	Parity = 1;
	return true;
}
