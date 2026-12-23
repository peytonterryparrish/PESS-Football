// v0.27 menu27 (-pfnomenu27), the title and the main menu (owner: "The main menu in the home screen can be improved. I think we should do some better
// cinematics or better, background just to make it feel a little bit more alive on the main menu, right? The start menu").
//   the tour   one still picture with its clouds and lamps moving became a slow journey through nine of the game's 1998 pictures: the globe, Paris,
//              the square, Marseille at dusk, down the tunnel and out into the ground. The camera travels over each (whole picture pixels, one
//              step nearer than before, so there is something to travel over) and one gives way to the next through a short dip into the
//              dark blue. The films of the game (films22) come between them as before
//   the air    ticker tape coming down
//   the start  the banner comes down and the ribbon in from the side as the title opens
// The menu's own option MENU MOVEMENT turns all of it off (the still picture, as before). Every picture was in the game already.
#include "PFNation.h"
#include "PFFlow.h"
#include "PFCore.h"
#include "PFFrame25.h"
#include "Engine/Canvas.h"
#include "Misc/CommandLine.h"
#include "Engine/Texture2D.h"

namespace
{
	bool Menu27() { static const bool b = PF::Ship(TEXT("menu27")); return b; }
	// a picture and the way over it: where the middle of the view is at its start and end, in parts of what there is to spare (0 left / top, 1 right / foot)
	struct FStop27 { const TCHAR* Bg; float X0, Y0, X1, Y1; };
	const FStop27 Tour[] = {
		{ TEXT("28_france_globe"), 0.35f, 0.9f, 1.0f, 0.35f }, { TEXT("08_tricolor_boulevard"), 0.0f, 0.75f, 1.0f, 0.55f }, { TEXT("12_bunting_square"), 1.0f, 0.2f, 0.1f, 0.6f },
		{ TEXT("26_tricolor_grandstand"), 0.3f, 0.2f, 1.0f, 1.0f }, { TEXT("03_marseille_twilight"), 0.95f, 0.1f, 0.15f, 0.75f }, { TEXT("29_training_ground"), 0.1f, 0.0f, 0.8f, 0.8f },
		{ TEXT("05_tunnel_glow"), 0.2f, 0.4f, 0.8f, 0.6f }, { TEXT("01_opening_day"), 0.0f, 0.9f, 1.0f, 0.3f }, { TEXT("02_floodlight_night"), 0.1f, 0.9f, 1.0f, 0.15f } };
	constexpr float Stop27 = 13.f, Dip27 = 0.55f;   // seconds a picture, seconds into the dark and out of it
	float H27(int32 i) { return FMath::Frac(FMath::Sin(i * 78.233f + 1.7f) * 43758.5453f); }
}

float UPFFlow::MenuIn27(int32 i) const
{
	static const bool bShots = FParse::Param(FCommandLine::Get(), TEXT("pfmenushots")); if (!Menu27() || !MenuLife || bShots) return 1.f;   // (the test pictures are taken in the first moment)
	const float T = FMath::Clamp((ScreenT - 0.12f * i) / 0.55f, 0.f, 1.f), L = 1.f - T; return 1.f - L * L * L;
}

void UPFFlow::MenuBack27(UCanvas* C, bool bTitle, float Scrim)
{
	if (PhotoTour29(C, bTitle, Scrim)) return;   // v0.29
	const TCHAR* Still = bTitle ? TEXT("ui2/28_france_globe") : TEXT("ui2/01_opening_day");
	if (!Menu27() || !MenuLife || !UI2()) { CBg(C, U2(bTitle ? TEXT("2005") : TEXT("2068"), Still), Scrim); return; }
	BeginLayout(C);
	// the clock of the tour runs on between the two screens; a test asks for a stop of its own with -pfmenustop=
	static const int32 Fix = []() { int32 V = -1; FParse::Value(FCommandLine::Get(), TEXT("pfmenustop="), V); return V; }();
	const int32 N = UE_ARRAY_COUNT(Tour); const float T = Time / Stop27; const int32 I = Fix >= 0 ? Fix % N : int32(T) % N; const float Way = FMath::Frac(T), S = Way * Stop27;
	const FStop27& Q = Tour[I];
	Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x050A1E));
	if (UTexture2D* Tx = GetTex(FString::Printf(TEXT("GameData/UI/c98/ui2/bg/%s.png#n"), Q.Bg)))
	{
		// whole picture pixels: the scale that fills the screen, and one more
		const float K = FMath::CeilToFloat(FMath::Max(C->ClipX / Tx->GetSizeX(), C->ClipY / Tx->GetSizeY()) - 0.01f) + 1.f, W = Tx->GetSizeX() * K, H = Tx->GetSizeY() * K;
		const float E = FMath::Lerp(Way, FMath::SmoothStep(0.f, 1.f, Way), 0.6f);
		const float X = -FMath::RoundToFloat((W - C->ClipX) * FMath::Lerp(Q.X0, Q.X1, E)), Y = -FMath::RoundToFloat((H - C->ClipY) * FMath::Lerp(Q.Y0, Q.Y1, E));
		TexUV(C, Tx, X, Y, W, H, 0, 0, Tx->GetSizeX(), Tx->GetSizeY(), FLinearColor::White); LifeDraw(C, Q.Bg, X, Y, K);
	}
	// the next picture and what moves in it: read and unpacked beside the game half a stop before, made into pictures one a frame at the end of this one
	static int32 Asked = -1; static double AskedAt = 0.; static TArray<FString> Next;
	if (Way > 0.5f && Asked != I)
	{
		Asked = I; AskedAt = FPlatformTime::Seconds(); TArray<FString> L; const TCHAR* Nx = Tour[(I + 1) % N].Bg; L.Add(FString::Printf(TEXT("GameData/UI/c98/ui2/bg/%s.png"), Nx)); LifeFiles(Nx, L);
		Next.Reset(); for (const FString& F : L) if (!HasTex(F + TEXT("#n"))) Next.Add(F);
		PFFrame25::Preload(Next, false);
	}
	if (Way > 0.8f && Next.Num() && Asked == I && FPlatformTime::Seconds() - AskedAt > 0.4) GetTex(Next.Pop() + TEXT("#n"));
	const float Dk = Fix >= 0 ? 0.f : FMath::Clamp(1.f - FMath::Min(S, Stop27 - S) / Dip27, 0.f, 1.f);
	// under the words the picture is held back a little
	if (Scrim + Dk > 0.f) Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x050A1E, 1.f - (1.f - Scrim) * (1.f - Dk)));
}

void UPFFlow::MenuAir27(UCanvas* C, bool bTitle)
{
	if (!Menu27() || !MenuLife || !UI2()) return;
	static const uint32 Col[4] = { 0xF4F1E6, 0x2F5BE0, 0xE8283C, 0xF6B91C };
	const float Px = FMath::Max(2.f, FMath::RoundToFloat(3.f * MU)); const int32 N = bTitle ? 110 : 56;
	for (int32 i = 0; i < N; ++i)
	{
		// each scrap its own pace, sway and turn; near ones larger and quicker
		const float Near = H27(i), Sp = 0.045f + 0.075f * Near, Y = FMath::Frac(H27(i + 200) + Time * Sp) * 1.08f - 0.04f, X = FMath::Frac(H27(i + 400) + Time * 0.006f * (0.5f + Near) + 0.018f * FMath::Sin(Time * (0.7f + Near) + i));
		const float Tn = FMath::Sin(Time * (2.2f + 3.f * H27(i + 600)) + i * 1.3f), Sz = Px * (1.f + (Near > 0.35f) + (Near > 0.75f));
		FLinearColor Cl = PFHex(Col[i % 4], (bTitle ? 0.85f : 0.5f) * (0.55f + 0.45f * Near)); if (Tn < 0.f) { Cl.R *= 0.62f; Cl.G *= 0.62f; Cl.B *= 0.68f; }   // its other side is in the shade
		Box(C, FMath::RoundToFloat(X * C->ClipX), FMath::RoundToFloat(Y * C->ClipY), FMath::Max(Px, FMath::RoundToFloat(Sz * 2.f * FMath::Abs(Tn))), Sz, Cl);
	}
}
