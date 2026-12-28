#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HAL/IConsoleManager.h"
#include "OceanSpheres.h"
#include "OceanMindComponent.generated.h"

UCLASS()
class UOceanMindComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void UpdateMind(double DeltaSeconds, const FVector& Viewer, double Speed, const FVector2D& PlanetSize);
	void ReportEvent(const FVector& Position, double Radius, double Strength);
	void SpawnSphere(const FVector& Position, double Radius, const FOceanMood& Mood, double RiseTime, double HoldTime, double FallTime);
	void ClearSpheres();
	void LockMood(const FOceanMood& InMood);
	void UnlockMood();
	const FOceanMood& GetPlayerMood() const { return PlayerMood; }
	const TArray<FOceanSphere>& GetActiveSpheres() const { return Active; }
	int32 GetNumSpawned() const { return Spawned.Num(); }
	bool IsLocked() const { return Locked.IsSet(); }

	UPROPERTY(EditAnywhere, Category="Player", meta=(ClampMin="1", Units="m"))
	float PlayerRadius = 200.f;

	UPROPERTY(EditAnywhere, Category="Player", meta=(ClampMin="1", Units="m/s"))
	float NoticeSpeed = 100.f;

	UPROPERTY(EditAnywhere, Category="Player", meta=(ClampMin="0.1", Units="s"))
	float SlowestNoticeTime = 5.f;

	UPROPERTY(EditAnywhere, Category="Player", meta=(ClampMin="0.1", Units="s"))
	float FastestNoticeTime = 2.f;

	UPROPERTY(EditAnywhere, Category="Player", meta=(ClampMin="0.1", Units="s"))
	float AttentionFallTime = 20.f;

	UPROPERTY(EditAnywhere, Category="Events", meta=(ClampMin="0.1", Units="s"))
	float EventRiseTime = 3.f;

	UPROPERTY(EditAnywhere, Category="Events", meta=(ClampMin="0.1", Units="s"))
	float EventFallTime = 60.f;

	UPROPERTY(EditAnywhere, Category="Spawned", meta=(ClampMin="0.1", Units="s"))
	float SpawnRiseTime = 3.f;

	UPROPERTY(EditAnywhere, Category="Spawned", meta=(ClampMin="0.1", Units="s"))
	float SpawnFallTime = 5.f;

private:
	struct FSpawnedSphere
	{
		FOceanSphere Sphere;
		double RiseTime = 0.0;
		double HoldTime = 0.0;
		double FallTime = 0.0;
		double Age = 0.0;
		double Shown = 0.0;

		double GetStrength() const;
	};

	void MoodFromConsole(const TArray<FString>& Args);
	void EventFromConsole(const TArray<FString>& Args);
	void SpawnFromConsole(const TArray<FString>& Args);
	FVector GetLookedAtPosition() const;

	FOceanMood PlayerMood;
	TOptional<FOceanMood> Locked;
	TArray<FSpawnedSphere> Spawned;
	TArray<FOceanSphere> Active;
	TArray<TUniquePtr<FAutoConsoleCommand>> Commands;
};
