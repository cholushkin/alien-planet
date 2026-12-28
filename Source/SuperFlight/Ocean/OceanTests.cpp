#include "OceanMesh.h"
#include "OceanRockMap.h"
#include "OceanWaves.h"
#include "PlanetField.h"
#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags OceanTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;
	const FOceanWaveSettings OceanTestSettings[] = { {}, { 6.0, 2.0, 0.0, 0.3, 0.9, 1.0 }, { 0.1, 0.1, 3.0, 0.1, 5.0, 1.0 }, { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 } };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOceanFoldTest, "SuperFlight.Ocean.WavesNeverFold", OceanTestFlags)
bool FOceanFoldTest::RunTest(const FString& Parameters)
{
	constexpr double Step = 0.01;
	for (const FOceanWaveSettings& Settings : OceanTestSettings)
	{
		const FOceanWaves Waves(Settings);
		FRandomStream Random(3);
		int32 Folded = 0;
		for (int32 Index = 0; Index < 20000; ++Index)
		{
			const FVector2D Position(Random.FRandRange(-5000.0, 5000.0), Random.FRandRange(-5000.0, 5000.0));
			const double Angle = Random.FRandRange(0.0, UE_DOUBLE_TWO_PI);
			const FVector2D Direction(FMath::Cos(Angle), FMath::Sin(Angle));
			const double Time = Random.FRandRange(0.0, 10000.0);
			const FVector Change = Waves.GetOffset(Position + Direction * Step, Time, 1.0) - Waves.GetOffset(Position, Time, 1.0);
			Folded += Step + (FVector2D(Change) | Direction) <= 0.0;
		}
		TestEqual(TEXT("Places where the surface folds over"), Folded, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOceanHeightTest, "SuperFlight.Ocean.HeightMatchesSurface", OceanTestFlags)
bool FOceanHeightTest::RunTest(const FString& Parameters)
{
	for (const FOceanWaveSettings& Settings : OceanTestSettings)
	{
		const FOceanWaves Waves(Settings);
		FRandomStream Random(5);
		double Largest = 0.0;
		for (int32 Index = 0; Index < 5000; ++Index)
		{
			const FVector2D Position(Random.FRandRange(-100000.0, 100000.0), Random.FRandRange(-100000.0, 100000.0));
			const double Time = Random.FRandRange(0.0, 10000.0);
			const FVector Offset = Waves.GetOffset(Position, Time, 1.0);
			const double Height = Waves.GetHeight(Position + FVector2D(Offset), Time, [](const FVector2D&) { return 1000.0; });
			Largest = FMath::Max(Largest, FMath::Abs(Height - Offset.Z));
		}
		AddInfo(FString::Printf(TEXT("Largest height error: %.4f m"), Largest));
		TestTrue(TEXT("Height is within 5 cm of the surface"), Largest < 0.05);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOceanRockTest, "SuperFlight.Ocean.WavesStayBelowRock", OceanTestFlags)
bool FOceanRockTest::RunTest(const FString& Parameters)
{
	const FPlanetField Field(1, 12, 14);
	const FOceanWaves Waves(OceanTestSettings[1]);
	const FVector2D Size = Field.GetSize();
	const FVector2D Center = Field.GetHexCenter(1, 0);
	const double Start = FPlatformTime::Seconds();
	const FOceanRockMap Map = FOceanRockMap::Build(Field, Center);
	AddInfo(FString::Printf(TEXT("Building the rock map took %.0f ms"), (FPlatformTime::Seconds() - Start) * 1000.0));

	const FOceanRockMap Lap = FOceanRockMap::Build(Field, Center + Size);
	int32 Different = 0;
	for (int32 Index = 0; Index < Map.Distances.Num(); ++Index)
	{
		Different += Map.Distances[Index].Encoded != Lap.Distances[Index].Encoded;
	}
	TestEqual(TEXT("Cells that differ after a full lap"), Different, 0);

	FRandomStream Random(9);
	int32 NearRock = 0;
	int32 TooHigh = 0;
	for (int32 Index = 0; Index < 50000; ++Index)
	{
		const FVector2D Position = Center + FVector2D(Random.FRandRange(-1200.0, 1200.0), Random.FRandRange(-1200.0, 1200.0));
		const double Distance = Field.Sample(FVector(Position, 0.0));
		if (Distance > 0.0 && Distance < 10.0)
		{
			++NearRock;
			TooHigh += Waves.GetScale(Map.Sample(Position)) * Waves.GetMaxHeight() > Distance * 0.75;
		}
	}
	AddInfo(FString::Printf(TEXT("%d places near rock, %d where waves can get too high"), NearRock, TooHigh));
	TestTrue(TEXT("Places near rock were tested"), NearRock > 500);
	TestTrue(TEXT("At most 1% of places near rock have waves that are too high"), TooHigh * 100 <= NearRock);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOceanMeshTest, "SuperFlight.Ocean.MeshHasNoHoles", OceanTestFlags)
bool FOceanMeshTest::RunTest(const FString& Parameters)
{
	const UE::Geometry::FDynamicMesh3 Mesh = OceanMesh::Build(FOceanWaves::FinestCell, 1.0);
	int32 Open = 0;
	for (const int32 Edge : Mesh.BoundaryEdgeIndicesItr())
	{
		const UE::Geometry::FIndex2i Ends = Mesh.GetEdgeV(Edge);
		Open += Mesh.GetVertex(Ends.A).GetAbsMax() < OceanMesh::BorderDistance * 0.99;
	}
	int32 FacingDown = 0;
	for (const int32 Triangle : Mesh.TriangleIndicesItr())
	{
		FacingDown += Mesh.GetTriNormal(Triangle).Z <= 0.0;
	}
	AddInfo(FString::Printf(TEXT("%d triangles"), Mesh.TriangleCount()));
	TestEqual(TEXT("Open edges inside the surface"), Open, 0);
	TestEqual(TEXT("Triangles facing down"), FacingDown, 0);
	return true;
}

#endif
