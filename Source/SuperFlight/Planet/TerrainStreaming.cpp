#include "TerrainStreaming.h"
#include "IslandDefinition.h"
#include "PlanetTerrain.h"
#include "SuperFlight.h"
#include "TerrainChunkComponent.h"
#include "TerrainMesher.h"
#include "Containers/Queue.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "PackedNormal.h"
#include "Tasks/Task.h"

namespace
{
	constexpr int64 RenderBytesPerCorner = sizeof(FVector3f) + 2 * sizeof(FPackedRGBA16N) + sizeof(FVector2f) + sizeof(FColor) + sizeof(uint32);
}

struct FTerrainBuild
{
	struct FResult
	{
		int32 SynTexLayer = INDEX_NONE;
		FVector Origin;
		UE::Geometry::FDynamicMesh3 Mesh;
		double Time = 0.0;
	};

	explicit FTerrainBuild(const TSharedRef<const FPlanetTerrain>& InTerrain, const TSharedRef<const FIslandDefinition>& InIsland, double InVoxelSize)
		: Terrain(InTerrain)
		, Island(InIsland)
		, VoxelSize(InVoxelSize)
	{
	}

	int32 Num() const { return Island->SynTexLayers.Num() + Chunks.Num(); }

	FResult Create(int32 Index) const
	{
		const double Start = FPlatformTime::Seconds();
		const int32 Chunk = Index - Island->SynTexLayers.Num();
		FResult Result;
		if (Chunk < 0)
		{
			Result.SynTexLayer = Index;
			Result.Mesh = TerrainMesher::ToDynamicMesh(Island->SynTexLayers[Index].Build(*Terrain, Result.Origin), MetersToUnits);
		}
		else
		{
			Result.Origin = Chunks[Chunk];
			Result.Mesh = TerrainMesher::ToDynamicMesh(TerrainMesher::Build(*Terrain, Result.Origin, VoxelSize), MetersToUnits);
		}
		Result.Time = FPlatformTime::Seconds() - Start;
		return Result;
	}

	const TSharedRef<const FPlanetTerrain> Terrain;
	const TSharedRef<const FIslandDefinition> Island;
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

void FTerrainStreaming::Generate(const TSharedRef<const FPlanetTerrain>& Terrain, const TSharedRef<const FIslandDefinition>& Island, double VoxelSize, UMaterialInterface* Material, const FVector& Viewer)
{
	CancelBuild();
	Stats = FTerrainStats();
	StartTime = FPlatformTime::Seconds();
	Build = MakeShared<FTerrainBuild>(Terrain, Island, VoxelSize);
	BuildMaterial = Material;
	SynTexMaterials.Reset();
	for (const FIslandSynTex& Layer : Island->SynTexLayers)
	{
		SynTexMaterials.Add(Layer.Material ? Layer.Material.Get() : Material);
	}

	const double Size = TerrainMesher::ChunkVoxels * VoxelSize;
	const FBox Bounds = Terrain->GetBounds();
	const FIntVector First(FMath::FloorToInt32(Bounds.Min.X / Size), FMath::FloorToInt32(Bounds.Min.Y / Size), FMath::FloorToInt32(Bounds.Min.Z / Size));
	const FIntVector Last(FMath::FloorToInt32(Bounds.Max.X / Size), FMath::FloorToInt32(Bounds.Max.Y / Size), FMath::FloorToInt32(Bounds.Max.Z / Size));
	Grid.Box = FBox(FVector(First) * Size, FVector(Last + FIntVector(1)) * Size);
	Grid.Chunks = Last - First + FIntVector(1);
	Grid.VoxelSize = VoxelSize;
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
			Stats.CollisionMemory += Chunk->GetCollisionMemory();
		}
	}
	Destroy(Current);
	Current = MoveTemp(Pending);
	CurrentChunkSize = TerrainMesher::ChunkVoxels * Grid.VoxelSize;
	Pending.Reset();
	Build.Reset();
	Stats.Shown = Current.Num() - Stats.SynTexLayers;
	Stats.TotalTime = FPlatformTime::Seconds() - StartTime;
	return true;
}

void FTerrainStreaming::StartTasks()
{
	const int32 Workers = FMath::Min(FMath::Max(FPlatformMisc::NumberOfCoresIncludingHyperthreads() - 6, 2), Build->Num());
	for (int32 Worker = 0; Worker < Workers; ++Worker)
	{
		UE::Tasks::Launch(UE_SOURCE_LOCATION, [Build = Build]
		{
			for (int32 Index = Build->Next++; Index < Build->Num() && !Build->bCancelled; Index = Build->Next++)
			{
				Build->Results.Enqueue(Build->Create(Index));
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
		const bool bIsSynTex = Result.SynTexLayer != INDEX_NONE;
		const int32 Triangles = Result.Mesh.TriangleCount();
		if (bIsSynTex)
		{
			const FIslandSynTex& Layer = Build->Island->SynTexLayers[Result.SynTexLayer];
			UE_LOG(LogSuperFlight, Display, TEXT("SynTex layer %d (%s): ground at %.0f m, %d triangles, %.0f ms."), Result.SynTexLayer, *Layer.Name, Result.Origin.Z, Triangles, Result.Time * 1000.0);
			UE_CLOG(Triangles == 0, LogSuperFlight, Warning, TEXT("SynTex layer %d (%s) is empty. Check that it has a texture with dark pixels."), Result.SynTexLayer, *Layer.Name);
			UE_CLOG(Triangles > 0 && Result.Origin.Z < 0.0, LogSuperFlight, Warning, TEXT("SynTex layer %d (%s) stands under water. Change its position."), Result.SynTexLayer, *Layer.Name);
		}
		if (Triangles == 0)
		{
			continue;
		}
		Stats.Triangles += Triangles;
		Stats.MeshMemory += TerrainMesher::GetMemory(Result.Mesh);
		Stats.RenderMemory += Triangles * 3 * RenderBytesPerCorner;
		if (bIsSynTex)
		{
			++Stats.SynTexLayers;
		}
		else
		{
			Stats.Mesh.Add(Result.Time);
		}

		const double ApplyStart = FPlatformTime::Seconds();
		UTerrainChunkComponent* Chunk = NewObject<UTerrainChunkComponent>(&Owner);
		Chunk->bIsSynTex = bIsSynTex;
		Chunk->SetMaterial(0, bIsSynTex ? SynTexMaterials[Result.SynTexLayer].Get() : BuildMaterial.Get());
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
	return Stats.Finished == Build->Num()
		&& !Pending.ContainsByPredicate([](const TWeakObjectPtr<UTerrainChunkComponent>& Chunk) { return Chunk.IsValid() && !Chunk->IsCollisionPrepared(); });
}

void FTerrainStreaming::DrawChunks() const
{
#if ENABLE_DRAW_DEBUG
	auto Draw = [this](const TArray<TWeakObjectPtr<UTerrainChunkComponent>>& Chunks, double Size, const FColor& Color)
	{
		const FVector Extent(Size * 0.5 * MetersToUnits);
		for (const TWeakObjectPtr<UTerrainChunkComponent>& Chunk : Chunks)
		{
			if (Chunk.IsValid() && !Chunk->bIsSynTex)
			{
				DrawDebugBox(Owner.GetWorld(), Chunk->GetComponentLocation() + Extent, Extent, Color);
			}
		}
	};
	Draw(Current, CurrentChunkSize, FColor::Green);
	Draw(Pending, TerrainMesher::ChunkVoxels * Grid.VoxelSize, FColor::Yellow);
#endif
}

void FTerrainStreaming::DrawBox() const
{
#if ENABLE_DRAW_DEBUG
	if (Grid.Box.IsValid)
	{
		constexpr float Thickness = 300.f;
		DrawDebugBox(Owner.GetWorld(), Grid.Box.GetCenter() * MetersToUnits, Grid.Box.GetExtent() * MetersToUnits, FColor::Orange, false, -1.f, 0, Thickness);
	}
#endif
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
