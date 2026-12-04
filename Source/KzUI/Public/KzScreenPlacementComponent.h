// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "KzScreenPlacementComponent.generated.h"

/** Where a widget goes on screen: the point its alignment point lands on. */
USTRUCT(BlueprintType)
struct KZUI_API FKzScreenPlacement
{
	GENERATED_BODY()

	/** As a fraction of the screen: 0, 0 is the top left corner and 1, 1 the bottom right. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement")
	FVector2D Position = FVector2D(0.5, 0.5);

	/** The widget's own point that lands there: 0, 0 its top left corner, 0.5, 0.5 its center. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement")
	FVector2D Alignment = FVector2D(0.5, 0.5);

	bool operator==(const FKzScreenPlacement& Other) const { return Position == Other.Position && Alignment == Other.Alignment; }
};

/**
 * Where widgets go on screen while the actor it is on is the player's view target, as each camera of a cinematic: every Kz Placement Box
 * whose tag it lists moves there. The ones it doesn't list keep the layout they were given.
 */
UCLASS(ClassGroup = (KzUI), meta = (BlueprintSpawnableComponent))
class KZUI_API UKzScreenPlacementComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement", meta = (Categories = "UI.Placement", ForceInlineRow))
	TMap<FGameplayTag, FKzScreenPlacement> Placements;
};