#include "SynTex.h"
#include "Misc/AutomationTest.h"
#include "Misc/Crc.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags SynTexTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

	FSynTexField MakePattern(const TArray<FString>& Rows)
	{
		FSynTexField Pattern;
		Pattern.Width = Rows[0].Len();
		Pattern.Height = Rows.Num();
		for (const FString& Row : Rows)
		{
			for (const TCHAR Pixel : Row)
			{
				Pattern.Values.Add(Pixel == '#' ? 0.f : (Pixel == 'o' ? 0.4f : 1.f));
			}
		}
		return Pattern;
	}

	FSynTexField MakeRooms()
	{
		return MakePattern({
			TEXT("#####.#####"), TEXT("#####.#####"), TEXT("##.......##"), TEXT("##.......##"), TEXT("##.......##"), TEXT("..........."),
			TEXT("##.......##"), TEXT("##.......##"), TEXT("##.......##"), TEXT("#####.#####"), TEXT("#####.#####") });
	}

	FSynTexField MakeGray()
	{
		return MakePattern({
			TEXT("..oo..#."), TEXT(".o##o.#."), TEXT(".o##o..."), TEXT("..oo...."), TEXT("#...oo.."), TEXT("##..o#o."), TEXT("....oo.."), TEXT(".#....#.") });
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSynTexPrototypeTest, "SuperFlight.SynTex.MatchesPrototype", SynTexTestFlags)
bool FSynTexPrototypeTest::RunTest(const FString& Parameters)
{
	struct FCase { FSynTexField Pattern; int32 Size; int32 TileSize; int32 Seed; uint32 Expected; };
	const FCase Cases[] = {
		{ MakeRooms(), 32, 2, 1234, 0x6492fc59 }, { MakeRooms(), 32, 4, 1, 0xc58646d4 }, { MakeRooms(), 64, 4, 77, 0x26cefad1 }, { MakeRooms(), 20, 5, 9, 0xd4883be3 },
		{ MakeGray(), 32, 2, 1234, 0x765222be }, { MakeGray(), 32, 4, 1, 0xc86d956a }, { MakeGray(), 64, 4, 77, 0xd80c9a73 }, { MakeGray(), 20, 5, 9, 0xdb5b4fad } };
	for (const FCase& Case : Cases)
	{
		FSynTexSettings Settings;
		Settings.Pattern = Case.Pattern;
		Settings.ImageSize = Case.Size;
		Settings.TileSize = Case.TileSize;
		Settings.Seed = Case.Seed;
		Settings.bMask = false;
		TArray<uint8> Bytes;
		for (const float Value : SynTex::Generate(Settings).Values)
		{
			Bytes.Add(uint8(FMath::RoundToInt32(Value * 100.f)));
		}
		TestEqual(FString::Printf(TEXT("Image of size %d, tile %d, seed %d"), Case.Size, Case.TileSize, Case.Seed), FCrc::MemCrc32(Bytes.GetData(), Bytes.Num()), Case.Expected);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSynTexMeshTest, "SuperFlight.SynTex.MeshIsClosed", SynTexTestFlags)
bool FSynTexMeshTest::RunTest(const FString& Parameters)
{
	for (const int32 GridSize : { 16, 32, 50 })
	{
		FSynTexSettings Settings;
		Settings.Pattern = MakeGray();
		Settings.TileSize = 4;
		Settings.Seed = 3;
		const FSynTexMesh Mesh = SynTex::BuildMesh(SynTex::Generate(Settings), GridSize, FVector(200.0, 200.0, 80.0), 30.0);
		TMap<FIntPoint, int32> Edges;
		double Volume = 0.0;
		for (const FIntVector& T : Mesh.Triangles)
		{
			for (int32 Index = 0; Index < 3; ++Index)
			{
				const int32 A = T[Index];
				const int32 B = T[(Index + 1) % 3];
				Edges.FindOrAdd(FIntPoint(FMath::Min(A, B), FMath::Max(A, B))) += A < B ? 1 : -1;
			}
			Volume += Mesh.Positions[T.X] | (Mesh.Positions[T.Z] ^ Mesh.Positions[T.Y]);
		}
		int32 Open = 0;
		for (const TPair<FIntPoint, int32>& Edge : Edges)
		{
			Open += Edge.Value != 0;
		}
		const FBox Box(Mesh.Positions);
		TestTrue(TEXT("There are triangles"), Mesh.Triangles.Num() > 100);
		TestEqual(TEXT("Open edges"), Open, 0);
		TestTrue(TEXT("Triangles face outward"), Volume > 0.0);
		TestTrue(TEXT("Fits in its size"), FBox(FVector(-100.0, -100.0, -30.0), FVector(100.0, 100.0, 80.0)).ExpandBy(0.01).IsInsideOrOn(Box.Min) && FBox(FVector(-100.0, -100.0, -30.0), FVector(100.0, 100.0, 80.0)).ExpandBy(0.01).IsInsideOrOn(Box.Max));
	}
	return true;
}

#endif
