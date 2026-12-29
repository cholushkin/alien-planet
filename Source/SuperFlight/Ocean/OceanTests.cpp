#include "OceanBubble.h"
#include "OceanMesh.h"
#include "OceanMindComponent.h"
#include "OceanRockMap.h"
#include "OceanSpheres.h"
#include "OceanWaves.h"
#include "PlanetField.h"
#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags OceanTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;
	const FOceanWaveMoods OceanTestMoods;

	TArray<FOceanSphere> MakeSpheres(FRandomStream& Random, const FVector2D& Near, int32 Count)
	{
		TArray<FOceanSphere> Spheres;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FOceanSphere& Sphere = Spheres.AddDefaulted_GetRef();
			Sphere.Radius = Random.FRandRange(50.0, 800.0);
			Sphere.Center = FVector(Near.X + Random.FRandRange(-600.0, 600.0), Near.Y + Random.FRandRange(-600.0, 600.0), Random.FRandRange(-50.0, 200.0));
			Sphere.Mood = { Random.FRand(), Random.FRand(), Random.FRand() };
		}
		return Spheres;
	}

	FOceanWaveShape GetTestShape(const TArray<FOceanSphere>& Spheres, const FVector2D& Position)
	{
		return FOceanWaveShape(OceanTestMoods.Blend(FOceanSphere::GetMoodAt(Spheres, Position)));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOceanFoldTest, "SuperFlight.Ocean.WavesNeverFold", OceanTestFlags)
bool FOceanFoldTest::RunTest(const FString& Parameters)
{
	constexpr double Step = 0.01;
	const FOceanWaves Waves;
	FRandomStream Random(3);
	int32 Folded = 0;
	double Tightest = 1.0;
	for (int32 Index = 0; Index < 60000; ++Index)
	{
		const FVector2D Position(Random.FRandRange(-5000.0, 5000.0), Random.FRandRange(-5000.0, 5000.0));
		TArray<FOceanSphere> Spheres = MakeSpheres(Random, Position, Index % 5);
		if (Index % 2)
		{
			for (FOceanSphere& Sphere : Spheres)
			{
				Sphere.Mood = { 0.0, 1.0, 0.0 };
			}
		}
		const double Angle = Random.FRandRange(0.0, UE_DOUBLE_TWO_PI);
		const FVector2D Direction(FMath::Cos(Angle), FMath::Sin(Angle));
		const double Time = Random.FRandRange(0.0, 10000.0);
		auto Offset = [&](const FVector2D& At) { return Waves.GetOffset(At, Time, GetTestShape(Spheres, At)); };
		const FVector Change = Offset(Position + Direction * Step) - Offset(Position);
		const double Stretch = 1.0 + (FVector2D(Change) | Direction) / Step;
		Tightest = FMath::Min(Tightest, Stretch);
		Folded += Stretch <= 0.0;
	}
	AddInfo(FString::Printf(TEXT("Tightest place keeps %.2f of its width"), Tightest));
	TestEqual(TEXT("Places where the surface folds over"), Folded, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOceanHeightTest, "SuperFlight.Ocean.HeightMatchesSurface", OceanTestFlags)
bool FOceanHeightTest::RunTest(const FString& Parameters)
{
	const FOceanWaves Waves;
	FRandomStream Random(5);
	double Largest = 0.0;
	double Seconds = 0.0;
	constexpr int32 Count = 10000;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector2D Position(Random.FRandRange(-100000.0, 100000.0), Random.FRandRange(-100000.0, 100000.0));
		const TArray<FOceanSphere> Spheres = MakeSpheres(Random, Position, FOceanSphere::MaxActive);
		const double Time = Random.FRandRange(0.0, 10000.0);
		const FVector Offset = Waves.GetOffset(Position, Time, GetTestShape(Spheres, Position));
		const double Start = FPlatformTime::Seconds();
		const double Height = Waves.GetHeight(Position + FVector2D(Offset), Time, [&](const FVector2D& At) { return GetTestShape(Spheres, At); });
		Seconds += FPlatformTime::Seconds() - Start;
		Largest = FMath::Max(Largest, FMath::Abs(Height - Offset.Z));
	}
	AddInfo(FString::Printf(TEXT("Largest height error: %.4f m. One height with 16 spheres takes %.2f microseconds"), Largest, Seconds / Count * 1e6));
	TestTrue(TEXT("Height is within 5 cm of the surface"), Largest < 0.05);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOceanSphereTest, "SuperFlight.Ocean.SpheresBlend", OceanTestFlags)
bool FOceanSphereTest::RunTest(const FString& Parameters)
{
	const FOceanSphere Angry = { FVector::ZeroVector, 300.0, { 0.0, 0.6, 0.0 } };
	const FOceanSphere Watching = { FVector::ZeroVector, 300.0, { 1.0, 0.0, 0.0 } };
	const FOceanSphere High = { FVector(0.0, 0.0, 400.0), 300.0, { 0.0, 1.0, 0.0 } };
	const FVector2D Middle = FVector2D::ZeroVector;
	TestEqual(TEXT("Mood outside a sphere"), FOceanSphere::GetMoodAt({ Angry }, FVector2D(301.0, 0.0)).Agitation, 0.0);
	TestEqual(TEXT("Mood under a sphere that does not touch the water"), FOceanSphere::GetMoodAt({ High }, Middle).Agitation, 0.0);
	TestEqual(TEXT("Mood inside one sphere"), FOceanSphere::GetMoodAt({ Angry }, Middle).Agitation, 0.6, 1e-6);
	TestEqual(TEXT("Mood inside two spheres adds up"), FOceanSphere::GetMoodAt({ Angry, Angry }, Middle).Agitation, 0.84, 1e-6);
	TestEqual(TEXT("Anger pushes attention away"), FOceanSphere::GetMoodAt({ Watching, Angry }, Middle).Attention, 0.4, 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOceanMindTest, "SuperFlight.Ocean.MindReacts", OceanTestFlags)
bool FOceanMindTest::RunTest(const FString& Parameters)
{
	constexpr double Frame = 1.0 / 60.0;
	const FVector2D Planet(50000.0, 40000.0);
	UOceanMindComponent* Mind = NewObject<UOceanMindComponent>();
	auto Wait = [&](double Seconds, const FVector& Viewer, double Speed)
	{
		for (double Time = 0.0; Time < Seconds; Time += Frame)
		{
			Mind->UpdateMind(Frame, Viewer, Speed, Planet);
		}
	};
	const FVector High(0.0, 0.0, 500.0);
	const FVector Low(0.0, 0.0, 5.0);

	Wait(10.0, High, 300.0);
	TestEqual(TEXT("Active spheres when flying high"), Mind->GetActiveSpheres().Num(), 0);
	Wait(1.0, FVector(0.0, 0.0, 190.0), 10.0);
	const double Slow = Mind->GetPlayerMood().Attention;
	Wait(30.0, High, 0.0);
	TestEqual(TEXT("Attention after leaving"), Mind->GetPlayerMood().Attention, 0.0);
	Wait(1.0, Low, 100.0);
	TestTrue(TEXT("Low and quick is noticed faster"), Mind->GetPlayerMood().Attention > Slow * 1.5);
	Wait(5.0, Low, 100.0);
	TestEqual(TEXT("Attention after staying low"), Mind->GetPlayerMood().Attention, 1.0);
	Wait(30.0, High, 0.0);

	Mind->ReportEvent(FVector(100.0, 0.0, 0.0), 300.0, 1.0);
	Wait(3.1, High, 0.0);
	TestTrue(TEXT("An event makes an angry sphere"), FOceanSphere::GetMoodAt(Mind->GetActiveSpheres(), FVector2D(100.0, 0.0)).Agitation > 0.9);
	TestEqual(TEXT("Agitation far from the event"), FOceanSphere::GetMoodAt(Mind->GetActiveSpheres(), FVector2D(1000.0, 0.0)).Agitation, 0.0);
	Wait(1.0, High + FVector(Planet.X, -Planet.Y, 0.0), 0.0);
	TestTrue(TEXT("The event is still there after a full lap"), FOceanSphere::GetMoodAt(Mind->GetActiveSpheres(), FVector2D(100.0 + Planet.X, -Planet.Y)).Agitation > 0.9);
	Wait(62.0, High, 0.0);
	TestEqual(TEXT("Active spheres after the event"), Mind->GetNumSpawned(), 0);

	for (int32 Index = 0; Index < 40; ++Index)
	{
		Mind->SpawnSphere(FVector(Index * 200.0, 0.0, 0.0), 300.0, { 0.0, 0.0, 1.0 }, 1.0, 1000.0, 1.0);
	}
	int32 Most = 0;
	double LargestJump = 0.0;
	TArray<FOceanSphere> Before;
	for (double X = 0.0; X < 8000.0; X += 300.0 * Frame)
	{
		Mind->UpdateMind(Frame, FVector(X, 0.0, 5.0), 300.0, Planet);
		const TArray<FOceanSphere>& Now = Mind->GetActiveSpheres();
		Most = FMath::Max(Most, Now.Num());
		for (double At = 0.0; At < 8000.0; At += 200.0)
		{
			const FVector2D Position(At, 0.0);
			LargestJump = FMath::Max(LargestJump, FMath::Abs(FOceanSphere::GetMoodAt(Now, Position).Sync - FOceanSphere::GetMoodAt(Before, Position).Sync));
		}
		Before = Now;
	}
	const double Start = FPlatformTime::Seconds();
	Wait(10.0, Low, 0.0);
	AddInfo(FString::Printf(TEXT("Updating 40 spheres takes %.2f microseconds. Largest mood change in one frame: %.3f"), (FPlatformTime::Seconds() - Start) / 600.0 * 1e6, LargestJump));
	TestEqual(TEXT("Most active spheres"), Most, FOceanSphere::MaxActive);
	TestTrue(TEXT("Spheres fade when they take turns"), LargestJump < 0.05);
	Mind->ClearSpheres();
	TestEqual(TEXT("Spheres after clearing"), Mind->GetNumSpawned(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOceanRockTest, "SuperFlight.Ocean.WavesStayBelowRock", OceanTestFlags)
bool FOceanRockTest::RunTest(const FString& Parameters)
{
	const FPlanetField Field(1, 12, 14);
	const FOceanWaveSettings Angry = OceanTestMoods.Blend({ 0.0, 1.0, 0.0 });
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
			TooHigh += FOceanWaveShape(Angry).LimitToRock(Map.Sample(Position)).MaxHeight > Distance * 0.75;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOceanBubbleTest, "SuperFlight.Ocean.BubbleNeverJumps", OceanTestFlags)
bool FOceanBubbleTest::RunTest(const FString& Parameters)
{
	constexpr double Step = 0.01;
	const FOceanBubbleTimes Times;
	const FOceanBubbleSize Size;
	for (const double PopAge : { 2.5, 4.5, 6.0, 10.0, Times.GetPopAge() })
	{
		double FastestBubble = 0.0;
		double FastestWater = 0.0;
		FOceanBubbleState Last = FOceanBubbleState::Get(Times, Size, 0.0, PopAge);
		TestFalse(TEXT("Hidden at the start"), Last.bVisible);
		for (double Age = Step; Age < PopAge + 20.0; Age += Step)
		{
			const FOceanBubbleState State = FOceanBubbleState::Get(Times, Size, Age, PopAge);
			FastestBubble = FMath::Max(FastestBubble, FMath::Abs(State.Height - Last.Height) / Step);
			for (double X = 0.0; X < 800.0; X += 20.0)
			{
				FastestWater = FMath::Max(FastestWater, FMath::Abs(State.Swell.GetHeight(FVector2D(X, 0.0)) - Last.Swell.GetHeight(FVector2D(X, 0.0))) / Step);
			}
			Last = State;
		}
		TestTrue(TEXT("The bubble moves smoothly"), FastestBubble < 200.0);
		TestTrue(TEXT("The water moves smoothly"), FastestWater < 60.0);
		TestTrue(TEXT("The bubble ends"), Last.bFinished && !Last.bVisible);
		TestEqual(TEXT("The sea is flat again"), Last.Swell.GetHeight(FVector2D::ZeroVector), 0.0);
	}
	return true;
}

#endif
