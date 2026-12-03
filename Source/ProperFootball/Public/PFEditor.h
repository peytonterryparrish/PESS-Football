// v0.13 EDITOR (L'ATELIER): the game's own screens for the edit layer (PFEdit.h): any nation, player and sticker.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PFWorld.h"
#include "PFEditor.generated.h"

class UCanvas;
class UPFFlow;
struct FPFPadState;
struct FPFMenuItem;

enum class EPFEdScreen : uint8 { Home, Nations, Nation, Squad, Player, Sticker, Import, Message };

UCLASS()
class PROPERFOOTBALL_API UPFEditor : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	static UPFEditor* Get(const UObject* Ctx);
	void Enter();
	void Tick(float Dt, const FPFPadState& Pad);
	void Draw(UCanvas* C);
	EPFEdScreen Screen = EPFEdScreen::Home;
	int32 Sel = 0, Nation = 8, Player = 9;   // Player 0..21

private:
	FString Msg, Msg2; EPFEdScreen MsgNext = EPFEdScreen::Home;
	FString Sure; float SureT = 0.f;         // a reset has to be pressed twice
	UPFFlow* F() const;
	TArray<FPFMenuItem> Items();
	void Say(const FString& A, const FString& B, EPFEdScreen Next) { Msg = A; Msg2 = B; MsgNext = Next; Screen = EPFEdScreen::Message; Sel = 0; }
	FString NId() const; FString NPath() const; FString PPath() const; FString SPath() const;
	void Cycle(const FString& Path, const TCHAR* Key, const FString& Now, int32 D);     // the next picture in the Images folder
	bool Twice(const FString& What);
};
