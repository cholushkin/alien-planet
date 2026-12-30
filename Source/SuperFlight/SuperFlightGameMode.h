// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SuperFlightGameMode.generated.h"

class UIslandPreset;
class UWorld;

/**
 *  Simple GameMode for a third person game
 */
UCLASS(abstract)
class ASuperFlightGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	
	/** Constructor */
	ASuperFlightGameMode();

	/** The island that is generated on Play */
	UPROPERTY(EditDefaultsOnly, Category="Planet")
	TSoftObjectPtr<UIslandPreset> IslandPreset = TSoftObjectPtr<UIslandPreset>(FSoftObjectPath(TEXT("/Game/Planet/IP_Default.IP_Default")));

	/** Play in this map opens the planet. Empty turns this off */
	UPROPERTY(EditDefaultsOnly, Category="Planet")
	TSoftObjectPtr<UWorld> OpenPlanetFrom = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/ThirdPerson/Lvl_ThirdPerson.Lvl_ThirdPerson")));

	/** Width of one hexagonal world tile. There is only one island so far, so this only changes what SuperFlight.Debug.Sectors draws */
	UPROPERTY(EditDefaultsOnly, Category="Planet", meta=(ClampMin="2600", Units="m"))
	float SectorWidth = 3072.f;

	/** Time for adding finished chunks */
	UPROPERTY(EditDefaultsOnly, Category="Planet", meta=(ClampMin="0.1", Units="ms"))
	float ApplyTimePerFrame = 2.f;
};



