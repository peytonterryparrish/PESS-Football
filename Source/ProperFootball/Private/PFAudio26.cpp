// Proper Football v0.26 - sound on the contact (switch audio26; -pfnoaudio26: as v0.25.1).
//
// What was wrong (measured on the files, 21 Dec 2026): a pass peaked at 0.07 of full scale, so the sound of nearly every touch was not there; the
// loud part of a pass came 111 ms after the boot met the ball, of the net 220 ms, of the post 325 ms; the goal's roar was cut off; every kick was
// the same sound at the same loudness from the middle; a pack opened in silence; and the crowd stopped dead at every change of screen.
// Now: new files that begin on the hit (Tools/ue/synth_audio26.py), two or three of each, a little higher or lower each time, as loud as the ball
// was struck, from the side of the screen it is on; the dribbler's touches; the opening of a pack; the crowd held down behind the pause menu.
// Nothing here is read by the match: it only listens. -pfsoundlog writes each cue.
#include "PFFlow.h"
#include "PFMatch.h"
#include "PFNation.h"
#include "PFCore.h"
#include "PFGame.h"
#include "Misc/CommandLine.h"
#include "Misc/App.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "GameFramework/PlayerController.h"

namespace PFAudio26N
{
	bool On() { static const bool b = PF::Ship(TEXT("audio26")); return b; }
	bool LogOn() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("pfsoundlog")); return b; }
	// cue, file, how many of it, loudness, how far the pitch wanders, whether it comes from the ball
	struct FCue { const TCHAR* Cue; const TCHAR* File; int32 N; float Vol; float Wander; bool bBall; };
	static const FCue Cues[] = {
		{ TEXT("kick_pass"), TEXT("s26_pass"), 3, 0.85f, 0.07f, true }, { TEXT("kick_shot"), TEXT("s26_shot"), 3, 1.f, 0.05f, true }, { TEXT("kick_header"), TEXT("s26_header"), 2, 0.9f, 0.06f, true },
		{ TEXT("touch"), TEXT("s26_touch"), 3, 0.5f, 0.10f, true }, { TEXT("ball_bounce"), TEXT("s26_bounce"), 2, 0.8f, 0.07f, true }, { TEXT("catch"), TEXT("s26_catch"), 2, 1.f, 0.06f, true },
		{ TEXT("slide"), TEXT("s26_slide"), 1, 0.9f, 0.08f, true }, { TEXT("net"), TEXT("s26_net"), 1, 1.f, 0.05f, true }, { TEXT("post"), TEXT("s26_post"), 1, 1.f, 0.03f, true },
		{ TEXT("whistle_short"), TEXT("s26_whistle_short"), 1, 1.f, 0.02f, false }, { TEXT("whistle_long"), TEXT("s26_whistle_long"), 1, 1.f, 0.02f, false }, { TEXT("whistle_three"), TEXT("s26_whistle_three"), 1, 1.f, 0.f, false },
		{ TEXT("crowd_goal"), TEXT("s26_crowd_goal"), 1, 1.f, 0.03f, false }, { TEXT("crowd_ooh"), TEXT("s26_crowd_ooh"), 1, 1.f, 0.05f, false }, { TEXT("crowd_groan"), TEXT("s26_crowd_groan"), 1, 1.f, 0.05f, false } };
	const FCue* Find(FName Cue) { for (const FCue& Q : Cues) if (Cue == FName(Q.Cue)) return &Q; return nullptr; }
	// read once, on the kick-off screen (WarmNames26), not in the middle of play
	USoundBase* RainSnd()
	{
		static bool bTried = false; static TWeakObjectPtr<USoundBase> S; if (!S.IsValid() && !bTried) { bTried = true; if (FPackageName::DoesPackageExist(TEXT("/Game/PF/Fab26/f26_rain"))) if (USoundBase* L = LoadObject<USoundBase>(nullptr, TEXT("/Game/PF/Fab26/f26_rain.f26_rain"))) { L->AddToRoot(); S = L; } UE_LOG(LogPF, Display, TEXT("PF26 rain loop %d"), S.IsValid() ? 1 : 0); }
		return S.Get();
	}
}
using namespace PFAudio26N;

bool UPFFlow::Audio26() { return On(); }

void UPFFlow::WarmNames26(TArray<FName>& Out)
{
	if (!On()) return; if (PF::Ship(TEXT("rainsound26"))) RainSnd();
	for (const FCue& Q : Cues) { if (Q.N < 2) Out.Add(Q.File); else for (int32 i = 0; i < Q.N; ++i) Out.Add(*FString::Printf(TEXT("%s_%d"), Q.File, i)); }
}

// one cue: Pan -1 (left) .. 1 (right), Vol on top of the cue's own
bool UPFFlow::Play26(FName Cue, float Vol, float Pan)
{
	if (!On()) return false;
	const FCue* Q = Find(Cue); const bool bOwn = !Q && Cue.ToString().StartsWith(TEXT("s26_")); if (!Q && !bOwn) return false;
	Vol *= SfxVol / 10.f * (Q ? Q->Vol : 1.f); if (Vol <= 0.f || !WorldRef.IsValid()) return true;
	// the same thing twice within a twentieth of a second is one sound (a goal raised its whistle and its roar twice)
	double& Was = Last26.FindOrAdd(Cue); const double Now = FPlatformTime::Seconds(); const double Gap = Cue == FName(TEXT("crowd_goal")) || Cue == FName(TEXT("crowd_ooh")) ? 1.2 : 0.05;
	if (Was > 0. && Now - Was < Gap) return true; Was = Now;
	FName File = Q ? FName(Q->File) : Cue;
	if (Q && Q->N > 1) { int32& Lk = Pick26.FindOrAdd(Cue); Lk = (Lk + 1 + FMath::RandRange(0, Q->N - 2)) % Q->N; File = *FString::Printf(TEXT("%s_%d"), Q->File, Lk); }   // never the same one twice in a row
	USoundBase* S = FindSound(File); if (!S) return !Q;
	const float Pitch = Q ? 1.f + FMath::FRandRange(-Q->Wander, Q->Wander) : 1.f;
	if (LogOn()) UE_LOG(LogPF, Display, TEXT("PF26 sound %s (%s) vol %.2f pitch %.2f pan %.2f"), *Cue.ToString(), *File.ToString(), Vol, Pitch, Pan);
	APlayerController* Pc = UGameplayStatics::GetPlayerController(WorldRef.Get(), 0);
	if (Pc && FMath::Abs(Pan) > 0.04f)
	{
		if (!Side26)
		{
			Side26 = NewObject<USoundAttenuation>(this); FSoundAttenuationSettings& A = Side26->Attenuation;
			A.bAttenuate = false; A.bSpatialize = true; A.bAttenuateWithLPF = false; A.bEnableListenerFocus = false; A.bEnableOcclusion = false; A.bEnableReverbSend = false; A.StereoSpread = 0.f;
		}
		FVector L, F, R; Pc->GetAudioListenerPosition(L, F, R);
		const float X = FMath::Clamp(Pan, -1.f, 1.f);
		UGameplayStatics::PlaySoundAtLocation(WorldRef.Get(), S, L + (R * X + F * FMath::Sqrt(FMath::Max(0.f, 1.f - X * X))) * 300.f, FRotator::ZeroRotator, FMath::Min(1.6f, Vol * 1.2f), Pitch, 0.f, Side26);
	}
	else UGameplayStatics::PlaySound2D(WorldRef.Get(), S, Vol, Pitch);
	return true;
}

// a cue the match raised: as loud as the ball was struck, from where it is on the screen
void UPFFlow::MatchSfx26(FName Cue, const FPFMatch& M)
{
	const FCue* Q = Find(Cue); if (!Q) { PlaySfx(Cue, Cue.ToString().StartsWith(TEXT("crowd")) ? 0.8f : 0.7f); return; }
	// (raised as the ball crosses the line: heard as it meets the net, a tenth of a second on - Touches26)
	if (Cue == FName(TEXT("net")) && M.Phase == EPFPhase::Goal && NetDue26 == 0.f && M.PhaseT < 0.2f) { NetDue26 = 0.35f; return; }
	const float Sp = float(M.Ball.Vel.Size()); float V = 0.8f;
	if (Cue == FName(TEXT("kick_pass"))) V = FMath::GetMappedRangeValueClamped(FVector2f(4.f, 22.f), FVector2f(0.35f, 0.85f), Sp);
	else if (Cue == FName(TEXT("kick_shot"))) V = FMath::GetMappedRangeValueClamped(FVector2f(12.f, 32.f), FVector2f(0.55f, 1.f), Sp);
	else if (Cue == FName(TEXT("ball_bounce"))) V = FMath::GetMappedRangeValueClamped(FVector2f(2.f, 9.f), FVector2f(0.25f, 0.8f), float(FMath::Abs(M.Ball.Vel.Z)) + 0.15f * Sp);
	else if (Cue == FName(TEXT("net"))) V = FMath::GetMappedRangeValueClamped(FVector2f(3.f, 20.f), FVector2f(0.45f, 1.f), M.NetHitT[0] < M.NetHitT[1] ? M.NetHitV[0] : M.NetHitV[1]);
	Play26(Cue, V, Q->bBall ? BallPan26(M) : 0.f);
}

float UPFFlow::BallPan26(const FPFMatch& M) const
{
	const float Px = float(M.Proj.GroundToAtlas(FVector2D(M.Ball.Pos.X, M.Ball.Pos.Y)).X - M.CamCenter.X) * FPFMatch::CamZoom;   // screen pixels at 1080p
	return FMath::Clamp(Px / 960.f, -1.f, 1.f) * 0.65f;
}

// the dribbler's boot on the ball: once a step, as the ball is drawn (PFMatch.cpp, "touched on the foot-contact frames")
void UPFFlow::Touches26(const FPFMatch& M)
{
	if (!On()) return;
	if (NetDue26 > 0.f)
	{
		NetDue26 -= FApp::GetDeltaTime();
		if (NetDue26 <= 0.f || FMath::Min(M.NetHitT[0], M.NetHitT[1]) < 0.12f) { NetDue26 = -1.f; MatchSfx26(TEXT("net"), M); NetDue26 = 0.f; }
	}
	const int32 O = M.Phase == EPFPhase::Play && !M.InReplay() && !M.OpeningNow() ? M.Ball.Owner : -1;
	if (!M.P.IsValidIndex(O) || M.P[O].bKeeper || M.P[O].Vel.Size() < 1.2f) { TouchMan26 = -1; return; }
	const int32 Step = FMath::FloorToInt(M.P[O].Gait * 2.f);
	if (O == TouchMan26 && Step != TouchStep26) Play26(TEXT("touch"), FMath::GetMappedRangeValueClamped(FVector2f(2.f, 8.f), FVector2f(0.45f, 0.95f), float(M.P[O].Vel.Size())), BallPan26(M));
	TouchMan26 = O; TouchStep26 = Step;
}

// ---- the opening of a pack: what happened between two moments of it (UPFNation, EPFNScreen::Open)
void UPFNation::OpenSounds26(float Was, float Now)
{
	UPFFlow* Fl = F(); if (!Fl || !On() || Now <= Was) return;
	auto At = [&](float T) { return Was < T && Now >= T && (Now - Was < 0.2f || T >= 1.6f); };   // hurried on: only the end of it
	if (At(0.02f)) Fl->Play26(TEXT("s26_pack_thud"), 0.8f);
	if (At(0.35f)) Fl->Play26(TEXT("s26_pack_rustle"), 0.6f);
	if (At(0.98f)) { Fl->Last26.Remove(TEXT("s26_pack_rustle")); Fl->Play26(TEXT("s26_pack_rustle"), 0.9f); }
	if (At(1.60f)) Fl->Play26(TEXT("s26_pack_tear"), 0.9f);
	if (At(1.75f)) Fl->Play26(TEXT("s26_pack_burst"), PickSlot >= 2 ? 0.9f : 0.65f);
	for (int32 i = 0; i < 5; ++i) if (At(OpenLen() + 0.02f + i * 0.06f)) { Fl->Last26.Remove(TEXT("s26_card_fly")); Fl->Play26(TEXT("s26_card_fly"), 0.8f, -0.6f + 0.3f * i); }
}
// a sticker shows its face: the better it is the longer it rings; the crowd only for the three best
void UPFNation::CardSound26(int32 i)
{
	UPFFlow* Fl = F(); if (!Fl) return; const int32 Tr = OpenCards[i] % 8; const float Pan = -0.6f + 0.3f * i; const bool bSp = OpenSpecial[i];
	static const TCHAR* St[] = { TEXT("s26_card_0"), TEXT("s26_card_1"), TEXT("s26_card_2"), TEXT("s26_card_3") };
	Fl->Play26(St[Tr >= 6 ? 3 : Tr >= 3 || bSp ? 2 : Tr == 2 ? 1 : 0], 0.85f, Pan);
	if (Tr >= 5 || bSp) Fl->Play26(TEXT("crowd_goal"), Tr >= 6 ? 0.8f : 0.5f);
}

// the rain of a wet match under the crowd (a recording from the bought packs, in the game's pak only; without it, silence as before)
void UPFFlow::RainLoop26(const FPFMatch* M)
{
	if (!M || M->Setup.Weather != 1 || !On() || !PF::Ship(TEXT("rainsound26")) || !WorldRef.IsValid()) { if (Rain26) { Rain26->FadeOut(0.5f, 0.f); Rain26 = nullptr; } return; }
	if (!Rain26)
	{
		USoundBase* S = RainSnd();
		if (!S) return;
		Rain26 = UGameplayStatics::CreateSound2D(WorldRef.Get(), S, 0.0001f, 1.f, 0.f, nullptr, true); if (Rain26) Rain26->Play();
	}
	if (Rain26) Rain26->SetVolumeMultiplier(0.38f * SfxVol / 10.f * Hush26 + 0.0001f);
}
