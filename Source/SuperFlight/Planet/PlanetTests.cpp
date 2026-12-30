#include "IslandDefinition.h"
#include "IslandPreset.h"
#include "PlanetTerrain.h"
#include "SectorGrid.h"
#include "TerrainMesher.h"
#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags PlanetTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;
	constexpr double TestVoxel = 4.0;
	constexpr double TestChunk = TestVoxel * TerrainMesher::ChunkVoxels;

	template <typename... ModifierTypes>
	FPlanetTerrain MakeTerrain(uint32 Seed)
	{
		UIslandPreset* Preset = NewObject<UIslandPreset>();
		Preset->Generation.Modifiers.Reset();
		(Preset->Generation.Modifiers.Add(TInstancedStruct<FIslandModifier>::Make<ModifierTypes>()), ...);
		return FPlanetTerrain(1, Preset->CreateIsland(Seed));
	}

	FPlanetTerrain MakeDefaultTerrain(uint32 Seed)
	{
		return FPlanetTerrain(1, GetDefault<UIslandPreset>()->CreateIsland(Seed));
	}

	int32 CountDifferences(const FPlanetTerrain& A, const FPlanetTerrain& B, double MinDistance, double MaxDistance)
	{
		FRandomStream Random(7);
		int32 Different = 0;
		for (int32 Index = 0; Index < 20000; ++Index)
		{
			const double Angle = Random.FRandRange(0.0, UE_DOUBLE_TWO_PI);
			const double Distance = Random.FRandRange(MinDistance, MaxDistance);
			const FVector Position(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, Random.FRandRange(-190.0, 600.0));
			Different += A.Sample(Position) != B.Sample(Position);
		}
		return Different;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetSeedTest, "SuperFlight.Planet.SeedDecidesIsland", PlanetTestFlags)
bool FPlanetSeedTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Differences between two islands with the same seed"), CountDifferences(MakeDefaultTerrain(5), MakeDefaultTerrain(5), 0.0, 1500.0), 0);
	TestTrue(TEXT("Another seed makes another island"), CountDifferences(MakeDefaultTerrain(5), MakeDefaultTerrain(6), 0.0, 700.0) > 10000);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetReachTest, "SuperFlight.Planet.IslandEndsAtReach", PlanetTestFlags)
bool FPlanetReachTest::RunTest(const FString& Parameters)
{
	const FPlanetTerrain Empty(1, nullptr);
	for (uint32 Seed = 1; Seed <= 10; ++Seed)
	{
		TestEqual(TEXT("Places outside the reach that the island changes"), CountDifferences(MakeDefaultTerrain(Seed), Empty, FIslandDefinition::Reach + 0.01, 2000.0), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetModifierTest, "SuperFlight.Planet.ModifiersAreIndependent", PlanetTestFlags)
bool FPlanetModifierTest::RunTest(const FString& Parameters)
{
	const FPlanetTerrain Base = MakeTerrain<FIslandBase>(3);
	TestTrue(TEXT("Base adds land"), CountDifferences(Base, FPlanetTerrain(1, nullptr), 0.0, 700.0) > 1000);
	TestTrue(TEXT("Noise land adds land"), CountDifferences(MakeTerrain<FIslandNoiseLand>(3), FPlanetTerrain(1, nullptr), 0.0, 700.0) > 1000);
	TestTrue(TEXT("Overhangs change the island"), CountDifferences(Base, MakeTerrain<FIslandBase, FIslandOverhangs>(3), 0.0, 700.0) > 100);
	TestTrue(TEXT("Caves change the island"), CountDifferences(Base, MakeTerrain<FIslandBase, FIslandCaves>(3), 0.0, 700.0) > 100);
	TestTrue(TEXT("Arches change the island"), CountDifferences(Base, MakeTerrain<FIslandBase, FIslandArches>(3), 0.0, 700.0) > 100);
	TestTrue(TEXT("Spires change the island"), CountDifferences(Base, MakeTerrain<FIslandBase, FIslandSpires>(3), 0.0, 700.0) > 100);
	TestTrue(TEXT("Floating formations change the island"), CountDifferences(Base, MakeTerrain<FIslandBase, FIslandFloatingRocks>(3), 0.0, 700.0) > 100);

	const FPlanetTerrain Spires = MakeTerrain<FIslandSpires>(3);
	const FPlanetTerrain More = MakeTerrain<FIslandArches, FIslandSpires>(3);
	FRandomStream Random(4);
	int32 Lost = 0;
	int32 Rock = 0;
	for (int32 Index = 0; Index < 50000; ++Index)
	{
		const FVector Position(Random.FRandRange(-700.0, 700.0), Random.FRandRange(-700.0, 700.0), Random.FRandRange(0.0, 300.0));
		if (Spires.Sample(Position) < 0.f)
		{
			++Rock;
			Lost += More.Sample(Position) >= 0.f;
		}
	}
	TestTrue(TEXT("Spires were found"), Rock > 100);
	TestEqual(TEXT("Places where spires moved after adding arches"), Lost, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetChunkBorderTest, "SuperFlight.Planet.ChunksMatch", PlanetTestFlags)
bool FPlanetChunkBorderTest::RunTest(const FString& Parameters)
{
	const FPlanetTerrain Terrain = MakeDefaultTerrain(1);
	auto BorderVertices = [](const FTerrainMesh& Mesh, int32 Axis, double Plane)
	{
		TSet<FVector> Result;
		for (FVector Position : Mesh.Positions)
		{
			if (Position[Axis] == Plane)
			{
				Position[Axis] = 0.0;
				Result.Add(Position);
			}
		}
		return Result;
	};

	int32 Shared = 0;
	int32 Missing = 0;
	int32 WrongWinding = 0;
	int32 Triangles = 0;
	int32 Rejected = 0;
	for (int32 Index = 0; Index < 48; ++Index)
	{
		const FVector Origin = FVector(Index % 6 - 3, (Index / 6) % 4 - 2, Index / 24 - 1) * TestChunk;
		const FTerrainMesh Mesh = TerrainMesher::Build(Terrain, Origin, TestVoxel);
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			FVector Next = Origin;
			Next[Axis] += TestChunk;
			const TSet<FVector> A = BorderVertices(Mesh, Axis, TestChunk);
			const TSet<FVector> B = BorderVertices(TerrainMesher::Build(Terrain, Next, TestVoxel), Axis, 0.0);
			Shared += A.Intersect(B).Num();
			Missing += A.Difference(B).Num() + B.Difference(A).Num();
		}
		for (const FIntVector& T : Mesh.Triangles)
		{
			const FVector Cross = (Mesh.Positions[T.Z] - Mesh.Positions[T.X]) ^ (Mesh.Positions[T.Y] - Mesh.Positions[T.X]);
			const FVector Normal(Mesh.Normals[T.X] + Mesh.Normals[T.Y] + Mesh.Normals[T.Z]);
			WrongWinding += Cross.Size() > 0.01 * FMath::Square(TestVoxel) && (Cross.GetSafeNormal() | Normal.GetSafeNormal()) < -0.3;
		}
		Triangles += Mesh.Triangles.Num();
		Rejected += Mesh.Triangles.Num() - TerrainMesher::ToDynamicMesh(Mesh, 100.0).TriangleCount();
	}
	AddInfo(FString::Printf(TEXT("Shared border vertices %d, facing against their normals %d of %d"), Shared, WrongWinding, Triangles));
	TestTrue(TEXT("Borders have geometry"), Shared > 1000);
	TestEqual(TEXT("Border vertices without a match"), Missing, 0);
	TestTrue(TEXT("At least 98% of triangles face away from rock"), WrongWinding * 50 < Triangles);
	TestEqual(TEXT("Triangles rejected by the dynamic mesh"), Rejected, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetSkippedChunkTest, "SuperFlight.Planet.SkippedChunksAreEmpty", PlanetTestFlags)
bool FPlanetSkippedChunkTest::RunTest(const FString& Parameters)
{
	FRandomStream Random(3);
	int32 Skipped = 0;
	int32 Wrong = 0;
	for (uint32 Seed = 1; Seed <= 4; ++Seed)
	{
		const FPlanetTerrain Terrain = MakeDefaultTerrain(Seed);
		for (int32 Index = 0; Index < 400; ++Index)
		{
			const FVector Origin = FVector(Random.RandRange(-11, 10), Random.RandRange(-11, 10), Random.RandRange(-3, 7)) * TestChunk;
			if (!Terrain.MayContainSurface(FBox(Origin, Origin + FVector(TestChunk))))
			{
				++Skipped;
				Wrong += TerrainMesher::Build(Terrain, Origin, TestVoxel).Triangles.Num() > 0;
			}
		}
	}
	TestTrue(TEXT("Some chunks are skipped"), Skipped > 100);
	TestEqual(TEXT("Skipped chunks that contain surface"), Wrong, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetNoiseLandTest, "SuperFlight.Planet.NoiseLand", PlanetTestFlags)
bool FPlanetNoiseLandTest::RunTest(const FString& Parameters)
{
	auto CountLand = [](float Threshold)
	{
		UIslandPreset* Preset = NewObject<UIslandPreset>();
		FIslandNoiseLand NoiseLand;
		NoiseLand.Threshold = FFloatInterval(Threshold, Threshold);
		Preset->Generation.Modifiers.Reset();
		Preset->Generation.Modifiers.Add(TInstancedStruct<FIslandModifier>::Make<FIslandNoiseLand>(NoiseLand));
		const FPlanetTerrain Terrain(1, Preset->CreateIsland(3));
		int32 Land = 0;
		for (int32 Index = 0; Index < 10000; ++Index)
		{
			Land += Terrain.Sample(FVector((Index % 100 - 50) * 20.0, (Index / 100 - 50) * 20.0, 1.0)) < 0.f;
		}
		return Land;
	};
	const int32 Low = CountLand(0.2f);
	const int32 High = CountLand(0.5f);
	AddInfo(FString::Printf(TEXT("Land with threshold 0.2: %d, with 0.5: %d"), Low, High));
	TestTrue(TEXT("There is land"), High > 100);
	TestTrue(TEXT("A higher threshold leaves less land"), High < Low * 0.8);

	const FPlanetTerrain Terrain = MakeTerrain<FIslandNoiseLand>(3);
	int32 Skipped = 0;
	int32 Wrong = 0;
	for (int32 Index = 0; Index < 1000; ++Index)
	{
		const FVector Origin = FVector(Index % 20 - 10, Index / 20 % 10 * 2 - 10, Index / 200 - 1) * TestChunk;
		if (!Terrain.MayContainSurface(FBox(Origin, Origin + FVector(TestChunk))))
		{
			++Skipped;
			Wrong += TerrainMesher::Build(Terrain, Origin, TestVoxel).Triangles.Num() > 0;
		}
	}
	TestTrue(TEXT("Some chunks are skipped"), Skipped > 100);
	TestEqual(TEXT("Skipped chunks that contain surface"), Wrong, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanetSynTexTest, "SuperFlight.Planet.SynTexStandsOnGround", PlanetTestFlags)
bool FPlanetSynTexTest::RunTest(const FString& Parameters)
{
	const FPlanetTerrain Terrain = MakeDefaultTerrain(1);
	FIslandSynTex Layer;
	Layer.Position = FVector2D(120.0, -80.0);
	Layer.SynTex.Seed = 1;
	Layer.SynTex.bMask = false;
	Layer.SynTex.Pattern.Width = 4;
	Layer.SynTex.Pattern.Height = 4;
	Layer.SynTex.Pattern.Values.Init(0.f, 16);

	FVector Origin;
	const FTerrainMesh Mesh = Layer.Build(Terrain, Origin);
	const FBox Box(Mesh.Positions);
	TestTrue(TEXT("Rock below the origin"), Terrain.Sample(Origin - FVector(0.0, 0.0, 0.1)) < 0.f);
	TestTrue(TEXT("Air above the origin"), Terrain.Sample(Origin + FVector(0.0, 0.0, 0.1)) > 0.f);
	TestEqual(TEXT("Top"), Box.Max.Z, double(Layer.Height), 0.01);
	TestEqual(TEXT("Bottom"), Box.Min.Z, -double(Layer.Foundation), 0.01);
	TestEqual(TEXT("Width"), Box.GetSize().X, double(Layer.Width), 0.01);
	TestEqual(TEXT("Triangles in the dynamic mesh"), TerrainMesher::ToDynamicMesh(Mesh, 100.0).TriangleCount(), Mesh.Triangles.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSectorGridTest, "SuperFlight.Planet.SectorGrid", PlanetTestFlags)
bool FSectorGridTest::RunTest(const FString& Parameters)
{
	const FSectorGrid Grid{ 3072.0 };
	for (int32 Row = -3; Row <= 3; ++Row)
	{
		for (int32 Column = -3; Column <= 3; ++Column)
		{
			const FIntPoint Sector(Column, Row);
			const FVector2D Center = Grid.GetCenter(Sector);
			TestEqual(TEXT("Center belongs to its sector"), Grid.FindSector(Center), Sector);
			TestEqual(TEXT("Border is half a width from the center"), Grid.GetBorderDistance(Center), 1536.0, 0.01);
			for (int32 Corner = 0; Corner < 6; ++Corner)
			{
				const FVector2D Position = Grid.GetCorner(Sector, Corner);
				const FVector2D Side = (Position + Grid.GetCorner(Sector, Corner + 1)) * 0.5;
				TestEqual(TEXT("Inside a corner"), Grid.FindSector(FMath::Lerp(Center, Position, 0.99)), Sector);
				TestEqual(TEXT("Inside a side"), Grid.FindSector(FMath::Lerp(Center, Side, 0.99)), Sector);
				TestNotEqual(TEXT("Outside a side"), Grid.FindSector(FMath::Lerp(Center, Side, 1.01)), Sector);
				TestEqual(TEXT("Side is on the border"), Grid.GetBorderDistance(Side), 0.0, 0.01);
			}
		}
	}
	return true;
}

#endif
