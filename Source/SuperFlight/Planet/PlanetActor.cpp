#include "PlanetActor.h"
#include "IslandDefinition.h"
#include "IslandPreset.h"
#include "OceanBubbleComponent.h"
#include "OceanMindComponent.h"
#include "OceanSurfaceComponent.h"
#include "PlanetTerrain.h"
#include "SectorGrid.h"
#include "SuperFlight.h"
#include "SuperFlightCharacter.h"
#include "SuperFlightGameMode.h"
#include "TerrainMesher.h"
#include "TerrainStreaming.h"
#include "CanvasItem.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Debug/DebugDrawService.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"

namespace
{
	constexpr uint32 WorldSeed = 1;

	TAutoConsoleVariable<bool> DebugInfo(TEXT("SuperFlight.Debug.Info"), true, TEXT("Text with position, speed and island."));
	TAutoConsoleVariable<bool> DebugOcean(TEXT("SuperFlight.Debug.Ocean"), false, TEXT("Mood spheres and values, and points on the water height that gameplay uses. The points must sit on the surface."));
	TAutoConsoleVariable<bool> DebugChunks(TEXT("SuperFlight.Debug.Chunks"), false, TEXT("Box around each island chunk that has a surface. Green is shown, yellow waits for the new island to be ready."));
	TAutoConsoleVariable<bool> DebugIslandBox(TEXT("SuperFlight.Debug.IslandBox"), false, TEXT("Box around the whole marching cubes grid of the island, with its size, voxels and chunks."));
	TAutoConsoleVariable<bool> DebugSectors(TEXT("SuperFlight.Debug.Sectors"), false, TEXT("Borders of the hexagonal world tiles around the player. Each tile will hold one island."));
}

APlanetActor::APlanetActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Ocean = CreateDefaultSubobject<UOceanSurfaceComponent>(TEXT("Ocean"));
	Ocean->SetupAttachment(RootComponent);
	OceanMind = CreateDefaultSubobject<UOceanMindComponent>(TEXT("OceanMind"));
}

void APlanetActor::BeginPlay()
{
	Super::BeginPlay();
	Terrain = MakeShared<const FPlanetTerrain>(WorldSeed, nullptr);
	Streaming = MakeShared<FTerrainStreaming>(*this);
	CreateSkyAndLight();
	Ocean->Start(Terrain.ToSharedRef());

	UOceanBubbleComponent* Bubble = NewObject<UOceanBubbleComponent>(this, TEXT("OceanBubble"));
	Bubble->SetupAttachment(RootComponent);
	AddInstanceComponent(Bubble);
	Bubble->RegisterComponent();

	DrawHandle = UDebugDrawService::Register(TEXT("Game"), FDebugDrawDelegate::CreateUObject(this, &APlanetActor::DrawInfo));
	PlacePlayer();
	GenerateIsland();
}

void APlanetActor::EndPlay(const EEndPlayReason::Type Reason)
{
	UDebugDrawService::Unregister(DrawHandle);
	if (Streaming)
	{
		Streaming->Clear();
		Streaming.Reset();
	}
	Super::EndPlay(Reason);
}

const ASuperFlightGameMode& APlanetActor::GetSettings() const
{
	const ASuperFlightGameMode* GameMode = GetWorld()->GetAuthGameMode<ASuperFlightGameMode>();
	return GameMode ? *GameMode : *GetDefault<ASuperFlightGameMode>();
}

void APlanetActor::GenerateIsland(const FString& PresetName, TOptional<int32> Seed)
{
	if (!PresetName.IsEmpty() || !Preset)
	{
		const FSoftObjectPath Path = PresetName.IsEmpty()
			? GetSettings().IslandPreset.ToSoftObjectPath()
			: FSoftObjectPath(FString::Printf(TEXT("/Game/Planet/%s.%s"), *PresetName, *PresetName));
		const UIslandPreset* Found = Cast<UIslandPreset>(Path.TryLoad());
		UE_CLOG(!Found, LogSuperFlight, Error, TEXT("Island preset %s was not found."), *Path.ToString());
		if (!Found && Preset)
		{
			return;
		}
		Preset = Found ? Found : GetDefault<UIslandPreset>();
	}

	const FIslandGeneration& Generation = Preset->Generation;
	TerrainMaterial = Generation.Material.LoadSynchronous();
	UE_CLOG(!TerrainMaterial, LogSuperFlight, Error, TEXT("Material %s of island preset %s was not found."), *Generation.Material.ToString(), *Preset->GetName());

	const int32 IslandSeed = Seed.Get(Generation.Seed);
	const TSharedRef<const FIslandDefinition> Island = Preset->CreateIsland(uint32(IslandSeed));
	IslandName = FString::Printf(TEXT("%s, seed %d, radius %.0f m, height %.0f m, twist %.0f m, %d modifiers, %d SynTex layers"),
		*Preset->GetName(), IslandSeed, Island->Radius, Island->Height, Island->Twist, Island->Shapes.Num(), Island->SynTexLayers.Num());

	const TSharedRef<const FPlanetTerrain> NewTerrain = MakeShared<const FPlanetTerrain>(WorldSeed, Island);
	NextTerrain = NewTerrain;
	Streaming->Generate(NewTerrain, Island, FMath::Clamp(Generation.VoxelSize, 1.f, 32.f), TerrainMaterial, GetViewer());
}

float APlanetActor::SampleTerrain(const FVector& Position) const
{
	return Terrain ? Terrain->Sample(Position) : TNumericLimits<float>::Max();
}

void APlanetActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateBoost();
	if (Streaming->Update(GetSettings().ApplyTimePerFrame / 1000.0))
	{
		Terrain = MoveTemp(NextTerrain);
		Ocean->SetTerrain(Terrain.ToSharedRef());
		const FTerrainStats& Stats = Streaming->GetStats();
		UE_LOG(LogSuperFlight, Display, TEXT("Island ready in %.1f s: %s. %d of %d chunks have a surface, %lld triangles."), Stats.TotalTime, *IslandName, Stats.Shown, Stats.Requested, Stats.Triangles);
		UE_LOG(LogSuperFlight, Display, TEXT("Preparing one chunk: mesh %s; adding it %s; collision %s."), *Stats.Mesh.ToString(), *Stats.Apply.ToString(), *Stats.Collision.ToString());
	}
	KeepPlayerOutOfRock();

	const FVector Viewer = GetViewer();
	const double Speed = LastViewer ? FMath::Min(FVector::Dist(Viewer, *LastViewer), 100.0) / FMath::Max(DeltaSeconds, 0.001f) : 0.0;
	LastViewer = Viewer;
	const FVector2D WithoutWrapping(UE_BIG_NUMBER);
	OceanMind->UpdateMind(DeltaSeconds, Viewer, Speed, WithoutWrapping);
	UpdateSurroundings(Viewer);
	if (DebugChunks.GetValueOnGameThread())
	{
		Streaming->DrawChunks();
	}
	if (DebugIslandBox.GetValueOnGameThread())
	{
		Streaming->DrawBox();
	}
	if (DebugSectors.GetValueOnGameThread())
	{
		FSectorGrid{ GetSettings().SectorWidth }.DrawBorders(GetWorld(), FVector2D(Viewer));
	}
}

void APlanetActor::CreateSkyAndLight()
{
	Sun = NewObject<UDirectionalLightComponent>(this);
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetIntensity(8.f);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetWorldRotation(FRotator(-38.f, 35.f, 0.f));
	Sun->RegisterComponent();

	Atmosphere = NewObject<USkyAtmosphereComponent>(this);
	Atmosphere->SetupAttachment(RootComponent);
	Atmosphere->TransformMode = ESkyAtmosphereTransformMode::PlanetTopAtComponentTransform;
	Atmosphere->RegisterComponent();

	SkyLight = NewObject<USkyLightComponent>(this);
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->RegisterComponent();

	Fog = NewObject<UExponentialHeightFogComponent>(this);
	Fog->SetupAttachment(RootComponent);
	Fog->RegisterComponent();
}

void APlanetActor::PlacePlayer()
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	const FVector Start(-FIslandDefinition::Reach - 100.0, 0.0, 250.0);
	Pawn->SetActorLocation(Start * MetersToUnits, false, nullptr, ETeleportType::ResetPhysics);
	Pawn->GetController()->SetControlRotation(FRotator(-5.f, 0.f, 0.f));
	if (ASuperFlightCharacter* Character = Cast<ASuperFlightCharacter>(Pawn))
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
		Character->StartFlight();
	}
}

FVector APlanetActor::GetViewer() const
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!PlayerController)
	{
		return FVector::ZeroVector;
	}
	if (const APawn* Pawn = PlayerController->GetPawn())
	{
		return Pawn->GetActorLocation() / MetersToUnits;
	}
	FVector Location;
	FRotator Rotation;
	PlayerController->GetPlayerViewPoint(Location, Rotation);
	return Location / MetersToUnits;
}

void APlanetActor::KeepPlayerOutOfRock()
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	const FVector Start = Pawn->GetActorLocation() / MetersToUnits;
	const float AllowedDepth = float(Streaming->GetGrid().VoxelSize);
	if (SampleTerrain(Start) > -AllowedDepth)
	{
		return;
	}
	FVector Position = Start;
	for (int32 Step = 0; Step < 400 && SampleTerrain(Position) < 2.f; ++Step)
	{
		Position.Z += 5.0;
	}
	Pawn->SetActorLocation(Position * MetersToUnits, false, nullptr, ETeleportType::TeleportPhysics);
}

void APlanetActor::UpdateBoost()
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	const ACharacter* Character = PlayerController ? Cast<ACharacter>(PlayerController->GetPawn()) : nullptr;
	if (!Character)
	{
		return;
	}
	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	const bool bWantsBoost = PlayerController->IsInputKeyDown(EKeys::LeftShift) || PlayerController->IsInputKeyDown(EKeys::Gamepad_LeftShoulder);
	if (bWantsBoost && !bBoosting)
	{
		NormalFlySpeed = Movement->MaxFlySpeed;
		NormalAcceleration = Movement->MaxAcceleration;
		Movement->MaxFlySpeed *= BoostMultiplier;
		Movement->MaxAcceleration *= BoostMultiplier;
	}
	else if (!bWantsBoost && bBoosting)
	{
		Movement->MaxFlySpeed = NormalFlySpeed;
		Movement->MaxAcceleration = NormalAcceleration;
	}
	bBoosting = bWantsBoost;
}

void APlanetActor::UpdateSurroundings(const FVector& Viewer)
{
	Atmosphere->SetWorldLocation(FVector(Viewer.X, Viewer.Y, 0.0) * MetersToUnits);

	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!PlayerController)
	{
		return;
	}
	FVector Camera;
	FRotator Rotation;
	PlayerController->GetPlayerViewPoint(Camera, Rotation);
	Ocean->UpdateSurface(FVector2D(Viewer), Camera / MetersToUnits, OceanMind->GetActiveSpheres());
	if (DebugOcean.GetValueOnGameThread())
	{
		Ocean->DrawDebug(FVector2D(Viewer));
	}
	if (bUnderwater != Ocean->IsUnderwater())
	{
		bUnderwater = Ocean->IsUnderwater();
		Fog->SetFogDensity(bUnderwater ? 0.06f : 0.002f);
		Fog->SetFogHeightFalloff(bUnderwater ? 0.001f : 0.05f);
		Fog->SetFogInscatteringColor(bUnderwater ? FLinearColor(0.004f, 0.05f, 0.07f) : FLinearColor(0.12f, 0.17f, 0.25f));
	}
}

void APlanetActor::DrawInfo(UCanvas* Canvas, APlayerController* PlayerController)
{
	if (!Canvas || !Streaming || !PlayerController || PlayerController->GetWorld() != GetWorld())
	{
		return;
	}
	auto DrawText = [&](const FString& Line, double Y)
	{
		FCanvasTextItem Text(FVector2D(30.0, Y), FText::FromString(Line), GEngine->GetSmallFont(), FLinearColor::White);
		Text.EnableShadow(FLinearColor::Black);
		Text.Scale = FVector2D(1.3);
		Canvas->DrawItem(Text);
	};

	if (DebugInfo.GetValueOnGameThread())
	{
		const FVector Viewer = GetViewer();
		const APawn* Pawn = PlayerController->GetPawn();
		const FTerrainStats& Stats = Streaming->GetStats();
		const FPlatformMemoryStats Memory = FPlatformMemory::GetStats();
		constexpr double MB = 1024.0 * 1024.0;
		constexpr double GB = 1024.0 * MB;
		const FString Lines[] = {
			FString::Printf(TEXT("Island: %s"), *IslandName),
			Streaming->IsGenerating()
				? FString::Printf(TEXT("Generating: %d of %d chunks"), FMath::Min(Stats.Finished, Stats.Requested), Stats.Requested)
				: FString::Printf(TEXT("Chunks: %d   Triangles: %.1f million   Generated in %.1f s"), Stats.Shown, Stats.Triangles / 1e6, Stats.TotalTime),
			Streaming->IsGenerating()
				? FString(TEXT("Island memory: waiting for the new island"))
				: FString::Printf(TEXT("Island memory: about %.0f MB RAM (mesh %.0f, render copy %.0f, collision %.0f)   about %.0f MB GPU"),
					(Stats.MeshMemory + Stats.RenderMemory + Stats.CollisionMemory) / MB, Stats.MeshMemory / MB, Stats.RenderMemory / MB, Stats.CollisionMemory / MB, Stats.RenderMemory / MB),
			FString::Printf(TEXT("%s memory: %.1f GB RAM (highest %.1f GB)"), GIsEditor ? TEXT("Whole editor") : TEXT("Whole game"), Memory.UsedPhysical / GB, Memory.PeakUsedPhysical / GB),
			FString::Printf(TEXT("Position: %.0f, %.0f m   Height: %.0f m   Speed: %.0f m/s"), Viewer.X, Viewer.Y, Viewer.Z, Pawn ? Pawn->GetVelocity().Size() / MetersToUnits : 0.0),
			TEXT("Shift / LB: boost")
		};
		double Y = Canvas->ClipY - 22.0 * UE_ARRAY_COUNT(Lines) - 30.0;
		for (const FString& Line : Lines)
		{
			DrawText(Line, Y);
			Y += 22.0;
		}
	}

	if (DebugOcean.GetValueOnGameThread())
	{
		const FOceanMood& Mood = OceanMind->GetPlayerMood();
		DrawText(FString::Printf(TEXT("Player sphere: attention %.2f   agitation %.2f   sync %.2f%s      Active spheres: %d (spawned: %d)"),
			Mood.Attention, Mood.Agitation, Mood.Sync, OceanMind->IsLocked() ? TEXT("   (locked)") : TEXT(""), OceanMind->GetActiveSpheres().Num(), OceanMind->GetNumSpawned()), 30.0);
	}

	if (DebugIslandBox.GetValueOnGameThread())
	{
		const FTerrainGrid& Grid = Streaming->GetGrid();
		const FTerrainStats& Stats = Streaming->GetStats();
		const FVector Size = Grid.Box.GetSize();
		const FIntVector Voxels = Grid.Chunks * TerrainMesher::ChunkVoxels;
		DrawText(FString::Printf(TEXT("Island box: %.0f x %.0f x %.0f m   from (%.0f, %.0f, %.0f) to (%.0f, %.0f, %.0f)"),
			Size.X, Size.Y, Size.Z, Grid.Box.Min.X, Grid.Box.Min.Y, Grid.Box.Min.Z, Grid.Box.Max.X, Grid.Box.Max.Y, Grid.Box.Max.Z), 52.0);
		DrawText(FString::Printf(TEXT("Marching cubes: %d x %d x %d voxels of %.1f m (%.1f million)"),
			Voxels.X, Voxels.Y, Voxels.Z, Grid.VoxelSize, double(Voxels.X) * Voxels.Y * Voxels.Z / 1e6), 74.0);
		DrawText(FString::Printf(TEXT("Chunks: %d x %d x %d = %d   Calculated: %d   Skipped: %d"),
			Grid.Chunks.X, Grid.Chunks.Y, Grid.Chunks.Z, Grid.Chunks.X * Grid.Chunks.Y * Grid.Chunks.Z, Stats.Requested, Grid.Chunks.X * Grid.Chunks.Y * Grid.Chunks.Z - Stats.Requested), 96.0);
	}

	if (DebugSectors.GetValueOnGameThread())
	{
		const FSectorGrid Grid{ GetSettings().SectorWidth };
		const FVector2D Viewer(GetViewer());
		const FIntPoint Sector = Grid.FindSector(Viewer);
		const FVector2D Center = Grid.GetCenter(Sector);
		DrawText(FString::Printf(TEXT("Hex tile: column %d, row %d   width %.0f m   center (%.0f, %.0f)   nearest border: %.0f m"),
			Sector.X, Sector.Y, Grid.Width, Center.X, Center.Y, Grid.GetBorderDistance(Viewer)), 118.0);
	}
}
