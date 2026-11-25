// Copyright 2026 kirzo

#pragma once

#include "Components/ProgressBar.h"
#include "KzSelectableWidgetInterface.h"
#include "KzWidgetStyle.h"
#include "KzProgressBar.generated.h"

/**
 * ProgressBar with per-state looks (transform, opacity, loops, and the colour of a text look as its
 * fill), so the bar of a slider row reacts with the row's texts. It is never an option itself: states
 * arrive from the option it belongs to, a KzOptionWidget row or a KzTextBlock's Linked Widgets.
 */
UCLASS(meta = (PrioritizeCategories = "Style"))
class KZUI_API UKzProgressBar : public UProgressBar, public IKzSelectableWidgetInterface
{
	GENERATED_BODY()

public:
	/** Per-state looks. Null leaves the bar as it is. */
	UPROPERTY(Category = Style, EditAnywhere, BlueprintReadOnly)
	TSubclassOf<UKzWidgetStyleSet> Style;

#if WITH_EDITORONLY_DATA
	/** State shown in the designer. */
	UPROPERTY(Category = Style, EditAnywhere)
	EKzUIWidgetState PreviewState = EKzUIWidgetState::Normal;
#endif

	/** Replaces the style set and shows its look at once. */
	UFUNCTION(Category = "KzUI|ProgressBar", BlueprintCallable)
	void SetStyle(TSubclassOf<UKzWidgetStyleSet> NewStyle);

	//~ Begin UWidget Interface
	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void SetIsEnabled(bool bInIsEnabled) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	//~ End UWidget Interface

public:
	//~ Begin IKzSelectableWidgetInterface
	virtual bool IsSelectable_Implementation() const override { return false; }
	virtual void OnSelect_Implementation() override;
	virtual void OnDeselect_Implementation() override;
	virtual void OnHovered_Implementation() override;
	virtual void OnUnhovered_Implementation() override;
	//~ End IKzSelectableWidgetInterface

private:
	bool bHovered = false;

	bool bSelected = false;

	FKzStyleAnimator Animator;

	/** Takes the look of the current state, blending into it with bAnimate. */
	void ApplyStyle(bool bAnimate);

	/** Writes the animator's pose: a text look's colour as the fill with bColors, transform and opacity always. */
	void ApplyPose(bool bColors);
};