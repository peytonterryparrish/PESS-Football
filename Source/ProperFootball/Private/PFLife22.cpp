// v0.21.4: a little life behind the menus.
//   life22   (-pfnolife22)   the owner's 1998 pictures move: clouds sway, the crowd stirs, flags and bunting in the wind, lamps and beams
//                            breathe, the sea and the cameras glint, the men on the tactics floor pass the ball. Every piece is cut out of the
//                            pictures themselves (Tools/wc98/bg_life.py -> GameData/UI/c98/ui2/life) and laid on in whole picture pixels
//   films22  (-pfnofilms22)  the title and the main menu show short films of the game between spells of their picture, under a dark blue wash
//                            so the words stay easy to read (Tools/wc98/menu_films.py -> GameData/UI/c98/film/*.film: JPEG frames in a row)
#include "PFFlow.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/PlatformApplicationMisc.h"
#include "PFNation.h"
#include "PFCore.h"
#include "PFMatch.h"
#include "PFGame.h"
#include "Async/Async.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "UnrealClient.h"
#include "TextureResource.h"

namespace
{
	struct FLAnim { FString File; int32 X = 0, Y = 0, W = 0, H = 0, N = 1; float Fps = 6.f; };
	struct FLGlow { FString File; int32 X = 0, Y = 0, W = 0, H = 0; float Lo = 0.f, Hi = 0.5f, Period = 5.f, Flick = 0.f; };
	struct FLSpark { TArray<FIntPoint> At; FLinearColor Col = FLinearColor::White; float Every = 1.f; int32 Size = 1; };
	struct FLScene { FString Sky, Fg, Moves; int32 SkyH = 0, M = 0; float Period = 70.f; bool bBirds = false; TArray<FLAnim> Anims; TArray<FLGlow> Glows; TArray<FLSpark> Sparks; };
	const TMap<FString, FLScene>& Scenes()
	{
		static TMap<FString, FLScene> S; static bool bRead = false; if (bRead) return S; bRead = true;
		const TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/UI/c98/ui2/life/life.json")); const TSharedPtr<FJsonObject>* A = nullptr;
		if (!J.IsValid() || !J->TryGetObjectField(TEXT("scenes"), A)) return S;
		auto Num = [](const TSharedPtr<FJsonObject>& O, const TCHAR* K, double D) { double V = D; O->TryGetNumberField(K, V); return V; };
		auto Each = [](const TSharedPtr<FJsonObject>& O, const TCHAR* K, TFunctionRef<void(const TSharedPtr<FJsonObject>&)> F) { const TArray<TSharedPtr<FJsonValue>>* L = nullptr; if (O->TryGetArrayField(K, L)) for (const TSharedPtr<FJsonValue>& V : *L) F(V->AsObject()); };
		for (const auto& KV : (*A)->Values)
		{
			const TSharedPtr<FJsonObject> O = KV.Value->AsObject(); FLScene& T = S.Add(FString(*KV.Key)); const TSharedPtr<FJsonObject>* K = nullptr;
			if (O->TryGetObjectField(TEXT("sky"), K)) { T.Sky = (*K)->GetStringField(TEXT("sky")); T.Fg = (*K)->GetStringField(TEXT("fg")); T.SkyH = int32(Num(*K, TEXT("h"), 0)); T.M = int32(Num(*K, TEXT("m"), 0)); T.Period = float(Num(*K, TEXT("period"), 70)); }
			O->TryGetStringField(TEXT("moves"), T.Moves); O->TryGetBoolField(TEXT("birds"), T.bBirds);
			Each(O, TEXT("anims"), [&](const TSharedPtr<FJsonObject>& Q) { FLAnim& N = T.Anims.AddDefaulted_GetRef(); N.File = Q->GetStringField(TEXT("file")); N.X = int32(Num(Q, TEXT("x"), 0)); N.Y = int32(Num(Q, TEXT("y"), 0)); N.W = int32(Num(Q, TEXT("w"), 1)); N.H = int32(Num(Q, TEXT("h"), 1)); N.N = FMath::Max(1, int32(Num(Q, TEXT("n"), 1))); N.Fps = float(Num(Q, TEXT("fps"), 6)); });
			Each(O, TEXT("glows"), [&](const TSharedPtr<FJsonObject>& Q) { FLGlow& N = T.Glows.AddDefaulted_GetRef(); N.File = Q->GetStringField(TEXT("file")); N.X = int32(Num(Q, TEXT("x"), 0)); N.Y = int32(Num(Q, TEXT("y"), 0)); N.W = int32(Num(Q, TEXT("w"), 1)); N.H = int32(Num(Q, TEXT("h"), 1)); N.Lo = float(Num(Q, TEXT("lo"), 0)); N.Hi = float(Num(Q, TEXT("hi"), 0.5)); N.Period = float(Num(Q, TEXT("period"), 5)); N.Flick = float(Num(Q, TEXT("flicker"), 0)); });
			Each(O, TEXT("sparks"), [&](const TSharedPtr<FJsonObject>& Q)
			{
				FLSpark& N = T.Sparks.AddDefaulted_GetRef(); N.Every = float(Num(Q, TEXT("every"), 1)); N.Size = int32(Num(Q, TEXT("size"), 1));
				const TArray<TSharedPtr<FJsonValue>>& Cl = Q->GetArrayField(TEXT("col")); if (Cl.Num() > 2) N.Col = FLinearColor(FColor(uint8(Cl[0]->AsNumber()), uint8(Cl[1]->AsNumber()), uint8(Cl[2]->AsNumber())));
				for (const TSharedPtr<FJsonValue>& V : Q->GetArrayField(TEXT("pts"))) { const TArray<TSharedPtr<FJsonValue>>& P = V->AsArray(); N.At.Add(FIntPoint(int32(P[0]->AsNumber()), int32(P[1]->AsNumber()))); }
			});
		}
		return S;
	}
	float Hash(int32 i) { return FMath::Frac(FMath::Sin(i * 12.9898f + 4.1f) * 43758.5453f); }

	// ---- films
	struct FFilm { TArray<uint8> Bytes; TArray<FIntPoint> At; int32 W = 0, H = 0; float Fps = 15.f; };
	typedef TSharedPtr<FFilm, ESPMode::ThreadSafe> FFilmRef;
	FFilmRef ReadFilm(const FString& Path)
	{
		FFilmRef F = MakeShared<FFilm, ESPMode::ThreadSafe>(); if (!FFileHelper::LoadFileToArray(F->Bytes, *Path, FILEREAD_Silent) || F->Bytes.Num() < 32) return nullptr;
		const int32* I = reinterpret_cast<const int32*>(F->Bytes.GetData()); if (I[0] != 0x31464650) return nullptr;   // "PFF1", frames, width, height, frames a second x 100, then offset and size of each
		const int32 N = I[1]; F->W = I[2]; F->H = I[3]; F->Fps = I[4] / 100.f; if (N < 1 || N > 2000 || F->Bytes.Num() < 20 + N * 8) return nullptr;
		for (int32 k = 0; k < N; ++k) { const FIntPoint P(I[5 + k * 2], I[6 + k * 2]); if (P.X < 0 || P.Y < 1 || P.X > F->Bytes.Num() - P.Y) return nullptr; F->At.Add(P); }
		return F;
	}
	struct FReel
	{
		TArray<FString> Names; bool bRead = false; int32 Cur = -1, Shown = -1; float T = 0.f, Last = -1.f; FFilmRef Film; TFuture<FFilmRef> Opening;
		TFuture<TArray<uint8>> Frame; int32 Asked = -1; TWeakObjectPtr<UTexture2D> Tex; FString Where;
	};
	FReel& Reel() { static FReel R; return R; }
	constexpr float Fade = 0.8f;   // seconds of the change
	float Rest() { static const float R = [] { float V = 8.f; FParse::Value(FCommandLine::Get(), TEXT("pffilmrest="), V); return V; }(); return R; }   // seconds of the picture between films
}

// the living pieces of one picture: X, Y its corner on the screen, K screen pixels a picture pixel
// v0.27: the files a scene's movement is made of
void UPFFlow::LifeFiles(const FString& Scene, TArray<FString>& Out)
{
	const FLScene* S = Scenes().Find(Scene); if (!S) return; const FString Dir = TEXT("GameData/UI/c98/ui2/life/");
	if (!S->Sky.IsEmpty()) { Out.AddUnique(Dir + S->Sky); Out.AddUnique(Dir + S->Fg); }
	for (const FLAnim& A : S->Anims) Out.AddUnique(Dir + A.File);
	for (const FLGlow& G : S->Glows) Out.AddUnique(Dir + G.File);
}

void UPFFlow::LifeDraw(UCanvas* C, const FString& Scene, float X, float Y, float K)
{
	static const bool bOn = PF::Ship(TEXT("life22")); if (!bOn || !MenuLife) return;
	const FLScene* S = Scenes().Find(Scene); if (!S) return;
	const FString Dir = TEXT("GameData/UI/c98/ui2/life/");
	auto Put = [&](UTexture2D* T, float Px, float Py, float W, float H, float U0, float V0, const FLinearColor& Tint, ESimpleElementBlendMode B)
	{
		if (!T) return; const float Tw = T->GetSizeX(), Th = T->GetSizeY();
		FCanvasTileItem It(FVector2D(FMath::RoundToFloat(X + Px * K), FMath::RoundToFloat(Y + Py * K)), T->GetResource(), FVector2D(W * K, H * K), FVector2D(U0 / Tw, V0 / Th), FVector2D((U0 + W) / Tw, (V0 + H) / Th), Tint); It.BlendMode = B; C->DrawItem(It);
	};
	if (!S->Sky.IsEmpty())
	{
		const float D = FMath::RoundToFloat(S->M * FMath::Sin(2.f * PI * Time / S->Period));
		Put(GetTex(Dir + S->Sky + TEXT("#n")), 0, 0, 640, S->SkyH, S->M - D, 0, FLinearColor::White, SE_BLEND_Opaque);
		Put(GetTex(Dir + S->Fg + TEXT("#n")), 0, 0, 640, S->SkyH, 0, 0, FLinearColor::White, SE_BLEND_Translucent);
	}
	if (S->bBirds)   // three birds over the hills now and then
	{
		const float T = FMath::Fmod(Time + 6.f, 34.f);
		if (T < 16.f) for (int32 i = 0; i < 3; ++i)
		{
			const int32 Bx = int32(660 - T * 44.f + i * 17), By = int32(96 + i * 9 - (i == 1) * 14 + 5.f * FMath::Sin(T * 0.8f)), W = int32(Time * 5.f + i * 0.4f) % 2; const FLinearColor Bc = PFHex(0x20103A);
			auto Px = [&](int32 Ax, int32 Ay) { Box(C, X + (Bx + Ax) * K, Y + (By + Ay) * K, K, K, Bc); };
			Px(0, 0); Px(-1, W ? -1 : 0); Px(1, W ? -1 : 0); Px(-2, W ? -2 : 1); Px(2, W ? -2 : 1); Px(-3, W ? -2 : 1); Px(3, W ? -2 : 1);
		}
	}
	for (const FLAnim& A : S->Anims) { const int32 F = int32(Time * A.Fps) % A.N; Put(GetTex(Dir + A.File + TEXT("#n")), A.X, A.Y, A.W, A.H, 0, F * A.H, FLinearColor::White, SE_BLEND_Translucent); }
	for (int32 i = 0; i < S->Glows.Num(); ++i)
	{
		const FLGlow& G = S->Glows[i]; float A = FMath::Lerp(G.Lo, G.Hi, 0.5f - 0.5f * FMath::Cos(2.f * PI * (Time / G.Period + i * 0.37f)));
		if (G.Flick > 0.f && Hash(int32(Time * 14.f) + i * 31) < 0.035f) A *= 1.f - G.Flick;   // a tube that blinks now and then
		Put(GetTex(Dir + G.File + TEXT("#n")), G.X, G.Y, G.W, G.H, 0, 0, FLinearColor(A, A, A, 1.f), SE_BLEND_Additive);
	}
	for (int32 s = 0; s < S->Sparks.Num(); ++s)
	{
		const FLSpark& P = S->Sparks[s]; const float Per = FMath::Max(0.5f, P.Every * 10.f), Len = FMath::Min(0.22f, Per * 0.3f);
		for (int32 i = 0; i < P.At.Num(); ++i)
		{
			const float T = Time + Hash(i * 7 + s) * Per * 3.f; const int32 Turn = int32(T / Per); const float Lit = (T - Turn * Per - Hash(i + Turn * 13) * (Per - Len)) / Len; if (Lit < 0.f || Lit > 1.f) continue;
			const float A = FMath::Sin(Lit * PI); Box(C, X + P.At[i].X * K, Y + P.At[i].Y * K, K * P.Size, K * P.Size, FLinearColor(P.Col.R, P.Col.G, P.Col.B, A));
			if (P.Size > 1 && A > 0.6f) { Box(C, X + (P.At[i].X - 1) * K, Y + P.At[i].Y * K, K * 4, K, FLinearColor(P.Col.R, P.Col.G, P.Col.B, 0.35f * A)); Box(C, X + P.At[i].X * K, Y + (P.At[i].Y - 1) * K, K, K * 4, FLinearColor(P.Col.R, P.Col.G, P.Col.B, 0.35f * A)); }
		}
	}
	if (S->Moves == TEXT("tactics"))   // gold men on the glass floor pass a ball and run on
	{
		static const FVector2D At[4][5] = { { { .18, .5 }, { .34, .22 }, { .36, .78 }, { .52, .5 }, { .6, .18 } }, { { .22, .46 }, { .42, .2 }, { .4, .8 }, { .6, .56 }, { .72, .24 } }, { { .26, .52 }, { .52, .26 }, { .5, .84 }, { .7, .48 }, { .82, .3 } }, { { .24, .5 }, { .44, .24 }, { .56, .74 }, { .78, .6 }, { .86, .42 } } };
		static const int32 Has[5] = { 0, 1, 3, 4, 2 }; const float T = Time / 2.4f; const int32 A = int32(T) % 4, B = (A + 1) % 4; const float Ez = FMath::SmoothStep(0.f, 1.f, FMath::Frac(T));
		auto Sp = [&](FVector2D Q) { const float V = Q.Y, Yy = 210.f + 126.f * V * (0.75f + 0.25f * V), L = FMath::Lerp(112.f, -14.f, (Yy - 210.f) / 126.f), R = 640.f - L; return FVector2D(FMath::RoundToFloat(FMath::Lerp(L, R, Q.X)), FMath::RoundToFloat(Yy)); };
		FVector2D M[5]; for (int32 i = 0; i < 5; ++i) { M[i] = Sp(FMath::Lerp(At[A][i], At[B][i], Ez)); Box(C, X + (M[i].X - 3) * K, Y + (M[i].Y - 2) * K, 7 * K, 5 * K, PFHex(0x061040, 0.8f)); Box(C, X + (M[i].X - 2) * K, Y + (M[i].Y - 3) * K, 5 * K, 5 * K, PFHex(0xF6B91C, 0.85f)); Box(C, X + (M[i].X - 1) * K, Y + (M[i].Y - 3) * K, 3 * K, K, PFHex(0xFFF2C0, 0.9f)); }
		const int32 Tn = int32(T); const FVector2D B0 = M[Has[Tn % 5]], B1 = M[Has[(Tn + 1) % 5]], Bp = FMath::Lerp(B0, B1, FMath::Clamp((FMath::Frac(T) - 0.45f) / 0.4f, 0.f, 1.f));
		Box(C, X + FMath::RoundToFloat(Bp.X + 3) * K, Y + FMath::RoundToFloat(Bp.Y + 1) * K, 3 * K, 3 * K, FLinearColor::White);
	}
}

// the title's and the main menu's films. Frames are read ahead on another thread; with no film there it draws nothing
void UPFFlow::FilmDraw(UCanvas* C, const TCHAR* Where, float Wash)
{
	static const bool bOn = PF::Ship(TEXT("films22")); if (!bOn || !MenuLife) return;
	FReel& R = Reel();
	if (!R.bRead) { R.bRead = true; if (const TSharedPtr<FJsonObject> J = PF::LoadJson(TEXT("GameData/UI/c98/film/films.json"))) for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("films"))) R.Names.Add(V->AsString()); R.Cur = R.Names.Num() ? FMath::RandRange(0, R.Names.Num() - 1) : -1; FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper")); }
	if (R.Names.Num() == 0) return;
	const float Dt = R.Last < 0.f ? 0.f : FMath::Clamp(Time - R.Last, 0.f, 0.1f); if (R.Last >= 0.f && Time - R.Last > 1.f) { R.T = 0.f; R.Film.Reset(); R.Opening = TFuture<FFilmRef>(); R.Shown = R.Asked = -1; R.Frame = TFuture<TArray<uint8>>(); }   // back from another screen: its picture first
	R.Last = Time; R.T += Dt;
	const float T = R.T - Rest();
	if (T < -2.f) return;
	if (!R.Film.IsValid())   // opened two seconds ahead
	{
		if (!R.Opening.IsValid()) { const FString P = PF::DataPath(FString::Printf(TEXT("GameData/UI/c98/film/%s.film"), *R.Names[R.Cur])); R.Opening = Async(EAsyncExecution::ThreadPool, [P]() { return ReadFilm(P); }); R.Shown = R.Asked = -1; }
		if (!R.Opening.IsReady()) { R.T = FMath::Min(R.T, Rest() - 0.05f); return; }
		R.Film = R.Opening.Get(); R.Opening = TFuture<FFilmRef>();
		if (!R.Film.IsValid()) { R.Cur = (R.Cur + 1) % R.Names.Num(); R.T = 0.f; return; }
	}
	const FFilmRef F = R.Film; const int32 N = F->At.Num(); const float Len = N / F->Fps;
	if (T > Len) { R.Cur = (R.Cur + 1) % R.Names.Num(); R.T = 0.f; R.Film.Reset(); R.Frame = TFuture<TArray<uint8>>(); R.Shown = R.Asked = -1; return; }
	const int32 Want = FMath::Clamp(int32(FMath::Max(0.f, T) * F->Fps), 0, N - 1);
	if (R.Frame.IsValid() && R.Frame.IsReady())
	{
		TArray<uint8> Raw = R.Frame.Get(); R.Frame = TFuture<TArray<uint8>>();
		if (Raw.Num() == F->W * F->H * 4)
		{
			UTexture2D* Tx = R.Tex.Get();
			if (!Tx || Tx->GetSizeX() != F->W || Tx->GetSizeY() != F->H) { Tx = PF::MakeTexture(Raw, F->W, F->H, true, false, false); if (Tx) { if (R.Tex.IsValid()) Keep.Remove(R.Tex.Get()); Keep.Add(Tx); R.Tex = Tx; } }
			else
			{
				uint8* Data = static_cast<uint8*>(FMemory::Malloc(Raw.Num())); FMemory::Memcpy(Data, Raw.GetData(), Raw.Num()); FUpdateTextureRegion2D* Rg = new FUpdateTextureRegion2D(0, 0, 0, 0, F->W, F->H);
				Tx->UpdateTextureRegions(0, 1, Rg, F->W * 4, 4, Data, [](uint8* D, const FUpdateTextureRegion2D* Q) { FMemory::Free(D); delete Q; });
			}
			R.Shown = R.Asked;
		}
	}
	const int32 Next = R.Shown < 0 ? 0 : FMath::Min(N - 1, FMath::Max(Want, R.Shown) + (Want >= R.Shown ? 1 : 0));
	if (!R.Frame.IsValid() && Next != R.Shown && (R.Shown < 0 || Want >= R.Shown))
	{
		R.Asked = Next;
		R.Frame = Async(EAsyncExecution::ThreadPool, [F, Next]()
		{
			TArray<uint8> Raw; IImageWrapperModule& IWM = FModuleManager::GetModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper")); const TSharedPtr<IImageWrapper> W = IWM.CreateImageWrapper(EImageFormat::JPEG); const FIntPoint P = F->At[Next];
			if (W.IsValid() && W->SetCompressed(F->Bytes.GetData() + P.X, P.Y)) W->GetRaw(ERGBFormat::BGRA, 8, Raw); return Raw;
		});
	}
	UTexture2D* Tx = R.Tex.Get(); if (!Tx || R.Shown < 0 || T < 0.f) return;
	const float A = FMath::Clamp(FMath::Min(T, Len - T) / Fade, 0.f, 1.f), K = FMath::Max(C->ClipX / F->W, C->ClipY / F->H), W = F->W * K, H = F->H * K;
	TexUV(C, Tx, FMath::RoundToFloat((C->ClipX - W) * 0.5f), FMath::RoundToFloat((C->ClipY - H) * 0.5f), W, H, 0, 0, F->W, F->H, FLinearColor(1, 1, 1, A));
	if (Wash > 0.f) Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x050A1E, Wash * A));
}

// -pfmenufilm (test only, with -UseFixedTimeStep -FPS=30): every second picture of the match is kept, with nothing over it (mf_<n>.png), and
// a line in the log says what is in it. Tools/wc98/menu_films.py picks the moments and packs them
bool UPFFlow::FilmShoot(const FPFMatch& M)
{
	static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("pfmenufilm")); if (!bOn) return false;
	static int32 From = [] { int32 F = 0; FParse::Value(FCommandLine::Get(), TEXT("pffilmfrom="), F); return F; }();
	static int32 N = -1; ++N; if (N & 1 || N / 2 < From) return true;
	int32 Dive = -1; for (const FPFPlayer& Q : M.P) if (Q.bKeeper && Q.Act == EPFAct::Dive) Dive = Q.Index;
	UE_LOG(LogPF, Display, TEXT("PFFILM %05d phase %d goal %.2f replay %d dive %d shot %d ball %.1f %.1f %.1f open %d clock %.2f"), N / 2, int32(M.Phase), M.GoalT, M.ReplayIdx, Dive, M.Shots[0] + M.Shots[1], M.Ball.Pos.X, M.Ball.Pos.Y, M.Ball.Pos.Z, M.OpeningNow() ? 1 : 0, M.MatchClock);
	FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("mf_%05d.png"), N / 2), false, false);
	return true;
}

// v0.21.5: why the match should wait now: the pad dropped out, or another window came to the front. Null when all is well
const TCHAR* UPFFlow::AwayNow()
{
	static bool bBound = false, bGone = false, bFront = false;
	if (!bBound) { bBound = true; IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddLambda([](EInputDeviceConnectionState S, FPlatformUserId, FInputDeviceId) { if (S == EInputDeviceConnectionState::Disconnected) bGone = true; }); }
	const bool bNow = FPlatformApplicationMisc::IsThisApplicationForeground(), bLeft = bFront && !bNow; bFront = bNow;
	{ static float Tst = -1.f; if (Tst < 0.f) { Tst = 0.f; FParse::Value(FCommandLine::Get(), TEXT("pfpadgone="), Tst); } if (Tst > 0.f && MatchActor && MatchActor->Match.MatchClock > Tst) { Tst = 0.f; bGone = true; } static int32 Af = 0; if (bPause && PauseWhy && FParse::Param(FCommandLine::Get(), TEXT("pfpadshot"))) { if (++Af == 40) { PauseSel = 5; bQuitAsk = true; FScreenshotRequest::RequestScreenshot(TEXT("padgone.png"), false, false); } if (Af > 90) FPlatformMisc::RequestExit(false); } }   // test hook: the pad drops out at this minute
	if (bGone) { bGone = false; return TEXT("THE CONTROLLER DROPPED OUT. THE MATCH WAITS."); }
	return bLeft ? TEXT("THE MATCH WAITED FOR YOU.") : nullptr;
}
