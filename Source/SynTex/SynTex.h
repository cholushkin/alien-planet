#pragma once

#include "CoreMinimal.h"
#include "SynTex.generated.h"

class UTexture2D;

UENUM(BlueprintType)
enum class ESynTexAlgorithm : uint8
{
	WaveFunctionCollapse UMETA(DisplayName="WFC")
};

/** Grayscale image. 0 is black, 1 is white */
USTRUCT()
struct FSynTexField
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Width = 0;

	UPROPERTY()
	int32 Height = 0;

	UPROPERTY()
	TArray<float> Values;

	bool IsEmpty() const { return Values.IsEmpty(); }
	float Get(int32 X, int32 Y) const { return Values[Y * Width + X]; }
};

USTRUCT(BlueprintType)
struct SYNTEX_API FSynTexSettings
{
	GENERATED_BODY()

	/** Small sample image. Black becomes the tallest geometry, white stays empty */
	UPROPERTY(EditAnywhere, Category="SynTex")
	TObjectPtr<UTexture2D> Texture;

	UPROPERTY(EditAnywhere, Category="SynTex")
	ESynTexAlgorithm Algorithm = ESynTexAlgorithm::WaveFunctionCollapse;

	/** Pixels copied from the texture as one piece. At most half of the texture is used */
	UPROPERTY(EditAnywhere, Category="SynTex", meta=(ClampMin="2", ClampMax="64"))
	int32 TileSize = 16;

	/** Width and height of the generated image in pixels */
	UPROPERTY(EditAnywhere, Category="SynTex", meta=(ClampMin="8", ClampMax="256"))
	int32 ImageSize = 32;

	/** 0 follows the island seed */
	UPROPERTY(EditAnywhere, Category="SynTex", meta=(ClampMin="0"))
	int32 Seed = 0;

	/** Removes everything outside a circle */
	UPROPERTY(EditAnywhere, Category="SynTex")
	bool bMask = true;

	/** Part of the image width */
	UPROPERTY(EditAnywhere, Category="SynTex", meta=(ClampMin="0.1", ClampMax="0.8", EditCondition="bMask"))
	float MaskRadius = 0.4f;

	/** Part of the mask radius where geometry gets lower */
	UPROPERTY(EditAnywhere, Category="SynTex", meta=(ClampMin="0.01", ClampMax="0.5", EditCondition="bMask"))
	float MaskSoftness = 0.2f;

	/** Marching cubes cells along each side. Does not depend on the voxel size of the island */
	UPROPERTY(EditAnywhere, Category="SynTex", meta=(ClampMin="8", ClampMax="128"))
	int32 GridSize = 32;

	/** Copy of the texture, because packaged textures cannot be read. Updated on every save */
	UPROPERTY()
	FSynTexField Pattern;

	void LoadPattern();
};

struct FSynTexMesh
{
	TArray<FVector> Positions;
	TArray<FIntVector> Triangles;
};

namespace SynTex
{
	SYNTEX_API FSynTexField Generate(const FSynTexSettings& Settings);

	/** Centered on the origin and closed on all sides. Geometry starts at Z = -Foundation and black reaches Size.Z */
	SYNTEX_API FSynTexMesh BuildMesh(const FSynTexField& Field, int32 GridSize, const FVector& Size, double Foundation);
}
