// Proper Football v0.23.1 - test only: -pffilm24=<scenes> (with -pfmatch -pfwatch -pfnoopening19, off screen): keepers off their line, crosses,
// aimed shots and loose balls on film, the match's own rules playing them. Pictures f24_<scene>_<nnn>.png, 15 a second of game time.
// Scenes: 0 shot from 14 m, 1 slotted late, 2 round him, 3 over him, 4 straight at him, 5-7 the computer's man, 8-11 crosses, 12-15 corners,
// 16 near post, 17 middle, 18 far post, 19 halfway, 20 volley to a post, 21 header to a post, 22-25 a ball in the air and B, 26-27 the same and A,
// 28 nobody presses, 29 loose on the ground and B, 30-31 a rebound off the keeper and B
// v0.25: 33 the computer's keeper has it in his hands, the room on the far side, 34 on the near side, 35 at his feet, 36 nobody free near him;
// 37 the first kick-off, 38 after a home goal, 39 after an away goal, 40 the second half (the whole middle of the pitch)
#include "PFMatch.h"
#include "PFWorld.h"
#include "PFCore.h"
#include "PFMoves.h"
#include "PFBallPhys.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"

namespace PFFilm24N
{
	inline FVector2D SafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	inline FVector2D Rot(FVector2D V, float Deg) { const float R = FMath::DegreesToRadians(Deg), C = FMath::Cos(R), S = FMath::Sin(R); return FVector2D(V.X * C - V.Y * S, V.X * S + V.Y * C); }
	inline FVector2D V2(const FVector& V) { return FVector2D(V.X, V.Y); }
	FVector Launch(FVector From, FVector2D To, float Zt, float T)
	{
		constexpr float Dt = 1.f / 120.f, G = 13.f;
		FVector V((To.X - From.X) / T, (To.Y - From.Y) / T, (Zt - From.Z + 0.5f * G * T * T) / T);
		for (int32 k = 0; k < 8; ++k) { FVector B = From, Vn = V; float Sp = 0.f; for (float t = 0.f; t < T; t += Dt) { Vn.Z -= G * Dt; PFBallPhys::Air(Vn, Sp, Dt); B += Vn * Dt; } V += (FVector(To.X, To.Y, Zt) - B) / T; }
		return V;
	}
}
using namespace PFFilm24N;

bool FPFMatch::Film24(float Dt)
{
	static int32 On = -1; static FString L; if (On < 0) On = FParse::Value(FCommandLine::Get(), TEXT("pffilm24="), L, false) ? 1 : 0;
	if (!On || P.Num() < 22) return false;
	static TArray<int32> List; static int32 Li = -1, Fr = 0, Att = -1, Gk = -1, Press = -1, k = 0, Seed = 1; static float T = 99.f, Wait = 4.f, Z0 = 1.f, Zb = 1.5f, CutT = -1.f, EndT = -1.f, Len = 4.f; static FVector2D Cam, Aim; static FString Note;
	if (Wait > 0.f) { Wait -= Dt; Phase = EPFPhase::Play; PresentTick(Dt); if (Wait <= 0.f) { Z0 = CamZoom; TArray<FString> Q; L.ParseIntoArray(Q, TEXT(",")); for (const FString& X : Q) { FString A, B; if (X.Split(TEXT("-"), &A, &B)) for (int32 i = FCString::Atoi(*A); i <= FCString::Atoi(*B); ++i) List.Add(i); else List.Add(FCString::Atoi(*X)); } FParse::Value(FCommandLine::Get(), TEXT("pffilmzoom="), Zb); FParse::Value(FCommandLine::Get(), TEXT("pffilmseed="), Seed); } return true; }
	auto Stick = [&](FVector2D W) { return W.IsNearlyZero() ? FVector2D::ZeroVector : SafeN(Proj.DirToScreen(SafeN(W))); };
	if (T > Len || (EndT > 0.f && T > EndT)) Half = 1;   // (after the second half's kick-off the next scene is at the same goal as ever)
	const int32 Ad = AttackDir(0); const FVector2D Gc = GoalCentre(0, true);
	if (T > Len || (EndT > 0.f && T > EndT))
	{
		if (List.IsValidIndex(Li)) UE_LOG(LogPF, Display, TEXT("PFFILM24 scene %d, %d pictures: %s"), List[Li], Fr, *Note);
		if (++Li >= List.Num()) { static float Q = 0.f; --Li; T = 99.f; Li = List.Num(); Q += Dt; if (Q > 1.5f) FPlatformMisc::RequestExit(false); return true; }
		const int32 N = List[Li]; T = 0.f; Fr = 0; k = 0; Press = -1; CutT = -1.f; EndT = -1.f; Len = 4.5f; Note = TEXT(""); Rng = PF::FRng(1000 + Seed * 97 + N * 13); FRandomStream R(50 + Seed * 31 + N * 7);
		static TArray<FPFPlayer> P0; if (P0.Num() == 0) { for (FPFPlayer& Q : P) { Q.Act = EPFAct::None; Q.Vel = Q.Wish = FVector2D::ZeroVector; Q.PresClip = NAME_None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0.f; Q.Strike = 0; Q.bCharging = false; } P0 = P; }
		P = P0; Phase = EPFPhase::Play; PhaseT = 5.f; SetBanner(TEXT(""), 0); GoalT = -1.f; Highlight = 0.f; MatchClock = 10.f; HalfT = 10.f; Half = 1; Dust.Reset(); bPreShot = bPreShotHeld = false; BufPass = BufLob = BufThrough = BufShoot = 0.f; bKeeperHands = false; OffsideMask = 0; OffsideTeam = -1; PenShotT = -1.f; PadBeats = -1; CarOwner = -2; LooseEv = -2; AntT = 99.f; BP_PlanCool = 0.f; PathPos.Reset(); Score[0] = Score[1] = 0; HitStop = 0.f; bSPAim = bSPShot = bSPCharging = false; RestartTaker = OutTaker = -1;
		Gk = -1; Att = -1; TArray<int32> Us, Th; for (FPFPlayer& Q : P) { if (Q.bKeeper) { if (Q.Team == 1) Gk = Q.Index; continue; } (Q.Team == 0 ? Us : Th).Add(Q.Index); } Att = Us.Last();
		const bool bPad = !(N >= 5 && N <= 15); Setup.bWatchOnly = !bPad; Setup.Home.bHuman = bPad; Human = bPad ? Att : -1; Ball = FPFBall(); Aim = FVector2D::ZeroVector;
		for (int32 i = 0; i < Us.Num(); ++i) P[Us[i]].Pos = FVector2D(Gc.X - Ad * (34.f + i * 1.5f), (i % 5 - 2) * 9.f); for (int32 i = 0; i < Th.Num(); ++i) P[Th[i]].Pos = FVector2D(Gc.X - Ad * (31.f + i * 1.5f), (i % 5 - 2) * 10.f + 3.f);
		static const bool bKits = FParse::Param(FCommandLine::Get(), TEXT("pffilmkits"));   // test: each scene played by two more nations, both in their second kits
		if (bKits)
		{
			const TArray<FPFClub>& Nn = PFWorld::Nations(); for (int32 t = 0; t < 2; ++t) { FPFTeamSetup& S = t ? Setup.Away : Setup.Home; const FPFClub& X = Nn[(Li + t * 16) % Nn.Num()]; S.Figure = X.Id; S.Name = X.Name; S.Short = X.Name.Left(3).ToUpper(); S.Kit = X.Kits.Away; S.KeeperKit = X.Kits.Keeper1; S.KeeperFigure.Reset(); S.bAwayKit = true; Note += X.Id + TEXT(" "); }
			PFWorld::DressKeepers(Setup); Dress24();
		}
		FPFPlayer& A = P[Att]; FPFPlayer& K = P[Gk]; K.Pos = Gc - FVector2D(Ad * 3.5f, 0.f); K.Facing = FVector2D(-Ad, 0);
		const float Side = (N + Seed) % 2 ? 1.f : -1.f;
		if (N <= 7) { A.Pos = FVector2D(Gc.X - Ad * 27.f, Side * R.FRandRange(0.f, 7.f)); A.Facing = SafeN(Gc - A.Pos); A.Vel = A.Facing * 5.f; Ball.Owner = Att; Ball.LastTouch = Att; Ball.LastTeam = 0; Ball.Pos = FVector(A.Pos + A.Facing * 0.5f, 0.11f); P[Th[0]].Pos = A.Pos - FVector2D(Ad * 4.5f, 2.5f); P[Th[1]].Pos = A.Pos - FVector2D(Ad * 6.f, -4.f); Len = 5.5f; }
		else if (N <= 15)
		{
			const bool Co = N >= 12; const int32 By = Us[0]; const FVector2D From = Co ? FVector2D(Gc.X - Ad * 0.4f, Side * 33.5f) : FVector2D(Gc.X - Ad * 10.f, Side * 26.f);
			const int32 Na = N == 8 ? 1 : Co ? 5 : 3, Nd = N == 8 ? 2 : Co ? 6 : 4; P[By].Pos = From;
			for (int32 i = 1; i <= Na; ++i) { P[Us[i]].Pos = FVector2D(Gc.X - Ad * R.FRandRange(5.f, 12.f), R.FRandRange(-6.f, 6.f)); P[Us[i]].Facing = FVector2D(Ad, 0); }
			for (int32 i = 0; i < Nd; ++i) { P[Th[i]].Pos = i < Na ? P[Us[i + 1]].Pos + FVector2D(Ad * 1.1f, R.FRandRange(-0.8f, 0.8f)) : FVector2D(Gc.X - Ad * 5.f, R.FRandRange(-4.f, 4.f)); P[Th[i]].Facing = FVector2D(-Ad, 0); }
			K.Pos = Gc + FVector2D(-Ad * 1.6f, 0.f); static const float Dep[8] = { 5.f, 4.5f, 10.f, 6.f, 4.f, 5.f, 9.f, 3.f };
			const FVector2D To(Gc.X - Ad * Dep[N - 8], N % 3 == 0 ? 2.f : N % 3 == 1 ? -2.f : 0.f); Ball.Pos = FVector(From.X, From.Y, 0.15f); Ball.Vel = Launch(Ball.Pos, To, 2.1f, 1.5f); Ball.LastTouch = By; Ball.LastTeam = 0; Ball.LastKind = int32(EPFKick::Lob); P[By].NoTouch = 1.f; ++KickN; Len = 4.f;
		}
		else if (N <= 19)
		{
			A.Pos = FVector2D(Gc.X - Ad * 15.f, 5.f); A.Facing = SafeN(Gc - A.Pos); Ball.Owner = Att; Ball.LastTouch = Att; Ball.LastTeam = 0; Ball.Pos = FVector(A.Pos + A.Facing * 0.5f, 0.11f); Len = 2.6f;
			const float An = N == 16 ? 60.f : N == 17 ? 0.f : N == 18 ? -60.f : -25.f; Aim = FVector2D(Ad * FMath::Cos(FMath::DegreesToRadians(An)), FMath::Sin(FMath::DegreesToRadians(An)));
		}
		else if (N >= 33 && N <= 36)
		{
			// the computer's keeper with the ball, all of ours on one side of the pitch
			const int32 At1 = AttackDir(1); const float Sd = N == 34 ? -1.f : 1.f;
			for (FPFPlayer& Q : P)
			{
				if (Q.bKeeper) continue;
				if (Q.Team == 0) Q.Pos = FVector2D(Gc.X + At1 * R.FRandRange(20.f, 48.f), N == 36 ? (Q.Index % 10 - 4.5f) * 6.f : -Sd * R.FRandRange(2.f, 28.f));
				else Q.Pos = FVector2D(Gc.X + At1 * (Q.Setup.Role == EPFRole::DEF ? R.FRandRange(16.f, 24.f) : Q.Setup.Role == EPFRole::MID ? R.FRandRange(28.f, 40.f) : R.FRandRange(44.f, 54.f)), FMath::Clamp((float)Q.Setup.Slot.Y * At1 * 26.f, -30.f, 30.f));
				Q.Facing = FVector2D(Q.Team == 0 ? Ad : At1, 0);
			}
			if (N == 36) { int32 q = 0; for (int32 i : Th) if (P[i].Setup.Role != EPFRole::FWD && Us.IsValidIndex(q)) P[Us[q++]].Pos = P[i].Pos + FVector2D(-At1 * 2.5f, 1.f); }
			K.Pos = Gc + FVector2D(At1 * 3.f, 0.f); K.Facing = FVector2D(At1, 0); Ball.Pos = FVector(K.Pos, 1.f); Gk25 = FGk25(); GkPlan = -1; HoldT = 0.f;
			if (N == 35) { Ball.Owner = Gk; Ball.Pos.Z = 0.11f; Ball.LastTouch = Gk; Ball.LastTeam = 1; } else GiveKeeperHands(K);
			Len = 9.f;
		}
		else if (N >= 37)
		{
			// the kick-offs: after a goal the scorers had their back line at halfway
			const int32 Kick = N == 38 ? 1 : N == 40 ? 1 : 0; LineX[0] = N == 38 ? -2.f : -24.f; LineX[1] = N == 39 ? -2.f : -24.f; Half = N == 40 ? 2 : 1;
			Phase = N == 37 ? EPFPhase::PreKick : N == 40 ? EPFPhase::HalfTime : EPFPhase::Goal; PlaceForKickoff(Kick); Phase = EPFPhase::PreKick; PhaseT = 0.f; Len = 1.6f;
		}
		else if (N <= 21 || N == 32)
		{
			A.Pos = FVector2D(Gc.X - Ad * (N == 32 ? 15.f : 10.f), 1.f); A.Facing = FVector2D(Ad, 0); const FVector2D F(Gc.X - Ad * 18.f, 20.f); P[Us[0]].Pos = F; Ball.Pos = FVector(F.X, F.Y, 0.2f); Ball.Vel = Launch(Ball.Pos, A.Pos, N == 32 ? 1.38f : N == 20 ? 0.8f : 2.f, 1.4f); Ball.LastTouch = Us[0]; P[Us[0]].NoTouch = 1.f; Ball.LastTeam = 0; Ball.LastKind = int32(EPFKick::Lob); ++KickN; Aim = FVector2D(Ad * 0.5f, -0.87f); Len = 3.2f; K.Pos = Gc - FVector2D(Ad * 1.6f, 0.f);
		}
		else
		{
			// a ball that comes loose among five of each
			const FVector2D Mid(Gc.X - Ad * (N >= 30 ? 9.f : 12.f), 0.f);
			for (int32 i = 0; i < 5; ++i) { P[Us[i]].Pos = Mid + FVector2D(R.FRandRange(-8.f, 6.f), R.FRandRange(-10.f, 10.f)); P[Th[i]].Pos = Mid + FVector2D(Ad * R.FRandRange(-2.f, 7.f), R.FRandRange(-10.f, 10.f)); }
			Human = Us[9]; const FVector2D To = Mid + FVector2D(R.FRandRange(-4.f, 3.f), R.FRandRange(-5.f, 5.f));
			if (N == 29) { Ball.Pos = FVector(Mid.X + Ad * 4.f, 4.f, 0.11f); Ball.Vel = FVector(SafeN(To - V2(Ball.Pos)) * 6.f, 0.f); Ball.LastKind = 16; Ball.LastTouch = Th[0]; if (Seed % 2 == 0) { P[Us[0]].Pos = To + FVector2D(-Ad * 3.5f, 1.5f); for (int32 i = 0; i < Th.Num(); ++i) P[Th[i]].Pos = To + FVector2D(Ad * (i - 3) * 1.6f, -9.f - i * 1.2f); } }   // (even seeds: he is there first)
			else if (N >= 30) { Ball.Pos = FVector(Gc.X - Ad * 1.5f, 1.5f, 0.8f); Ball.Vel = Launch(Ball.Pos, To, 0.12f, 0.9f); Ball.LastKind = 18; Ball.LastTouch = Gk; P[Gk].NoTouch = 1.f; }
			else { Ball.Pos = FVector(Gc.X - Ad * 6.f, 0.f, 2.f); Ball.Vel = Launch(Ball.Pos, To, 1.3f, 1.5f); Ball.LastKind = int32(EPFKick::Header); Ball.LastTouch = Th[0]; P[Th[0]].NoTouch = 1.f; }
			Ball.LastTeam = 1; ++KickN; Len = 4.2f;
		}
		Cam = Proj.ToAtlas(FVector(Ball.Pos.X, Ball.Pos.Y, 0.8f)); return true;
	}
	const int32 N = List[Li], NS = 8; const float Fd = 1.f / 15.f, Hs = Fd / NS;
	for (int32 s = 0; s < NS; ++s, ++k)
	{
		T += Hs; FPFPadInput In; FPFPlayer& A = P[Att]; const FPFPlayer& K = P[Gk]; const FVector2D B = V2(Ball.Pos); const float Gap = FVector2D::Distance(K.Pos, B), Dg = FVector2D::Distance(B, Gc);
		if (N <= 4)
		{
			FVector2D Dir = SafeN(Gc - A.Pos), At(Ad * 0.55f, N == 0 ? 1.f : -1.f); In.bSprint = Gap > 6.f; bool bGo = false;
			if (N == 0) bGo = Dg < 14.5f; else if (N == 1) bGo = Gap < 4.f || Dg < 6.5f; else if (N == 3) { bGo = Gap < 5.6f; At = FVector2D(Ad, 0); }
			else if (N == 2) { if (CutT < 0.f && Gap < 2.5f) CutT = T; if (CutT >= 0.f) { if (T - CutT < 0.28f) { Dir = Rot(SafeN(K.Pos - B), Seed % 2 ? 68.f : -68.f); In.bSprint = true; } bGo = T - CutT > 0.26f;   // (game seconds: 0.42 s at the pad)
				 At = SafeN(Gc - A.Pos); } }
			In.Move = Stick(Dir); if (Press < 0 && bGo && Ball.Owner == Att) Press = k;
			if (Press >= 0) { const int32 H = N == 2 ? 4 : N == 1 ? 12 : 22; In.bShootPressed = k == Press; In.bShootHeld = k - Press < H; In.bShootReleased = k - Press == H; In.bChipMod = N == 3; In.Move = k - Press > 60 ? FVector2D::ZeroVector : Stick(k - Press >= H - 2 ? At : Dir); }
		}
		else if ((N >= 16 && N <= 21) || N == 32)
		{
			if (Press < 0 && (N <= 19 ? T > 0.5f : FVector2D::Distance(B, A.Pos) < 8.f)) Press = k;
			if (Press >= 0) { const int32 q = k - Press; In.bShootPressed = q == 0; In.bShootHeld = q < 22; In.bShootReleased = q == 22; In.Move = Stick(Aim); }
		}
		else if (N >= 22 && N < 33 && N != 28 && Human >= 0)
		{
			FVector2D At; float Tm = 99.f; if (Ball.Owner < 0) InterceptFor(P[Human], At, Tm, 0.f, 2.2f);
			if (Press < 0 && Tm < 0.6f) Press = k;
			if (Press >= 0) { const int32 q = k - Press; const bool bA = N == 26 || N == 27; if (bA) { In.bPass = q == 0; In.bPassHeld = q < 14; } else { In.bShootPressed = q == 0; In.bShootHeld = q < 16; In.bShootReleased = q == 16; } if (bA) In.Move = Stick(FVector2D(-Ad, 0.4f)); }
		}
		static int64 Ev0 = 0; static const bool bTl = FParse::Param(FCommandLine::Get(), TEXT("pftouchlog"));
		if (bTl && BallEvent24() != Ev0) { Ev0 = BallEvent24(); UE_LOG(LogPF, Display, TEXT("PFTOUCH scene %d pic %d t %.2f: man %d team %d kind %d clip %s, ball at %.1f %.1f %.1f going %.1f %.1f %.1f"), N, Fr, T, Ball.LastTouch, Ball.LastTeam, Ball.LastKind, P.IsValidIndex(Ball.LastTouch) ? *P[Ball.LastTouch].Clip.ToString() : TEXT("-"), Ball.Pos.X, Ball.Pos.Y, Ball.Pos.Z, Ball.Vel.X, Ball.Vel.Y, Ball.Vel.Z); }
		if (bTl && (N == 32 || N == 29) && s == 0 && Human >= 0) { const FPFPlayer& Hq = P[Human]; UE_LOG(LogPF, Display, TEXT("PFMAN pic %d man %d face %.0f act %d %s strike %d actt %.2f chest %d age %.2f pre %d view %d"), Fr, Human, FMath::RadiansToDegrees(FMath::Atan2(Hq.Facing.Y, Hq.Facing.X)), int32(Hq.Act), *Hq.Clip.ToString(), Hq.Strike, Hq.ActT, bChestOn, ChestAge, bPreShot, Hq.DrawDir); UE_LOG(LogPF, Display, TEXT("PFMAN   wish %.2f v %.1f ball %.2f %.2f off vel %.1f owner %d"), Hq.Wish.Size(), Hq.Vel.Size(), Ball.Pos.X - Hq.Pos.X, Ball.Pos.Y - Hq.Pos.Y, Ball.Vel.Size(), Ball.Owner); }
		const int32 Hu = Human; const FName Kc = K.Clip; const EPFAct Ka = K.Act; const int32 Kn = KickN;
		Step(Hs, In); MatchClock = 10.f;
		static int32 Ow0 = -1; if (Ball.Owner != Ow0) { Ow0 = Ball.Owner; if (Ow0 >= 0) Note += FString::Printf(TEXT(" [%.2f ball to %d%s]"), T, Ow0, P[Ow0].Team == 0 ? TEXT("") : TEXT(" theirs")); }
		if (EndT > 0.f && Phase == EPFPhase::Goal && T < EndT - 0.35f) GoalT = -1.f;   // the GOAL letters wait until the ball has been seen in the net
		if (Human != Hu) Note += FString::Printf(TEXT(" [%.2f control %d]"), T, Human);
		if (P[Gk].Act != Ka && P[Gk].Act != EPFAct::None) Note += FString::Printf(TEXT(" [%.2f keeper %s, %.1f m out]"), T, *P[Gk].Clip.ToString(), FVector2D::Distance(P[Gk].Pos, Gc));
		if (KickN != Kn) Note += FString::Printf(TEXT(" [%.2f kick %d by %d %s]"), T, Ball.LastKind, Ball.LastTouch, P.IsValidIndex(Ball.LastTouch) ? *P[Ball.LastTouch].Clip.ToString() : TEXT("-"));
		if (N < 33 && EndT < 0.f && (Phase != EPFPhase::Play || KeeperHolding())) { EndT = T + 0.8f; Note += Phase == EPFPhase::Goal ? TEXT(" GOAL") : KeeperHolding() ? TEXT(" HELD") : TEXT(" OUT"); }
	}
	SaveTagT = FMath::Max(0.f, SaveTagT - Fd / GameSpeed); BannerT = FMath::Max(0.f, BannerT - Fd / GameSpeed); if (BannerT <= 0.f && Phase == EPFPhase::Play) SetBanner(TEXT(""), 0.f);
	PresentTick(Fd / GameSpeed); AtmosTime += Fd;
	const FVector2D Cw = Proj.ToAtlas(FVector(Ball.Pos.X, Ball.Pos.Y, 0.8f)); Cam = FMath::Lerp(Cam, Cw, 0.25f);
	if (N >= 37) Cam = Proj.ToAtlas(FVector(0.f, 0.f, 0.f));   // the whole of both sides
	CamZoom = Z0 * (N >= 37 ? 0.48f : Zb); CamCenter = CamFocusS = Cam; CamVel = FVector2D::ZeroVector; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("f24_%02d_%03d.png"), N, Fr++), false, false);
	return true;
}
