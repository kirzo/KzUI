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

	/**
	 * As a fraction of the Canvas Panel the Kz Placement Box is in, the screen if it fills it: 0, 0 its top left corner and 1, 1 its bottom
	 * right. In a Canvas Panel inside an aspect-locked Size Box it is a fraction of the shot, whatever the screen.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement")
	FVector2D Position = FVector2D(0.5, 0.5);

	/** The widget's own point that lands there: 0, 0 its top left corner, 0.5, 0.5 its center. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement")
	FVector2D Alignment = FVector2D(0.5, 0.5);

#if WITH_EDITORONLY_DATA
	/** Size of the rectangle the editor draws to frame it while looking through the camera, in pixels of a 1080p screen. Only a preview. */
	UPROPERTY(EditAnywhere, Category = "Placement")
	FVector2D PreviewSize = FVector2D(400.0, 300.0);
#endif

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

#if WITH_EDITOR
	/**
	 * Draws the placements of the camera an editor viewport looks through, piloted or as Sequencer's camera cut: a cross on each Position
	 * and a Preview Size rectangle around it by its Alignment, with its tag.
	 */
	static void DrawPreviews(class UCanvas* Canvas, class APlayerController* Player);
#endif
};