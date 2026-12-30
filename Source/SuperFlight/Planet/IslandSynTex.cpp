#include "IslandSynTex.h"
#include "PlanetTerrain.h"
#include "TerrainMesher.h"

FTerrainMesh FIslandSynTex::Build(const FPlanetTerrain& Terrain, FVector& OutOrigin) const
{
	OutOrigin = FVector(Position, Terrain.FindGround(Position));
	FSynTexMesh Source = ::SynTex::BuildMesh(::SynTex::Generate(SynTex), FMath::Clamp(SynTex.GridSize, 8, 128), FVector(Width, Width, Height), Foundation);

	FTerrainMesh Mesh;
	Mesh.Positions = MoveTemp(Source.Positions);
	Mesh.Triangles = MoveTemp(Source.Triangles);
	Mesh.FaceColors.Init(FVector4f(Color), Mesh.Triangles.Num());
	Mesh.FaceNormals.Reserve(Mesh.Triangles.Num());
	for (const FIntVector& Triangle : Mesh.Triangles)
	{
		const FVector& A = Mesh.Positions[Triangle.X];
		Mesh.FaceNormals.Add(FVector3f((Mesh.Positions[Triangle.Z] - A) ^ (Mesh.Positions[Triangle.Y] - A)).GetSafeNormal(UE_SMALL_NUMBER, FVector3f::UpVector));
	}
	return Mesh;
}
