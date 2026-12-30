#include "PlanetSubsystem.h"
#include "PlanetActor.h"
#include "SuperFlightGameMode.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

void UPlanetSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	const ASuperFlightGameMode* GameMode = World.GetAuthGameMode<ASuperFlightGameMode>();
	if (!GameMode)
	{
		return;
	}
	if (!UGameplayStatics::HasOption(GameMode->OptionsString, TEXT("planet")))
	{
		if (UWorld::RemovePIEPrefix(World.GetOutermost()->GetName()) == GameMode->OpenPlanetFrom.GetLongPackageName())
		{
			UGameplayStatics::OpenLevel(&World, TEXT("/Engine/Maps/Entry"), true, FString::Printf(TEXT("planet?game=%s"), *GameMode->GetClass()->GetPathName()));
		}
		return;
	}

	Planet = World.SpawnActor<APlanetActor>();
	GenerateCommand = MakeUnique<FAutoConsoleCommand>(
		TEXT("SuperFlight.Island.Generate"),
		TEXT("Rebuild the island after a change. Optional: a preset name from Content/Planet and a seed, for example IP_Default 5."),
		FConsoleCommandWithArgsDelegate::CreateUObject(this, &UPlanetSubsystem::GenerateIsland));
}

void UPlanetSubsystem::Deinitialize()
{
	GenerateCommand.Reset();
	Planet = nullptr;
	Super::Deinitialize();
}

double UPlanetSubsystem::SampleTerrain(const FVector& Position) const
{
	return Planet ? Planet->SampleTerrain(Position) : TNumericLimits<double>::Max();
}

void UPlanetSubsystem::GenerateIsland(const TArray<FString>& Arguments)
{
	FString PresetName;
	TOptional<int32> Seed;
	for (const FString& Argument : Arguments)
	{
		if (Argument.IsNumeric())
		{
			Seed = FCString::Atoi(*Argument);
		}
		else
		{
			PresetName = Argument;
		}
	}
	if (Planet)
	{
		Planet->GenerateIsland(PresetName, Seed);
	}
}
