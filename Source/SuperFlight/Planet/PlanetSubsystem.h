#pragma once

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Subsystems/WorldSubsystem.h"
#include "PlanetSubsystem.generated.h"

class APlanetActor;

UCLASS()
class UPlanetSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;

	/** Meters. Negative is rock, positive is air or water */
	double SampleTerrain(const FVector& Position) const;
	void GenerateIsland(const TArray<FString>& Arguments);
	bool HasPlanet() const { return Planet != nullptr; }

private:
	UPROPERTY(Transient)
	TObjectPtr<APlanetActor> Planet;

	TUniquePtr<FAutoConsoleCommand> GenerateCommand;
};
