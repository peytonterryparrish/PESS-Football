// COUPE 98 v0.31 - a commentator (Options, COMMENTARY; it starts OFF until the owner has heard it: nobody who wrote this can hear). Thirty-two
// lines in one made voice, no real man's and no player's name. He speaks on what the match itself puts up (its banners, the goals, the
// whistles), never over himself, never the same line twice running, and leaves ordinary play alone. Sounds: /Game/PF/Audio/c31_*.
#include "PFFlow.h"
#include "PFGame.h"
#include "PFCore.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"

bool UPFFlow::Say31(const TCHAR* Line, int32 N, float Wait, bool bOver)
{
	if (!Voice31 || !WorldRef.IsValid() || SfxVol <= 0) return false;
	const double Now = FPlatformTime::Seconds(); if (!bOver && Now < VoiceBusy31) return false;
	static TMap<FString, int32> Last; int32 K = 0; if (N > 1) { int32& L = Last.FindOrAdd(Line); L = (L + 1 + FMath::RandRange(0, N - 2)) % N; K = L; }
	const FName File(*(N > 1 ? FString::Printf(TEXT("c31_%s_%d"), Line, K) : FString::Printf(TEXT("c31_%s"), Line)));
	USoundBase* S = FindSound(File); if (!S) return false;
	VoiceNext31 = File; VoiceAt31 = Now + Wait; VoiceBusy31 = Now + Wait + S->GetDuration() + 1.2; return true;
}

void UPFFlow::Voice31Tick(const FPFMatch& M)
{
	static FString Was; static int32 Goals = 0; static EPFPhase Ph = EPFPhase::Play; static bool bOpen = false; static float Run = 0.f;
	const double Now = FPlatformTime::Seconds();
	if (!VoiceNext31.IsNone() && Now >= VoiceAt31)
	{
		if (USoundBase* S = FindSound(VoiceNext31)) UGameplayStatics::PlaySound2D(WorldRef.Get(), S, 1.15f * SfxVol / 10.f);
		UE_LOG(LogPF, Display, TEXT("PF31 voice %s at %.0f'"), *VoiceNext31.ToString(), M.MatchClock); VoiceNext31 = NAME_None;
	}
	if (!Voice31) return;
	const int32 G = M.Score[0] + M.Score[1]; const bool bNow = M.OpeningNow();
	if (bNow && !bOpen) Say31(TEXT("start_1"), 1, 1.2f, false);
	if (M.Phase != Ph)
	{
		if (M.Phase == EPFPhase::Play && Ph == EPFPhase::PreKick && G == 0 && M.MatchClock < 3.f) Say31(TEXT("start_0"), 1, 0.2f, true);
		else if (M.Phase == EPFPhase::HalfTime) Say31(TEXT("half"), 1, 1.0f, true); else if (M.Phase == EPFPhase::FullTime) Say31(TEXT("full_0"), 1, 1.0f, true);
	}
	if (G > Goals)
	{
		const bool bLate = M.MatchClock > 85.f && FMath::Abs(M.Score[0] - M.Score[1]) == 1, bLevel = M.Score[0] == M.Score[1]; const bool bHead = M.Ball.LastKind == int32(EPFKick::Header);
		if (bLate) Say31(TEXT("goal_late"), 1, 0.15f, true); else if (bLevel) Say31(TEXT("goal_eq"), 1, 0.15f, true); else if (bHead) Say31(TEXT("goal_head"), 1, 0.15f, true); else Say31(TEXT("goal"), 4, 0.15f, true);
	}
	const FString B = M.BannerT > 0.f ? M.Banner : FString();
	if (B != Was && !B.IsEmpty() && G == Goals)
	{
		if (B == TEXT("SAVE!")) Say31(TEXT("save"), 3, 0.1f, false); else if (B == TEXT("POST!") || B == TEXT("CROSSBAR!")) Say31(TEXT("post"), 1, 0.05f, true);
		else if (B.Contains(TEXT("PENALTY"))) Say31(TEXT("pen"), 1, 0.3f, true); else if (B.Contains(TEXT("RED CARD"))) Say31(TEXT("red"), 1, 0.3f, true); else if (B.Contains(TEXT("YELLOW"))) Say31(TEXT("yellow"), 1, 0.4f, false);
		else if (B.Contains(TEXT("OFFSIDE"))) Say31(TEXT("offside"), 1, 0.4f, false); else if (B == TEXT("CORNER KICK")) Say31(TEXT("corner"), 1, 0.5f, false); else if (B.Contains(TEXT("FREE KICK")) || B.Contains(TEXT("FOUL"))) Say31(TEXT("foul"), 1, 0.3f, false);
		else if (B == TEXT("GOAL KICK") && M.Ball.LastKind == int32(EPFKick::Shot)) Say31(TEXT("miss"), 2, 0.1f, false);
	}
	// a man away with grass in front of him and the goal near
	const int32 O = M.Ball.Owner; Run = M.Phase == EPFPhase::Play && M.P.IsValidIndex(O) && !M.P[O].bKeeper && M.P[O].Pos.X * M.AttackSign(M.P[O].Team) > 24.f && M.P[O].Vel.Size() > 5.5f ? Run + FApp::GetDeltaTime() : 0.f;
	if (Run > 0.8f && Now > VoiceBusy31 + 9.0) { Say31(TEXT("run"), 2, 0.f, false); Run = -99.f; }
	Was = B; Goals = G; Ph = M.Phase; bOpen = bNow;
}
