#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

class AActor;
class FPlanetTerrain;
class UMaterialInterface;
class UTerrainChunkComponent;
struct FTerrainBuild;

struct FTerrainStats
{
	struct FTime
	{
		double Sum = 0.0;
		double Longest = 0.0;
		int32 Count = 0;

		void Add(double Seconds);
		FString ToString() const;
	};

	int32 Requested = 0;
	int32 Finished = 0;
	int32 Shown = 0;
	int64 Triangles = 0;
	double TotalTime = 0.0;
	FTime Mesh;
	FTime Apply;
	FTime Collision;
};

class FTerrainStreaming
{
public:
	explicit FTerrainStreaming(AActor& InOwner);
	~FTerrainStreaming();

	void Generate(const TSharedRef<const FPlanetTerrain>& Terrain, double VoxelSize, UMaterialInterface* Material, const FVector& Viewer);
	bool Update(double TimeLimit);
	void Clear();

	bool IsGenerating() const { return Build.IsValid(); }
	const FTerrainStats& GetStats() const { return Stats; }

private:
	void CancelBuild();
	void StartTasks();
	void ApplyResults(double TimeLimit);
	bool IsBuildReady() const;
	static void Destroy(TArray<TWeakObjectPtr<UTerrainChunkComponent>>& Chunks);

	AActor& Owner;
	TSharedPtr<FTerrainBuild> Build;
	TWeakObjectPtr<UMaterialInterface> BuildMaterial;
	TArray<TWeakObjectPtr<UTerrainChunkComponent>> Pending;
	TArray<TWeakObjectPtr<UTerrainChunkComponent>> Current;
	FTerrainStats Stats;
	double StartTime = 0.0;
};
