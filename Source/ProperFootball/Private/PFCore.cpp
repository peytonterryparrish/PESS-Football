#include "PFCore.h"
#include "Async/ParallelFor.h"
#include "PFFrame25.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Engine/Texture2D.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogPF);

namespace PF
{
	// v0.11: an absolute path (a user's Mods file) is used as it is
	FString DataPath(const FString& Rel)
	{
		// v0.23, test only: -pfw98a=<folder> has sheets still being made; a file of GameData/Sprites/W98A that is in it is read from there
		if (FCommandLine::IsInitialized())
		{
			static const FString Alt = [] { FString V; FParse::Value(FCommandLine::Get(), TEXT("pfw98a="), V); return V; }();
			if (!Alt.IsEmpty() && Rel.StartsWith(TEXT("GameData/Sprites/W98A/"))) { const FString F = Alt / FPaths::GetCleanFilename(Rel); if (FPaths::FileExists(F)) return F; }
		}
		// v0.31 eyes31: the portraits with eyes (Tools/wc98/ui/portraits_eyes31.py); the old files stay for -pfnoeyes31
		if (Rel.StartsWith(TEXT("GameData/Portraits/")) && FCommandLine::IsInitialized())
		{
			static const bool bEyes = Ship(TEXT("eyes31")); if (bEyes) { const FString F = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / (TEXT("GameData/Portraits31/") + Rel.Mid(19))); if (FPaths::FileExists(F)) return F; }
		}
		return FPaths::IsRelative(Rel) ? FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / Rel) : Rel;
	}

	bool Ship(const TCHAR* Name)
	{
		const TCHAR* Cmd = FCommandLine::Get();
		return FParse::Param(Cmd, *FString::Printf(TEXT("pf%s"), Name)) || (!FParse::Param(Cmd, *FString::Printf(TEXT("pfno%s"), Name)) && !FParse::Param(Cmd, TEXT("pfv016")));
	}

	bool Board(const TCHAR* Name)
	{
		static const TCHAR* Approved[] = { TEXT("looks27"), TEXT("celeb27"), TEXT("looks28") };   // the owner said yes on 22 Dec 2026
		for (const TCHAR* A : Approved) if (FCString::Stricmp(A, Name) == 0) return Ship(Name);
		const TCHAR* Cmd = FCommandLine::Get();
		return !FParse::Param(Cmd, *FString::Printf(TEXT("pfno%s"), Name)) && (FParse::Param(Cmd, *FString::Printf(TEXT("pf%s"), Name)) || FParse::Param(Cmd, TEXT("pfboard")));
	}

	bool LoadText(const FString& Rel, FString& Out)
	{
		const PFFrame25::FLoad Note(TEXT("text"), Rel);
		if (FFileHelper::LoadFileToString(Out, *DataPath(Rel))) return true;
		UE_LOG(LogPF, Warning, TEXT("PF missing text %s"), *Rel);
		return false;
	}

	TSharedPtr<FJsonObject> LoadJson(const FString& Rel)
	{
		FString S;
		if (!LoadText(Rel, S)) return nullptr;
		TSharedPtr<FJsonObject> Obj;
		TSharedRef<TJsonReader<>> R = TJsonReaderFactory<>::Create(S);
		if (!FJsonSerializer::Deserialize(R, Obj) || !Obj.IsValid())
		{
			// top-level arrays are wrapped so callers always get an object
			TArray<TSharedPtr<FJsonValue>> Arr;
			TSharedRef<TJsonReader<>> R2 = TJsonReaderFactory<>::Create(S);
			if (FJsonSerializer::Deserialize(R2, Arr))
			{
				Obj = MakeShared<FJsonObject>();
				Obj->SetArrayField(TEXT("items"), Arr);
				return Obj;
			}
			UE_LOG(LogPF, Warning, TEXT("PF bad json %s"), *Rel);
			return nullptr;
		}
		return Obj;
	}

	// v0.13: PNG or JPEG, told apart by the first bytes
	static TSharedPtr<IImageWrapper> Wrap(const TArray<uint8>& B)
	{
		if (B.Num() < 64) return nullptr;
		IImageWrapperModule& IWM = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		const bool bPng = B[0] == 0x89 && B[1] == 'P' && B[2] == 'N', bJpg = B[0] == 0xFF && B[1] == 0xD8;
		if (!bPng && !bJpg) return nullptr;
		TSharedPtr<IImageWrapper> W = IWM.CreateImageWrapper(bPng ? EImageFormat::PNG : EImageFormat::JPEG);
		return W.IsValid() && W->SetCompressed(B.GetData(), B.Num()) ? W : nullptr;
	}
	bool ImageSize(const FString& Rel, int32& Wd, int32& Ht)
	{
		TArray<uint8> Bytes; if (!FFileHelper::LoadFileToArray(Bytes, *DataPath(Rel), FILEREAD_Silent)) return false;
		TSharedPtr<IImageWrapper> W = Wrap(Bytes); if (!W.IsValid()) return false;
		Wd = W->GetWidth(); Ht = W->GetHeight(); return true;
	}

	bool LoadPngRaw(const FString& Rel, TArray<uint8>& Raw, int32& Wd, int32& Ht)
	{
		if (PFFrame25::TakeRaw(Rel, Raw, Wd, Ht)) return true;   // v0.25.1 preload25: read and unpacked beside the game already
		const PFFrame25::FLoad Note(TEXT("png"), Rel);
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *DataPath(Rel)))
		{
			UE_LOG(LogPF, Warning, TEXT("PF missing png %s"), *Rel);
			return false;
		}
		TSharedPtr<IImageWrapper> W = Wrap(Bytes);
		if (!W.IsValid() || W->GetWidth() <= 0 || W->GetHeight() <= 0 || W->GetWidth() > 16384 || W->GetHeight() > 16384 || !W->GetRaw(ERGBFormat::BGRA, 8, Raw)) return false;
		Wd = W->GetWidth(); Ht = W->GetHeight();
		return true;
	}

	UTexture2D* MakeTexture(const TArray<uint8>& Raw, int32 Wd, int32 Ht, bool bSRGB, bool bSmooth, bool bMips)
	{
		if (Raw.Num() < Wd * Ht * 4) return nullptr;
		const PFFrame25::FLoad Note(TEXT("texture"), FString::Printf(TEXT("%dx%d"), Wd, Ht));
		UTexture2D* T = UTexture2D::CreateTransient(Wd, Ht, PF_B8G8R8A8);
		if (!T) return nullptr;
		T->Filter = bSmooth ? TF_Bilinear : TF_Nearest;
		T->SRGB = bSRGB;
		T->NeverStream = true;
		T->LODGroup = bSmooth ? TEXTUREGROUP_UI : TEXTUREGROUP_Pixels2D;
		T->AddressX = TA_Clamp; T->AddressY = TA_Clamp;
		void* Dst = T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Dst, Raw.GetData(), Wd * Ht * 4);
		T->GetPlatformData()->Mips[0].BulkData.Unlock();
		if (bMips)
		{
			// v0.12: box-filtered mips, colours weighted by alpha so transparent texels don't darken the edges
			T->Filter = TF_Trilinear;
			TArray<uint8> Src = Raw; int32 W = Wd, H = Ht;
			while (W > 1 && H > 1 && T->GetPlatformData()->Mips.Num() < 7)
			{
				const int32 W2 = W / 2, H2 = H / 2;
				TArray<uint8> Out; Out.SetNumUninitialized(W2 * H2 * 4);
				for (int32 y = 0; y < H2; ++y)
					for (int32 x = 0; x < W2; ++x)
					{
						int32 Sum[3] = { 0, 0, 0 }, A = 0;
						for (int32 k = 0; k < 4; ++k)
						{
							const uint8* Q = &Src[((y * 2 + (k >> 1)) * W + x * 2 + (k & 1)) * 4];
							const int32 Al = Q[3]; A += Al;
							for (int32 c = 0; c < 3; ++c) Sum[c] += Q[c] * Al;
						}
						uint8* D = &Out[(y * W2 + x) * 4];
						for (int32 c = 0; c < 3; ++c) D[c] = A > 0 ? uint8(Sum[c] / A) : Src[((y * 2) * W + x * 2) * 4 + c];
						D[3] = uint8(A / 4);
					}
				FTexture2DMipMap* M = new FTexture2DMipMap(W2, H2, 1);
				T->GetPlatformData()->Mips.Add(M);
				void* Md = (M->BulkData.Lock(LOCK_READ_WRITE), M->BulkData.Realloc(int64(W2) * H2 * 4));
				// v0.29 sharp29: a halved picture is a little soft; each small size is sharpened against its four neighbours (its colours only, by
				// how solid they are; the next size is still made from the unsharpened one)
				static const bool bSharp = PF::Ship(TEXT("sharp29"));
				if (bSharp && T->GetPlatformData()->Mips.Num() >= 3 && T->GetPlatformData()->Mips.Num() <= 5)   // (from the quarter size down: the sizes the whole-pitch cameras use; the ordinary cameras keep theirs)
				{
					uint8* Dm = static_cast<uint8*>(Md); const uint8* O0 = Out.GetData();
					ParallelFor(TEXT("PFSharp"), H2, 64, [&](int32 y)
					{
						for (int32 x = 0; x < W2; ++x)
						{
							const uint8* Q = O0 + (y * W2 + x) * 4; uint8* D = Dm + (y * W2 + x) * 4; D[0] = Q[0]; D[1] = Q[1]; D[2] = Q[2]; D[3] = Q[3];
							if (Q[3] < 24) continue;
							int32 S3[3] = { 0, 0, 0 }, Aw = 0;
							auto Nb = [&](int32 X, int32 Y) { if (X < 0 || Y < 0 || X >= W2 || Y >= H2) return; const uint8* E = O0 + (Y * W2 + X) * 4; Aw += E[3]; for (int32 c = 0; c < 3; ++c) S3[c] += E[c] * E[3]; };
							Nb(x - 1, y); Nb(x + 1, y); Nb(x, y - 1); Nb(x, y + 1); if (Aw < 64) continue;
							for (int32 c = 0; c < 3; ++c) { const float Df = float(Q[c]) - float(S3[c]) / Aw; D[c] = uint8(FMath::Clamp(FMath::RoundToInt(Q[c] + 0.7f * FMath::Clamp(Df, -60.f, 60.f)), 0, 255)); }
						}
					});
				}
				else FMemory::Memcpy(Md, Out.GetData(), W2 * H2 * 4);
				M->BulkData.Unlock();
				Src = MoveTemp(Out); W = W2; H = H2;
			}
		}
		T->UpdateResource();
		return T;
	}

	UTexture2D* LoadTexture(const FString& Rel, bool bSRGB, bool bSmooth, bool bMips)
	{
		TArray<uint8> Raw; int32 Wd = 0, Ht = 0;
		if (!LoadPngRaw(Rel, Raw, Wd, Ht)) return nullptr;
		return MakeTexture(Raw, Wd, Ht, bSRGB, bSmooth, bMips);
	}
}

static FVector2D JsonVec2(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, FVector2D Def)
{
	const TArray<TSharedPtr<FJsonValue>>* A;
	if (O.IsValid() && O->TryGetArrayField(Key, A) && A->Num() >= 2) return FVector2D((*A)[0]->AsNumber(), (*A)[1]->AsNumber());
	return Def;
}

bool FPFProjection::Load()
{
	TSharedPtr<FJsonObject> P = PF::LoadJson(TEXT("ArtSource/Packs/R08_Final_93_Club_Stadiums_4K/Projection.json"));
	if (!P.IsValid()) return false;
	Origin = JsonVec2(P, TEXT("origin_4k_px"), Origin);
	AtlasSize = JsonVec2(P, TEXT("atlas_4k_size_px"), AtlasSize);
	const TArray<TSharedPtr<FJsonValue>>* M;
	if (P->TryGetArrayField(TEXT("world_xyz_to_4k"), M) && M->Num() == 2)
	{
		const TArray<TSharedPtr<FJsonValue>>& R0 = (*M)[0]->AsArray();
		const TArray<TSharedPtr<FJsonValue>>& R1 = (*M)[1]->AsArray();
		Ax = FVector2D(R0[0]->AsNumber(), R1[0]->AsNumber());
		Ay = FVector2D(R0[1]->AsNumber(), R1[1]->AsNumber());
		Az = FVector2D(R0[2]->AsNumber(), R1[2]->AsNumber());
	}
	const TArray<TSharedPtr<FJsonValue>>* K;
	if (P->TryGetArrayField(TEXT("kickoff_reference_16x9_crop_xywh_4k_px"), K) && K->Num() == 4)
		KickoffView = FVector2D((*K)[2]->AsNumber(), (*K)[3]->AsNumber());
	UE_LOG(LogPF, Log, TEXT("PF projection Ax=%s Ay=%s Az=%s"), *Ax.ToString(), *Ay.ToString(), *Az.ToString());
	return true;
}

FVector2D FPFProjection::AtlasToGround(const FVector2D& A) const
{
	const FVector2D D = A - Origin;
	const double Det = Ax.X * Ay.Y - Ay.X * Ax.Y;
	return FVector2D((D.X * Ay.Y - Ay.X * D.Y) / Det, (Ax.X * D.Y - D.X * Ax.Y) / Det);
}

FVector2D FPFProjection::ScreenDirToWorld(const FVector2D& S) const
{
	const double Det = Ax.X * Ay.Y - Ay.X * Ax.Y;
	return FVector2D((S.X * Ay.Y - Ay.X * S.Y) / Det, (Ax.X * S.Y - S.X * Ax.Y) / Det);
}
