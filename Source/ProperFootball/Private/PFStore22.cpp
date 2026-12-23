// Proper Football v0.21.2 - your man in the card store, drawn big (switch shopman22, on; -pfnoshopman22 puts v0.20.1's back).
// Owner (2026-12-12): "I want my guy to be much, much bigger and pixel perfect ... proportion to the shopkeeper and the shop".
// He was the match figure (96 texels tall, two thirds of a shop pixel each). Now each nation has him drawn 190 texels tall
// from the owner's own front figure (Tools/wc98/shopman.py, shopman_atlas.py -> GameData/UI/store/man/<nation>.png), shown at
// one texel a shop pixel: exactly two screen pixels at 1920 x 1080, the grid the shop itself is on. Takes: a walk to the
// right (mirrored to the left), three quiet idles, and a reach up a shelf seen from behind whose hand climbs frame by frame:
// the reach stops at the frame whose hand is at the pack, and only what is above a full stretch is a jump.
// An edited kit (no drawing of it) and a nation without a drawing keep the match figure, at the new size.
#include "PFNation.h"
#include "PFFlow.h"
#include "PFGame.h"
#include "PFCore.h"
#include "PFEdit.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"

namespace PFShopMan
{
	struct FTake { int32 First = 0, N = 1; float Dt = 0.14f; };
	struct FMan { FString Tex; TArray<FVector2D> Hand; };   // Hand: per reach frame, texels right of his middle and above the floor
	int32 Cw = 128, Ch = 248, Cols = 16; FVector2D Foot(64, 242);
	TMap<FString, FTake> Takes; TMap<FString, FMan> Men; bool bRead = false;

	bool On() { static const bool b = PF::Ship(TEXT("shopman22")) && FPaths::FileExists(PF::DataPath(TEXT("GameData/UI/store/man/man.json"))); return b; }
	const FMan* ManOf(const FString& Nation)
	{
		if (!On()) return nullptr;
		if (!bRead)
		{
			bRead = true;
			if (TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/UI/store/man/man.json")))
			{
				Cw = J->GetIntegerField(TEXT("w")); Ch = J->GetIntegerField(TEXT("h")); Cols = FMath::Max(1, J->GetIntegerField(TEXT("cols")));
				const TArray<TSharedPtr<FJsonValue>>& F = J->GetArrayField(TEXT("foot")); Foot = FVector2D(F[0]->AsNumber(), F[1]->AsNumber());
				for (const auto& KV : J->GetObjectField(TEXT("takes"))->Values) { const TSharedPtr<FJsonObject> O = KV.Value->AsObject(); FTake T; T.First = O->GetIntegerField(TEXT("first")); T.N = FMath::Max(1, O->GetIntegerField(TEXT("n"))); T.Dt = float(O->GetNumberField(TEXT("dt"))); Takes.Add(FString(*KV.Key), T); }
				for (const auto& KV : J->GetObjectField(TEXT("men"))->Values)
				{
					FMan M; M.Tex = FString::Printf(TEXT("GameData/UI/store/man/%s.png"), *FString(*KV.Key));
					for (const TSharedPtr<FJsonValue>& V : KV.Value->AsObject()->GetArrayField(TEXT("hand"))) { const TArray<TSharedPtr<FJsonValue>>& A = V->AsArray(); M.Hand.Add(FVector2D(A[0]->AsNumber(), A[1]->AsNumber())); }
					if (FPaths::FileExists(PF::DataPath(M.Tex)) && M.Hand.Num()) Men.Add(FString(*KV.Key), M);
				}
			}
		}
		return PFEdit::KitEdited(Nation, false) ? nullptr : Men.Find(Nation);
	}
}

bool UPFNation::ShopMan() const { return PFShopMan::On(); }

// the tap: which reach frame has his hand at Up (shop pixels above the floor), how far his hand is from his middle, what is left to jump
bool UPFNation::ShopManReach(float Up, float& HandX, float& Jump)
{
	using namespace PFShopMan;
	ManReach = 0; const FMan* M = ManOf(KitNation); if (!M) return false;
	int32 Best = M->Hand.Num() - 1; for (int32 i = 1; i < M->Hand.Num(); ++i) if (M->Hand[i].Y >= Up) { Best = i; break; }
	ManReach = Best; HandX = M->Hand[Best].X; Jump = FMath::Max(0.f, Up - float(M->Hand[Best].Y)); return true;
}

// he stands with his feet at (Fx, Fy) in design units; Dir: 0 facing us, 1 right, 2 away, 3 left; Tap 0..1 = how far up his arm is, < 0 none
bool UPFNation::ShopManDraw(UCanvas* C, float Fx, float Fy, int32 Dir, bool bWalking, float Walk, float Tap)
{
	using namespace PFShopMan;
	UPFFlow* Fl = F(); const FMan* M = Fl ? ManOf(KitNation) : nullptr; if (!M) return false;
	UTexture2D* T = Fl->GetTex(M->Tex + TEXT("#n")); if (!T) return false;
	const FTake* K = Takes.Find(bWalking ? TEXT("walk") : Tap >= 0.f ? TEXT("reach") : Dir == 2 ? TEXT("idle_north") : Dir == 0 ? TEXT("idle_south") : TEXT("idle_east")); if (!K) return false;
	int32 f;
	if (bWalking) f = int32(Walk * K->N) % K->N;
	else if (Tap >= 0.f) f = FMath::Clamp(FMath::RoundToInt(Tap * ManReach), 0, K->N - 1);
	else
	{
		// breathing: the take ends where it starts; a rest at the still drawing, then again
		const int32 i = int32(StoreT / FMath::Max(0.05f, K->Dt)) % (K->N + 9);
		f = i < K->N ? i : 0;
	}
	f += K->First;
	const bool bFlip = Dir == 3; constexpr float S = 2.f;   // a texel = a shop pixel = two design units
	const FVector2D P0 = Fl->DP(FMath::RoundToFloat(Fx / S) * S - (bFlip ? Cw - Foot.X : Foot.X) * S, FMath::RoundToFloat(Fy / S) * S - Foot.Y * S), P1 = Fl->DP(FMath::RoundToFloat(Fx / S) * S + (bFlip ? Foot.X : Cw - Foot.X) * S, FMath::RoundToFloat(Fy / S) * S + (Ch - Foot.Y) * S);
	const float U = (f % Cols) * Cw, V = (f / Cols) * Ch;
	Fl->TexUV(C, T, FMath::RoundToFloat(P0.X), FMath::RoundToFloat(P0.Y), FMath::RoundToFloat(P1.X - P0.X), FMath::RoundToFloat(P1.Y - P0.Y), bFlip ? U + Cw : U, V, bFlip ? U : U + Cw, V + Ch, Shop29() ? FLinearColor(1.f, 0.93f, 0.83f) : FLinearColor::White);
	return true;
}
