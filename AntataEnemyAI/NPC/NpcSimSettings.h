#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "NpcSimSettings.generated.h"

/** Project Settings > Game > Antata NPC Simulation. World-wide knobs for UNpcSimulationSubsystem. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Antata NPC Simulation"))
class ANTATA_API UNpcSimSettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	UNpcSimSettings() { CategoryName = TEXT("Game"); }
	static const UNpcSimSettings* Get() { return GetDefault<UNpcSimSettings>(); }

	// ---- Population caps per tier (the number of NPCs allowed in each LOD) ----
	/** Nearest NPCs get Full until this many; the rest are demoted. NPCs forced Full (combat, quest) ignore the cap. */
	UPROPERTY(Config, EditAnywhere, Category = "LOD", meta = (ClampMin = 0)) int32 MaxFull = 10;
	UPROPERTY(Config, EditAnywhere, Category = "LOD", meta = (ClampMin = 0)) int32 MaxReduced = 30;
	/** Abstract NPCs are pure data (no pawn cost); this can be large. Beyond it NPCs go Dormant. */
	UPROPERTY(Config, EditAnywhere, Category = "LOD", meta = (ClampMin = 0)) int32 MaxAbstract = 300;
	/** Seconds between LOD re-assignments. */
	UPROPERTY(Config, EditAnywhere, Category = "LOD", meta = (ClampMin = 0.1)) float LodEvalInterval = 0.5f;
	/** Moving to a farther tier needs distance > threshold x (1 + this). Stops flicker at borders. */
	UPROPERTY(Config, EditAnywhere, Category = "LOD", meta = (ClampMin = 0, ClampMax = 1)) float Hysteresis = 0.15f;

	// ---- Scheduler ----
	/** Max Reduced/Abstract brain steps per frame (round-robin). Full brains always step. */
	UPROPERTY(Config, EditAnywhere, Category = "Scheduler", meta = (ClampMin = 1)) int32 MaxStepsPerFrame = 24;

	// ---- Clock (drives routines) ----
	UPROPERTY(Config, EditAnywhere, Category = "Clock", meta = (ClampMin = 0, ClampMax = 24)) float StartGameHour = 8.f;
	/** 1 = a game hour per real minute (24 min days). 0 freezes the clock (drive it with SetGameHour). */
	UPROPERTY(Config, EditAnywhere, Category = "Clock", meta = (ClampMin = 0)) float GameHoursPerRealMinute = 1.f;
};
