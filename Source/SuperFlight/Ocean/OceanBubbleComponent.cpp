#include "OceanBubbleComponent.h"
#include "OceanMindComponent.h"
#include "OceanSurfaceComponent.h"
#include "SuperFlight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr double MeshRadius = 50.0;
	constexpr double MeshMargin = 1.3;
	constexpr double WatchingShare = 2.5;
	constexpr double SearchStep = 10.0;
	constexpr int32 SearchSteps = 18;
}

UOceanBubbleComponent::UOceanBubbleComponent()
{
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> BubbleMaterial(TEXT("/Game/Ocean/M_OceanBubble.M_OceanBubble"));
	SetStaticMesh(Sphere.Get());
	SetMaterial(0, BubbleMaterial.Get());

	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetMobility(EComponentMobility::Movable);
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetReverseCulling(true);
	SetVisibleFlag(false);
	CastShadow = false;
	bVisibleInRayTracing = false;
	bAffectDynamicIndirectLighting = false;
	bAffectDistanceFieldLighting = false;
}

void UOceanBubbleComponent::BeginPlay()
{
	Super::BeginPlay();
	Skin = CreateDynamicMaterialInstance(0);
	Command = MakeUnique<FAutoConsoleCommand>(TEXT("SuperFlight.Ocean.Bubble"),
		TEXT("Raise a bubble from the sea ahead of the camera. Optional: soap, coral, crystal or gemmarium, distance in m, radius in m."),
		FConsoleCommandWithArgsDelegate::CreateUObject(this, &UOceanBubbleComponent::LaunchFromConsole));
}

void UOceanBubbleComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	Command.Reset();
	Super::EndPlay(Reason);
}

void UOceanBubbleComponent::Launch(const FVector2D& Position, EOceanBubbleKind Kind)
{
	Times = { WarningTime, SwellTime, RiseTime, ShowTime, PopTime, RingTime };
	Size = { BubbleRadius, FlyHeight, RingHeight, RingSpeed };
	Center = Position;
	Age = 0.0;
	PopAge = Times.GetPopAge();
	Swell = FOceanSwell();
	bActive = true;
	SetVisibility(false);
	SetComponentTickEnabled(true);
	SetWorldScale3D(FVector(Size.Radius * MetersToUnits * MeshMargin / MeshRadius));
	if (Skin)
	{
		Skin->SetScalarParameterValue(TEXT("Radius"), Size.Radius * MetersToUnits);
		Skin->SetScalarParameterValue(TEXT("Kind"), float(Kind));
	}
	if (UOceanMindComponent* Mind = GetOwner()->FindComponentByClass<UOceanMindComponent>())
	{
		Mind->SpawnSphere(FVector(Center, 0.0), Size.Radius * WatchingShare, { 1.0, 0.0, 0.0 }, Times.Warning, PopAge - Times.Warning, Times.Ring);
	}
}

void UOceanBubbleComponent::Pop()
{
	PopAge = FMath::Min(PopAge, Age);
}

void UOceanBubbleComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bActive)
	{
		return;
	}
	Age += DeltaTime;
	if (IsVisible() && IsTouchingPlayer())
	{
		Pop();
	}

	const FOceanBubbleState State = FOceanBubbleState::Get(Times, Size, Age, PopAge);
	Swell = State.Swell;
	Swell.Center = Center;
	CenterHeight = State.Height;
	SetWorldLocation(FVector(Center, State.Height) * MetersToUnits);
	SetVisibility(State.bVisible);
	if (Skin)
	{
		Skin->SetScalarParameterValue(TEXT("Shape"), State.Shape);
		Skin->SetScalarParameterValue(TEXT("Pop"), State.Pop);
		Skin->SetScalarParameterValue(TEXT("Age"), Age);
	}
	if (State.bFinished)
	{
		Swell = FOceanSwell();
		bActive = false;
		SetComponentTickEnabled(false);
	}
}

bool UOceanBubbleComponent::IsTouchingPlayer() const
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	return Pawn && FVector::Distance(Pawn->GetActorLocation() / MetersToUnits, FVector(Center, CenterHeight)) < Size.Radius;
}

void UOceanBubbleComponent::LaunchFromConsole(const TArray<FString>& Args)
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!PlayerController)
	{
		return;
	}
	TArray<FString> Numbers = Args;
	EOceanBubbleKind Kind = EOceanBubbleKind::Soap;
	if (Numbers.Num() && !Numbers[0].IsNumeric())
	{
		if (Numbers[0] == TEXT("coral"))
		{
			Kind = EOceanBubbleKind::Coral;
		}
		else if (Numbers[0] == TEXT("crystal"))
		{
			Kind = EOceanBubbleKind::Crystal;
		}
		else if (Numbers[0] == TEXT("gemmarium"))
		{
			Kind = EOceanBubbleKind::Gemmarium;
		}
		else if (Numbers[0] != TEXT("soap"))
		{
			UE_LOG(LogSuperFlight, Warning, TEXT("Choose a bubble: soap, coral, crystal or gemmarium. Example: SuperFlight.Ocean.Bubble coral 700 100"));
			return;
		}
		Numbers.RemoveAt(0);
	}
	if (Numbers.IsValidIndex(1))
	{
		BubbleRadius = FMath::Max(FCString::Atof(*Numbers[1]), 10.f);
	}
	const double Distance = Numbers.IsValidIndex(0) ? FMath::Max(FCString::Atod(*Numbers[0]), 0.0) : LaunchDistance;
	FVector Camera;
	FRotator Rotation;
	PlayerController->GetPlayerViewPoint(Camera, Rotation);
	const FVector2D From = FVector2D(Camera) / MetersToUnits;
	const FVector2D Position = FindOpenWater(From, FVector2D(FRotator(0.0, Rotation.Yaw, 0.0).Vector()), Distance);
	Launch(Position, Kind);
	UE_LOG(LogSuperFlight, Display, TEXT("Bubble at %.0f %.0f m, %.0f m away."), Position.X, Position.Y, FVector2D::Distance(From, Position));
}

FVector2D UOceanBubbleComponent::FindOpenWater(const FVector2D& From, const FVector2D& Direction, double Distance) const
{
	const UOceanSurfaceComponent* Surface = GetOwner()->FindComponentByClass<UOceanSurfaceComponent>();
	FVector2D Best = From + Direction * Distance;
	double Widest = -1.0;
	for (int32 Step = 0; Surface && Step <= SearchSteps * 2; ++Step)
	{
		const double Angle = ((Step + 1) / 2) * SearchStep * (Step % 2 ? 1.0 : -1.0);
		const FVector2D Position = From + Direction.GetRotated(Angle) * Distance;
		const double Room = Surface->GetRockDistance(Position);
		if (Room > Widest)
		{
			Widest = Room;
			Best = Position;
		}
		if (Room > BubbleRadius * 1.5)
		{
			return Position;
		}
	}
	return Best;
}
