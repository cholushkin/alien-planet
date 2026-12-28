#include "PlanetField.h"
#include "PlanetMesher.h"
#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags PlanetTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetWrapTest, "SuperFlight.Planet.FieldWraps", PlanetTestFlags)
bool FPlanetWrapTest::RunTest(const FString& Parameters)
{
	for (const FIntPoint Layout : { FIntPoint(12, 14), FIntPoint(2, 2), FIntPoint(3, 4) })
	{
		const FPlanetField Field(1, Layout.X, Layout.Y);
		const FVector2D Size = Field.GetSize();
		FRandomStream Random(7);
		int32 Different = 0;
		int32 NearSurface = 0;
		for (int32 Index = 0; Index < 20000; ++Index)
		{
			FVector Position(Random.RandRange(0, int32(Size.X) - 1), Random.RandRange(0, int32(Size.Y) - 1), Random.RandRange(-200, 600));
			if (Index % 4 == 0)
			{
				Position.X = Random.RandRange(-40, 40);
			}
			if (Index % 4 == 1)
			{
				Position.Y = Random.RandRange(-40, 40);
			}
			const float Value = Field.Sample(Position);
			NearSurface += FMath::Abs(Value) < 20.f;
			for (const FVector2D Shift : { FVector2D(Size.X, 0.0), FVector2D(0.0, Size.Y), FVector2D(-3.0 * Size.X, 2.0 * Size.Y) })
			{
				Different += Field.Sample(Position + FVector(Shift, 0.0)) != Value;
			}
		}
		TestEqual(FString::Printf(TEXT("%dx%d: samples that differ after a full lap"), Layout.X, Layout.Y), Different, 0);
		TestTrue(TEXT("Samples include surface"), NearSurface > 500);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetSeamContinuityTest, "SuperFlight.Planet.NoStepAtSeam", PlanetTestFlags)
bool FPlanetSeamContinuityTest::RunTest(const FString& Parameters)
{
	const FPlanetField Field(1, 12, 14);
	const FVector2D Size = Field.GetSize();
	auto LargestStep = [&](double SeamX, double SeamY, bool bAlongX)
	{
		float Largest = 0.f;
		for (int32 Along = 0; Along < 9000; Along += 3)
		{
			for (int32 Z = -180; Z < 500; Z += 40)
			{
				const FVector A = bAlongX ? FVector(SeamX - 0.05, Along, Z) : FVector(Along, SeamY - 0.05, Z);
				const FVector B = bAlongX ? FVector(SeamX + 0.05, Along, Z) : FVector(Along, SeamY + 0.05, Z);
				Largest = FMath::Max(Largest, FMath::Abs(Field.Sample(A) - Field.Sample(B)));
			}
		}
		return Largest;
	};
	const float SeamX = LargestStep(Size.X, 0.0, true);
	const float SeamY = LargestStep(0.0, Size.Y, false);
	AddInfo(FString::Printf(TEXT("Largest change over 10 cm: X seam %.3f, Y seam %.3f"), SeamX, SeamY));
	TestTrue(TEXT("X seam is continuous"), SeamX < 1.f);
	TestTrue(TEXT("Y seam is continuous"), SeamY < 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetChunkSeamTest, "SuperFlight.Planet.ChunksMatchAtSeam", PlanetTestFlags)
bool FPlanetChunkSeamTest::RunTest(const FString& Parameters)
{
	const FPlanetField Field(1, 12, 14);
	const FVector2D Size = Field.GetSize();
	int32 Shared = 0;
	int32 Missing = 0;
	int32 WrongWinding = 0;
	int32 Triangles = 0;
	int32 Rejected = 0;

	auto BorderVertices = [](const FPlanetMeshData& Mesh, int32 Axis, double Plane)
	{
		TSet<FVector> Result;
		for (int32 Index = 0; Index < Mesh.SkirtStart; ++Index)
		{
			for (int32 Corner = 0; Corner < 3; ++Corner)
			{
				FVector Position = Mesh.Positions[Mesh.Triangles[Index][Corner]];
				if (Position[Axis] == Plane)
				{
					Position[Axis] = 0.0;
					Result.Add(Position);
				}
			}
		}
		return Result;
	};
	auto Compare = [&](const FVector& Before, const FVector& After, int32 Axis, double ChunkSize)
	{
		const FPlanetMeshData A = PlanetMesher::Build(Field, Before, ChunkSize);
		const FPlanetMeshData B = PlanetMesher::Build(Field, After, ChunkSize);
		const TSet<FVector> VerticesA = BorderVertices(A, Axis, ChunkSize);
		const TSet<FVector> VerticesB = BorderVertices(B, Axis, 0.0);
		Shared += VerticesA.Intersect(VerticesB).Num();
		Missing += VerticesA.Difference(VerticesB).Num() + VerticesB.Difference(VerticesA).Num();

		for (int32 Index = 0; Index < A.SkirtStart; ++Index)
		{
			const FIntVector T = A.Triangles[Index];
			const FVector Cross = (A.Positions[T.Z] - A.Positions[T.X]) ^ (A.Positions[T.Y] - A.Positions[T.X]);
			const FVector Normal(A.Normals[T.X] + A.Normals[T.Y] + A.Normals[T.Z]);
			WrongWinding += Cross.Size() > 0.01 * FMath::Square(ChunkSize / 32.0) && (Cross.GetSafeNormal() | Normal.GetSafeNormal()) < -0.3;
		}
		Triangles += A.SkirtStart;
		Rejected += A.Triangles.Num() - PlanetMesher::ToDynamicMesh(A, 100.0).TriangleCount();
	};

	for (double ChunkSize = 32.0; ChunkSize <= 1024.0; ChunkSize *= 2.0)
	{
		const double BaseZ = ChunkSize >= 256.0 ? -ChunkSize : -128.0;
		for (int32 Index = 0; Index < 12; ++Index)
		{
			const double Along = Index * 1024.0;
			Compare(FVector(Size.X - ChunkSize, Along, BaseZ), FVector(0.0, Along, BaseZ), 0, ChunkSize);
			Compare(FVector(Along, Size.Y - ChunkSize, BaseZ), FVector(Along, 0.0, BaseZ), 1, ChunkSize);
		}
	}
	const FVector2D Center = Field.GetHexCenter(1, 0);
	for (int32 Index = 0; Index < 16; ++Index)
	{
		const FVector Before(Center.X + Index * 32.0 - 256.0, Size.Y - 32.0, 32.0 * (Index % 6));
		Compare(Before, FVector(Before.X, 0.0, Before.Z), 1, 32.0);
	}

	AddInfo(FString::Printf(TEXT("Shared border vertices %d, missing %d, facing against their normals %d of %d, rejected triangles %d"), Shared, Missing, WrongWinding, Triangles, Rejected));
	TestTrue(TEXT("Seam has geometry"), Shared > 1000);
	TestEqual(TEXT("Border vertices without a match"), Missing, 0);
	TestTrue(TEXT("At least 98% of triangles face away from rock"), WrongWinding * 50 < Triangles);
	TestEqual(TEXT("Triangles rejected by the dynamic mesh"), Rejected, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetHexTest, "SuperFlight.Planet.HexagonsWrap", PlanetTestFlags)
bool FPlanetHexTest::RunTest(const FString& Parameters)
{
	const FPlanetField Field(1, 12, 14);
	int32 Wrong = 0;
	for (int32 Row = 0; Row < 14; ++Row)
	{
		for (int32 Column = 0; Column < 12; ++Column)
		{
			for (const FVector2D Shift : { FVector2D(0.0, 0.0), FVector2D(-Field.GetSize().X, Field.GetSize().Y) })
			{
				const FPlanetHex Hex = Field.FindHex(Field.GetHexCenter(Column, Row) + Shift + FVector2D(700.0, -900.0));
				Wrong += Hex.Column != Column || Hex.Row != Row || !Hex.FromCenter.Equals(FVector2D(700.0, -900.0), 1e-6);
			}
		}
	}
	TestEqual(TEXT("Hexagons found at the wrong place"), Wrong, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetBoundsTest, "SuperFlight.Planet.SkippedChunksAreEmpty", PlanetTestFlags)
bool FPlanetBoundsTest::RunTest(const FString& Parameters)
{
	const FPlanetField Field(1, 12, 14);
	FRandomStream Random(3);
	int32 Skipped = 0;
	int32 Wrong = 0;
	for (int32 Index = 0; Index < 1500; ++Index)
	{
		const double ChunkSize = 32 << Random.RandRange(0, 5);
		const FVector Origin(Random.RandRange(0, 1151) * 32.0, Random.RandRange(0, 1151) * 32.0, Random.RandRange(-10, 25) * 32.0);
		if (!Field.MayContainSurface(FBox(Origin, Origin + FVector(ChunkSize))))
		{
			++Skipped;
			Wrong += PlanetMesher::Build(Field, Origin, ChunkSize).Triangles.Num() > 0;
		}
	}
	TestTrue(TEXT("Some chunks are skipped"), Skipped > 100);
	TestEqual(TEXT("Skipped chunks that contain surface"), Wrong, 0);
	return true;
}

#endif
