#include "OceanMindComponent.h"
#include "SuperFlight.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
	constexpr double MetersToUnits = 100.0;
	constexpr double LookDistance = 3000.0;
	constexpr double ShowTime = 1.0;

	double MoveTowards(double Value, double Target, double DeltaSeconds, double RiseTime, double FallTime)
	{
		return Target > Value
			? FMath::Min(Target, Value + DeltaSeconds / FMath::Max(RiseTime, 0.1))
			: FMath::Max(Target, Value - DeltaSeconds / FMath::Max(FallTime, 0.1));
	}

	double GetNumber(const TArray<FString>& Args, int32 Index, double Default)
	{
		return Args.IsValidIndex(Index) ? FCString::Atod(*Args[Index]) : Default;
	}
}

double UOceanMindComponent::FSpawnedSphere::GetStrength() const
{
	const double Rise = Age / FMath::Max(RiseTime, 0.1);
	const double Fall = 1.0 - (Age - RiseTime - HoldTime) / FMath::Max(FallTime, 0.1);
	return FMath::Clamp(FMath::Min(Rise, Fall), 0.0, 1.0);
}

void UOceanMindComponent::BeginPlay()
{
	Super::BeginPlay();
	auto AddCommand = [this](const TCHAR* Name, const TCHAR* Help, void (UOceanMindComponent::*Run)(const TArray<FString>&))
	{
		Commands.Add(MakeUnique<FAutoConsoleCommand>(Name, Help, FConsoleCommandWithArgsDelegate::CreateUObject(this, Run)));
	};
	AddCommand(TEXT("SuperFlight.Ocean.Mood"), TEXT("Lock the mood of the player's sphere: attention agitation sync, each 0 to 1. No numbers unlocks it."), &UOceanMindComponent::MoodFromConsole);
	AddCommand(TEXT("SuperFlight.Ocean.Event"), TEXT("Disturb the ocean where the camera looks, as an explosion would. Optional: strength 0 to 1, radius in m."), &UOceanMindComponent::EventFromConsole);
	AddCommand(TEXT("SuperFlight.Ocean.Spawn"), TEXT("Put a mood sphere where the camera looks: watching, angry or sync. Optional: radius in m, strength 0 to 1, seconds (0 stays until cleared)."), &UOceanMindComponent::SpawnFromConsole);
	Commands.Add(MakeUnique<FAutoConsoleCommand>(TEXT("SuperFlight.Ocean.Clear"), TEXT("Remove all mood spheres except the player's."), FConsoleCommandDelegate::CreateUObject(this, &UOceanMindComponent::ClearSpheres)));
}

void UOceanMindComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	Commands.Reset();
	Super::EndPlay(Reason);
}

void UOceanMindComponent::UpdateMind(double DeltaSeconds, const FVector& Viewer, double Speed, const FVector2D& PlanetSize)
{
	const double Closeness = FMath::Clamp(1.0 - FMath::Abs(Viewer.Z) / PlayerRadius, 0.0, 1.0);
	const double Quickness = FMath::Clamp(Speed / NoticeSpeed, 0.0, 1.0);
	const double NoticeTime = Locked ? FastestNoticeTime : FMath::Lerp(SlowestNoticeTime, FastestNoticeTime, 0.5 * (Closeness + Quickness));
	const double CalmTime = Locked ? FastestNoticeTime : AttentionFallTime;
	const FOceanMood Target = Locked.Get({ Closeness > 0.0 ? 1.0 : 0.0, 0.0, 0.0 });
	PlayerMood.Attention = MoveTowards(PlayerMood.Attention, Target.Attention, DeltaSeconds, NoticeTime, CalmTime);
	PlayerMood.Agitation = MoveTowards(PlayerMood.Agitation, Target.Agitation, DeltaSeconds, NoticeTime, CalmTime);
	PlayerMood.Sync = MoveTowards(PlayerMood.Sync, Target.Sync, DeltaSeconds, NoticeTime, CalmTime);

	for (FSpawnedSphere& Spawn : Spawned)
	{
		Spawn.Age += DeltaSeconds;
		FVector& Center = Spawn.Sphere.Center;
		Center.X += FMath::RoundToDouble((Viewer.X - Center.X) / PlanetSize.X) * PlanetSize.X;
		Center.Y += FMath::RoundToDouble((Viewer.Y - Center.Y) / PlanetSize.Y) * PlanetSize.Y;
	}
	Spawned.RemoveAll([](const FSpawnedSphere& Spawn) { return Spawn.Age > Spawn.RiseTime + Spawn.HoldTime + Spawn.FallTime; });
	Spawned.StableSort([&Viewer](const FSpawnedSphere& A, const FSpawnedSphere& B)
	{
		return FVector::Distance(A.Sphere.Center, Viewer) - A.Sphere.Radius < FVector::Distance(B.Sphere.Center, Viewer) - B.Sphere.Radius;
	});

	constexpr int32 MaxShown = FOceanSphere::MaxActive - 1;
	int32 NumShown = 0;
	for (const FSpawnedSphere& Spawn : Spawned)
	{
		NumShown += Spawn.Shown > 0.0;
	}

	Active.Reset();
	if (FMath::Max3(PlayerMood.Attention, PlayerMood.Agitation, PlayerMood.Sync) > 0.0)
	{
		Active.Add({ Viewer, PlayerRadius, PlayerMood });
	}
	for (int32 Index = 0; Index < Spawned.Num(); ++Index)
	{
		FSpawnedSphere& Spawn = Spawned[Index];
		if (Index < MaxShown && (Spawn.Shown > 0.0 || NumShown < MaxShown))
		{
			NumShown += Spawn.Shown == 0.0;
			Spawn.Shown = FMath::Min(1.0, Spawn.Shown + DeltaSeconds / ShowTime);
		}
		else
		{
			Spawn.Shown = FMath::Max(0.0, Spawn.Shown - DeltaSeconds / ShowTime);
		}
		if (Spawn.Shown > 0.0)
		{
			const double Strength = Spawn.GetStrength() * Spawn.Shown;
			const FOceanMood& Mood = Spawn.Sphere.Mood;
			Active.Add({ Spawn.Sphere.Center, Spawn.Sphere.Radius, { Mood.Attention * Strength, Mood.Agitation * Strength, Mood.Sync * Strength } });
		}
	}
}

void UOceanMindComponent::ReportEvent(const FVector& Position, double Radius, double Strength)
{
	SpawnSphere(Position, Radius, { 0.0, Strength, 0.0 }, EventRiseTime, 0.0, EventFallTime);
}

void UOceanMindComponent::SpawnSphere(const FVector& Position, double Radius, const FOceanMood& Mood, double RiseTime, double HoldTime, double FallTime)
{
	FSpawnedSphere& Spawn = Spawned.AddDefaulted_GetRef();
	Spawn.Sphere.Center = Position;
	Spawn.Sphere.Radius = FMath::Max(Radius, 1.0);
	Spawn.Sphere.Mood = { FMath::Clamp(Mood.Attention, 0.0, 1.0), FMath::Clamp(Mood.Agitation, 0.0, 1.0), FMath::Clamp(Mood.Sync, 0.0, 1.0) };
	Spawn.RiseTime = RiseTime;
	Spawn.HoldTime = HoldTime;
	Spawn.FallTime = FallTime;
}

void UOceanMindComponent::MoodFromConsole(const TArray<FString>& Args)
{
	if (Args.IsEmpty())
	{
		UnlockMood();
	}
	else
	{
		LockMood({ GetNumber(Args, 0, 0.0), GetNumber(Args, 1, 0.0), GetNumber(Args, 2, 0.0) });
	}
}

void UOceanMindComponent::EventFromConsole(const TArray<FString>& Args)
{
	ReportEvent(GetLookedAtPosition(), GetNumber(Args, 1, 300.0), GetNumber(Args, 0, 1.0));
}

void UOceanMindComponent::ClearSpheres()
{
	Spawned.Reset();
}

void UOceanMindComponent::SpawnFromConsole(const TArray<FString>& Args)
{
	const FString Name = Args.IsEmpty() ? FString() : Args[0];
	const double Strength = GetNumber(Args, 2, 1.0);
	FOceanMood Mood;
	if (Name == TEXT("watching"))
	{
		Mood.Attention = Strength;
	}
	else if (Name == TEXT("angry"))
	{
		Mood.Agitation = Strength;
	}
	else if (Name == TEXT("sync"))
	{
		Mood.Sync = Strength;
	}
	else
	{
		UE_LOG(LogSuperFlight, Warning, TEXT("Choose a mood: watching, angry or sync. Example: SuperFlight.Ocean.Spawn angry 300 1 30"));
		return;
	}
	const double Seconds = GetNumber(Args, 3, 30.0);
	SpawnSphere(GetLookedAtPosition(), GetNumber(Args, 1, 300.0), Mood, SpawnRiseTime, Seconds > 0.0 ? Seconds : TNumericLimits<double>::Max(), SpawnFallTime);
}

FVector UOceanMindComponent::GetLookedAtPosition() const
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!PlayerController)
	{
		return FVector::ZeroVector;
	}
	FVector Camera;
	FRotator Rotation;
	PlayerController->GetPlayerViewPoint(Camera, Rotation);
	const FVector Direction = Rotation.Vector();
	FHitResult Hit;
	FCollisionQueryParams Query;
	Query.AddIgnoredActor(PlayerController->GetPawn());
	if (GetWorld()->LineTraceSingleByChannel(Hit, Camera, Camera + Direction * LookDistance * MetersToUnits, ECC_Visibility, Query) && Hit.Location.Z > 0.0)
	{
		return Hit.Location / MetersToUnits;
	}
	Camera /= MetersToUnits;
	const double ToWater = Direction.Z < 0.0 && Camera.Z > 0.0 ? FMath::Min(-Camera.Z / Direction.Z, LookDistance) : LookDistance;
	const FVector End = Camera + Direction * ToWater;
	return FVector(End.X, End.Y, 0.0);
}

void UOceanMindComponent::LockMood(const FOceanMood& InMood)
{
	Locked = FOceanMood{ FMath::Clamp(InMood.Attention, 0.0, 1.0), FMath::Clamp(InMood.Agitation, 0.0, 1.0), FMath::Clamp(InMood.Sync, 0.0, 1.0) };
}

void UOceanMindComponent::UnlockMood()
{
	Locked.Reset();
}
