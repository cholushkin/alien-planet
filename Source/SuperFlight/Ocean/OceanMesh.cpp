#include "OceanMesh.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"

using namespace UE::Geometry;

FDynamicMesh3 OceanMesh::Build(double FinestCell, double Scale)
{
	FDynamicMesh3 Mesh;
	Mesh.EnableAttributes();
	FDynamicMeshNormalOverlay* Normals = Mesh.Attributes()->PrimaryNormals();
	TMap<FIntPoint, int32> Vertices;

	auto AddPoint = [&](const FVector2D& Position)
	{
		Normals->AppendElement(FVector3f::UpVector);
		return Mesh.AppendVertex(FVector3d(Position.X, Position.Y, 0.0) * Scale);
	};
	auto GetVertex = [&](const FIntPoint& Point)
	{
		if (const int32* Vertex = Vertices.Find(Point))
		{
			return *Vertex;
		}
		return Vertices.Add(Point, AddPoint(FVector2D(Point) * FinestCell));
	};
	auto AddTriangle = [&](int32 A, int32 B, int32 C)
	{
		const FIndex3i Triangle(A, C, B);
		const int32 Id = Mesh.AppendTriangle(Triangle);
		if (Id >= 0)
		{
			Normals->SetTriangle(Id, Triangle);
		}
	};

	constexpr int32 Half = Cells / 2;
	for (int32 Level = 0; Level < Levels; ++Level)
	{
		const int32 Step = 1 << Level;
		const int32 Hole = Level > 0 ? Half / 2 : 0;
		for (int32 Y = -Half; Y < Half; ++Y)
		{
			for (int32 X = -Half; X < Half; ++X)
			{
				const bool bInsideX = X >= -Hole && X < Hole;
				const bool bInsideY = Y >= -Hole && Y < Hole;
				if (bInsideX && bInsideY)
				{
					continue;
				}
				const FIntPoint Corners[] = { FIntPoint(X, Y) * Step, FIntPoint(X + 1, Y) * Step, FIntPoint(X + 1, Y + 1) * Step, FIntPoint(X, Y + 1) * Step };
				int32 SplitEdge = INDEX_NONE;
				if (bInsideX && Y == Hole)
				{
					SplitEdge = 0;
				}
				else if (bInsideY && X == -Hole - 1)
				{
					SplitEdge = 1;
				}
				else if (bInsideX && Y == -Hole - 1)
				{
					SplitEdge = 2;
				}
				else if (bInsideY && X == Hole)
				{
					SplitEdge = 3;
				}

				const int32 First = FMath::Max(SplitEdge, 0);
				const int32 A = GetVertex(Corners[First]);
				const int32 B = GetVertex(Corners[(First + 1) % 4]);
				const int32 C = GetVertex(Corners[(First + 2) % 4]);
				const int32 D = GetVertex(Corners[(First + 3) % 4]);
				if (SplitEdge == INDEX_NONE)
				{
					AddTriangle(A, B, C);
					AddTriangle(A, C, D);
				}
				else
				{
					const int32 Middle = GetVertex((Corners[First] + Corners[(First + 1) % 4]) / 2);
					AddTriangle(Middle, B, C);
					AddTriangle(Middle, C, D);
					AddTriangle(Middle, D, A);
				}
			}
		}
	}

	const int32 Step = 1 << (Levels - 1);
	TArray<FIntPoint> Border;
	for (int32 Index = -Half; Index < Half; ++Index)
	{
		Border.Add(FIntPoint(Index, -Half) * Step);
	}
	for (int32 Index = -Half; Index < Half; ++Index)
	{
		Border.Add(FIntPoint(Half, Index) * Step);
	}
	for (int32 Index = Half; Index > -Half; --Index)
	{
		Border.Add(FIntPoint(Index, Half) * Step);
	}
	for (int32 Index = Half; Index > -Half; --Index)
	{
		Border.Add(FIntPoint(-Half, Index) * Step);
	}
	const double Stretch = BorderDistance / (Half * Step * FinestCell);
	TArray<int32> Outer;
	for (const FIntPoint& Point : Border)
	{
		Outer.Add(AddPoint(FVector2D(Point) * FinestCell * Stretch));
	}
	for (int32 Index = 0; Index < Border.Num(); ++Index)
	{
		const int32 Next = (Index + 1) % Border.Num();
		AddTriangle(GetVertex(Border[Index]), Outer[Index], Outer[Next]);
		AddTriangle(GetVertex(Border[Index]), Outer[Next], GetVertex(Border[Next]));
	}
	return Mesh;
}
