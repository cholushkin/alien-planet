#pragma once

#include "CoreMinimal.h"
#include "SynTex.h"
#include "IslandSynTex.generated.h"

class FPlanetTerrain;
class UMaterialInterface;
struct FTerrainMesh;

/** One SynTex geometry on the island. It is not part of the terrain, so terrain edits do not change it */
USTRUCT(BlueprintType)
struct FIslandSynTex
{
	GENERATED_BODY()

	/** Only for this list and the log */
	UPROPERTY(EditAnywhere, Category="Layer")
	FString Name;

	UPROPERTY(EditAnywhere, Category="Layer", meta=(ShowOnlyInnerProperties))
	FSynTexSettings SynTex;

	/** From the center of the island. The layer stands on the highest rock at this point */
	UPROPERTY(EditAnywhere, Category="Placement", meta=(Units="m"))
	FVector2D Position = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, Category="Placement", meta=(ClampMin="10", ClampMax="2000", Units="m"))
	float Width = 200.f;

	/** Height of black pixels */
	UPROPERTY(EditAnywhere, Category="Placement", meta=(ClampMin="1", ClampMax="1000", Units="m"))
	float Height = 80.f;

	/** How far walls continue below the ground point, so that they do not hang in the air on slopes */
	UPROPERTY(EditAnywhere, Category="Placement", meta=(ClampMin="0", ClampMax="500", Units="m"))
	float Foundation = 120.f;

	UPROPERTY(EditAnywhere, Category="Look")
	FLinearColor Color = FLinearColor(0.16f, 0.18f, 0.16f);

	/** Empty uses the island material */
	UPROPERTY(EditAnywhere, Category="Look")
	TObjectPtr<UMaterialInterface> Material;

	FTerrainMesh Build(const FPlanetTerrain& Terrain, FVector& OutOrigin) const;
};
