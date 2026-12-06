// Proper Football v0.17 candidate - the keeper walking with the ball in his hands (-pfgkhold; off until the owner approves).
//
// Owner: "When they hold the ball in their hands, we don't have an animation for them holding the soccer ball as they walk, so
// we need that in the game." The keeper sets (keeper.json from the front, keeper_back.json from behind) have no gk_hold_walk
// or gk_hold_ball, so PresentPose's "carry" fell through to the idle frame: he glided with his legs still. The engine already
// plays gk_hold_walk (by gait, 8 directions), gk_hold_ball (the still) and the last frame of gk_catch (the first 0.6 s after
// a catch) the moment a set has them, so this file only swaps the set the keeper loads:
//   -pfgkhold          the candidate "a" (ball at the chest)
//   -pfgkhold=<v>      candidate <v>: a, b (ball at the belly, arms low), c (tucked under the right arm)
//   -pfgkhold=ac       several letters: each nation's keeper gets one of them, the same every match (owner, 2026-12-05: A and
//                      C both Best, "use both A and C"); his front set and back set always match
// GameData/Sprites/W98A/<role>_gkhold_<v>.{json,png} is the approved set with the new takes added below it (same frames,
// same places; Tools/coupe/gk_hold_atlas.py), <role>_gkhold_<v>_head.png its head mask, and <role>_gkhold_<v>_hands.json
// the glove anchor of every new frame, where HeldBall draws the ball (in front of him, behind him facing away). v0.17
// heads_keepers: an anchor's third value says it per frame (1 = before the body): "c" always, so his forearm and hip cover the
// tucked ball, and "a" facing away. Without the switch nothing here runs and no file is read.
//
// Test only: -pfholdfilm films a catch, the hold, and a walk with the ball through all eight facings, for the keeper of each
// goal (front set and back set), from the match camera (A) and a close one (B) at 15 frames a second
// (ghold_<scene>_<A|B>_<frame>.png in Saved/Screenshots/WindowsEditor; PFHOLD log lines; Tools/ue/gkhold_film.sh).
#include "PFMatch.h"
#include "PFSprites.h"
#include "PFCore.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/Crc.h"
#include "Dom/JsonObject.h"

namespace PFGkHold
{
	const FString& Variant()
	{
		static const FString V = []()
		{
			FString S;
			if (FParse::Value(FCommandLine::Get(), TEXT("pfgkhold="), S)) return S.ToLower();
			if (FParse::Param(FCommandLine::Get(), TEXT("pfgkhold"))) return FString(TEXT("a"));
			return FString(PF::Ship(TEXT("gkhold")) ? TEXT("ac") : TEXT(""));   // v0.17 ship state: a and c (-pfnogkhold: the approved walk)
		}();
		return V;
	}

	// the candidate letters of -pfgkhold, in order ("ac" -> a, c)
	static TArray<FString> Letters()
	{
		TArray<FString> L;
		for (const TCHAR C : Variant()) if (FChar::IsAlpha(C) && !L.Contains(FString::Chr(C))) L.Add(FString::Chr(C));
		return L;
	}

	// PFSprites Load: a keeper role ("keeper", "keeper_back") becomes its -pfgkhold candidate, with the glove anchors. With more
	// than one letter the nation picks its letter by a fixed hash of its id, so a keeper carries the ball the same way every match.
	void Role(FString& Role, TMap<FName, FVector2D>& Hands, TMap<FName, bool>& Behind, const FString& Nation)
	{
		const TArray<FString> L = Letters();
		if (L.Num() == 0) return;
		const FString V = L.Num() == 1 ? L[0] : L[FCrc::StrCrc32(*Nation.ToLower()) % uint32(L.Num())];
		const FString R = Role + TEXT("_gkhold_") + V;
		if (!FPaths::FileExists(PF::DataPath(FString::Printf(TEXT("GameData/Sprites/W98A/%s.json"), *R))))
		{
			UE_LOG(LogPF, Warning, TEXT("PF gkhold: no GameData/Sprites/W98A/%s.json, the approved %s set is used"), *R, *Role);
			return;
		}
		Role = R;
		if (TSharedPtr<FJsonObject> HJ = PF::LoadJson(FString::Printf(TEXT("GameData/Sprites/W98A/%s_hands.json"), *R)))
			for (const auto& KV : HJ->Values)
			{
				const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
				if (A.Num() >= 2) Hands.Add(FName(*KV.Key), FVector2D(A[0]->AsNumber(), A[1]->AsNumber()));
				if (A.Num() >= 3) Behind.Add(FName(*KV.Key), A[2]->AsNumber() > 0.5);
			}
		UE_LOG(LogPF, Log, TEXT("PF gkhold: %s for %s (%d glove anchors)"), *R, *Nation, Hands.Num());
	}
}

namespace PFGkHoldFilmNS
{
	constexpr float FrameDt = 1.f / 15.f, RG = 13.f;
	inline FVector2D SafeDir(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	struct FHoldScene { int32 View = 0; bool bWalk8 = false; };
}


bool FPFMatch::GKHoldFilm(float Dt)
{
	static int32 On = -1;
	if (On < 0) On = FParse::Param(FCommandLine::Get(), TEXT("pfholdfilm")) ? 1 : 0;
	if (!On || P.Num() < 22) return false;
	static TArray<PFGkHoldFilmNS::FHoldScene> Scenes;
	static int32 Sc = -1, Fr = 0, Parity = 0, Who = -1, Sh = -1;
	static float T = 0.f, Wait = 5.f, Z0 = 1.f, TEnd = 9.f;
	static bool bStarted = false, bCaught = false;
	static FVector2D K0, CamA, CamB;
	static TArray<FVector2D> Legs;   // the walk: a world direction per leg
	static float LegT = 1.f, WalkFrom = 0.f, Tc = 0.7f;
	static FString Tag;
	if (Scenes.Num() == 0)
	{
		const bool bOnlyWalk8 = FParse::Param(FCommandLine::Get(), TEXT("pfholdwalk8")), bOnlyCatch = FParse::Param(FCommandLine::Get(), TEXT("pfholdcatch"));
		for (int32 View = 0; View < 2; ++View)
		{
			if (!bOnlyWalk8) Scenes.Add({ View, false });
			if (!bOnlyCatch) Scenes.Add({ View, true });
		}
		Z0 = CamZoom;
		Tag = PFGkHold::Variant().IsEmpty() ? FString(TEXT("none")) : PFGkHold::Variant();
		Phase = EPFPhase::Play; SetBanner(TEXT(""), 0);
		UE_LOG(LogPF, Display, TEXT("PFHOLD %d scenes, variant %s"), Scenes.Num(), *Tag);
	}
	if (Wait > 0.f) { Wait -= Dt; Phase = EPFPhase::Play; PresentTick(Dt); return true; }
	if (Sc >= Scenes.Num()) { static float Q = 0.f; Q += Dt; if (Q > 1.5f) FPlatformMisc::RequestExit(false); return true; }
	// the close camera for the frame just stepped
	if (Parity == 1)
	{
		CamZoom = Z0 * 2.2f; CamCenter = CamB; CamFocusS = CamB; CamVel = FVector2D::ZeroVector;
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ghold_%02d_B_%03d.png"), Sc, Fr), false, false);
		Parity = 0; ++Fr;
		return true;
	}
	// a world direction drawn at screen angle Ang (0 = down the screen, 90 = right), as AnimDrill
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
	if (!bStarted || T > TEnd)
	{
		if (bStarted) UE_LOG(LogPF, Display, TEXT("PFHOLD scene %d frames %d"), Sc, Fr);
		++Sc; bStarted = true;
		if (Sc >= Scenes.Num()) return true;
		const PFGkHoldFilmNS::FHoldScene& Z = Scenes[Sc];
		Who = -1;
		for (const FPFPlayer& Q : P) if (Q.bKeeper && Q.SetFront >= 0 && Q.SpriteSet == (Z.View ? Q.SetBack : Q.SetFront)) { Who = Q.Index; break; }
		if (Who < 0) { UE_LOG(LogPF, Warning, TEXT("PFHOLD scene %d: no keeper drawn %s"), Sc, Z.View ? TEXT("from behind") : TEXT("from the front")); T = 99.f; TEnd = 0.f; return true; }
		Sh = -1;
		for (const FPFPlayer& Q : P) if (!Q.bKeeper && Q.Team != P[Who].Team) { Sh = Q.Index; break; }
		for (FPFPlayer& Q : P) { Q.Act = EPFAct::None; Q.Vel = FVector2D::ZeroVector; Q.Wish = FVector2D::ZeroVector; Q.PresClip = NAME_None; Q.bCharging = false; Q.PendingKick = EPFKick::None; Q.SetT = 0.f; Q.ReactWait = 0.f; Q.TurnT = 0.f; Q.SkillT = 0.f; Q.TouchT = 0.f; Q.DrawDir = 255; Q.KickAnim = NAME_None; Q.DiveDir = FVector2D::ZeroVector; Q.bRestAdded = false; }
		bKeeperHands = false; HoldT = 0.f; Ball = FPFBall(); Dust.Reset(); GoalT = -1.f; Highlight = 0.f; SetBanner(TEXT(""), 0);
		FPFPlayer& K = P[Who];
		const float Gx = GoalCentre(K.Team, false).X, In = Gx < 0.f ? 1.f : -1.f;
		T = -1.f; Fr = 0; Parity = 0; bCaught = false;
		Legs.Reset();
		if (!Z.bWalk8)
		{
			// a shot at his chest from 14 m; he takes it (the catch clip), holds it, then walks out with it, across, and stops
			K.Pos = FVector2D(Gx + In * 1.5f, 0.f); K.Facing = FVector2D(In, 0.f);
			P[Sh].Pos = FVector2D(Gx + In * 15.f, 1.5f); P[Sh].Facing = FVector2D(-In, 0.f);
			Ball.Pos = FVector(P[Sh].Pos + FVector2D(-In * 0.6f, 0.f), 0.11f); Ball.Owner = Sh;
			Tc = 0.7f; WalkFrom = Tc + 1.3f; LegT = 1.0f;
			Legs = { FVector2D(In, 0.f), FVector2D(0.f, 1.f), FVector2D(-In, 0.f) };
			TEnd = WalkFrom + LegT * Legs.Num() + 1.2f;
		}
		else
		{
			// with the ball in his hands from the start: out and back along each line, one leg per screen facing (S then N,
			// SE then NW, E then W, NE then SW), so he stays on the spot the close camera films
			K.Pos = FVector2D(Gx + In * 8.f, 0.f); K.Facing = FVector2D(In, 0.f);
			P[Sh].Pos = FVector2D(Gx + In * 30.f, 6.f);
			GiveKeeperHands(K); HoldT = 1.f;
			for (int32 a : { 0, 180, 45, 225, 90, 270, 135, 315 }) Legs.Add(WorldFor(float(a)));
			Tc = -1.f; WalkFrom = 0.f; LegT = 0.9f;
			TEnd = WalkFrom + LegT * Legs.Num() + 0.8f; T = -0.3f;
		}
		K0 = K.Pos;
		// fixed cameras (only the men move, so the GIFs stay small): A the match camera's framing, between his walk and the
		// play; B 2.2 times closer, on the middle of his walk (the middle of the box round its corners)
		{
			FVector2D At = K.Pos, Lo = K.Pos, Hi = K.Pos;
			for (const FVector2D& L : Legs) { At += L * 1.6f * LegT; Lo = FVector2D(FMath::Min(Lo.X, At.X), FMath::Min(Lo.Y, At.Y)); Hi = FVector2D(FMath::Max(Hi.X, At.X), FMath::Max(Hi.Y, At.Y)); }
			const FVector2D C = (Lo + Hi) * 0.5f;
			CamA = Proj.ToAtlas(FVector(C + FVector2D(In * 4.f, 0.f), 0.f));
			CamB = Proj.ToAtlas(FVector(C.X, C.Y, 0.9f));
		}
		UE_LOG(LogPF, Display, TEXT("PFHOLD scene %d | view %s | kind %s | variant %s | keeper %d"), Sc, Z.View ? TEXT("back") : TEXT("front"), Z.bWalk8 ? TEXT("walk8") : TEXT("catch"), *Tag, Who);
	}
	const PFGkHoldFilmNS::FHoldScene& Z = Scenes[Sc];
	FPFPlayer& K = P[Who];
	const float Gx = GoalCentre(K.Team, false).X, In = Gx < 0.f ? 1.f : -1.f;
	const int32 NS = 8; const float H = PFGkHoldFilmNS::FrameDt / NS;
	for (int32 s = 0; s < NS; ++s)
	{
		const float Tp = T; T += H;
		auto At = [&](float X) { return Tp < X && T >= X; };
		for (FPFPlayer& Q : P) if (Q.Index != Who) { Q.Vel = FVector2D::ZeroVector; Q.Act = EPFAct::None; Q.Wish = FVector2D::ZeroVector; }
		if (K.Act != EPFAct::None) { K.ActT += H; if (K.ActT >= K.ActLen) { OnActEnd(K); K.Act = EPFAct::None; K.PendingKick = EPFKick::None; } }
		if (!Z.bWalk8)
		{
			FPFPlayer& S = P[Sh];
			const FVector Target(K.Pos.X + In * 0.35f, K.Pos.Y, 1.05f);
			if (At(-0.25f)) { StartClip(S, TEXT("shot"), EPFKick::None); S.KickAnim = TEXT("-"); }
			if (At(0.f))
			{
				const FVector From = Ball.Pos; Ball.Owner = -1;
				FVector V = (Target - From) / Tc; V.Z = (Target.Z - From.Z) / Tc + 0.5f * PFGkHoldFilmNS::RG * Tc; Ball.Vel = V;
			}
			if (At(Tc - 0.18f)) { StartClip(K, TEXT("gk_catch")); K.Act = EPFAct::Dive; K.DiveDir = FVector2D::ZeroVector; K.Facing = FVector2D(In, 0.f); }
			if (At(Tc)) { GiveKeeperHands(K); bCaught = true; }
		}
		// the walk with the ball, leg by leg, then he stands with it
		const bool bHeld = bKeeperHands && Ball.Owner == Who;
		if (bHeld) HoldT += H;
		const int32 Leg = T >= WalkFrom ? int32((T - WalkFrom) / LegT) : -1;
		if (bHeld && K.Act == EPFAct::None && Leg >= 0 && Leg < Legs.Num())
		{
			const float Spd = 1.6f;
			K.Facing = Legs[Leg]; K.Vel = Legs[Leg] * Spd; K.Pos += K.Vel * H;
			K.Gait += 1.2f * H;
		}
		else if (K.Act == EPFAct::None) K.Vel = FVector2D::ZeroVector;
		// the ball: in his hands, or flying to him
		if (Ball.Owner >= 0 && P.IsValidIndex(Ball.Owner))
		{
			const FPFPlayer& O = P[Ball.Owner];
			Ball.Pos = bKeeperHands && O.Index == Ball.Owner ? FVector(O.Pos, 1.0f) : FVector(O.Pos + O.Facing * 0.55f, 0.11f);
			Ball.Vel = FVector::ZeroVector;
		}
		else
		{
			Ball.Pos += Ball.Vel * H; Ball.Vel.Z -= PFGkHoldFilmNS::RG * H;
			if (Ball.Pos.Z < 0.11f) { Ball.Pos.Z = 0.11f; Ball.Vel.Z = 0.f; }
			Ball.Roll += FVector2D(Ball.Vel.X, Ball.Vel.Y).Size() * H;
		}
		MatchClock += H / 60.f;
	}
	PresentTick(PFGkHoldFilmNS::FrameDt);
	CamZoom = Z0; CamCenter = CamA; CamFocusS = CamA; CamVel = FVector2D::ZeroVector;
	FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("ghold_%02d_A_%03d.png"), Sc, Fr), false, false);
	Parity = 1;
	(void)bCaught; (void)K0;
	return true;
}
