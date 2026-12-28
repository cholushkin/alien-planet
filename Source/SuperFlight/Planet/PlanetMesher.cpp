#include "PlanetMesher.h"
#include "PlanetField.h"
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

	const FIntVector CornerOffsets[8] = {
		{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0},
		{0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}
	};
}

FPlanetMeshData PlanetMesher::Build(const FPlanetField& Field, const FVector& Origin, double ChunkSize)
{
	constexpr int32 Points = ChunkVoxels + 3;
	const double Voxel = ChunkSize / ChunkVoxels;
	FPlanetMeshData Data;

	TArray<float> Values;
	Values.SetNumUninitialized(Points * Points * Points);
	auto PointIndex = [](int32 X, int32 Y, int32 Z) { return ((Z + 1) * Points + Y + 1) * Points + X + 1; };

	bool bHasRock = false;
	bool bHasAir = false;
	for (int32 Z = -1; Z <= ChunkVoxels + 1; ++Z)
	{
		for (int32 Y = -1; Y <= ChunkVoxels + 1; ++Y)
		{
			for (int32 X = -1; X <= ChunkVoxels + 1; ++X)
			{
				float Value = Field.Sample(Origin + FVector(X, Y, Z) * Voxel);
				if (FMath::Abs(Value) < 1e-4f)
				{
					Value = 1e-4f;
				}
				Values[PointIndex(X, Y, Z)] = Value;
				(Value < 0.f ? bHasRock : bHasAir) = true;
			}
		}
	}
	if (!bHasRock || !bHasAir)
	{
		return Data;
	}

	auto GridNormal = [&](const FIntVector& P)
	{
		return FVector3f(
			Values[PointIndex(P.X + 1, P.Y, P.Z)] - Values[PointIndex(P.X - 1, P.Y, P.Z)],
			Values[PointIndex(P.X, P.Y + 1, P.Z)] - Values[PointIndex(P.X, P.Y - 1, P.Z)],
			Values[PointIndex(P.X, P.Y, P.Z + 1)] - Values[PointIndex(P.X, P.Y, P.Z - 1)]);
	};

	TArray<int32> EdgeVertices;
	EdgeVertices.Init(INDEX_NONE, Points * Points * Points * 3);
	auto GetVertex = [&](FIntVector A, FIntVector B)
	{
		if (B.X < A.X || B.Y < A.Y || B.Z < A.Z)
		{
			Swap(A, B);
		}
		const int32 Axis = B.X != A.X ? 0 : (B.Y != A.Y ? 1 : 2);
		int32& Vertex = EdgeVertices[PointIndex(A.X, A.Y, A.Z) * 3 + Axis];
		if (Vertex == INDEX_NONE)
		{
			const float ValueA = Values[PointIndex(A.X, A.Y, A.Z)];
			const float ValueB = Values[PointIndex(B.X, B.Y, B.Z)];
			const float Alpha = FMath::Clamp(ValueA / (ValueA - ValueB), 0.001f, 0.999f);
			const FVector Position = FMath::Lerp(FVector(A), FVector(B), double(Alpha)) * Voxel;
			const FVector3f Normal = FMath::Lerp(GridNormal(A), GridNormal(B), Alpha).GetSafeNormal(UE_SMALL_NUMBER, FVector3f::UpVector);
			Vertex = Data.Positions.Add(Position);
			Data.Normals.Add(Normal);
			Data.Colors.Add(FVector4f(Field.GetColor(Origin + Position, Normal)));
		}
		return Vertex;
	};

	for (int32 Z = 0; Z < ChunkVoxels; ++Z)
	{
		for (int32 Y = 0; Y < ChunkVoxels; ++Y)
		{
			for (int32 X = 0; X < ChunkVoxels; ++X)
			{
				int32 Case = 0;
				for (int32 Corner = 0; Corner < 8; ++Corner)
				{
					const FIntVector P = FIntVector(X, Y, Z) + CornerOffsets[Corner];
					Case |= (Values[PointIndex(P.X, P.Y, P.Z)] < 0.f ? 1 : 0) << Corner;
				}
				for (uint64 Packed = FCubeTables::Triangles(Case); Packed != 0; Packed >>= 12)
				{
					int32 Vertices[3];
					for (int32 Index = 0; Index < 3; ++Index)
					{
						const uint8* Edge = FCubeTables::Edges()[(Packed >> (Index * 4)) & 0xf];
						Vertices[Index] = GetVertex(FIntVector(X, Y, Z) + CornerOffsets[Edge[0]], FIntVector(X, Y, Z) + CornerOffsets[Edge[1]]);
					}
					Data.Triangles.Emplace(Vertices[0], Vertices[1], Vertices[2]);
				}
			}
		}
	}

	Data.SkirtStart = Data.Triangles.Num();
	auto SharesBorder = [&](const FVector& A, const FVector& B)
	{
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			if (A[Axis] == B[Axis] && (A[Axis] == 0.0 || A[Axis] == ChunkSize))
			{
				return true;
			}
		}
		return false;
	};
	for (int32 TriangleIndex = 0; TriangleIndex < Data.SkirtStart; ++TriangleIndex)
	{
		const FIntVector Triangle = Data.Triangles[TriangleIndex];
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const int32 A = Triangle[Index];
			const int32 B = Triangle[(Index + 1) % 3];
			if (!SharesBorder(Data.Positions[A], Data.Positions[B]))
			{
				continue;
			}
			const int32 First = Data.Positions.Num();
			for (const int32 Source : { A, B, B, A })
			{
				const bool bLowered = Data.Positions.Num() - First >= 2;
				const FVector Position = Data.Positions[Source] - (bLowered ? FVector(Data.Normals[Source]) * Voxel * 1.5 : FVector::ZeroVector);
				const FVector3f Normal = Data.Normals[Source];
				const FVector4f Color = Data.Colors[Source];
				Data.Positions.Add(Position);
				Data.Normals.Add(Normal);
				Data.Colors.Add(Color);
			}
			Data.Triangles.Emplace(First + 1, First, First + 3);
			Data.Triangles.Emplace(First + 1, First + 3, First + 2);
		}
	}
	return Data;
}

FDynamicMesh3 PlanetMesher::ToDynamicMesh(const FPlanetMeshData& Data, double Scale)
{
	FDynamicMesh3 Mesh;
	Mesh.EnableAttributes();
	Mesh.Attributes()->EnablePrimaryColors();
	FDynamicMeshNormalOverlay* Normals = Mesh.Attributes()->PrimaryNormals();
	FDynamicMeshColorOverlay* Colors = Mesh.Attributes()->PrimaryColors();
	for (int32 Index = 0; Index < Data.Positions.Num(); ++Index)
	{
		Mesh.AppendVertex(Data.Positions[Index] * Scale);
		Normals->AppendElement(Data.Normals[Index]);
		Colors->AppendElement(Data.Colors[Index]);
	}
	for (const FIntVector& Triangle : Data.Triangles)
	{
		const FIndex3i Indices(Triangle.X, Triangle.Y, Triangle.Z);
		const int32 TriangleId = Mesh.AppendTriangle(Indices);
		if (TriangleId >= 0)
		{
			Normals->SetTriangle(TriangleId, Indices);
			Colors->SetTriangle(TriangleId, Indices);
		}
	}
	return Mesh;
}
