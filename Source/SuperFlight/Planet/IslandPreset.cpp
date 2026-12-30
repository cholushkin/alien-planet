#include "IslandPreset.h"
#include "IslandDefinition.h"
#include "PlanetNoise.h"
#include "Math/RandomStream.h"
#include "Misc/Crc.h"
#include "UObject/ObjectSaveContext.h"

UIslandPreset::UIslandPreset()
{
	Generation.Colors = {
		{ FLinearColor(0.085f, 0.018f, 0.15f), FLinearColor(0.005f, 0.2f, 0.11f) },
		{ FLinearColor(0.16f, 0.03f, 0.015f), FLinearColor(0.3f, 0.16f, 0.008f) },
		{ FLinearColor(0.015f, 0.045f, 0.11f), FLinearColor(0.3f, 0.015f, 0.11f) },
		{ FLinearColor(0.09f, 0.08f, 0.05f), FLinearColor(0.05f, 0.015f, 0.3f) }
	};
	Generation.Modifiers.Add(TInstancedStruct<FIslandModifier>::Make<FIslandBase>());
	Generation.Modifiers.Add(TInstancedStruct<FIslandModifier>::Make<FIslandOverhangs>());
	Generation.Modifiers.Add(TInstancedStruct<FIslandModifier>::Make<FIslandCaves>());
	Generation.Modifiers.Add(TInstancedStruct<FIslandModifier>::Make<FIslandArches>());
	Generation.Modifiers.Add(TInstancedStruct<FIslandModifier>::Make<FIslandSpires>());
	Generation.Modifiers.Add(TInstancedStruct<FIslandModifier>::Make<FIslandFloatingRocks>());
}

void UIslandPreset::PreSave(FObjectPreSaveContext Context)
{
	Super::PreSave(Context);
	for (FIslandSynTex& Layer : Generation.SynTexLayers)
	{
		Layer.SynTex.LoadPattern();
	}
}

TSharedRef<const FIslandDefinition> UIslandPreset::CreateIsland(uint32 Seed) const
{
	auto Pick = [Seed](const FFloatInterval& Range, uint32 Salt)
	{
		return double(FRandomStream(int32(PlanetNoise::Mix(Seed, Salt))).FRandRange(Range.Min, Range.Max));
	};

	TSharedRef<FIslandDefinition> Island = MakeShared<FIslandDefinition>();
	Island->Seed = Seed;
	Island->Radius = FMath::Clamp(Pick(Generation.Radius, 1), 100.0, 1000.0);
	Island->Height = FMath::Clamp(Pick(Generation.Height, 2), 10.0, 1000.0);
	Island->Twist = FMath::Clamp(Pick(Generation.Twist, 3), 0.0, 150.0);
	if (!Generation.Colors.IsEmpty())
	{
		const FIslandColors& Colors = Generation.Colors[PlanetNoise::Mix(Seed, 4) % uint32(Generation.Colors.Num())];
		Island->RockColor = Colors.Rock;
		Island->TopColor = Colors.Top;
	}

	TMap<const UScriptStruct*, uint32> Uses;
	for (const TInstancedStruct<FIslandModifier>& Entry : Generation.Modifiers)
	{
		if (const FIslandModifier* Modifier = Entry.GetPtr())
		{
			const uint32 Type = FCrc::StrCrc32(*Entry.GetScriptStruct()->GetName());
			const uint32 ModifierSeed = PlanetNoise::Mix(PlanetNoise::Mix(Seed, Type), Uses.FindOrAdd(Entry.GetScriptStruct())++);
			if (const TSharedPtr<const FIslandShape> Shape = Modifier->Create(*Island, ModifierSeed))
			{
				Island->Shapes.Add(Shape.ToSharedRef());
			}
		}
	}

	Island->SynTexLayers = Generation.SynTexLayers;
	for (int32 Index = 0; Index < Island->SynTexLayers.Num(); ++Index)
	{
		FSynTexSettings& SynTex = Island->SynTexLayers[Index].SynTex;
		SynTex.LoadPattern();
		if (SynTex.Seed == 0)
		{
			SynTex.Seed = int32(PlanetNoise::Mix(PlanetNoise::Mix(Seed, 5), Index) % 100000);
		}
	}
	return Island;
}
