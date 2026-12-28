#pragma once

#include "CoreMinimal.h"
#include "DynamicMesh/DynamicMesh3.h"

class FPlanetField;

struct FPlanetMeshData
{
	TArray<FVector> Positions;
	TArray<FVector3f> Normals;
	TArray<FVector4f> Colors;
	TArray<FIntVector> Triangles;
	int32 SkirtStart = 0;
};

namespace PlanetMesher
{
	constexpr int32 ChunkVoxels = 32;

	FPlanetMeshData Build(const FPlanetField& Field, const FVector& Origin, double ChunkSize);
	UE::Geometry::FDynamicMesh3 ToDynamicMesh(const FPlanetMeshData& Data, double Scale);
}
