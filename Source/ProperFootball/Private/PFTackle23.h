#pragma once
#include "CoreMinimal.h"

// v0.23 (PFTackle23.cpp): the tackling moves of the player_tk23 sheet: the poke, the block, the slide and the fall with their get-ups, the hop, the jolt
struct FPFPlayer;
namespace PFTackle23 { bool On(); bool Drawn(FName Pose); float Flat(const FPFPlayer& Pl); }
