#pragma once

#include "CoreMinimal.h"
#include "IslandModifiers.generated.h"

class FIslandShape;
struct FIslandDefinition;

USTRUCT()
struct FIslandModifier
{
	GENERATED_BODY()

	virtual ~FIslandModifier() = default;
	virtual TSharedPtr<const FIslandShape> Create(const FIslandDefinition& Island, uint32 Seed) const { return nullptr; }
};

/** Main land mass: outline, size and elevation */
USTRUCT(DisplayName="Base")
struct FIslandBase : public FIslandModifier
{
	GENERATED_BODY()

	/** How far the coast moves in and out. 0 is a circle */
	UPROPERTY(EditAnywhere, Category="Base", meta=(ClampMin="0", ClampMax="1"))
	FFloatInterval Outline = FFloatInterval(0.3f, 0.55f);

	/** Distance between hills */
	UPROPERTY(EditAnywhere, Category="Base", meta=(ClampMin="50", Units="m"))
	FFloatInterval HillSize = FFloatInterval(220.f, 320.f);

	/** Height of each flat step. 0 makes no steps */
	UPROPERTY(EditAnywhere, Category="Base", meta=(ClampMin="0", Units="m"))
	FFloatInterval TerraceHeight = FFloatInterval(0.f, 0.f);

	/** Bumps on all surfaces */
	UPROPERTY(EditAnywhere, Category="Base", meta=(ClampMin="0", ClampMax="80", Units="m"))
	FFloatInterval Roughness = FFloatInterval(25.f, 45.f);

	virtual TSharedPtr<const FIslandShape> Create(const FIslandDefinition& Island, uint32 Seed) const override;
};

/** Use in place of Base. Noise decides where land is, so there can be bays, lakes and several small islands */
USTRUCT(DisplayName="Noise land")
struct FIslandNoiseLand : public FIslandModifier
{
	GENERATED_BODY()

	/** Size of the largest noise features */
	UPROPERTY(EditAnywhere, Category="Noise", meta=(ClampMin="50", Units="m"))
	FFloatInterval FeatureSize = FFloatInterval(500.f, 800.f);

	/** Layers of noise. Each has half the size of the one before */
	UPROPERTY(EditAnywhere, Category="Noise", meta=(ClampMin="1", ClampMax="6"))
	int32 Octaves = 4;

	/** Strength of each layer compared to the one before. Higher is rougher */
	UPROPERTY(EditAnywhere, Category="Noise", meta=(ClampMin="0.3", ClampMax="0.8"))
	FFloatInterval Persistence = FFloatInterval(0.45f, 0.55f);

	/** Part of the island radius where land gets lower toward the edge */
	UPROPERTY(EditAnywhere, Category="Mask", meta=(ClampMin="0.05", ClampMax="1"))
	FFloatInterval Softness = FFloatInterval(0.4f, 0.6f);

	/** Lower noise is under water. Higher values leave less land */
	UPROPERTY(EditAnywhere, Category="Mask", meta=(ClampMin="0.02", ClampMax="0.9"))
	FFloatInterval Threshold = FFloatInterval(0.3f, 0.4f);

	virtual TSharedPtr<const FIslandShape> Create(const FIslandDefinition& Island, uint32 Seed) const override;
};

/** Pushes the upper part of slopes outward */
USTRUCT(DisplayName="Overhangs")
struct FIslandOverhangs : public FIslandModifier
{
	GENERATED_BODY()

	/** How far the rock is pushed outward */
	UPROPERTY(EditAnywhere, Category="Overhangs", meta=(ClampMin="0", ClampMax="100", Units="m"))
	FFloatInterval Depth = FFloatInterval(20.f, 45.f);

	/** Height from one overhang to the next */
	UPROPERTY(EditAnywhere, Category="Overhangs", meta=(ClampMin="20", Units="m"))
	FFloatInterval Spacing = FFloatInterval(70.f, 120.f);

	virtual TSharedPtr<const FIslandShape> Create(const FIslandDefinition& Island, uint32 Seed) const override;
};

/** Cuts tunnels and chambers, above and below water */
USTRUCT(DisplayName="Caves")
struct FIslandCaves : public FIslandModifier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Caves", meta=(ClampMin="0", ClampMax="60", Units="m"))
	FFloatInterval TunnelRadius = FFloatInterval(9.f, 16.f);

	/** Distance between tunnels */
	UPROPERTY(EditAnywhere, Category="Caves", meta=(ClampMin="40", Units="m"))
	FFloatInterval Spacing = FFloatInterval(120.f, 180.f);

	/** 0 makes no chambers, 1 makes large ones everywhere */
	UPROPERTY(EditAnywhere, Category="Caves", meta=(ClampMin="0", ClampMax="1"))
	FFloatInterval Chambers = FFloatInterval(0.3f, 0.6f);

	virtual TSharedPtr<const FIslandShape> Create(const FIslandDefinition& Island, uint32 Seed) const override;
};

USTRUCT(DisplayName="Arches")
struct FIslandArches : public FIslandModifier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Arches", meta=(ClampMin="0", ClampMax="100"))
	FInt32Interval Count = FInt32Interval(3, 9);

	UPROPERTY(EditAnywhere, Category="Arches", meta=(ClampMin="10", ClampMax="500", Units="m"))
	FFloatInterval Radius = FFloatInterval(90.f, 230.f);

	UPROPERTY(EditAnywhere, Category="Arches", meta=(ClampMin="4", ClampMax="100", Units="m"))
	FFloatInterval Thickness = FFloatInterval(18.f, 38.f);

	virtual TSharedPtr<const FIslandShape> Create(const FIslandDefinition& Island, uint32 Seed) const override;
};

USTRUCT(DisplayName="Spires")
struct FIslandSpires : public FIslandModifier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Spires", meta=(ClampMin="0", ClampMax="100"))
	FInt32Interval Count = FInt32Interval(3, 12);

	/** Height above water */
	UPROPERTY(EditAnywhere, Category="Spires", meta=(ClampMin="10", ClampMax="1500", Units="m"))
	FFloatInterval Height = FFloatInterval(200.f, 560.f);

	/** Radius at the bottom */
	UPROPERTY(EditAnywhere, Category="Spires", meta=(ClampMin="10", ClampMax="300", Units="m"))
	FFloatInterval Radius = FFloatInterval(40.f, 85.f);

	/** How far the tip is from the point above the bottom */
	UPROPERTY(EditAnywhere, Category="Spires", meta=(ClampMin="0", ClampMax="500", Units="m"))
	FFloatInterval Lean = FFloatInterval(0.f, 140.f);

	virtual TSharedPtr<const FIslandShape> Create(const FIslandDefinition& Island, uint32 Seed) const override;
};

/** Rocks in the air */
USTRUCT(DisplayName="Floating formations")
struct FIslandFloatingRocks : public FIslandModifier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Floating formations", meta=(ClampMin="0", ClampMax="100"))
	FInt32Interval Count = FInt32Interval(3, 12);

	/** Height above water */
	UPROPERTY(EditAnywhere, Category="Floating formations", meta=(ClampMin="0", ClampMax="1500", Units="m"))
	FFloatInterval Altitude = FFloatInterval(300.f, 580.f);

	UPROPERTY(EditAnywhere, Category="Floating formations", meta=(ClampMin="10", ClampMax="300", Units="m"))
	FFloatInterval Radius = FFloatInterval(25.f, 85.f);

	virtual TSharedPtr<const FIslandShape> Create(const FIslandDefinition& Island, uint32 Seed) const override;
};
