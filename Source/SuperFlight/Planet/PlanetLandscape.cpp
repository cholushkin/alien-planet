#include "PlanetLandscape.h"
#include "OceanBubbleComponent.h"
#include "OceanMindComponent.h"
#include "OceanSurfaceComponent.h"
#include "PlanetChunkComponent.h"
#include "PlanetField.h"
#include "PlanetMesher.h"
#include "PlanetSettings.h"
#include "SuperFlight.h"
#include "SuperFlightCharacter.h"
#include "Async/ParallelFor.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Debug/DebugDrawService.h"
#include "DrawDebugHelpers.h"
#include "Engine/Canvas.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "CanvasItem.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Tasks/Task.h"
#include "TextureResource.h"

#if WITH_EDITOR
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionVertexColor.h"
#endif

namespace
{
	constexpr int32 MaxLevel = 5;
	constexpr double RootSize = 1024.0;
	constexpr int32 MapResolution = 384;
	const FColor LevelColors[MaxLevel + 1] = { FColor::Red, FColor::Orange, FColor::Yellow, FColor::Green, FColor::Cyan, FColor::Blue };

	void OpenPlanet(UWorld& World, const FString& ExtraOptions)
	{
		const FString Options = FString::Printf(TEXT("planet?game=%s"), *World.GetAuthGameMode()->GetClass()->GetPathName()) + ExtraOptions;
		UGameplayStatics::OpenLevel(&World, TEXT("/Engine/Maps/Entry"), true, Options);
	}

	double ChunkSizeAtLevel(int32 Level)
	{
		return PlanetMesher::ChunkVoxels * double(1 << Level);
	}
}

struct FPlanetChunk
{
	FVector PlanetOrigin = FVector::ZeroVector;
	FVector RealOrigin = FVector::ZeroVector;
	int32 Level = 0;
	int32 Triangles = 0;
	double Priority = 0.0;
	bool bRequested = false;
	bool bBuilt = false;
	bool bShown = false;
	bool bSplit = false;
	TWeakObjectPtr<UPlanetChunkComponent> Component;
	TArray<TSharedPtr<FPlanetChunk>> Children;

	double Size() const { return ChunkSizeAtLevel(Level); }
	bool IsReady() const { return bBuilt && (Level > 0 || !Component.IsValid() || Component->IsCollisionReady()); }
	double DistanceTo(const FVector& Viewer) const
	{
		return FMath::Sqrt(FBox(RealOrigin, RealOrigin + FVector(Size())).ComputeSquaredDistanceToPoint(Viewer));
	}
};

struct FPlanetStreaming
{
	struct FResult
	{
		TWeakPtr<FPlanetChunk> Chunk;
		UE::Geometry::FDynamicMesh3 Mesh;
	};

	TMap<FIntVector, TSharedPtr<FPlanetChunk>> Roots;
	TQueue<FResult, EQueueMode::Mpsc> Results;
	TQueue<TArray<FColor>, EQueueMode::Mpsc> MapResults;
	std::atomic<int32> Running = 0;
	std::atomic<bool> bStop = false;
	int32 Waiting = 0;
	int32 Shown = 0;
	int32 Total = 0;
	double WorstBuildTime = 0.0;
};

APlanetLandscape::APlanetLandscape()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Ocean = CreateDefaultSubobject<UOceanSurfaceComponent>(TEXT("Ocean"));
	Ocean->SetupAttachment(RootComponent);
	OceanMind = CreateDefaultSubobject<UOceanMindComponent>(TEXT("OceanMind"));
}

void APlanetLandscape::BeginPlay()
{
	Super::BeginPlay();
	SetActorTransform(FTransform::Identity);
	UPlanetSettings::Reload().ApplyDebugDefaults();

	Field = MakeShared<const FPlanetField>(Seed, Columns, Rows);
	Streaming = MakeShared<FPlanetStreaming>();
	EffectiveViewDistance = FMath::Min(double(ViewDistance), Field->GetSize().GetMin() * 0.5 - RootSize);

	CreateMaterials();
	if (bCreateSkyAndLight && !TActorIterator<ADirectionalLight>(GetWorld()))
	{
		CreateSkyAndLight();
	}

	Ocean->Start(Field);

	UOceanBubbleComponent* Bubble = NewObject<UOceanBubbleComponent>(this, TEXT("OceanBubble"));
	Bubble->SetupAttachment(RootComponent);
	AddInstanceComponent(Bubble);
	Bubble->RegisterComponent();

	CreateMap();
	DrawHandle = UDebugDrawService::Register(TEXT("Game"), FDebugDrawDelegate::CreateUObject(this, &APlanetLandscape::DrawInfo));

	if (bPlacePlayer)
	{
		PlacePlayer();
	}
}

void APlanetLandscape::EndPlay(const EEndPlayReason::Type Reason)
{
	UDebugDrawService::Unregister(DrawHandle);
	if (Streaming)
	{
		Streaming->bStop = true;
		for (const TPair<FIntVector, TSharedPtr<FPlanetChunk>>& Root : Streaming->Roots)
		{
			DestroyChunk(*Root.Value);
		}
		Streaming.Reset();
	}
	Super::EndPlay(Reason);
}

void APlanetLandscape::CreateMaterials()
{
#if WITH_EDITOR
	auto AddExpression = [](UMaterial* Material, UMaterialExpression* Expression)
	{
		Material->GetExpressionCollection().AddExpression(Expression);
		Expression->Material = Material;
	};
	auto AddConstant = [&](UMaterial* Material, float Value)
	{
		UMaterialExpressionConstant* Constant = NewObject<UMaterialExpressionConstant>(Material);
		Constant->R = Value;
		AddExpression(Material, Constant);
		return Constant;
	};

	if (!TerrainMaterial)
	{
		UMaterial* Material = NewObject<UMaterial>(this);
		UMaterialExpressionVertexColor* Color = NewObject<UMaterialExpressionVertexColor>(Material);
		AddExpression(Material, Color);
		Material->GetEditorOnlyData()->BaseColor.Connect(0, Color);
		Material->GetEditorOnlyData()->Roughness.Connect(0, AddConstant(Material, 0.85f));
		Material->GetEditorOnlyData()->Specular.Connect(0, AddConstant(Material, 0.25f));
		Material->PostEditChange();
		TerrainMaterial = Material;
	}
#else
	UE_CLOG(!TerrainMaterial, LogSuperFlight, Warning, TEXT("The terrain material is only generated in editor builds. Assign it on the actor."));
#endif
}

void APlanetLandscape::CreateSkyAndLight()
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
	bUnderwater = true;
}

void APlanetLandscape::PlacePlayer()
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	const UPlanetSettings* Settings = GetDefault<UPlanetSettings>();
	const int32 Column = Settings->bRandomStartIsland ? FMath::RandHelper(Field->GetColumns()) : (Settings->StartColumn - 1) % Field->GetColumns();
	const int32 Row = Settings->bRandomStartIsland ? FMath::RandHelper(Field->GetRows()) : (Settings->StartRow - 1) % Field->GetRows();
	FVector Start(Field->GetHexCenter(Column, Row) - FVector2D(450.0, 0.0), FPlanetField::MaxZ);
	while (Start.Z > 150.0 && Field->Sample(Start) > 60.f)
	{
		Start.Z -= 5.0;
	}
	Pawn->SetActorLocation(Start * MetersToUnits, false, nullptr, ETeleportType::ResetPhysics);
	Pawn->GetController()->SetControlRotation(FRotator(-15.f, 0.f, 0.f));
	if (ASuperFlightCharacter* Character = Cast<ASuperFlightCharacter>(Pawn))
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
		Character->StartFlight();
	}
}

FVector APlanetLandscape::GetViewer() const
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

void APlanetLandscape::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateTestControls();
	KeepPlayerOutOfRock();
	const FVector Viewer = GetViewer();

	if (!PlanetDebug::FreezeStreaming.GetValueOnGameThread())
	{
		StreamingViewer = Viewer;
	}

	FinishBuilding();
	UpdateRoots(StreamingViewer);

	TArray<TSharedPtr<FPlanetChunk>> ToBuild;
	Streaming->Shown = 0;
	Streaming->Total = 0;
	for (const TPair<FIntVector, TSharedPtr<FPlanetChunk>>& Root : Streaming->Roots)
	{
		if (!Root.Value->bRequested)
		{
			ToBuild.Add(Root.Value);
		}
		UpdateChunk(*Root.Value, StreamingViewer, ToBuild);
		ShowChunk(*Root.Value, true);
	}
	Streaming->Waiting = ToBuild.Num();
	const FVector Travel = LastViewer.X < 1e12 ? (Viewer - LastViewer).GetClampedToMaxSize(100.0) / FMath::Max(DeltaSeconds, 0.001f) : FVector::ZeroVector;
	for (const TSharedPtr<FPlanetChunk>& Chunk : ToBuild)
	{
		Chunk->Priority = FMath::Min(Chunk->DistanceTo(Viewer), Chunk->DistanceTo(Viewer + Travel * 0.5)) / Chunk->Size();
	}
	StartBuilding(ToBuild);
	OceanMind->UpdateMind(DeltaSeconds, Viewer, Travel.Size(), Field->GetSize());
	UpdateSurroundings(Viewer);
	DrawDebugShapes(Viewer);
	LastViewer = Viewer;

	TArray<FColor> MapPixels;
	if (Streaming->MapResults.Dequeue(MapPixels))
	{
		MapTexture = UTexture2D::CreateTransient(MapResolution, MapResolution, PF_B8G8R8A8);
		MapTexture->AddressX = TA_Wrap;
		MapTexture->AddressY = TA_Wrap;
		FTexture2DMipMap& Mip = MapTexture->GetPlatformData()->Mips[0];
		FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), MapPixels.GetData(), MapPixels.Num() * sizeof(FColor));
		Mip.BulkData.Unlock();
		MapTexture->UpdateResource();
	}
}

void APlanetLandscape::UpdateRoots(const FVector& Viewer)
{
	const FVector2D Size = Field->GetSize();
	const FIntPoint Count(FMath::RoundToInt32(Size.X / RootSize), FMath::RoundToInt32(Size.Y / RootSize));

	for (auto It = Streaming->Roots.CreateIterator(); It; ++It)
	{
		FPlanetChunk& Root = *It.Value();
		const FVector2D ToRoot = FVector2D(Root.PlanetOrigin) + RootSize * 0.5 - FVector2D(Viewer);
		const FVector Nearest = Root.PlanetOrigin - FVector(FMath::RoundToDouble(ToRoot.X / Size.X) * Size.X, FMath::RoundToDouble(ToRoot.Y / Size.Y) * Size.Y, 0.0);
		if (Nearest != Root.RealOrigin)
		{
			MoveChunk(Root, Nearest - Root.RealOrigin);
		}

		const double Limit = It.Key().Z < 0 ? SeabedViewDistance : EffectiveViewDistance;
		if (Root.DistanceTo(Viewer) > Limit + RootSize * 0.25)
		{
			DestroyChunk(Root);
			It.RemoveCurrent();
		}
	}

	const int32 Range = FMath::CeilToInt32(EffectiveViewDistance / RootSize) + 1;
	const FIntPoint Center(FMath::FloorToInt32(Viewer.X / RootSize), FMath::FloorToInt32(Viewer.Y / RootSize));
	for (int32 Y = Center.Y - Range; Y <= Center.Y + Range; ++Y)
	{
		for (int32 X = Center.X - Range; X <= Center.X + Range; ++X)
		{
			for (int32 Z = -1; Z <= 0; ++Z)
			{
				const FIntVector Key(((X % Count.X) + Count.X) % Count.X, ((Y % Count.Y) + Count.Y) % Count.Y, Z);
				if (Streaming->Roots.Contains(Key))
				{
					continue;
				}
				TSharedPtr<FPlanetChunk> Root = MakeShared<FPlanetChunk>();
				Root->Level = MaxLevel;
				Root->PlanetOrigin = FVector(Key) * RootSize;
				Root->RealOrigin = FVector(X, Y, Z) * RootSize;
				const FBox Box(Root->PlanetOrigin, Root->PlanetOrigin + FVector(RootSize));
				if (Root->DistanceTo(Viewer) <= (Z < 0 ? SeabedViewDistance : EffectiveViewDistance) && Field->MayContainSurface(Box))
				{
					Streaming->Roots.Add(Key, Root);
				}
			}
		}
	}
}

void APlanetLandscape::UpdateChunk(FPlanetChunk& Chunk, const FVector& Viewer, TArray<TSharedPtr<FPlanetChunk>>& ToBuild)
{
	++Streaming->Total;
	const double SplitDistance = DetailDistance * Chunk.Size() * 0.5 * (Chunk.bSplit ? 1.15 : 1.0);
	const bool bSplit = Chunk.Level > 0 && Chunk.IsReady() && Chunk.DistanceTo(Viewer) < SplitDistance;
	if (bSplit && !Chunk.bSplit)
	{
		const double ChildSize = Chunk.Size() * 0.5;
		for (int32 Index = 0; Index < 8; ++Index)
		{
			const FVector Offset = FVector(Index & 1, (Index >> 1) & 1, Index >> 2) * ChildSize;
			const FVector Origin = Chunk.PlanetOrigin + Offset;
			if (Field->MayContainSurface(FBox(Origin, Origin + FVector(ChildSize))))
			{
				TSharedPtr<FPlanetChunk>& Child = Chunk.Children.Add_GetRef(MakeShared<FPlanetChunk>());
				Child->Level = Chunk.Level - 1;
				Child->PlanetOrigin = Origin;
				Child->RealOrigin = Chunk.RealOrigin + Offset;
			}
		}
	}
	else if (!bSplit && Chunk.bSplit)
	{
		for (const TSharedPtr<FPlanetChunk>& Child : Chunk.Children)
		{
			DestroyChunk(*Child);
		}
		Chunk.Children.Reset();
	}
	Chunk.bSplit = bSplit;

	for (const TSharedPtr<FPlanetChunk>& Child : Chunk.Children)
	{
		if (!Child->bRequested)
		{
			ToBuild.Add(Child);
		}
		UpdateChunk(*Child, Viewer, ToBuild);
	}
}

void APlanetLandscape::ShowChunk(FPlanetChunk& Chunk, bool bShow)
{
	bool bShowChildren = bShow && Chunk.bSplit;
	for (const TSharedPtr<FPlanetChunk>& Child : Chunk.Children)
	{
		bShowChildren &= Child->IsReady();
	}

	const bool bShowSelf = bShow && !bShowChildren && Chunk.IsReady();
	if (Chunk.bShown != bShowSelf)
	{
		Chunk.bShown = bShowSelf;
		if (UPlanetChunkComponent* Component = Chunk.Component.Get())
		{
			Component->SetVisibility(bShowSelf);
		}
	}
	Streaming->Shown += bShowSelf && Chunk.Component.IsValid();

	for (const TSharedPtr<FPlanetChunk>& Child : Chunk.Children)
	{
		ShowChunk(*Child, bShowChildren);
	}
}

void APlanetLandscape::MoveChunk(FPlanetChunk& Chunk, const FVector& Shift)
{
	Chunk.RealOrigin += Shift;
	if (UPlanetChunkComponent* Component = Chunk.Component.Get())
	{
		Component->SetWorldLocation(Chunk.RealOrigin * MetersToUnits, false, nullptr, ETeleportType::TeleportPhysics);
	}
	for (const TSharedPtr<FPlanetChunk>& Child : Chunk.Children)
	{
		MoveChunk(*Child, Shift);
	}
}

void APlanetLandscape::DestroyChunk(FPlanetChunk& Chunk)
{
	for (const TSharedPtr<FPlanetChunk>& Child : Chunk.Children)
	{
		DestroyChunk(*Child);
	}
	Chunk.Children.Reset();
	if (UPlanetChunkComponent* Component = Chunk.Component.Get())
	{
		Component->DestroyComponent();
	}
}

void APlanetLandscape::StartBuilding(TArray<TSharedPtr<FPlanetChunk>>& ToBuild)
{
	const int32 MaxRunning = FMath::Max(FPlatformMisc::NumberOfCoresIncludingHyperthreads() - 6, 2);
	const int32 Free = MaxRunning - Streaming->Running;
	if (Free <= 0 || ToBuild.IsEmpty())
	{
		return;
	}
	ToBuild.Sort([](const TSharedPtr<FPlanetChunk>& A, const TSharedPtr<FPlanetChunk>& B) { return A->Priority < B->Priority; });
	for (int32 Index = 0; Index < FMath::Min(Free, ToBuild.Num()); ++Index)
	{
		const TSharedPtr<FPlanetChunk>& Chunk = ToBuild[Index];
		Chunk->bRequested = true;
		++Streaming->Running;
		UE::Tasks::Launch(UE_SOURCE_LOCATION, [Weak = TWeakPtr<FPlanetChunk>(Chunk), Origin = Chunk->PlanetOrigin, Size = Chunk->Size(), Field = Field, Streaming = Streaming]
		{
			if (!Streaming->bStop && Weak.IsValid())
			{
				const FPlanetMeshData Data = PlanetMesher::Build(*Field, Origin, Size);
				Streaming->Results.Enqueue({ Weak, PlanetMesher::ToDynamicMesh(Data, MetersToUnits) });
			}
			--Streaming->Running;
		}, UE::Tasks::ETaskPriority::BackgroundNormal);
	}
}

void APlanetLandscape::FinishBuilding()
{
	const double Start = FPlatformTime::Seconds();
	FPlanetStreaming::FResult Result;
	while ((FPlatformTime::Seconds() - Start) * 1000.0 < MeshCreationTimePerFrame && Streaming->Results.Dequeue(Result))
	{
		const TSharedPtr<FPlanetChunk> Chunk = Result.Chunk.Pin();
		if (!Chunk)
		{
			continue;
		}
		Chunk->bBuilt = true;
		Chunk->Triangles = Result.Mesh.TriangleCount();
		if (Result.Mesh.TriangleCount() == 0)
		{
			continue;
		}

		UPlanetChunkComponent* Component = NewObject<UPlanetChunkComponent>(this);
		Component->bDeferCollisionUpdates = true;
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCanEverAffectNavigation(false);
		Component->SetTangentsType(EDynamicMeshComponentTangentsMode::NoTangents);
		Component->SetMaterial(0, TerrainMaterial);
		Component->SetCastShadow(Chunk->Level <= MaxShadowLevel);
		Component->SetVisibility(false);
		Component->SetMesh(MoveTemp(Result.Mesh));
		Component->SetupAttachment(RootComponent);
		Component->SetRelativeLocation(Chunk->RealOrigin * MetersToUnits);
		Component->RegisterComponent();
		Chunk->Component = Component;
		if (Chunk->Level == 0)
		{
			Component->BuildCollision();
		}
	}
	Streaming->WorstBuildTime = FMath::Max(Streaming->WorstBuildTime * 0.98, (FPlatformTime::Seconds() - Start) * 1000.0);
}

void APlanetLandscape::UpdateSurroundings(const FVector& Viewer)
{
	if (Atmosphere)
	{
		Atmosphere->SetWorldLocation(FVector(Viewer.X, Viewer.Y, 0.0) * MetersToUnits);
	}

	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!PlayerController)
	{
		return;
	}
	FVector Camera;
	FRotator Rotation;
	PlayerController->GetPlayerViewPoint(Camera, Rotation);
	Ocean->UpdateSurface(FVector2D(Viewer), Camera / MetersToUnits, OceanMind->GetActiveSpheres());
	if (PlanetDebug::Ocean.GetValueOnGameThread())
	{
		Ocean->DrawDebug(FVector2D(Viewer));
	}
	if (Fog && bUnderwater != Ocean->IsUnderwater())
	{
		bUnderwater = Ocean->IsUnderwater();
		Fog->SetFogDensity(bUnderwater ? 0.06f : 0.002f);
		Fog->SetFogHeightFalloff(bUnderwater ? 0.001f : 0.05f);
		Fog->SetFogInscatteringColor(bUnderwater ? FLinearColor(0.004f, 0.05f, 0.07f) : FLinearColor(0.12f, 0.17f, 0.25f));
	}
}

void APlanetLandscape::UpdateTestControls()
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

	if (PlayerController->WasInputKeyJustPressed(EKeys::J))
	{
		JumpFullLap(1, 0);
	}
	if (PlayerController->WasInputKeyJustPressed(EKeys::K))
	{
		JumpFullLap(0, 1);
	}
	if (PlayerController->WasInputKeyJustPressed(EKeys::M) || PlayerController->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
	{
		PlanetDebug::Map->Set(!PlanetDebug::Map.GetValueOnGameThread(), ECVF_SetByConsole);
	}
}

void APlanetLandscape::JumpFullLap(int32 X, int32 Y)
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr)
	{
		const FVector Shift(Field->GetSize().X * X, Field->GetSize().Y * Y, 0.0);
		Pawn->SetActorLocation(Pawn->GetActorLocation() + Shift * MetersToUnits, false, nullptr, ETeleportType::TeleportPhysics);
		LastViewer += Shift;
	}
}

void APlanetLandscape::KeepPlayerOutOfRock()
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	const FVector Start = Pawn->GetActorLocation() / MetersToUnits;
	FVector Position = Start;
	for (int32 Step = 0; Step < 8; ++Step)
	{
		const float Distance = Field->Sample(Position);
		if (Distance > -1.5f)
		{
			break;
		}
		const FVector Direction = FVector(
			Field->Sample(Position + FVector(1.0, 0.0, 0.0)) - Distance,
			Field->Sample(Position + FVector(0.0, 1.0, 0.0)) - Distance,
			Field->Sample(Position + FVector(0.0, 0.0, 1.0)) - Distance).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
		Position += Direction * (2.0 - Distance);
	}
	if (Position != Start)
	{
		Pawn->SetActorLocation(Position * MetersToUnits, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void APlanetLandscape::CreateMap()
{
	UE::Tasks::Launch(UE_SOURCE_LOCATION, [Field = Field, Streaming = Streaming]
	{
		TArray<FColor> Pixels;
		Pixels.SetNumUninitialized(MapResolution * MapResolution);
		ParallelFor(MapResolution, [&](int32 Y)
		{
			for (int32 X = 0; X < MapResolution && !Streaming->bStop; ++X)
			{
				FVector Position((X + 0.5) * Field->GetSize().X / MapResolution, (Y + 0.5) * Field->GetSize().Y / MapResolution, 0.0);
				const FPlanetHex Hex = Field->FindHex(FVector2D(Position));
				FLinearColor Color(0.01f, 0.06f, 0.1f);
				if (Hex.FromCenter.Size() < 1300.0)
				{
					for (Position.Z = 640.0; Position.Z > 0.0; Position.Z -= 10.0)
					{
						if (Field->Sample(Position) < 0.f)
						{
							Color = Field->GetColor(Position, FVector3f::UpVector) * float(0.6 + Position.Z / 350.0);
							break;
						}
					}
				}
				Color.A = 1.f;
				Pixels[Y * MapResolution + X] = Color.ToFColor(true);
			}
		}, EParallelForFlags::BackgroundPriority);
		Streaming->MapResults.Enqueue(MoveTemp(Pixels));
	}, UE::Tasks::ETaskPriority::BackgroundLow);
}

void APlanetLandscape::ForEachShownChunk(TFunctionRef<void(const FPlanetChunk&)> Visit) const
{
	auto VisitChunk = [&](const FPlanetChunk& Chunk, const auto& Self) -> void
	{
		if (Chunk.bShown && Chunk.Component.IsValid())
		{
			Visit(Chunk);
		}
		for (const TSharedPtr<FPlanetChunk>& Child : Chunk.Children)
		{
			Self(*Child, Self);
		}
	};
	for (const TPair<FIntVector, TSharedPtr<FPlanetChunk>>& Root : Streaming->Roots)
	{
		VisitChunk(*Root.Value, VisitChunk);
	}
}

void APlanetLandscape::DrawDebugShapes(const FVector& Viewer) const
{
#if ENABLE_DRAW_DEBUG
	const UWorld* World = GetWorld();
	const bool bChunks = PlanetDebug::Chunks.GetValueOnGameThread();
	const bool bCollision = PlanetDebug::Collision.GetValueOnGameThread();
	if (bChunks || bCollision)
	{
		const int32 OnlyLevel = PlanetDebug::ChunkLevel.GetValueOnGameThread();
		const double MaxDistance = PlanetDebug::ChunkDistance.GetValueOnGameThread();
		ForEachShownChunk([&](const FPlanetChunk& Chunk)
		{
			const double Distance = Chunk.DistanceTo(Viewer);
			if (Distance > MaxDistance)
			{
				return;
			}
			const FVector Center = (Chunk.RealOrigin + Chunk.Size() * 0.5) * MetersToUnits;
			const FVector Extent(Chunk.Size() * 0.5 * MetersToUnits);
			const float Thickness = float(FMath::Clamp(Distance * 0.2, 4.0, 400.0));
			if (bChunks && (OnlyLevel < 0 || OnlyLevel == Chunk.Level))
			{
				DrawDebugBox(World, Center, Extent * 0.985, LevelColors[Chunk.Level], false, -1.f, 0, Thickness);
			}
			if (bCollision && Chunk.Level == 0 && Chunk.Component->IsCollisionReady())
			{
				DrawDebugBox(World, Center, Extent * 0.94, FColor::Magenta, false, -1.f, 0, Thickness);
			}
		});
	}

	const FVector2D Size = Field->GetSize();
	if (PlanetDebug::Hexagons.GetValueOnGameThread())
	{
		const double RowSpacing = Size.Y / Field->GetRows();
		const double HalfWidth = FPlanetField::ColumnSpacing * 0.5;
		const double Tip = RowSpacing * 0.5 + FMath::Square(FPlanetField::ColumnSpacing) / (8.0 * RowSpacing);
		const double Side = RowSpacing - Tip;
		const FVector Corners[] = { {0.0, Tip, 0.0}, {HalfWidth, Side, 0.0}, {HalfWidth, -Side, 0.0}, {0.0, -Tip, 0.0}, {-HalfWidth, -Side, 0.0}, {-HalfWidth, Side, 0.0} };
		const FVector Current(FVector2D(Viewer) - Field->FindHex(FVector2D(Viewer)).FromCenter, 2.0);
		for (int32 Row = -2; Row <= 2; ++Row)
		{
			for (int32 Column = -2; Column <= 2; ++Column)
			{
				const FVector Center = Current + FVector((Column + 0.5 * (Row & 1)) * FPlanetField::ColumnSpacing, Row * RowSpacing, 0.0);
				for (int32 Index = 0; Index < 6; ++Index)
				{
					const FVector A = (Center + Corners[Index]) * MetersToUnits;
					const FVector B = (Center + Corners[(Index + 1) % 6]) * MetersToUnits;
					DrawDebugLine(World, A, B, FColor::White, false, -1.f, 0, 600.f);
					DrawDebugLine(World, A, A + FVector(0.0, 0.0, 400.0 * MetersToUnits), FColor::White, false, -1.f, 0, 600.f);
				}
			}
		}
	}

	if (PlanetDebug::PlanetEdges.GetValueOnGameThread())
	{
		constexpr double Reach = 6000.0;
		constexpr double Step = 500.0;
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			const int32 Other = 1 - Axis;
			const double Edge = FMath::RoundToDouble(Viewer[Axis] / Size[Axis]) * Size[Axis];
			if (FMath::Abs(Edge - Viewer[Axis]) > Reach)
			{
				continue;
			}
			const FColor Color = Axis == 0 ? FColor::Red : FColor::Green;
			const double Middle = FMath::GridSnap(Viewer[Other], Step);
			auto Point = [&](double Along, double Z)
			{
				FVector Result(0.0, 0.0, Z);
				Result[Axis] = Edge;
				Result[Other] = Middle + Along;
				return Result * MetersToUnits;
			};
			for (double Along = -Reach; Along <= Reach; Along += Step)
			{
				DrawDebugLine(World, Point(Along, -200.0), Point(Along, 1000.0), Color, false, -1.f, 0, 300.f);
			}
			for (double Z = -200.0; Z <= 1000.0; Z += 200.0)
			{
				DrawDebugLine(World, Point(-Reach, Z), Point(Reach, Z), Color, false, -1.f, 0, 300.f);
			}
		}
	}
#endif
}

void APlanetLandscape::DrawLabels(UCanvas* Canvas) const
{
	auto DrawLabel = [&](const FVector& Position, const FString& Label, const FColor& Color, float Scale)
	{
		const FVector Screen = Canvas->Project(Position * MetersToUnits);
		if (Screen.Z > 0.0)
		{
			FCanvasTextItem Text(FVector2D(Screen), FText::FromString(Label), GEngine->GetSmallFont(), FLinearColor(Color));
			Text.EnableShadow(FLinearColor::Black);
			Text.bCentreX = true;
			Text.Scale = FVector2D(Scale);
			Canvas->DrawItem(Text);
		}
	};

	const FVector Viewer = GetViewer();
	if (PlanetDebug::ChunkLabels.GetValueOnGameThread())
	{
		const int32 OnlyLevel = PlanetDebug::ChunkLevel.GetValueOnGameThread();
		const double MaxDistance = PlanetDebug::ChunkDistance.GetValueOnGameThread();
		ForEachShownChunk([&](const FPlanetChunk& Chunk)
		{
			if (Chunk.DistanceTo(Viewer) <= MaxDistance && (OnlyLevel < 0 || OnlyLevel == Chunk.Level))
			{
				DrawLabel(Chunk.RealOrigin + Chunk.Size() * 0.5, FString::Printf(TEXT("L%d  %d"), Chunk.Level, Chunk.Triangles), LevelColors[Chunk.Level], 1.f);
			}
		});
	}

	if (PlanetDebug::Hexagons.GetValueOnGameThread())
	{
		const double RowSpacing = Field->GetSize().Y / Field->GetRows();
		const FVector2D Current = FVector2D(Viewer) - Field->FindHex(FVector2D(Viewer)).FromCenter;
		for (int32 Row = -2; Row <= 2; ++Row)
		{
			for (int32 Column = -2; Column <= 2; ++Column)
			{
				const FVector2D Center = Current + FVector2D((Column + 0.5 * (Row & 1)) * FPlanetField::ColumnSpacing, Row * RowSpacing);
				const FPlanetHex Hex = Field->FindHex(Center);
				DrawLabel(FVector(Center, 450.0), FString::Printf(TEXT("Hexagon %d, %d"), Hex.Column + 1, Hex.Row + 1), FColor::White, 1.4f);
			}
		}
	}
}

void APlanetLandscape::DrawInfo(UCanvas* Canvas, APlayerController* PlayerController)
{
	if (!Canvas || !Field || !Streaming || !PlayerController || PlayerController->GetWorld() != GetWorld())
	{
		return;
	}

	const FVector Viewer = GetViewer();
	const FVector2D Size = Field->GetSize();
	const FVector2D OnPlanet = Field->Wrap(FVector2D(Viewer));
	const FPlanetHex Hex = Field->FindHex(OnPlanet);

	DrawLabels(Canvas);

	if (PlanetDebug::Info.GetValueOnGameThread())
	{
		const APawn* Pawn = PlayerController->GetPawn();
		const FString Lines[] = {
			FString::Printf(TEXT("Hexagon: column %d of %d, row %d of %d"), Hex.Column + 1, Field->GetColumns(), Hex.Row + 1, Field->GetRows()),
			FString::Printf(TEXT("Planet position: %.0f, %.0f m   Height: %.0f m"), OnPlanet.X, OnPlanet.Y, Viewer.Z),
			FString::Printf(TEXT("Real position: %.0f, %.0f m   Laps: %d, %d"), Viewer.X, Viewer.Y, FMath::FloorToInt32(Viewer.X / Size.X), FMath::FloorToInt32(Viewer.Y / Size.Y)),
			FString::Printf(TEXT("Speed: %.0f m/s"), Pawn ? Pawn->GetVelocity().Size() / MetersToUnits : 0.0),
			FString::Printf(TEXT("Chunks: %d shown, %d loaded, %d waiting"), Streaming->Shown, Streaming->Total, Streaming->Waiting + Streaming->Running.load()),
			TEXT("Shift / LB: boost   J / K: jump one full lap   M / Start: map")
		};
		float Y = Canvas->ClipY - 22.f * UE_ARRAY_COUNT(Lines) - 30.f;
		for (const FString& Line : Lines)
		{
			FCanvasTextItem Text(FVector2D(30.0, Y), FText::FromString(Line), GEngine->GetSmallFont(), FLinearColor::White);
			Text.EnableShadow(FLinearColor::Black);
			Text.Scale = FVector2D(1.3);
			Canvas->DrawItem(Text);
			Y += 22.f;
		}
	}

	if (PlanetDebug::Ocean.GetValueOnGameThread())
	{
		const FOceanMood& Mood = OceanMind->GetPlayerMood();
		FCanvasTextItem Text(FVector2D(30.0, 30.0), FText::FromString(FString::Printf(TEXT("Player sphere: attention %.2f   agitation %.2f   sync %.2f%s      Active spheres: %d (spawned: %d)"),
			Mood.Attention, Mood.Agitation, Mood.Sync, OceanMind->IsLocked() ? TEXT("   (locked)") : TEXT(""), OceanMind->GetActiveSpheres().Num(), OceanMind->GetNumSpawned())), GEngine->GetSmallFont(), FLinearColor::White);
		Text.EnableShadow(FLinearColor::Black);
		Text.Scale = FVector2D(1.3);
		Canvas->DrawItem(Text);
	}

	if (PlanetDebug::Map.GetValueOnGameThread() && MapTexture && MapTexture->GetResource())
	{
		constexpr double Span = 1.6;
		const double MapSize = FMath::Min(Canvas->ClipX, Canvas->ClipY) * 0.42;
		const FVector2D Corner(Canvas->ClipX - MapSize - 20.0, 20.0);
		const FVector2D UV = OnPlanet / Size;
		FCanvasTileItem Tile(Corner, MapTexture->GetResource(), FVector2D(MapSize), UV - Span * 0.5, UV + Span * 0.5, FLinearColor(1.f, 1.f, 1.f, 0.9f));
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tile);

		auto DrawLine = [&](const FVector2D& A, const FVector2D& B, const FLinearColor& Color, float Thickness)
		{
			FCanvasLineItem Line(A, B);
			Line.SetColor(Color);
			Line.LineThickness = Thickness;
			Canvas->DrawItem(Line);
		};
		for (int32 Edge = -1; Edge <= 2; ++Edge)
		{
			const FVector2D At = ((FVector2D(Edge) - UV) / Span + 0.5) * MapSize;
			if (At.X > 0.0 && At.X < MapSize)
			{
				DrawLine(Corner + FVector2D(At.X, 0.0), Corner + FVector2D(At.X, MapSize), FLinearColor(1.f, 1.f, 1.f, 0.5f), 1.f);
			}
			if (At.Y > 0.0 && At.Y < MapSize)
			{
				DrawLine(Corner + FVector2D(0.0, At.Y), Corner + FVector2D(MapSize, At.Y), FLinearColor(1.f, 1.f, 1.f, 0.5f), 1.f);
			}
		}
		const FVector2D Middle = Corner + MapSize * 0.5;
		const FVector2D Forward = FVector2D(FRotator(0.0, PlayerController->GetControlRotation().Yaw, 0.0).Vector());
		const FVector2D Side(-Forward.Y, Forward.X);
		DrawLine(Middle + Forward * 12.0, Middle - Forward * 7.0 + Side * 7.0, FLinearColor::Yellow, 3.f);
		DrawLine(Middle + Forward * 12.0, Middle - Forward * 7.0 - Side * 7.0, FLinearColor::Yellow, 3.f);
	}
}

void UPlanetPreviewSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	const AGameModeBase* GameMode = World.GetAuthGameMode();
	if (!GameMode || TActorIterator<APlanetLandscape>(&World))
	{
		return;
	}
	if (!UGameplayStatics::HasOption(GameMode->OptionsString, TEXT("planet")))
	{
		const UPlanetSettings& Settings = UPlanetSettings::Reload();
		if (Settings.bStartOnPlay && UWorld::RemovePIEPrefix(World.GetOutermost()->GetName()) == Settings.StartFromMap.GetLongPackageName())
		{
			OpenPlanet(World, FString());
		}
		return;
	}
	APlanetLandscape* Planet = World.SpawnActorDeferred<APlanetLandscape>(APlanetLandscape::StaticClass(), FTransform::Identity);
	Planet->Columns = UGameplayStatics::GetIntOption(GameMode->OptionsString, TEXT("columns"), Planet->Columns);
	Planet->Rows = UGameplayStatics::GetIntOption(GameMode->OptionsString, TEXT("rows"), Planet->Rows);
	Planet->Seed = UGameplayStatics::GetIntOption(GameMode->OptionsString, TEXT("seed"), Planet->Seed);
	Planet->FinishSpawning(FTransform::Identity);
}

static FAutoConsoleCommandWithWorldAndArgs OpenPlanetCommand(
	TEXT("SuperFlight.Planet"),
	TEXT("Opens the planet preview while playing. Optional: columns rows seed"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const AGameModeBase* GameMode = World ? World->GetAuthGameMode() : nullptr;
		if (!GameMode)
		{
			UE_LOG(LogSuperFlight, Warning, TEXT("Press Play first, then run SuperFlight.Planet."));
			return;
		}
		FString Options;
		const TCHAR* Names[] = { TEXT("columns"), TEXT("rows"), TEXT("seed") };
		for (int32 Index = 0; Index < FMath::Min(Args.Num(), 3); ++Index)
		{
			Options += FString::Printf(TEXT("?%s=%d"), Names[Index], FCString::Atoi(*Args[Index]));
		}
		OpenPlanet(*World, Options);
	}));
