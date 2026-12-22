// Proper Football - core helpers: logging, run-time PNG/JSON loading, the stadium projection.
#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

class UTexture2D;
DECLARE_LOG_CATEGORY_EXTERN(LogPF, Log, All);

namespace PF
{
	// Absolute path of a project-relative data file (works in editor and packaged builds: files are staged NonUFS).
	FString DataPath(const FString& Rel);
	TSharedPtr<FJsonObject> LoadJson(const FString& Rel);
	// v0.17 ship state (coordinator, 2026-12-06): the v0.17 work is on with no switch: ui2, kits2, looks, heads, gkhold (ac),
	// gkdive2, fans2, gkmoves. Each keeps its old way for tests and A/B: -pfno<name> (-pfnoui2, -pfnokits2, -pfnolooks,
	// -pfnoheads, -pfnogkhold, -pfnogkdive2, -pfnofans2, -pfnogkmoves), or -pfv016 for all of them at once. The old -pf<name>
	// switches are still read (they change nothing now; -pfgkhold=<v> still picks the candidates).
	bool Ship(const TCHAR* Name);
	// v0.27: new art waits for the owner's yes (the approval board): off, -pf<name> shows it (-pfboard: all of it). Approved: add its
	// name to the list in PFCore.cpp and it is a Ship switch from then on
	bool Board(const TCHAR* Name);
	// v0.26 (PFTeam26.cpp): a save kept safe: written beside, the good one before it kept as .bak. LoadSafe: 1 read, 0 nothing
	// that can be used (what was there is kept as .bad), -1 there and unreadable (do not save over it). Head must be in it.
	bool SaveSafe(const FString& File, const FString& Text);
	int32 LoadSafe(const FString& File, FString& Out, const TCHAR* Head, const TCHAR* Tail);
	int32 SafeTest();
	bool LoadText(const FString& Rel, FString& Out);
	// Decodes a PNG into a transient, nearest-filtered, unmipped texture. bSRGB=false keeps raw 8-bit codes (kit key colours).
	UTexture2D* LoadTexture(const FString& Rel, bool bSRGB = true, bool bSmooth = false, bool bMips = false);   // bSmooth: bilinear (HD art), else nearest (pixel art); bMips (v0.12): a mip chain, for art drawn much smaller than it is
	// v0.10.3: the decoded BGRA pixels of a PNG (sprite foot rows, the referee's change kit), and a texture made from them
	bool ImageSize(const FString& Rel, int32& OutW, int32& OutH);   // v0.13: from the header alone
	bool LoadPngRaw(const FString& Rel, TArray<uint8>& OutBGRA, int32& OutW, int32& OutH);
	UTexture2D* MakeTexture(const TArray<uint8>& BGRA, int32 W, int32 H, bool bSRGB = true, bool bSmooth = false, bool bMips = false);

	// Deterministic small RNG so matches can be simulated and replayed.
	struct FRng
	{
		uint64 S = 0x9E3779B97F4A7C15ull;
		explicit FRng(uint64 Seed = 1) : S(Seed * 0x9E3779B97F4A7C15ull + 1) {}
		uint32 Next() { S ^= S << 13; S ^= S >> 7; S ^= S << 17; return uint32(S >> 11); }
		float Unit() { return (Next() & 0xFFFFFF) / float(0x1000000); }
		float Range(float A, float B) { return A + (B - A) * Unit(); }
		int32 Int(int32 N) { return N <= 0 ? 0 : int32(Next() % uint32(N)); }
		float Gauss() { float U = FMath::Max(Unit(), 1e-6f), V = Unit(); return FMath::Sqrt(-2.f * FMath::Loge(U)) * FMath::Cos(2.f * PI * V); }
	};
}

// The owner's stadium atlases share one affine projection: world metres (x along the pitch, y across, z up) -> 4K atlas pixels.
struct FPFProjection
{
	FVector2D Origin = FVector2D(1920, 1080);
	FVector2D Ax = FVector2D(21.889, -1.9595);   // atlas delta per +1 m world x
	FVector2D Ay = FVector2D(-10.298, -8.840);   // per +1 m world y
	FVector2D Az = FVector2D(2.136, -22.533);    // per +1 m height
	FVector2D AtlasSize = FVector2D(3840, 2160);
	FVector2D KickoffView = FVector2D(716.8, 403.2);

	bool Load();
	FVector2D ToAtlas(const FVector& W) const { return Origin + Ax * W.X + Ay * W.Y + Az * W.Z; }
	FVector2D GroundToAtlas(const FVector2D& W) const { return Origin + Ax * W.X + Ay * W.Y; }
	// atlas pixel on the ground plane -> world metres
	FVector2D AtlasToGround(const FVector2D& A) const;
	// a world ground direction -> screen direction (atlas space, y down)
	FVector2D DirToScreen(const FVector2D& D) const { return Ax * D.X + Ay * D.Y; }
	FVector2D ScreenDirToWorld(const FVector2D& S) const;
};
