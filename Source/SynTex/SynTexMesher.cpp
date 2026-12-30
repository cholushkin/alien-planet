#include "SynTex.h"
#include "Generators/MarchingCubes.h"

namespace
{
	struct FCubeTables : UE::Geometry::FMarchingCubes
	{
		static const uint8 (&Edges())[12][2] { return EdgeIndices; }
		static uint64 Triangles(int32 Case) { return TriTable[Case]; }
	};

	const FIntVector CubeCorners[8] = {
		{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0},
		{0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}
	};
}

FSynTexMesh SynTex::BuildMesh(const FSynTexField& Field, int32 GridSize, const FVector& Size, double Foundation)
{
	FSynTexMesh Mesh;
	if (Field.IsEmpty() || GridSize < 1)
	{
		return Mesh;
	}

	TArray<int32> Heights;
	Heights.Reserve(GridSize * GridSize);
	for (int32 Index = 0; Index < GridSize * GridSize; ++Index)
	{
		const float Value = Field.Get(Index % GridSize * Field.Width / GridSize, Index / GridSize * Field.Height / GridSize);
		Heights.Add(FMath::RoundToInt32((1.f - Value) * GridSize));
	}
	auto IsSolid = [&](const FIntVector& P)
	{
		if (P.X < 0 || P.Y < 0 || P.X >= GridSize || P.Y >= GridSize || P.Z < -1)
		{
			return false;
		}
		const int32 Height = Heights[P.Y * GridSize + P.X];
		return Height > 0 && P.Z < Height;
	};

	const FVector Cell = Size / GridSize;
	TMap<FIntVector, int32> Vertices;
	auto VertexBetween = [&](const FIntVector& A, const FIntVector& B)
	{
		const FIntVector Middle = A + B;
		if (const int32* Known = Vertices.Find(Middle))
		{
			return *Known;
		}
		const double Z = Middle.Z <= -2 ? -Foundation : (Middle.Z + 1) * 0.5 * Cell.Z;
		return Vertices.Add(Middle, Mesh.Positions.Emplace((Middle.X - GridSize + 1) * 0.5 * Cell.X, (Middle.Y - GridSize + 1) * 0.5 * Cell.Y, Z));
	};

	for (int32 Y = -1; Y < GridSize; ++Y)
	{
		for (int32 X = -1; X < GridSize; ++X)
		{
			for (int32 Z = -2; Z < GridSize; ++Z)
			{
				const FIntVector Corner(X, Y, Z);
				int32 Case = 0;
				for (int32 Index = 0; Index < 8; ++Index)
				{
					Case |= (IsSolid(Corner + CubeCorners[Index]) ? 1 : 0) << Index;
				}
				for (uint64 Packed = FCubeTables::Triangles(Case); Packed != 0; Packed >>= 12)
				{
					FIntVector Triangle;
					for (int32 Index = 0; Index < 3; ++Index)
					{
						const uint8* Edge = FCubeTables::Edges()[(Packed >> (Index * 4)) & 0xf];
						Triangle[Index] = VertexBetween(Corner + CubeCorners[Edge[0]], Corner + CubeCorners[Edge[1]]);
					}
					Mesh.Triangles.Add(Triangle);
				}
			}
		}
	}
	return Mesh;
}
