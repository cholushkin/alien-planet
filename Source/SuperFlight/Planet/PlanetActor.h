#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PlanetActor.generated.h"

class FPlanetTerrain;
class ASuperFlightGameMode;
class FTerrainStreaming;
class UCanvas;
class UDirectionalLightComponent;
class UIslandPreset;
class UExponentialHeightFogComponent;
class UMaterialInterface;
class UOceanMindComponent;
class UOceanSurfaceComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;

UCLASS()
class APlanetActor : public AActor
{
	GENERATED_BODY()

public:
	APlanetActor();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	void GenerateIsland(const FString& PresetName = FString(), TOptional<int32> Seed = {});
	float SampleTerrain(const FVector& Position) const;

	UPROPERTY(VisibleAnywhere, Category="Ocean")
	TObjectPtr<UOceanSurfaceComponent> Ocean;

	UPROPERTY(VisibleAnywhere, Category="Ocean")
	TObjectPtr<UOceanMindComponent> OceanMind;

	UPROPERTY(EditAnywhere, Category="Testing", meta=(ClampMin="1"))
	float BoostMultiplier = 20.f;

private:
	const ASuperFlightGameMode& GetSettings() const;
	void CreateSkyAndLight();
	void PlacePlayer();
	void KeepPlayerOutOfRock();
	void UpdateBoost();
	void UpdateSurroundings(const FVector& Viewer);
	void DrawInfo(UCanvas* Canvas, APlayerController* PlayerController);
	FVector GetViewer() const;

	UPROPERTY(Transient)
	TObjectPtr<const UIslandPreset> Preset;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> TerrainMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY(Transient)
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(Transient)
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;

	UPROPERTY(Transient)
	TObjectPtr<UExponentialHeightFogComponent> Fog;

	TSharedPtr<const FPlanetTerrain> Terrain;
	TSharedPtr<const FPlanetTerrain> NextTerrain;
	TSharedPtr<FTerrainStreaming> Streaming;
	FDelegateHandle DrawHandle;
	FString IslandName;
	TOptional<FVector> LastViewer;
	float NormalFlySpeed = 0.f;
	float NormalAcceleration = 0.f;
	bool bBoosting = false;
	bool bUnderwater = true;
};
