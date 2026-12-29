#pragma once

#include "CoreMinimal.h"
#include "Components/DynamicMeshComponent.h"
#include "OceanRockMap.h"
#include "OceanSpheres.h"
#include "OceanWaves.h"
#include "Tasks/Task.h"
#include "OceanSurfaceComponent.generated.h"

class FPlanetTerrain;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;

UCLASS()
class UOceanSurfaceComponent : public UDynamicMeshComponent
{
	GENERATED_BODY()

public:
	UOceanSurfaceComponent();

	void Start(const TSharedRef<const FPlanetTerrain>& InTerrain);
	void SetTerrain(const TSharedRef<const FPlanetTerrain>& InTerrain);
	void UpdateSurface(const FVector2D& Viewer, const FVector& Camera, const TArray<FOceanSphere>& InSpheres);
	double GetWaterHeight(const FVector2D& Position) const;
	double GetRockDistance(const FVector2D& Position) const { return RockMap.Sample(Position); }
	bool IsUnderwater() const { return bUnderwater; }
	void DrawDebug(const FVector2D& Viewer) const;

	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

	UPROPERTY(EditAnywhere, Category="Ocean")
	TObjectPtr<UMaterialInterface> SurfaceMaterial;

	UPROPERTY(EditAnywhere, Category="Ocean")
	TObjectPtr<UMaterialInterface> BelowMaterial;

	UPROPERTY(EditAnywhere, Category="Ocean", meta=(ClampMin="0", Units="m"))
	float SwellHeight = 1.f;

	UPROPERTY(EditAnywhere, Category="Ocean", meta=(ClampMin="0", Units="m"))
	float ChopHeight = 0.25f;

	UPROPERTY(EditAnywhere, Category="Ocean", meta=(ClampMin="0", Units="m"))
	float SyncHeight = 3.f;

	UPROPERTY(EditAnywhere, Category="Ocean", meta=(ClampMin="0", Units="m"))
	float RippleHeight = 0.07f;

	UPROPERTY(EditAnywhere, Category="Ocean", meta=(ClampMin="0", ClampMax="0.9"))
	float Sharpness = 0.6f;

	UPROPERTY(EditAnywhere, Category="Ocean", meta=(ClampMin="0"))
	float WaveSpeed = 0.7f;

	UPROPERTY(EditAnywhere, Category="Ocean|Angry", meta=(ClampMin="0", Units="m"))
	float AngrySwellHeight = 4.5f;

	UPROPERTY(EditAnywhere, Category="Ocean|Angry", meta=(ClampMin="0", Units="m"))
	float AngryChopHeight = 1.5f;

	UPROPERTY(EditAnywhere, Category="Ocean|Angry", meta=(ClampMin="0", Units="m"))
	float AngryRippleHeight = 0.15f;

	UPROPERTY(EditAnywhere, Category="Ocean|Angry", meta=(ClampMin="0", ClampMax="0.9"))
	float AngrySharpness = 0.9f;

	UPROPERTY(EditAnywhere, Category="Ocean|Angry", meta=(ClampMin="0"))
	float PulseRings = 2.f;

	UPROPERTY(EditAnywhere, Category="Ocean|Angry", meta=(ClampMin="0.2", Units="s"))
	float PulseTime = 2.f;

	UPROPERTY(EditAnywhere, Category="Ocean|Watching", meta=(ClampMin="0", Units="m"))
	float WatchingHeight = 0.3f;

	UPROPERTY(EditAnywhere, Category="Ocean|Watching", meta=(ClampMin="0", ClampMax="1"))
	float EyeRing = 0.7f;

	UPROPERTY(EditAnywhere, Category="Ocean|Sync", meta=(ClampMin="0.2", Units="s"))
	float BeatTime = 2.f;

private:
	void UpdateRockMap(const FVector2D& Viewer);
	void UseRockMap(FOceanRockMap&& Map);
	FOceanWaveShape GetShape(const FVector2D& Position) const;
	void SendWaves(const FVector2D& Origin, double Time);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Surface;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Below;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> WaveTexture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> RockTexture;

	TSharedPtr<const FPlanetTerrain> Terrain;
	FOceanWaves Waves;
	FOceanWaveMoods Moods;
	TArray<FOceanSphere> Spheres;
	FOceanRockMap RockMap;
	UE::Tasks::TTask<FOceanRockMap> RockMapTask;
	double LastTime = 0.0;
	bool bRockMapOutdated = false;
	bool bUnderwater = false;
};
