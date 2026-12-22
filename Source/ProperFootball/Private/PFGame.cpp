#include "PFGame.h"
#include "PFCore.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Engine/GameViewportClient.h"
#include "PFFlow.h"
#include "PFFrame25.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

void UPFGameInstance::Init()
{
	Super::Init();
	UE_LOG(LogPF, Log, TEXT("PF Proper Football starting"));
}

// ------------------------------------------------------------------------------------------------ match actor
APFMatchActor::APFMatchActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
}

void APFMatchActor::AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector)
{
	Super::AddReferencedObjects(InThis, Collector);
	CastChecked<APFMatchActor>(InThis)->Match.AddReferencedObjects(Collector);
}

void APFMatchActor::StartMatch(const FPFMatchSetup& S)
{
	Match = FPFMatch();
	Match.Init(S);
	bRunning = true;
	bPaused = false;
}

void APFMatchActor::Tick(float Dt)
{
	Super::Tick(Dt);
}

// ------------------------------------------------------------------------------------------------ controller
APFPlayerController::APFPlayerController()
{
	bShowMouseCursor = true; DefaultMouseCursor = EMouseCursor::None; CurrentMouseCursor = EMouseCursor::None;   // v0.13: the menus draw their own pointer
	// Enhanced Input must be the player-input class; don't rely on DefaultInput.ini alone (v0.1.0 shipped without it and ignored every key).
	OverridePlayerInputClass = UEnhancedPlayerInput::StaticClass();
}

static UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
{
	UInputAction* A = NewObject<UInputAction>(Outer, Name);
	A->ValueType = Type;
	return A;
}

void APFPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	Ctx = NewObject<UInputMappingContext>(this, TEXT("PF_Context"));
	IA_Move = MakeAction(this, TEXT("IA_Move"), EInputActionValueType::Axis2D);
	{
		FEnhancedActionKeyMapping& M = Ctx->MapKey(IA_Move, EKeys::Gamepad_Left2D);
		UInputModifierDeadZone* DZ = NewObject<UInputModifierDeadZone>(this);
		DZ->LowerThreshold = 0.18f; DZ->Type = EDeadZoneType::Radial;
		M.Modifiers.Add(DZ);
		// keyboard fallback: WASD / arrows. Y is screen-down positive in game, so W/Up = -Y.
		auto Key = [&](FKey K, bool bSwizzle, bool bNegate)
		{
			FEnhancedActionKeyMapping& KM = Ctx->MapKey(IA_Move, K);
			if (bSwizzle) { UInputModifierSwizzleAxis* S = NewObject<UInputModifierSwizzleAxis>(this); S->Order = EInputAxisSwizzle::YXZ; KM.Modifiers.Add(S); }
			if (bNegate) KM.Modifiers.Add(NewObject<UInputModifierNegate>(this));
		};
		Key(EKeys::D, false, false); Key(EKeys::A, false, true); Key(EKeys::S, true, false); Key(EKeys::W, true, true);
		Key(EKeys::Right, false, false); Key(EKeys::Left, false, true); Key(EKeys::Down, true, false); Key(EKeys::Up, true, true);
		// d-pad as movement too (menus)
		Key(EKeys::Gamepad_DPad_Right, false, false); Key(EKeys::Gamepad_DPad_Left, false, true); Key(EKeys::Gamepad_DPad_Down, true, false); Key(EKeys::Gamepad_DPad_Up, true, true);
	}
	// buttons: A B X Y LB RB Start Back Sprint (gamepad first, keyboard fallback)
	const TArray<TArray<FKey>> Keys = {
		{ EKeys::Gamepad_FaceButton_Bottom, EKeys::J, EKeys::Enter, EKeys::SpaceBar },  // A: pass / select
		{ EKeys::Gamepad_FaceButton_Right, EKeys::L, EKeys::BackSpace },               // B: lob / back
		{ EKeys::Gamepad_FaceButton_Left, EKeys::K },                                  // X: shoot / slide
		{ EKeys::Gamepad_FaceButton_Top, EKeys::I },                                   // Y: through ball
		{ EKeys::Gamepad_LeftShoulder, EKeys::Q },                                     // LB: switch player
		{ EKeys::Gamepad_RightShoulder, EKeys::E },                                    // RB
		{ EKeys::Gamepad_Special_Right, EKeys::Escape, EKeys::P },                     // Start: pause
		{ EKeys::Gamepad_Special_Left, EKeys::Tab },                                   // Back
		{ EKeys::Gamepad_RightTrigger, EKeys::LeftShift, EKeys::RightShift },          // Sprint
	};
	Buttons.Reset();
	ButtonKeys = Keys;
	for (int32 i = 0; i < Keys.Num(); ++i)
	{
		UInputAction* A = MakeAction(this, *FString::Printf(TEXT("IA_Btn%d"), i), EInputActionValueType::Boolean);
		for (const FKey& K : Keys[i]) Ctx->MapKey(A, K);
		Buttons.Add(A);
	}
	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent))
	{
		EIC->BindAction(IA_Move, ETriggerEvent::Triggered, this, &APFPlayerController::OnMove);
		EIC->BindAction(IA_Move, ETriggerEvent::Completed, this, &APFPlayerController::OnMoveDone);
	}
	{ FInputModeGameAndUI Im; Im.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); Im.SetHideCursorDuringCapture(false); SetInputMode(Im); }   // v0.13: so the pointer moves in the menus
	if (ULocalPlayer* LP = GetLocalPlayer())
		if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			Sub->AddMappingContext(Ctx, 0);
}

void APFPlayerController::OnMove(const FInputActionValue& V) { MoveRaw = V.Get<FVector2D>(); }
void APFPlayerController::OnMoveDone(const FInputActionValue& V) { MoveRaw = FVector2D::ZeroVector; }

void APFPlayerController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	UEnhancedInputLocalPlayerSubsystem* Sub = GetLocalPlayer() ? GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	auto Held = [&](int32 i) -> bool
	{
		if (ButtonKeys.IsValidIndex(i))
			for (const FKey& K : ButtonKeys[i]) if (IsInputKeyDown(K)) return true;
		if (!Sub || !Buttons.IsValidIndex(i)) return false;
		const FInputActionValue V = Sub->GetPlayerInput() ? Sub->GetPlayerInput()->GetActionValue(Buttons[i]) : FInputActionValue();
		return V.Get<bool>();
	};
	Prev = Pad;
	FPFPadState N;
	// Gamepad_Left2D reports up as +Y; the game uses screen space (y down). Keyboard mappings were built y-down already,
	// so flip only when the stick is the source: sticks never produce exact axis-aligned unit values like keys do.
	FVector2D M = MoveRaw;
	{	// direct key read as well (keyboard and d-pad), in screen space (y down)
		auto D = [&](FKey A, FKey B, FKey C) { return IsInputKeyDown(A) || IsInputKeyDown(B) || IsInputKeyDown(C) ? 1.f : 0.f; };
		const FVector2D K(D(EKeys::D, EKeys::Right, EKeys::Gamepad_DPad_Right) - D(EKeys::A, EKeys::Left, EKeys::Gamepad_DPad_Left),
		                  D(EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down) - D(EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up));
		if (!K.IsZero()) M = K;
	}
	const float StickY = GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
	const float StickX = GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	if (FVector2D(StickX, StickY).SizeSquared() > 0.03f) M = FVector2D(StickX, -StickY);
	if (M.SizeSquared() > 1.f) M.Normalize();
	N.Move = M;
	N.bA = Held(0); N.bB = Held(1); N.bX = Held(2); N.bY = Held(3); N.bLB = Held(4); N.bRB = Held(5); N.bStart = Held(6); N.bBack = Held(7); N.bSprint = Held(8);
	N.pA = N.bA && !Prev.bA; N.pB = N.bB && !Prev.bB; N.pX = N.bX && !Prev.bX; N.pY = N.bY && !Prev.bY;
	N.pLB = N.bLB && !Prev.bLB; N.pRB = N.bRB && !Prev.bRB; N.pStart = N.bStart && !Prev.bStart; N.pBack = N.bBack && !Prev.bBack;
	N.rX = !N.bX && Prev.bX; N.rB = !N.bB && Prev.bB;
	// right stick (skill moves): a flick is the stick crossing 0.7 sideways from near the middle. Keyboard: Z / C.
	{
		FVector2D L(GetInputAnalogKeyState(EKeys::Gamepad_RightX), -GetInputAnalogKeyState(EKeys::Gamepad_RightY));
		if (IsInputKeyDown(EKeys::Z)) L = FVector2D(-1, 0);
		if (IsInputKeyDown(EKeys::C)) L = FVector2D(1, 0);
		N.Look = L;
		N.pFlickL = L.X < -0.7f && Prev.Look.X > -0.45f;
		N.pFlickR = L.X > 0.7f && Prev.Look.X < 0.45f;
	}
	// v0.19: once the left stick has moved the man, the d-pad's up and down are the bench's: push up, pull back (a player who
	// runs with the d-pad keeps it for running)
	{
		static double StickAt = -99.;
		if (FVector2D(StickX, StickY).SizeSquared() > 0.12f) StickAt = FPlatformTime::Seconds();
		const bool bStick = FPlatformTime::Seconds() - StickAt < 20.;
		N.Push = (WasInputKeyJustPressed(EKeys::Two) || (bStick && WasInputKeyJustPressed(EKeys::Gamepad_DPad_Up)) ? 1 : 0) - (WasInputKeyJustPressed(EKeys::One) || (bStick && WasInputKeyJustPressed(EKeys::Gamepad_DPad_Down)) ? 1 : 0);
		if (bStick && (IsInputKeyDown(EKeys::Gamepad_DPad_Up) || IsInputKeyDown(EKeys::Gamepad_DPad_Down)) && FVector2D(StickX, StickY).SizeSquared() <= 0.03f) N.bBenchPad = true;
	}
	// menu navigation with repeat
	FVector2D Nav(FMath::Abs(M.X) > 0.5f ? FMath::Sign(M.X) : 0.f, FMath::Abs(M.Y) > 0.5f ? FMath::Sign(M.Y) : 0.f);
	if (Nav != PrevNav) { NavRepeat = 0.38f; if (!Nav.IsZero()) { N.pLeft = Nav.X < 0; N.pRight = Nav.X > 0; N.pUp = Nav.Y < 0; N.pDown = Nav.Y > 0; } }
	else if (!Nav.IsZero()) { NavRepeat -= Dt; if (NavRepeat <= 0) { NavRepeat = 0.11f; N.pLeft = Nav.X < 0; N.pRight = Nav.X > 0; N.pUp = Nav.Y < 0; N.pDown = Nav.Y > 0; } }
	PrevNav = Nav;
	// v0.13: the mouse and typing (menus only; UPFFlow decides)
	{
		float Mx = -1.f, My = -1.f;
		if (GetMousePosition(Mx, My)) { N.Mouse = FVector2D(Mx, My); N.bMouse = (N.Mouse - Prev.Mouse).SizeSquared() > 4.f; }
		N.pClick = WasInputKeyJustPressed(EKeys::LeftMouseButton); N.bLMB = IsInputKeyDown(EKeys::LeftMouseButton); N.rClick = WasInputKeyJustReleased(EKeys::LeftMouseButton); N.pRClick = WasInputKeyJustPressed(EKeys::RightMouseButton);
		N.Wheel = (WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1 : 0) - (WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1 : 0);
		N.pEsc = WasInputKeyJustPressed(EKeys::Escape); N.pBackspace = WasInputKeyJustPressed(EKeys::BackSpace); N.pEnter = WasInputKeyJustPressed(EKeys::Enter);
		const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
		static TArray<FKey> All; if (!All.Num()) EKeys::GetAllKeys(All);
		for (const FKey& K : All)
		{
			if (K.IsAxis1D() || K.IsAxis2D() || K.IsAxis3D() || !WasInputKeyJustPressed(K)) continue;
			if (K.IsGamepadKey()) { N.bPadUsed = true; continue; }
			if (K.IsMouseButton()) continue;
			N.bKeyUsed = true;
			if (K == EKeys::SpaceBar) { N.Typed.Add(TEXT(' ')); continue; }
			const uint32 *Kc = nullptr, *Cc = nullptr; FInputKeyManager::Get().GetCodesFromKey(K, Kc, Cc);
			if (Cc && *Cc > 32 && *Cc < 0x250) N.Typed.Add(bShift ? FChar::ToUpper(TCHAR(*Cc)) : FChar::ToLower(TCHAR(*Cc)));
		}
		if (FVector2D(StickX, StickY).SizeSquared() > 0.1f) N.bPadUsed = true;
	}
	// test only: an off-screen film (-pfgkreel, -pfreel) or -pfnopad takes no input (a pad in use elsewhere on this PC, e.g.
	// the owner playing, reached the hidden run: his Start paused a reel mid-scene)
	static const bool bDeaf = FParse::Param(FCommandLine::Get(), TEXT("pfnopad")) || FParse::Param(FCommandLine::Get(), TEXT("pfgkreel")) || FParse::Param(FCommandLine::Get(), TEXT("pfreel"));
	if (bDeaf) N = FPFPadState();
	Pad = N;
	if (N.pA || N.pB || N.pStart || N.pUp || N.pDown || N.pLeft || N.pRight)
		UE_LOG(LogPF, Log, TEXT("PF input A%d B%d Start%d U%d D%d L%d R%d (player input %s)"), N.pA, N.pB, N.pStart, N.pUp, N.pDown, N.pLeft, N.pRight,
			PlayerInput ? *PlayerInput->GetClass()->GetName() : TEXT("none"));
	if (UPFFlow* Flow = UPFFlow::Get(this)) { const PFFrame25::FPart Part(PFFrame25::Tick); Flow->Tick(PFFrame25::Steady(Dt), Pad); }   // v0.25.1 pace25
}

// ------------------------------------------------------------------------------------------------ HUD: draws the whole game (pitch, sprites, HUD, menus)
APFHUD::APFHUD()
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> M(TEXT("/Game/PF/M_PFSprite.M_PFSprite"));
	if (M.Succeeded()) SpriteMat = M.Object;
}

// v0.21.3 -pfperf (test only): every 5 s the frame times (average, the slowest 1 in 100, the slowest) and the memory held, in the log
static void PerfLine()
{
	static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("pfperf")); if (!bOn) return;
	static double Last = 0., From = 0.; static TArray<float> Ms; const double Now = FPlatformTime::Seconds();
	if (Last > 0.) Ms.Add(float((Now - Last) * 1000.)); else From = Now;
	Last = Now; if (Now - From < 5. || Ms.Num() < 2) return;
	Ms.Sort(); float Sum = 0.f; for (float M : Ms) Sum += M;
	const FPlatformMemoryStats St = FPlatformMemory::GetStats();
	UE_LOG(LogPF, Display, TEXT("PFPERF %d frames: average %.2f ms, 1 in 100 %.2f ms, slowest %.2f ms; memory %.2f GB (most %.2f GB)"), Ms.Num(), Sum / Ms.Num(), Ms[FMath::Min(Ms.Num() - 1, Ms.Num() * 99 / 100)], Ms.Last(), St.UsedPhysical / 1073741824., St.PeakUsedPhysical / 1073741824.);
	Ms.Reset(); From = Now;
}

void APFHUD::DrawHUD()
{
	Super::DrawHUD();
	PerfLine();
	if (UPFFlow* Flow = UPFFlow::Get(this)) { Flow->FrameNote(); Flow->Draw(Canvas, SpriteMat); }
}

// ------------------------------------------------------------------------------------------------ game mode
APFGameMode::APFGameMode()
{
	PlayerControllerClass = APFPlayerController::StaticClass();
	HUDClass = APFHUD::StaticClass();
	DefaultPawnClass = nullptr;
}

void APFGameMode::BeginPlay()
{
	Super::BeginPlay();
	// noworld26 (not rendering the empty 3D world behind the canvas) shipped on in v0.26.0 and made the finished game wait longer between pictures
	// (4.6 ms a picture; 3.4 with the world rendered; v0.25.1 4.1), though the editor build gained: off from v0.26.1, -pfhideworld26 tries it
	if (FParse::Param(FCommandLine::Get(), TEXT("pfhideworld26"))) if (UGameViewportClient* Vc = GetWorld() ? GetWorld()->GetGameViewport() : nullptr) Vc->bDisableWorldRendering = true;
	if (UPFFlow* Flow = UPFFlow::Get(this)) Flow->Begin(GetWorld());
}
