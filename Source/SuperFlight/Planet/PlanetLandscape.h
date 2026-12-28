#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "PlanetLandscape.generated.h"

class FPlanetField;
class UCanvas;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInterface;
class UOceanMindComponent;
class UOceanSurfaceComponent;
class UPlanetChunkComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UTexture2D;
struct FPlanetChunk;
struct FPlanetStreaming;

UCLASS()
class APlanetLandscape : public AActor
{
	GENERATED_BODY()

public:
	APlanetLandscape();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category="Planet")
	int32 Seed = 1;

	UPROPERTY(EditAnywhere, Category="Planet", meta=(ClampMin="1", ClampMax="64"))
	int32 Columns = 12;

	UPROPERTY(EditAnywhere, Category="Planet", meta=(ClampMin="2", ClampMax="64"))
	int32 Rows = 14;

	UPROPERTY(EditAnywhere, Category="Streaming", meta=(ClampMin="1000", Units="m"))
	float ViewDistance = 12000.f;

	UPROPERTY(EditAnywhere, Category="Streaming", meta=(ClampMin="100", Units="m"))
	float SeabedViewDistance = 1500.f;

	UPROPERTY(EditAnywhere, Category="Streaming", meta=(ClampMin="2", ClampMax="8"))
	float DetailDistance = 3.f;

	UPROPERTY(EditAnywhere, Category="Streaming", meta=(ClampMin="0", ClampMax="5"))
	int32 MaxShadowLevel = 3;

	UPROPERTY(EditAnywhere, Category="Streaming", meta=(ClampMin="0.5", Units="ms"))
	float MeshCreationTimePerFrame = 3.f;

	UPROPERTY(EditAnywhere, Category="Look")
	TObjectPtr<UMaterialInterface> TerrainMaterial;

	UPROPERTY(VisibleAnywhere, Category="Look")
	TObjectPtr<UOceanSurfaceComponent> Ocean;

	UPROPERTY(VisibleAnywhere, Category="Look")
	TObjectPtr<UOceanMindComponent> OceanMind;

	UPROPERTY(EditAnywhere, Category="Look")
	bool bCreateSkyAndLight = true;

	UPROPERTY(EditAnywhere, Category="Testing")
	bool bPlacePlayer = true;

	UPROPERTY(EditAnywhere, Category="Testing", meta=(ClampMin="1"))
	float BoostMultiplier = 20.f;

	void JumpFullLap(int32 X, int32 Y);

private:
	void CreateMaterials();
	void CreateSkyAndLight();
	void PlacePlayer();
	void UpdateRoots(const FVector& Viewer);
	void UpdateChunk(FPlanetChunk& Chunk, const FVector& Viewer, TArray<TSharedPtr<FPlanetChunk>>& ToBuild);
	void ShowChunk(FPlanetChunk& Chunk, bool bShow);
	void MoveChunk(FPlanetChunk& Chunk, const FVector& Shift);
	void DestroyChunk(FPlanetChunk& Chunk);
	void StartBuilding(TArray<TSharedPtr<FPlanetChunk>>& ToBuild);
	void FinishBuilding();
	void UpdateSurroundings(const FVector& Viewer);
	void UpdateTestControls();
	void KeepPlayerOutOfRock();
	void CreateMap();
	void DrawDebugShapes(const FVector& Viewer) const;
	void DrawLabels(UCanvas* Canvas) const;
	void ForEachShownChunk(TFunctionRef<void(const FPlanetChunk&)> Visit) const;
	void DrawInfo(UCanvas* Canvas, APlayerController* PlayerController);
	FVector GetViewer() const;

	UPROPERTY(Transient)
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY(Transient)
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(Transient)
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;

	UPROPERTY(Transient)
	TObjectPtr<UExponentialHeightFogComponent> Fog;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MapTexture;

	TSharedPtr<const FPlanetField> Field;
	TSharedPtr<FPlanetStreaming> Streaming;
	FDelegateHandle DrawHandle;
	FVector LastViewer = FVector(TNumericLimits<double>::Max());
	FVector StreamingViewer = FVector::ZeroVector;
	float EffectiveViewDistance = 0.f;
	float NormalFlySpeed = 0.f;
	float NormalAcceleration = 0.f;
	bool bBoosting = false;
	bool bUnderwater = false;
};

UCLASS()
class UPlanetPreviewSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
};
