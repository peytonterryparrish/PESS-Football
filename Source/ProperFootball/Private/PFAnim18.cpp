// Proper Football v0.18 anim-new candidates (see PFAnim18.h). Owner, round 18:
//   12 "When we're dribbling north, I don't like how the arms go out like that. We need the arms going across the chest"
//    6 "The overhead throws of the goalkeepers can be more realistic and masculine looking"
//   10 the keeper gets up holding the ball after a diving save
// Drawn by Tools/wc98/dribble2.py and Tools/wc98/gk_moves18.py, packed by Tools/coupe/anim18_atlas.py onto twins of the
// sets the game loads, so no approved frame moves and no existing file changes. Off by default: nothing ships on.
#include "PFAnim18.h"
#include "PFSprites.h"
#include "PFCore.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"

namespace PFAnim18
{
	// -pf<Name>=a|b|c (or the bare switch: a); 0 when off
	static TCHAR Letter(const TCHAR* Name)
	{
		const TCHAR* Cmd = FCommandLine::Get();
		FString V;
		if (FParse::Value(Cmd, *FString::Printf(TEXT("pf%s="), Name), V) && V.Len() >= 1)
		{
			const TCHAR C = FChar::ToLower(V[0]);
			return C >= TCHAR('a') && C <= TCHAR('c') ? C : TCHAR(0);
		}
		return FParse::Param(Cmd, *FString::Printf(TEXT("pf%s"), Name)) ? TCHAR('a') : TCHAR(0);
	}
	TCHAR Dribble2() { static const TCHAR c = Letter(TEXT("dribble2")); return c; }
	TCHAR GkThrow2() { static const TCHAR c = Letter(TEXT("gkthrow2")); return c; }
	TCHAR GkGetBall() { static const TCHAR c = Letter(TEXT("gkgetball")); return c; }

	bool Role(FString& Role, TMap<FName, FVector2D>& Hands)
	{
		FString R;
		if (Role == TEXT("player")) { if (!Dribble2()) return false; R = TEXT("player_drib18"); }
		else if (Role.StartsWith(TEXT("keeper")) && !Role.EndsWith(TEXT("_gk18"))) { if (!GkThrow2() && !GkGetBall()) return false; R = Role + TEXT("_gk18"); }
		else return false;
		if (!FPaths::FileExists(PF::DataPath(FString::Printf(TEXT("GameData/Sprites/W98A/%s.json"), *R))))
		{
			UE_LOG(LogPF, Warning, TEXT("PF anim18: no GameData/Sprites/W98A/%s.json, %s is used without the new takes (Tools/coupe/anim18_atlas.py makes the twins of the ship state's sets)"), *R, *Role);
			return false;
		}
		const FString HandsRel = FString::Printf(TEXT("GameData/Sprites/W98A/%s_hands.json"), *R);
		int32 N = 0;
		if (FPaths::FileExists(PF::DataPath(HandsRel)))
			if (TSharedPtr<FJsonObject> HJ = PF::LoadJson(HandsRel))
				for (const auto& KV : HJ->Values)
				{
					const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
					if (A.Num() >= 2) { Hands.Add(FName(*KV.Key), FVector2D(A[0]->AsNumber(), A[1]->AsNumber())); ++N; }
				}
		UE_LOG(LogPF, Log, TEXT("PF anim18: %s -> %s (dribble2 %c, gkthrow2 %c, gkgetball %c; %d glove anchors)"), *Role, *R,
			Dribble2() ? Dribble2() : TCHAR('-'), GkThrow2() ? GkThrow2() : TCHAR('-'), GkGetBall() ? GkGetBall() : TCHAR('-'), N);
		Role = R;
		return true;
	}

	FName DribbleTake(const FPFSpriteSet& S)
	{
		if (!Dribble2()) return NAME_None;
		const FName T(*FString::Printf(TEXT("dribble2_%c"), Dribble2()));
		return S.Anims.Contains(T) ? T : NAME_None;
	}

	FName ThrowTake(const FPFSpriteSet& S, bool bFlip)
	{
		if (!GkThrow2()) return NAME_None;
		const FName T(*FString::Printf(TEXT("gkm_throw2_%02d"), 2 * int32(GkThrow2() - TCHAR('a')) + (bFlip ? 1 : 0)));
		return S.Anims.Contains(T) ? T : NAME_None;
	}

	const TArray<FName>* GetBallPool(const FPFSpriteSet& S)
	{
		if (!GkGetBall()) return nullptr;
		// per set, by its id and atlas size (held by pointer: the address handed out stays put as the map grows)
		static TMap<FString, TSharedPtr<TArray<FName>>> Pools;
		const FString Key = FString::Printf(TEXT("%s|%.0fx%.0f"), *S.Id, S.AtlasPx.X, S.AtlasPx.Y);
		if (const TSharedPtr<TArray<FName>>* Hit = Pools.Find(Key)) return (*Hit)->Num() ? Hit->Get() : nullptr;
		TArray<FName>& P = *Pools.Add(Key, MakeShared<TArray<FName>>());
		const int32 C = int32(GkGetBall() - TCHAR('a'));
		for (int32 k = 0; k < 4; ++k)
		{
			const FName T(*FString::Printf(TEXT("gk_getball_%02d"), 4 * C + k));
			if (S.Anims.Contains(T)) P.Add(T);
		}
		return P.Num() ? &P : nullptr;
	}
}
