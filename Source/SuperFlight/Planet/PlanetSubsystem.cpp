#include "PlanetSubsystem.h"
#include "PlanetActor.h"
#include "PlanetSettings.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "Kismet/GameplayStatics.h"

void UPlanetSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	const AGameModeBase* GameMode = World.GetAuthGameMode();
	if (!GameMode)
	{
		return;
	}
	if (!UGameplayStatics::HasOption(GameMode->OptionsString, TEXT("planet")))
	{
		const UPlanetSettings& Settings = UPlanetSettings::Reload();
		if (Settings.bStartOnPlay && UWorld::RemovePIEPrefix(World.GetOutermost()->GetName()) == Settings.StartFromMap.GetLongPackageName())
		{
			UGameplayStatics::OpenLevel(&World, TEXT("/Engine/Maps/Entry"), true, FString::Printf(TEXT("planet?game=%s"), *GameMode->GetClass()->GetPathName()));
		}
		return;
	}

	Planet = World.SpawnActor<APlanetActor>();
	GenerateCommand = MakeUnique<FAutoConsoleCommand>(
		TEXT("SuperFlight.Island.Generate"),
		TEXT("Read Config/DefaultPlanet.ini and the island preset again, and rebuild the island."),
		FConsoleCommandDelegate::CreateUObject(this, &UPlanetSubsystem::GenerateIsland));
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

void UPlanetSubsystem::GenerateIsland()
{
	if (Planet)
	{
		Planet->GenerateIsland();
	}
}
