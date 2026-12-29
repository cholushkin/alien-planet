#include "TerrainStreaming.h"
#include "PlanetTerrain.h"
#include "SuperFlight.h"
#include "TerrainChunkComponent.h"
#include "TerrainMesher.h"
#include "Containers/Queue.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Tasks/Task.h"

struct FTerrainBuild
{
	struct FResult
	{
		FVector Origin;
		UE::Geometry::FDynamicMesh3 Mesh;
		double Time;
	};

	explicit FTerrainBuild(const TSharedRef<const FPlanetTerrain>& InTerrain, double InVoxelSize)
		: Terrain(InTerrain)
		, VoxelSize(InVoxelSize)
	{
	}

	const TSharedRef<const FPlanetTerrain> Terrain;
	const double VoxelSize;
	TArray<FVector> Chunks;
	TQueue<FResult, EQueueMode::Mpsc> Results;
	std::atomic<int32> Next = 0;
	std::atomic<bool> bCancelled = false;
};

void FTerrainStats::FTime::Add(double Seconds)
{
	Sum += Seconds;
	Longest = FMath::Max(Longest, Seconds);
	++Count;
}

FString FTerrainStats::FTime::ToString() const
{
	return FString::Printf(TEXT("%.1f ms average, %.1f ms longest"), Count > 0 ? Sum / Count * 1000.0 : 0.0, Longest * 1000.0);
}

FTerrainStreaming::FTerrainStreaming(AActor& InOwner)
	: Owner(InOwner)
{
}

FTerrainStreaming::~FTerrainStreaming()
{
	CancelBuild();
}

void FTerrainStreaming::Generate(const TSharedRef<const FPlanetTerrain>& Terrain, double VoxelSize, UMaterialInterface* Material, const FVector& Viewer)
{
	CancelBuild();
	Stats = FTerrainStats();
	StartTime = FPlatformTime::Seconds();
	Build = MakeShared<FTerrainBuild>(Terrain, VoxelSize);
	BuildMaterial = Material;

	const double Size = TerrainMesher::ChunkVoxels * VoxelSize;
	const FBox Bounds = Terrain->GetBounds();
	const FIntVector First(FMath::FloorToInt32(Bounds.Min.X / Size), FMath::FloorToInt32(Bounds.Min.Y / Size), FMath::FloorToInt32(Bounds.Min.Z / Size));
	const FIntVector Last(FMath::FloorToInt32(Bounds.Max.X / Size), FMath::FloorToInt32(Bounds.Max.Y / Size), FMath::FloorToInt32(Bounds.Max.Z / Size));
	for (int32 Z = First.Z; Z <= Last.Z; ++Z)
	{
		for (int32 Y = First.Y; Y <= Last.Y; ++Y)
		{
			for (int32 X = First.X; X <= Last.X; ++X)
			{
				const FVector Origin = FVector(X, Y, Z) * Size;
				if (Terrain->MayContainSurface(FBox(Origin, Origin + FVector(Size))))
				{
					Build->Chunks.Add(Origin);
				}
			}
		}
	}
	const FVector FromCorner = Viewer - FVector(Size * 0.5);
	Build->Chunks.Sort([&](const FVector& A, const FVector& B) { return FVector::DistSquared(A, FromCorner) < FVector::DistSquared(B, FromCorner); });
	Stats.Requested = Build->Chunks.Num();
	StartTasks();
}

bool FTerrainStreaming::Update(double TimeLimit)
{
	if (!Build)
	{
		return false;
	}
	ApplyResults(TimeLimit);
	if (!IsBuildReady())
	{
		return false;
	}

	for (const TWeakObjectPtr<UTerrainChunkComponent>& Chunk : Pending)
	{
		if (Chunk.IsValid())
		{
			Chunk->Show();
			Stats.Collision.Add(Chunk->GetCollisionTime());
		}
	}
	Destroy(Current);
	Current = MoveTemp(Pending);
	Pending.Reset();
	Build.Reset();
	Stats.Shown = Current.Num();
	Stats.TotalTime = FPlatformTime::Seconds() - StartTime;
	return true;
}

void FTerrainStreaming::StartTasks()
{
	const int32 Workers = FMath::Min(FMath::Max(FPlatformMisc::NumberOfCoresIncludingHyperthreads() - 6, 2), Build->Chunks.Num());
	for (int32 Worker = 0; Worker < Workers; ++Worker)
	{
		UE::Tasks::Launch(UE_SOURCE_LOCATION, [Build = Build]
		{
			for (int32 Index = Build->Next++; Index < Build->Chunks.Num() && !Build->bCancelled; Index = Build->Next++)
			{
				const double Start = FPlatformTime::Seconds();
				const FVector& Origin = Build->Chunks[Index];
				UE::Geometry::FDynamicMesh3 Mesh = TerrainMesher::ToDynamicMesh(TerrainMesher::Build(*Build->Terrain, Origin, Build->VoxelSize), MetersToUnits);
				Build->Results.Enqueue({ Origin, MoveTemp(Mesh), FPlatformTime::Seconds() - Start });
			}
		}, UE::Tasks::ETaskPriority::BackgroundNormal);
	}
}

void FTerrainStreaming::ApplyResults(double TimeLimit)
{
	const double Start = FPlatformTime::Seconds();
	FTerrainBuild::FResult Result;
	while (FPlatformTime::Seconds() - Start < TimeLimit && Build->Results.Dequeue(Result))
	{
		++Stats.Finished;
		const int32 Triangles = Result.Mesh.TriangleCount();
		if (Triangles == 0)
		{
			continue;
		}
		Stats.Triangles += Triangles;
		Stats.Mesh.Add(Result.Time);

		const double ApplyStart = FPlatformTime::Seconds();
		UTerrainChunkComponent* Chunk = NewObject<UTerrainChunkComponent>(&Owner);
		Chunk->SetMaterial(0, BuildMaterial.Get());
		Chunk->SetMesh(MoveTemp(Result.Mesh));
		Chunk->SetupAttachment(Owner.GetRootComponent());
		Chunk->SetRelativeLocation(Result.Origin * MetersToUnits);
		Chunk->RegisterComponent();
		Chunk->PrepareCollision();
		Pending.Add(Chunk);
		Stats.Apply.Add(FPlatformTime::Seconds() - ApplyStart);
	}
}

bool FTerrainStreaming::IsBuildReady() const
{
	return Stats.Finished == Stats.Requested
		&& !Pending.ContainsByPredicate([](const TWeakObjectPtr<UTerrainChunkComponent>& Chunk) { return Chunk.IsValid() && !Chunk->IsCollisionPrepared(); });
}

void FTerrainStreaming::CancelBuild()
{
	if (Build)
	{
		Build->bCancelled = true;
		Build.Reset();
	}
	Destroy(Pending);
}

void FTerrainStreaming::Clear()
{
	CancelBuild();
	Destroy(Current);
}

void FTerrainStreaming::Destroy(TArray<TWeakObjectPtr<UTerrainChunkComponent>>& Chunks)
{
	for (const TWeakObjectPtr<UTerrainChunkComponent>& Chunk : Chunks)
	{
		if (Chunk.IsValid())
		{
			Chunk->DestroyComponent();
		}
	}
	Chunks.Reset();
}
