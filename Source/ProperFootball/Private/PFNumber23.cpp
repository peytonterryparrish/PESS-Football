// v0.22.1 number23 (owner: "every player has number 10"; off with -pfnonumber23): every man wears his own number, the one the
// match display and the tactics board show (FPFPlayer::Setup.Number), on his back, chest and shorts. The owner's takes were
// drawn with a 10; Tools/coupe/numbers23.py took it out of every drawing and wrote where the number sits (the number map:
// for each texel of the cloth its place in the number, its light, and whether the cloth is in sight there, so an arm across
// the number covers it). Here those files are read: the cloth under the old 10 is put into the atlas and its UV map before
// the nation's kit is painted on, and each drawing gets its piece of the number map. PFMatch draws one tile over the body
// with /Game/PF/M_PFNumber23 (Tools/ue/make_number_material.py), which writes the number through the map; a mirrored drawing
// is read the other way round, so no number is ever back to front. An atlas without the files keeps its 10.
#include "PFSprites.h"
#include "PFCore.h"
#include "PFWorld.h"
#include "PFEdit.h"
#include "Async/ParallelFor.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Dom/JsonObject.h"
#include "Misc/Paths.h"

bool PFNum23::On() { static const bool b = PF::Ship(TEXT("number23")); return b; }

namespace
{
	struct FNum23
	{
		UTexture2D* Map = nullptr; int32 W = 0, H = 0;
		TMap<uint32, int32> At;             // a drawing's corner in the atlas (x << 16 | y) -> its entry
		struct FRect { int16 X, Y, W, H, Ox, Oy; bool bNum; };
		TArray<FRect> Rects;
		TArray<uint8> Px, Uv;               // the cloth under the old 10 (BGRA, A = 255 where it changes); U, V, garment * 16 + source (as B, G, R here)
	};

	FString Num23File(const FString& Role, const TCHAR* Suffix) { return FString::Printf(TEXT("GameData/Sprites/W98A/%s_num23%s"), *Role, Suffix); }

	// the number map with its mips: the place in the number is averaged over the drawing's own texels, the cover over all
	UTexture2D* MakeNumMap(TArray<uint8> S, int32 W, int32 H)
	{
		UTexture2D* T = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
		if (!T) return nullptr;
		T->Filter = TF_Trilinear; T->SRGB = false; T->NeverStream = true; T->LODGroup = TEXTUREGROUP_UI; T->AddressX = TA_Clamp; T->AddressY = TA_Clamp;
		FMemory::Memcpy(T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE), S.GetData(), int64(W) * H * 4);
		T->GetPlatformData()->Mips[0].BulkData.Unlock();
		while (W > 1 && H > 1 && T->GetPlatformData()->Mips.Num() < 4)
		{
			const int32 W2 = W / 2, H2 = H / 2;
			TArray<uint8> O; O.SetNumZeroed(int64(W2) * H2 * 4);
			ParallelFor(H2, [&](int32 y)
			{
				for (int32 x = 0; x < W2; ++x)
				{
					int32 Sum[3] = { 0, 0, 0 }, N = 0, A = 0;
					for (int32 k = 0; k < 4; ++k)
					{
						const uint8* Q = &S[(int64(y * 2 + (k >> 1)) * W + x * 2 + (k & 1)) * 4]; A += Q[3];
						if (Q[0]) { ++N; for (int32 c = 0; c < 3; ++c) Sum[c] += Q[c]; }   // B, the light, is 0 only outside every drawing
					}
					uint8* D = &O[(int64(y) * W2 + x) * 4];
					if (N) { for (int32 c = 0; c < 3; ++c) D[c] = uint8((Sum[c] + N / 2) / N); D[3] = uint8((A + 2) / 4); }
				}
			});
			FTexture2DMipMap* M = new FTexture2DMipMap(W2, H2, 1); T->GetPlatformData()->Mips.Add(M);
			M->BulkData.Lock(LOCK_READ_WRITE); FMemory::Memcpy(M->BulkData.Realloc(int64(W2) * H2 * 4), O.GetData(), int64(W2) * H2 * 4); M->BulkData.Unlock();
			S = MoveTemp(O); W = W2; H = H2;
		}
		T->UpdateResource(); T->AddToRoot();
		return T;
	}

	FNum23* Num23Of(const FString& Role)
	{
		if (!PFNum23::On()) return nullptr;
		static TMap<FString, TUniquePtr<FNum23>> Made;
		if (TUniquePtr<FNum23>* Hit = Made.Find(Role)) return Hit->Get();
		TUniquePtr<FNum23>& Slot = Made.Add(Role);
		if (!FPaths::FileExists(PF::DataPath(Num23File(Role, TEXT(".json"))))) return nullptr;   // a keeper, or an older atlas: its own drawn number
		TUniquePtr<FNum23> D = MakeUnique<FNum23>(); TArray<uint8> M; int32 W = 0, H = 0, Pw = 0, Ph = 0, Uw = 0, Uh = 0;
		const TSharedPtr<FJsonObject> J = PF::LoadJson(Num23File(Role, TEXT(".json")));
		if (!J.IsValid() || !PF::LoadPngRaw(Num23File(Role, TEXT(".png")), M, W, H) || !PF::LoadPngRaw(Num23File(Role, TEXT("_px.png")), D->Px, Pw, Ph)
			|| !PF::LoadPngRaw(Num23File(Role, TEXT("_uv.png")), D->Uv, Uw, Uh) || Pw != W || Ph != H || Uw != W || Uh != H)
		{
			UE_LOG(LogPF, Warning, TEXT("PF number23: %s's number files are not whole; its men keep the drawn 10"), *Role); return nullptr;
		}
		D->W = W; D->H = H;
		for (const auto& KV : J->GetObjectField(TEXT("rects"))->Values)
		{
			FString A, B; const TArray<TSharedPtr<FJsonValue>>& V = KV.Value->AsArray();
			if (!FString(*KV.Key).Split(TEXT(","), &A, &B) || V.Num() < 7) continue;
			auto I = [&V](int32 k) { return int16(V[k]->AsNumber()); };
			FNum23::FRect R{ I(0), I(1), I(2), I(3), I(4), I(5), I(6) != 0 };
			if (R.X < 0 || R.Y < 0 || R.X + R.W > W || R.Y + R.H > H) continue;
			D->At.Add((uint32(FCString::Atoi(*A)) << 16) | uint32(FCString::Atoi(*B)), D->Rects.Add(R));
		}
		D->Map = MakeNumMap(MoveTemp(M), W, H);
		if (!D->Map) return nullptr;
		UE_LOG(LogPF, Log, TEXT("PF number23: %s, %d drawings, number map %d x %d"), *Role, D->Rects.Num(), W, H);
		Slot = MoveTemp(D); return Slot.Get();
	}

	// Each texel the old 10 was on: Fn(its place in the atlas, its place in the patch files)
	template <typename F> void EachPatched(const FNum23& D, int32 W, int32 H, F&& Fn)
	{
		for (const auto& KV : D.At)
		{
			const FNum23::FRect& R = D.Rects[KV.Value]; const int32 X0 = int32(KV.Key >> 16) + R.Ox, Y0 = int32(KV.Key & 0xFFFF) + R.Oy;
			if (X0 < 0 || Y0 < 0 || X0 + R.W > W || Y0 + R.H > H) continue;
			for (int32 y = 0; y < R.H; ++y) for (int32 x = 0; x < R.W; ++x)
			{
				const int64 S = int64(R.Y + y) * D.W + R.X + x;
				if (D.Px[S * 4 + 3]) Fn(int64(Y0 + y) * W + X0 + x, S);
			}
		}
	}
}

void PFNum23::PatchAtlas(const FString& Role, TArray<uint8>& Px, int32 W, int32 H)
{
	const FNum23* D = Num23Of(Role);
	if (D && int64(W) * H * 4 == Px.Num()) EachPatched(*D, W, H, [&](int64 T, int64 S) { for (int32 c = 0; c < 3; ++c) Px[T * 4 + c] = D->Px[S * 4 + c]; });
}

void PFNum23::PatchMap(const FString& Role, TArray<uint8>& M, int32 Channels, int32 W, int32 H)
{
	const FNum23* D = Num23Of(Role);
	if (!D || int64(W) * H * Channels != M.Num()) return;
	EachPatched(*D, W, H, [&](int64 T, int64 S)
	{
		if (Channels == 1) M[T] = D->Uv[S * 4];
		else { M[T * 3] = D->Uv[S * 4 + 2]; M[T * 3 + 1] = D->Uv[S * 4 + 1]; M[T * 3 + 2] = D->Uv[S * 4]; }
	});
}

namespace
{
	float Lum23(const FVector3f& C) { return 0.299f * C.X + 0.587f * C.Y + 0.114f * C.Z; }
	float Dist23(const FVector3f& A, const FVector3f& B) { const FVector3f D = A - B; return FMath::Sqrt(0.30f * D.X * D.X + 0.59f * D.Y * D.Y + 0.11f * D.Z * D.Z); }
	// an ink that shows on this cloth: the first of the kit's own colours that does, else black or white; with an edge round it
	// where the cloth is partly its own colour (stripes, hoops, checks)
	void Ink23(const TArray<FVector3f>& Cloth, const TArray<FVector3f>& Want, FLinearColor& Ink, FLinearColor& Edge)
	{
		const FVector3f Black(0.075f, 0.075f, 0.095f), White(0.957f, 0.957f, 0.957f);
		auto Near = [&Cloth](const FVector3f& C) { TArray<float> D; for (const FVector3f& B : Cloth) D.Add(Dist23(C, B)); D.Sort(); return D.Num() ? D[D.Num() / 8] : 1.f; };   // how near the cloth comes to it
		auto Mean = [&Cloth](const FVector3f& C) { float S = 0.f; for (const FVector3f& B : Cloth) S += Dist23(C, B); return Cloth.Num() ? S / Cloth.Num() : 1.f; };
		FVector3f Best = Black; float Bs = -1.f; bool bDone = false;
		for (const FVector3f& C : Want) if (Near(C) >= 0.30f) { Best = C; Bs = Near(C); bDone = true; break; }
		if (!bDone) for (const FVector3f& C : { White, Black }) if (Near(C) >= 0.34f && Near(C) > Bs) { Best = C; Bs = Near(C); bDone = true; }
		if (!bDone) { float M = -1.f; for (int32 i = 0; i < Want.Num() + 2; ++i) { const FVector3f C = i < Want.Num() ? Want[i] : i == Want.Num() ? White : Black; const float K = Mean(C) + 0.5f * Near(C) + (i < Want.Num() ? 0.08f : 0.f); if (K > M) { M = K; Best = C; Bs = Near(C); } } }
		const FVector3f E = Dist23(Best, White) > Dist23(Best, Black) ? White : Black;
		Ink = FLinearColor(Best.X, Best.Y, Best.Z, 1.f); Edge = FLinearColor(E.X, E.Y, E.Z, Bs < 0.30f ? 1.f : 0.f);
	}
}

void PFNum23::Bind(FPFSpriteSet& S, const FString& Role, const FString& Nation, const FString& Kind)
{
	const FNum23* D = Num23Of(Role);
	if (!D) return;
	S.NumMap = D->Map;
	for (auto& KV : S.Frames)
	{
		FPFFrame& F = KV.Value;
		if (!F.bRect) continue;
		const int32* At = D->At.Find((uint32(FMath::RoundToInt(F.UV0.X * S.AtlasPx.X)) << 16) | uint32(FMath::RoundToInt(F.UV0.Y * S.AtlasPx.Y)));
		if (!At || !D->Rects[*At].bNum) continue;
		const FNum23::FRect& R = D->Rects[*At]; F.Num[0] = R.X; F.Num[1] = R.Y; F.Num[2] = R.W; F.Num[3] = R.H; F.Num[4] = R.Ox; F.Num[5] = R.Oy;
	}
	// his kit's number colour, as the kit is now (edited or not)
	const bool bAway = Kind == TEXT("away"); TArray<FVector3f> Back, Shorts, WantB, WantS; TArray<uint8> Strip;
	const FPFClub* Nw = PFWorld::FindNation(Nation);
	if (PFEdit::KitEdited(Nation, bAway) && Nw)
	{
		const FPFKit& K = bAway ? Nw->Kits.Away : Nw->Kits.Home; auto V = [](const FLinearColor& C) { return FVector3f(FMath::Clamp(C.R, 0.f, 1.f), FMath::Clamp(C.G, 0.f, 1.f), FMath::Clamp(C.B, 0.f, 1.f)); };
		Back = { V(K.Shirt) }; Shorts = { V(K.Shorts) }; WantB = { V(K.Trim) }; WantS = { V(K.Trim), V(K.Shirt) };
	}
	else if (PFKitParts::LoadStrip(Nation, Kind, Strip))
	{
		auto P = [&Strip](int32 X, int32 Y) { const uint8* C = &Strip[(Y * 64 + X) * 4]; return FVector3f(C[2], C[1], C[0]) / 255.f; };
		for (int32 y = 8; y <= 24; ++y) for (int32 x = -6; x <= 6; ++x) Back.Add(P((x + 64) % 64, y));      // U 0 is the middle of the back
		for (int32 y = 16; y <= 25; ++y) for (int32 x = 27; x <= 37; ++x) Back.Add(P(x, y));                // and 128 of the chest
		for (int32 y = 42; y <= 46; ++y) for (int32 x = 0; x < 64; ++x) Shorts.Add(P(x, y));
		WantB = { P(0, 56) };
		TArray<FVector3f> B = Back; B.Sort([](const FVector3f& A, const FVector3f& C) { return Lum23(A) < Lum23(C); });
		WantS = { P(0, 56), B[B.Num() / 2] };
		if (Strip[(56 * 64 + 1) * 4 + 2] == 255 && Strip[(56 * 64 + 1) * 4 + 1] == 0 && Strip[(56 * 64 + 1) * 4] == 255) WantS.Insert(P(2, 56), 0);   // the sheet says the shorts' own number colour (away23_designs.py)
	}
	else { Back = { FVector3f(0.1f, 0.2f, 0.8f) }; Shorts = { FVector3f(0.9f, 0.9f, 0.9f) }; }
	Ink23(Back, WantB, S.NumInk[0], S.NumInk[1]); Ink23(Shorts, WantS, S.NumInk[2], S.NumInk[3]);
	UE_LOG(LogPF, Log, TEXT("PF number23: %s %s shirt %s edge %.0f, shorts %s edge %.0f"), *Nation, *Kind, *S.NumInk[0].ToFColor(false).ToHex(), S.NumInk[1].A, *S.NumInk[2].ToFColor(false).ToHex(), S.NumInk[3].A);
}

// one for each kit: the tile's own colour says the number (Say), so all the numbers of a kit can go out in one batch
UMaterialInstanceDynamic* PFNum23::Make(const FPFSpriteSet& S)
{
	if (!S.NumMap) return nullptr;
	static UMaterialInterface* Mat = nullptr; static UTexture2D* Digits = nullptr; static bool bTried = false;
	if (!bTried)
	{
		bTried = true; TArray<uint8> Px; int32 W = 0, H = 0;
		Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/PF/M_PFNumber23.M_PFNumber23"));
		if (PF::LoadPngRaw(TEXT("GameData/Sprites/W98A/numbers23.png"), Px, W, H)) Digits = PF::MakeTexture(Px, W, H, false, true, true);
		if (Mat) Mat->AddToRoot(); if (Digits) Digits->AddToRoot();
		if (!Mat || !Digits) UE_LOG(LogPF, Warning, TEXT("PF number23: no /Game/PF/M_PFNumber23 (Tools/ue/make_number_material.py) or no numbers23.png: the shirts stay blank"));
	}
	if (!Mat || !Digits) return nullptr;
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Mat, GetTransientPackage());
	D->SetTextureParameterValue(TEXT("Map"), S.NumMap); D->SetTextureParameterValue(TEXT("Digits"), Digits);
	D->SetVectorParameterValue(TEXT("Ink"), S.NumInk[0]); D->SetVectorParameterValue(TEXT("Edge"), S.NumInk[1]);
	D->SetVectorParameterValue(TEXT("Ink2"), S.NumInk[2]); D->SetVectorParameterValue(TEXT("Edge2"), S.NumInk[3]);
	return D;
}

FLinearColor PFNum23::Say(int32 Number) { return FLinearColor::FromSRGBColor(FColor(uint8(FMath::Clamp(Number, 0, 99)), 0, 0, 255)); }   // (the canvas turns it back into these bytes)

bool PFNum23::Tile(const FPFSpriteSet& S, const FPFFrame& F, bool bMirrored, FVector2D& At, FVector2D& Size, FVector2D& UV0, FVector2D& UV1)
{
	if (!S.NumMap || F.Num[0] < 0) return false;
	const float W = S.NumMap->GetSizeX(), H = S.NumMap->GetSizeY();
	At = FVector2D(bMirrored ? F.Px.X - F.Num[4] - F.Num[2] : F.Num[4], F.Num[5]); Size = FVector2D(F.Num[2], F.Num[3]);
	UV0 = FVector2D(F.Num[0] / W, F.Num[1] / H); UV1 = FVector2D((F.Num[0] + F.Num[2]) / W, (F.Num[1] + F.Num[3]) / H);
	if (bMirrored) Swap(UV0.X, UV1.X);
	return true;
}
