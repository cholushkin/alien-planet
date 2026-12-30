#pragma once

#include "CoreMinimal.h"
#include "DynamicMesh/DynamicMesh3.h"

class FPlanetTerrain;

struct FTerrainMesh
{
	TArray<FVector> Positions;
	TArray<FVector3f> Normals;
	TArray<FIntVector> Triangles;
	TArray<FVector3f> FaceNormals;
	TArray<FVector4f> FaceColors;
};

namespace TerrainMesher
{
	constexpr int32 ChunkVoxels = 32;

	FTerrainMesh Build(const FPlanetTerrain& Terrain, const FVector& Origin, double VoxelSize);
	UE::Geometry::FDynamicMesh3 ToDynamicMesh(const FTerrainMesh& Source, double Scale);
	int64 GetMemory(const UE::Geometry::FDynamicMesh3& Mesh);
}
