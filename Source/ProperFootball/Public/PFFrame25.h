// Proper Football v0.25.1 - even motion and even frames (PFFrame25.cpp). The owner: "the game lags and stutters a lot ... game doesn't feel smooth"
#pragma once

#include "CoreMinimal.h"

namespace PFFrame25
{
	// where a frame's time goes (the frame note): what each part of it took, in seconds
	enum EPart { Tick, Sim, Pitch, Stands, Men, Hud, Menu, NumParts };
	void Add(EPart P, double Sec);
	struct FPart { EPart P; double T0; explicit FPart(EPart In) : P(In), T0(FPlatformTime::Seconds()) {} ~FPart() { Add(P, FPlatformTime::Seconds() - T0); } };
	// something read or made on the game's own thread while a frame waits for it
	struct FLoad { const TCHAR* Kind; FString What; double T0; FLoad(const TCHAR* K, const FString& W) : Kind(K), What(W), T0(FPlatformTime::Seconds()) {} ~FLoad(); };
	// once a drawn frame, before anything is drawn. Where: the screen, or the match and its phase
	void Frame(const TCHAR* Where, bool bMatch);
	// the frame time the game moves by: on a screen it is a whole number of the screen's own pictures
	float Steady(float Dt);
	bool On();       // switch smooth25: men, ball and replays drawn between two steps of the match
	// switch preload25: pictures a match will need are read and unpacked beside the game (on the kick-off screen); bTex: the flow makes them, one a frame (NextTex)
	void Preload(const TArray<FString>& Rels, bool bTex);
	bool TakeRaw(const FString& Rel, TArray<uint8>& Raw, int32& W, int32& H);   // PF::LoadPngRaw: one of them, if it is ready
	bool NextTex(FString& Rel);
	// switch gc25: the engine's tidying of memory waits while the ball is in play (at most 4 minutes)
	void Gc(bool bPlaying);
	// -pfframelog: where the ball and a man were drawn in this frame (how even their motion is: Saved/pf_frames.csv)
	void NoteDrawn(const FVector& Ball, const FVector2D& Man);
}
