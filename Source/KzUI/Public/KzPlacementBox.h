// Copyright 2026 kirzo

#pragma once

#include "Components/CanvasPanelSlot.h"
#include "Components/ContentWidget.h"
#include "Engine/EngineBaseTypes.h"
#include "GameplayTagContainer.h"
#include "KzScreenPlacementComponent.h"
#include "KzPlacementBox.generated.h"

class SBox;

/**
 * Places its content where the owning player's view target says, through the target's Kz Screen Placement Component and this box's
 * Placement tag: a choice menu moves with each camera cut of a cinematic. Goes straight in a Canvas Panel, anchored to a point, and
 * sets that slot's anchors, so placements are fractions of that panel; while the view target has no placement for the tag, the slot
 * keeps the layout it was given.
 */
UCLASS(meta = (PrioritizeCategories = "KzUI"))
class KZUI_API UKzPlacementBox : public UContentWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(Category = "KzUI|Placement", EditAnywhere, BlueprintReadOnly, meta = (Categories = "UI.Placement"))
	FGameplayTag Placement;

	//~ Begin UWidget Interface
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
	//~ End UWidget Interface

protected:
	//~ Begin UPanelWidget Interface
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void OnSlotAdded(UPanelSlot* InSlot) override;
	virtual void OnSlotRemoved(UPanelSlot* InSlot) override;
	//~ End UPanelWidget Interface

private:
	/** After the actors tick, so a camera cut of this frame is already the view target before anything paints. */
	void OnWorldPostActorTick(UWorld* World, ELevelTick TickType, float DeltaSeconds);

	/** Moves the slot to NewPlacement, or back to its layout with none; only a change touches the slot. */
	void ApplyPlacement(const FKzScreenPlacement* NewPlacement);

	TSharedPtr<SBox> MyBox;
	FDelegateHandle PostActorTickHandle;

	/** The slot's layout as given, kept the first time a placement moves it. */
	TOptional<FAnchorData> LaidOutLayout;
	TOptional<FKzScreenPlacement> Applied;
};