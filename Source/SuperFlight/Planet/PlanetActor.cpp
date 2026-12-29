#include "PlanetActor.h"
#include "IslandDefinition.h"
#include "IslandPreset.h"
#include "OceanBubbleComponent.h"
#include "OceanMindComponent.h"
#include "OceanSurfaceComponent.h"
#include "PlanetSettings.h"
#include "PlanetTerrain.h"
#include "SuperFlight.h"
#include "SuperFlightCharacter.h"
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

namespace
{
	constexpr uint32 WorldSeed = 1;

	TAutoConsoleVariable<bool> DebugInfo(TEXT("SuperFlight.Debug.Info"), true, TEXT("Text with position, speed and island."));
	TAutoConsoleVariable<bool> DebugOcean(TEXT("SuperFlight.Debug.Ocean"), false, TEXT("Mood spheres and values, and points on the water height that gameplay uses. The points must sit on the surface."));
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

void APlanetActor::GenerateIsland()
{
	const UPlanetSettings& Settings = UPlanetSettings::Reload();
	const UIslandPreset* Preset = Settings.IslandPreset.LoadSynchronous();
	if (!Preset)
	{
		UE_LOG(LogSuperFlight, Error, TEXT("Island preset %s was not found, so the default values are used. Set IslandPreset in Config/DefaultPlanet.ini."), *Settings.IslandPreset.ToString());
		Preset = GetDefault<UIslandPreset>();
	}
	TerrainMaterial = Settings.TerrainMaterial.LoadSynchronous();
	UE_CLOG(!TerrainMaterial, LogSuperFlight, Error, TEXT("Terrain material %s was not found. Set TerrainMaterial in Config/DefaultPlanet.ini."), *Settings.TerrainMaterial.ToString());
	ApplyTimeLimit = Settings.ApplyTimePerFrame / 1000.0;

	const TSharedRef<const FIslandDefinition> Island = Preset->CreateIsland(uint32(Settings.IslandSeed));
	IslandName = FString::Printf(TEXT("%s, seed %d, radius %.0f m, height %.0f m, twist %.0f m, %d modifiers"),
		*Settings.IslandPreset.GetAssetName(), Settings.IslandSeed, Island->Radius, Island->Height, Island->Twist, Island->Shapes.Num());

	const TSharedRef<const FPlanetTerrain> NewTerrain = MakeShared<const FPlanetTerrain>(WorldSeed, Island);
	NextTerrain = NewTerrain;
	Streaming->Generate(NewTerrain, Settings.VoxelSize, TerrainMaterial, GetViewer());
}

float APlanetActor::SampleTerrain(const FVector& Position) const
{
	return Terrain ? Terrain->Sample(Position) : TNumericLimits<float>::Max();
}

void APlanetActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateBoost();
	if (Streaming->Update(ApplyTimeLimit))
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
	const float AllowedDepth = GetDefault<UPlanetSettings>()->VoxelSize;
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
		const FString Lines[] = {
			FString::Printf(TEXT("Island: %s"), *IslandName),
			Streaming->IsGenerating()
				? FString::Printf(TEXT("Generating: %d of %d chunks"), Stats.Finished, Stats.Requested)
				: FString::Printf(TEXT("Chunks: %d   Triangles: %.1f million   Generated in %.1f s"), Stats.Shown, Stats.Triangles / 1e6, Stats.TotalTime),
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
}
