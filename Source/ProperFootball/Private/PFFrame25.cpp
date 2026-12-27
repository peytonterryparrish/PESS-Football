// Proper Football v0.25.1 - even motion and even frames.
// The owner, 14 Dec 2026: "the game lags and stutters alot, and frame rates drop alot ... game doesnt feel smooth in alot of moments".
//
// 1. smooth25. The match moves in steps of 1/120 s of match time, and match time runs at 0.62 of the clock: 75 steps a second. The camera moved on every
//    picture, the men and the ball only on those with a step in them, so at 144 pictures a second they stood still on every other one while the pitch went on
//    under them. They are now drawn between their last two places, by how far the clock is into the next step. Drawing only: the match itself is the same to the bit.
//    The replays (40 pictures a second, half of that in slow motion) are drawn between their pictures the same way.
// 2. pace25. The limit of 144 in the game's settings never held (the settings saved on the PC put 0 back): the game ran flat out, about 170 a second, and on
//    a screen of 240 Hz each picture stayed for one or two of the screen's own, in turns. The limit is now a whole part of the screen's rate (240: 120, 144:
//    144, 60: 60) and is kept; with vsync the screen shows each picture for that many of its own (rhi.SyncInterval); and the game moves by whole pictures of
//    the screen instead of by the clock's noise.
// 3. framenote25. Saved/pf_frames.txt: how even the last session was, its slowest frames and what they waited for. -pfframelog: every frame (Saved/pf_frames.csv).
#include "PFFrame25.h"
#include "PFMatch.h"
#include "PFCore.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformFileManager.h"
#include "Async/Async.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "UObject/UObjectGlobals.h"
#include "Engine/Engine.h"
#include <atomic>
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace PFFrame25
{
	bool On() { static const bool b = PF::Ship(TEXT("smooth25")); return b; }
	static bool OnScreen() { static const bool b = FApp::CanEverRender() && !FParse::Param(FCommandLine::Get(), TEXT("RenderOffScreen")) && !FApp::IsUnattended(); return b; }

	// ------------------------------------------------------------------------------------------------ the frame note
	struct FRow { float At = 0, Ms = 0, Gt = 0, Wait = 0, Rt = 0, Rhi = 0, Gpu = 0; float Part[NumParts] = {}; float Load = 0, Gc = 0; int32 Loads = 0; bool bMatch = false; FString Where, Why; };
	static double GPart[NumParts] = {}; static double GLoad = 0., GGc = 0., GGc0 = 0.; static int32 GLoads = 0; static FString GWhy;
	static TArray<FRow> Worst; static int32 Hist[2][2001] = {}; static int64 Cnt[2] = {}; static double Sum[2] = {}; static TArray<FString> Csv;
	static double Start = 0.; static float Period = 0.f; static int32 ScreenHz = 0, LimitHz = 0;

	void Add(EPart P, double Sec) { if (IsInGameThread()) GPart[P] += Sec; }
	static FVector GBall = FVector::ZeroVector; static FVector2D GMan = FVector2D::ZeroVector;
	void NoteDrawn(const FVector& Ball, const FVector2D& Man) { GBall = Ball; GMan = Man; }
	FLoad::~FLoad()
	{
		if (!IsInGameThread()) return;
		const double S = FPlatformTime::Seconds() - T0; GLoad += S; ++GLoads;
		if (S > 0.0005 && GWhy.Len() < 400) GWhy += FString::Printf(TEXT(" %s %s %.1f;"), Kind, *What, S * 1000.);
	}

	static FString Table()
	{
		FString O = TEXT("BONJOUR FOOTBALL 98: how even the last session's pictures were (this file stays on this PC)\r\n\r\n");
		auto Cv = [](const TCHAR* N) { const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(N); return V ? V->GetFloat() : -1.f; };
		O += FString::Printf(TEXT("screen %d Hz, limit %d pictures a second (t.MaxFPS %.0f), vsync %.0f, each shown for %.0f of the screen's, smooth25 %d, cores %d\r\n"), ScreenHz, LimitHz, Cv(TEXT("t.MaxFPS")), Cv(TEXT("r.VSync")), Cv(TEXT("rhi.SyncInterval")), On() ? 1 : 0, FPlatformMisc::NumberOfCoresIncludingHyperthreads());
		for (int32 b = 0; b < 2; ++b)
		{
			if (Cnt[b] < 10) continue;
			int64 Left = FMath::Max<int64>(1, Cnt[b] / 100); float Low = 0.f; for (int32 i = 2000; i >= 0; --i) { Left -= Hist[b][i]; if (Left <= 0) { Low = i * 0.1f; break; } }
			auto Over = [&](int32 Ms) { int64 N = 0; for (int32 i = Ms * 10; i <= 2000; ++i) N += Hist[b][i]; return N; };
			O += FString::Printf(TEXT("%s: %lld pictures, average %.1f ms (%.0f a second), the slowest 1 in 100 over %.1f ms; over 20 ms %lld, over 33 ms %lld, over 50 ms %lld, over 100 ms %lld\r\n"), b ? TEXT("match") : TEXT("menus"), Cnt[b], 1000. * Sum[b] / Cnt[b], Cnt[b] / FMath::Max(0.001, Sum[b]), Low, Over(20), Over(33), Over(50), Over(100));
		}
		O += TEXT("\r\nthe slowest pictures (ms): second | whole | game, its wait, render, rhi, graphics card | match step, pitch, stands, men, hud, menu | loads | tidying | where | what it waited for\r\n");
		for (const FRow& R : Worst) O += FString::Printf(TEXT("%7.1f | %6.1f | %5.1f %5.1f %5.1f %5.1f %5.1f | %5.1f %5.1f %5.1f %5.1f %5.1f %5.1f | %2d %5.1f | %5.1f | %s |%s\r\n"), R.At, R.Ms, R.Gt, R.Wait, R.Rt, R.Rhi, R.Gpu, R.Part[Sim], R.Part[Pitch], R.Part[Stands], R.Part[Men], R.Part[Hud], R.Part[Menu], R.Loads, R.Load, R.Gc, *R.Where, *R.Why);
		return O;
	}
	static void Save(bool bNow)
	{
		const FString F = FPaths::ProjectSavedDir() / TEXT("pf_frames.txt"), Fc = FPaths::ProjectSavedDir() / TEXT("pf_frames.csv");
		FString T = Table(); TArray<FString> C = MoveTemp(Csv); Csv.Reset();
		auto W = [F, Fc, T = MoveTemp(T), C = MoveTemp(C)]() { FFileHelper::SaveStringToFile(T, *F, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); if (C.Num()) FFileHelper::SaveStringArrayToFile(C, *Fc, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append); };
		if (bNow) W(); else Async(EAsyncExecution::ThreadPool, MoveTemp(W));
	}

	// ------------------------------------------------------------------------------------------------ preload25, gc25
	// v0.25.1 (the frame note): a match read its men's faces from disk the first time each one was shown, 5-17 ms of the game's own thread each time, a
	// sound 0.6-11 ms, its head sheets 135 ms in the first picture; and the engine tidied its memory in the middle of play (23 ms, once a minute)
	struct FPre { TArray<uint8> Raw; int32 W = 0, H = 0; std::atomic<bool> bDone{ false }; bool bOk = false, bTex = false; double Done = 0.; };
	static TMap<FString, TSharedPtr<FPre, ESPMode::ThreadSafe>> GPre;
	static bool PreOn() { static const bool b = PF::Ship(TEXT("preload25")); return b; }
	void Preload(const TArray<FString>& Rels, bool bTex)
	{
		if (!PreOn() || !IsInGameThread()) return;
		const double Now = FPlatformTime::Seconds();
		for (auto It = GPre.CreateIterator(); It; ++It) if (It.Value()->bDone && Now - It.Value()->Done > 90.) It.RemoveCurrent();   // never asked for
		for (const FString& Rel : Rels)
		{
			if (Rel.IsEmpty() || GPre.Contains(Rel)) continue;
			TSharedPtr<FPre, ESPMode::ThreadSafe> E = MakeShared<FPre, ESPMode::ThreadSafe>(); E->bTex = bTex; GPre.Add(Rel, E);
			Async(EAsyncExecution::ThreadPool, [E, Rel]() { E->bOk = PF::LoadPngRaw(Rel, E->Raw, E->W, E->H); E->Done = FPlatformTime::Seconds(); E->bDone = true; });
		}
	}
	bool TakeRaw(const FString& Rel, TArray<uint8>& Raw, int32& W, int32& H)
	{
		if (GPre.Num() == 0 || !IsInGameThread()) return false;
		TSharedPtr<FPre, ESPMode::ThreadSafe>* E = GPre.Find(Rel);
		if (!E || !(*E)->bDone) return false;   // (not yet: read as before; the copy being made is let go)
		const TSharedPtr<FPre, ESPMode::ThreadSafe> Got = *E; GPre.Remove(Rel);
		if (!Got->bOk) return false;
		Raw = MoveTemp(Got->Raw); W = Got->W; H = Got->H; return true;
	}
	bool NextTex(FString& Rel)
	{
		for (const auto& It : GPre) if (It.Value->bTex && It.Value->bDone) { Rel = It.Key; return true; }
		return false;
	}
	void Gc(bool bPlaying)
	{
		static const bool bOn = PF::Ship(TEXT("gc25")); if (!bOn || !GEngine) return;
		static double LastGc = FPlatformTime::Seconds(); static bool bHook = false;
		if (!bHook) { bHook = true; FCoreUObjectDelegates::GetPostGarbageCollect().AddLambda([]() { LastGc = FPlatformTime::Seconds(); }); }
		if (bPlaying && FPlatformTime::Seconds() - LastGc < 240.) GEngine->DelayGarbageCollection();
	}

	// ------------------------------------------------------------------------------------------------ the limit
	static int32 ReadHz()
	{
#if PLATFORM_WINDOWS
		HWND H = ::GetActiveWindow(); if (!H) H = ::GetForegroundWindow();
		MONITORINFOEXW Mi; FMemory::Memzero(Mi); Mi.cbSize = sizeof(Mi); DEVMODEW Dm; FMemory::Memzero(Dm); Dm.dmSize = sizeof(Dm);
		if (H && ::GetMonitorInfoW(::MonitorFromWindow(H, MONITOR_DEFAULTTOPRIMARY), &Mi) && ::EnumDisplaySettingsW(Mi.szDevice, ENUM_CURRENT_SETTINGS, &Dm) && Dm.dmDisplayFrequency > 23) return int32(Dm.dmDisplayFrequency);
#endif
		return 0;
	}
	static void Pace()
	{
		static const bool bOn = PF::Ship(TEXT("pace25")); if (!bOn || !OnScreen()) return;
		static double Next = 0.; const double Now = FPlatformTime::Seconds(); if (Now < Next) return; Next = Now + 5.;   // (the window may go over to another screen)
#if PLATFORM_WINDOWS
		static bool bPr = false; if (!bPr) { bPr = true; ::SetPriorityClass(::GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS); }   // before what else runs on the PC
#endif
		// (the settings saved on the PC put their own back: the game's 144 never held, it ran flat out)
		auto Keep = [](const TCHAR* Name, float Value, bool bLog)
		{
			IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name); if (!V || FMath::Abs(V->GetFloat() - Value) < 0.5f) return;
			V->Set(Value, EConsoleVariableFlags(V->GetFlags() & ECVF_SetByMask)); if (bLog) UE_LOG(LogPF, Display, TEXT("PF25 pace: %s put back to %.0f"), Name, Value);
		};
		static float Want = 0.f; static int32 Sync = 1;
		if (Want > 0.f) { Keep(TEXT("t.MaxFPS"), Want, true); Keep(TEXT("rhi.SyncInterval"), float(Sync), true); }
		int32 Hz = ReadHz(); if (Hz <= 0 || Hz == ScreenHz) return;
		ScreenHz = Hz; if (Hz == 59 || Hz == 119 || Hz == 143 || Hz == 164 || Hz == 239) ++Hz;   // (59.94 is read as 59)
		const int32 n = FMath::CeilToInt(Hz / 165.5f); LimitHz = FMath::RoundToInt(float(Hz) / n);
		Period = 1.f / Hz;
		Want = n > 1 ? float(Hz) / n : Hz + 3.f;
		// with vsync on, the screen itself shows each picture for n of its own (240 Hz: two each, 120 a second): the limit's timer alone left some for one
		// and some for three, as the drawing took more or less time
		Sync = n;
		Keep(TEXT("t.MaxFPS"), Want, false); Keep(TEXT("rhi.SyncInterval"), float(Sync), false);
		UE_LOG(LogPF, Display, TEXT("PF25 pace: a screen of %d Hz, %d pictures a second"), ScreenHz, LimitHz);
	}
	float Steady(float Dt)
	{
		static const IConsoleVariable* Vs = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"));
		if (Period <= 0.f || Dt > 0.05f || Dt <= 0.f || !Vs || Vs->GetInt() == 0) return Dt;
		static double Debt = 0.; static int32 Off = 0, Fails = 0;
		if (Off > 0) { --Off; const double Pay = Debt * 0.1; Debt -= Pay; return float(FMath::Max(0.0005, Dt + Pay)); }
		const double Out = FMath::Max(1., FMath::RoundToDouble((Dt + Debt) / Period)) * Period;
		Debt = (Debt + Dt - Out) * 0.99;
		if (FMath::Abs(Debt) > 0.75 * Period) { Fails = FMath::Min(Fails + 1, 8); Off = 60 << Fails; }   // the screen does not keep the rate it names (no vsync in the driver): the clock as it is
		return float(Out);
	}

	// ------------------------------------------------------------------------------------------------ once a frame
	void Frame(const TCHAR* Where, bool bMatch)
	{
		static const bool bNote = PF::Ship(TEXT("framenote25")) && FApp::CanEverRender(), bLog = FParse::Param(FCommandLine::Get(), TEXT("pfframelog"));
		static double Last = 0., NextSave = 0.; const double Now = FPlatformTime::Seconds();
		if (Last <= 0.)
		{
			Start = Now; NextSave = Now + 20.;
			if (bNote)
			{
				FCoreUObjectDelegates::GetPreGarbageCollectDelegate().AddLambda([]() { GGc0 = FPlatformTime::Seconds(); });
				FCoreUObjectDelegates::GetPostGarbageCollect().AddLambda([]() { GGc += FPlatformTime::Seconds() - GGc0; });
				FCoreDelegates::OnPreExit.AddLambda([]() { if (Cnt[0] + Cnt[1] > 100) Save(true); });
				if (bLog) { IFileManager::Get().Delete(*(FPaths::ProjectSavedDir() / TEXT("pf_frames.csv"))); Csv.Add(TEXT("at,ms,game,wait,render,rhi,gpu,tick,step,pitch,stands,men,hud,menu,loads,load,gc,bx,by,bz,mx,my,where,why")); }
			}
		}
		Pace();
		if (bNote && Last > 0.)
		{
			static FString WasAt; static bool bWas = false;   // (the frame that ends here began on that screen)
			const double S = Now - Last; const int32 b = bWas ? 1 : 0;
			++Cnt[b]; Sum[b] += S; ++Hist[b][FMath::Clamp(int32(S * 10000.), 0, 2000)];
			FRow R; R.At = float(Now - Start); R.Ms = float(S * 1000.);
			if (bLog || R.Ms > 20.f)
			{
				R.Gt = FPlatformTime::ToMilliseconds(GGameThreadTime); R.Wait = FPlatformTime::ToMilliseconds(GGameThreadWaitTime); R.Rt = FPlatformTime::ToMilliseconds(GRenderThreadTime); R.Rhi = FPlatformTime::ToMilliseconds(GRHIThreadTime); R.Gpu = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
				for (int32 i = 0; i < NumParts; ++i) R.Part[i] = float(GPart[i] * 1000.);
				R.Load = float(GLoad * 1000.); R.Loads = GLoads; R.Gc = float(GGc * 1000.); R.bMatch = bWas; R.Where = WasAt; R.Why = GWhy;
				if (bLog) Csv.Add(FString::Printf(TEXT("%.3f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%.2f,%.2f,%.4f,%.4f,%.4f,%.4f,%.4f,%s,%s"), R.At, R.Ms, R.Gt, R.Wait, R.Rt, R.Rhi, R.Gpu, R.Part[0], R.Part[1], R.Part[2], R.Part[3], R.Part[4], R.Part[5], R.Part[6], R.Loads, R.Load, R.Gc, GBall.X, GBall.Y, GBall.Z, GMan.X, GMan.Y, *R.Where, *R.Why.Replace(TEXT(","), TEXT(" "))));
				if (R.Ms > 20.f && R.At > 1.f)
				{
					if (Worst.Num() >= 80) { int32 m = 0; for (int32 i = 1; i < Worst.Num(); ++i) if (Worst[i].Ms < Worst[m].Ms) m = i; if (Worst[m].Ms < R.Ms) Worst.RemoveAt(m); }   // in the order they came
					if (Worst.Num() < 80) Worst.Add(MoveTemp(R));
				}
			}
			WasAt = Where; bWas = bMatch;
			if (Now > NextSave) { NextSave = Now + 30.; Save(false); }
		}
		Last = Now; FMemory::Memzero(GPart); GLoad = GGc = 0.; GLoads = 0; GWhy.Reset();
	}
}

// ---------------------------------------------------------------------------------------------------- between two steps of the match
namespace PFFrame25N
{
	constexpr float StepS = 1.f / 120.f;
	// a man's or the ball's place between two steps; a jump (put down for a kick-off, a restart) is not drawn as a run
	inline FVector2D Mid(const FVector2D& A, const FVector2D& B, float F, float Far) { return FVector2D::DistSquared(A, B) > Far * Far ? B : FMath::Lerp(A, B, double(F)); }
	inline FVector Mid(const FVector& A, const FVector& B, float F, float Far) { return FVector::DistSquared(A, B) > Far * Far ? B : FMath::Lerp(A, B, double(F)); }
}

void FPFMatch::SmoothKeep()
{
	if (!PFFrame25::On() || HeadScreen.Num() == 0) { bSmHave = false; return; }   // (never drawn: the sims and the tests)
	SmWas.SetNumUninitialized(P.Num() + Officials.Num() + Managers.Num()); int32 n = 0;
	for (const TArray<FPFPlayer>* L : { &P, &Officials, &Managers }) for (const FPFPlayer& Q : *L) SmWas[n++] = { Q.Pos, Q.Act, Q.Clip, Q.ActT };
	SmBall = Ball.Pos; bSmHave = true;
}

bool FPFMatch::SmoothIn()
{
	if (!bSmHave || bSmIn || bInReplayDraw || InReplay() || SmWas.Num() != P.Num() + Officials.Num() + Managers.Num()) return false;
	const float F = FMath::Clamp(Accum / PFFrame25N::StepS, 0.f, 1.f); int32 n = 0; SmReal.SetNumUninitialized(SmWas.Num()); SmSet.SetNumUninitialized(SmWas.Num());
	for (TArray<FPFPlayer>* L : { &P, &Officials, &Managers }) for (FPFPlayer& Q : *L)
	{
		const FSmooth& W = SmWas[n]; SmReal[n] = { Q.Pos, Q.Act, Q.Clip, Q.ActT };
		Q.Pos = PFFrame25N::Mid(W.Pos, Q.Pos, F, 0.5f);
		if (W.Act == Q.Act && W.Clip == Q.Clip && Q.ActT > W.ActT && Q.ActT - W.ActT < 0.03f) Q.ActT = FMath::Lerp(W.ActT, Q.ActT, F);   // (a dive's or a jump's height goes by it)
		SmSet[n] = { Q.Pos, Q.Act, Q.Clip, Q.ActT }; ++n;
	}
	SmBallReal = Ball.Pos; Ball.Pos = PFFrame25N::Mid(SmBall, Ball.Pos, F, 1.f); bSmIn = true; return true;
}

void FPFMatch::SmoothOut()
{
	int32 n = 0; bSmIn = false;
	for (TArray<FPFPlayer>* L : { &P, &Officials, &Managers }) for (FPFPlayer& Q : *L)
	{
		// (what moved him meanwhile, a hand-over's shift, stays: his last place goes with it)
		const FVector2D D = Q.Pos - SmSet[n].Pos; Q.Pos = SmReal[n].Pos; if (!D.IsNearlyZero(1e-6)) { Q.Pos += D; SmWas[n].Pos += D; }
		if (Q.ActT == SmSet[n].ActT) Q.ActT = SmReal[n].ActT;
		++n;
	}
	Ball.Pos = SmBallReal;
}

// the replay's picture between this one and the next
void FPFMatch::SmoothReplay(bool bIn)
{
	if (!PFFrame25::On() || !Replay.IsValidIndex(ReplayIdx) || !Replay.IsValidIndex(ReplayNext)) return;
	FSnap& A = Replay[ReplayIdx]; const FSnap& B = Replay[ReplayNext];
	if (bIn)
	{
		SmReal.SetNumUninitialized(A.P.Num()); SmBallReal = A.Ball.Pos;
		for (int32 i = 0; i < A.P.Num(); ++i)
		{
			FPFPlayer& Q = A.P[i]; SmReal[i] = { Q.Pos, Q.Act, Q.Clip, Q.ActT }; if (!B.P.IsValidIndex(i)) continue; const FPFPlayer& N = B.P[i];
			Q.Pos = PFFrame25N::Mid(Q.Pos, N.Pos, ReplayF, 1.2f);
			if (N.Act == Q.Act && N.Clip == Q.Clip && N.ActT > Q.ActT && N.ActT - Q.ActT < 0.08f) Q.ActT = FMath::Lerp(Q.ActT, N.ActT, ReplayF);
		}
		A.Ball.Pos = PFFrame25N::Mid(A.Ball.Pos, B.Ball.Pos, ReplayF, 2.5f);
	}
	else if (SmReal.Num() == A.P.Num())
	{
		for (int32 i = 0; i < A.P.Num(); ++i) { A.P[i].Pos = SmReal[i].Pos; A.P[i].ActT = SmReal[i].ActT; }
		A.Ball.Pos = SmBallReal;
	}
}
