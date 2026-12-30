#include "TerrainMesher.h"
#include "PlanetTerrain.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Generators/MarchingCubes.h"

using namespace UE::Geometry;

namespace
{
	struct FCubeTables : FMarchingCubes
	{
		static const uint8 (&Edges())[12][2] { return EdgeIndices; }
		static uint64 Triangles(int32 Case) { return TriTable[Case]; }
	};

	const FIntVector CubeCorners[8] = {
		{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0},
		{0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}
	};
}

FTerrainMesh TerrainMesher::Build(const FPlanetTerrain& Terrain, const FVector& Origin, double VoxelSize)
{
	constexpr int32 Points = ChunkVoxels + 3;
	constexpr float SmallestValue = 1e-4f;
	auto IndexOf = [](const FIntVector& P) { return ((P.Z + 1) * Points + P.Y + 1) * Points + P.X + 1; };

	FTerrainMesh Mesh;
	TArray<float> Values;
	Values.SetNumUninitialized(Points * Points * Points);
	bool bHasRock = false;
	bool bHasAir = false;
	for (int32 Z = -1; Z <= ChunkVoxels + 1; ++Z)
	{
		for (int32 Y = -1; Y <= ChunkVoxels + 1; ++Y)
		{
			for (int32 X = -1; X <= ChunkVoxels + 1; ++X)
			{
				const float Value = Terrain.Sample(Origin + FVector(X, Y, Z) * VoxelSize);
				Values[IndexOf({ X, Y, Z })] = FMath::Abs(Value) < SmallestValue ? SmallestValue : Value;
				(Value <= -SmallestValue ? bHasRock : bHasAir) = true;
			}
		}
	}
	if (!bHasRock || !bHasAir)
	{
		return Mesh;
	}

	auto NormalAt = [&](const FIntVector& P)
	{
		return FVector3f(
			Values[IndexOf({ P.X + 1, P.Y, P.Z })] - Values[IndexOf({ P.X - 1, P.Y, P.Z })],
			Values[IndexOf({ P.X, P.Y + 1, P.Z })] - Values[IndexOf({ P.X, P.Y - 1, P.Z })],
			Values[IndexOf({ P.X, P.Y, P.Z + 1 })] - Values[IndexOf({ P.X, P.Y, P.Z - 1 })]);
	};

	TArray<int32> EdgeVertices;
	EdgeVertices.Init(INDEX_NONE, Values.Num() * 3);
	auto VertexBetween = [&](FIntVector A, FIntVector B)
	{
		if (B.X < A.X || B.Y < A.Y || B.Z < A.Z)
		{
			Swap(A, B);
		}
		const int32 Axis = B.X != A.X ? 0 : (B.Y != A.Y ? 1 : 2);
		int32& Vertex = EdgeVertices[IndexOf(A) * 3 + Axis];
		if (Vertex == INDEX_NONE)
		{
			const float ValueA = Values[IndexOf(A)];
			const float Alpha = FMath::Clamp(ValueA / (ValueA - Values[IndexOf(B)]), 0.001f, 0.999f);
			const FVector Position = FMath::Lerp(FVector(A), FVector(B), double(Alpha)) * VoxelSize;
			const FVector3f Normal = FMath::Lerp(NormalAt(A), NormalAt(B), Alpha).GetSafeNormal(UE_SMALL_NUMBER, FVector3f::UpVector);
			Vertex = Mesh.Positions.Add(Position);
			Mesh.Normals.Add(Normal);
		}
		return Vertex;
	};

	auto AddTriangle = [&](const FIntVector& Triangle)
	{
		const FVector& A = Mesh.Positions[Triangle.X];
		const FVector& B = Mesh.Positions[Triangle.Y];
		const FVector& C = Mesh.Positions[Triangle.Z];
		const FVector3f Smooth = (Mesh.Normals[Triangle.X] + Mesh.Normals[Triangle.Y] + Mesh.Normals[Triangle.Z]).GetSafeNormal(UE_SMALL_NUMBER, FVector3f::UpVector);
		const FVector3f Normal = FVector3f((C - A) ^ (B - A)).GetSafeNormal(UE_SMALL_NUMBER, Smooth);
		Mesh.Triangles.Add(Triangle);
		Mesh.FaceNormals.Add(Normal);
		Mesh.FaceColors.Add(FVector4f(Terrain.GetColor(Origin + (A + B + C) / 3.0, Normal)));
	};

	for (int32 Z = 0; Z < ChunkVoxels; ++Z)
	{
		for (int32 Y = 0; Y < ChunkVoxels; ++Y)
		{
			for (int32 X = 0; X < ChunkVoxels; ++X)
			{
				const FIntVector Cell(X, Y, Z);
				int32 Case = 0;
				for (int32 Corner = 0; Corner < 8; ++Corner)
				{
					Case |= (Values[IndexOf(Cell + CubeCorners[Corner])] < 0.f ? 1 : 0) << Corner;
				}
				for (uint64 Packed = FCubeTables::Triangles(Case); Packed != 0; Packed >>= 12)
				{
					FIntVector Triangle;
					for (int32 Index = 0; Index < 3; ++Index)
					{
						const uint8* Edge = FCubeTables::Edges()[(Packed >> (Index * 4)) & 0xf];
						Triangle[Index] = VertexBetween(Cell + CubeCorners[Edge[0]], Cell + CubeCorners[Edge[1]]);
					}
					AddTriangle(Triangle);
				}
			}
		}
	}
	return Mesh;
}

FDynamicMesh3 TerrainMesher::ToDynamicMesh(const FTerrainMesh& Source, double Scale)
{
	FDynamicMesh3 Mesh;
	Mesh.EnableAttributes();
	Mesh.Attributes()->EnablePrimaryColors();
	FDynamicMeshNormalOverlay* Normals = Mesh.Attributes()->PrimaryNormals();
	FDynamicMeshColorOverlay* Colors = Mesh.Attributes()->PrimaryColors();
	for (const FVector& Position : Source.Positions)
	{
		Mesh.AppendVertex(Position * Scale);
	}
	for (int32 Index = 0; Index < Source.Triangles.Num(); ++Index)
	{
		const FIntVector& Triangle = Source.Triangles[Index];
		const int32 Added = Mesh.AppendTriangle(FIndex3i(Triangle.X, Triangle.Y, Triangle.Z));
		if (Added >= 0)
		{
			FIndex3i NormalElements;
			FIndex3i ColorElements;
			for (int32 Corner = 0; Corner < 3; ++Corner)
			{
				NormalElements[Corner] = Normals->AppendElement(Source.FaceNormals[Index]);
				ColorElements[Corner] = Colors->AppendElement(Source.FaceColors[Index]);
			}
			Normals->SetTriangle(Added, NormalElements);
			Colors->SetTriangle(Added, ColorElements);
		}
	}
	return Mesh;
}

int64 TerrainMesher::GetMemory(const FDynamicMesh3& Mesh)
{
	const int64 Vertices = int64(Mesh.MaxVertexID()) * sizeof(FVector3d);
	const int64 Triangles = int64(Mesh.MaxTriangleID()) * 2 * sizeof(FIndex3i);
	const int64 Edges = int64(Mesh.MaxEdgeID()) * sizeof(FDynamicMesh3::FEdge);
	return Vertices + Triangles + Edges + int64(Mesh.GetByteCount());
}
