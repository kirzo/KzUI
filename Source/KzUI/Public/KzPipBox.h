// Copyright 2026 kirzo

#pragma once

#include "Blueprint/UserWidgetPool.h"
#include "Components/Widget.h"
#include "KzPipBox.generated.h"

class SGridPanel;

/**
 * Shows a value as pips, one per unit of Max, each full to its share of Value: 2.5 out of 4 is two full, one half and one empty.
 * Pip Class implements Kz Pip Interface and only hears of its own changes. Pips Per Row breaks them into rows, filled from the top left.
 */
UCLASS(meta = (PrioritizeCategories = "KzUI"))
class KZUI_API UKzPipBox : public UWidget
{
	GENERATED_BODY()

public:
	UKzPipBox(const FObjectInitializer& ObjectInitializer);

	/** The widget of each pip. */
	UPROPERTY(Category = "KzUI|Pips", EditAnywhere, BlueprintReadOnly, meta = (MustImplement = "/Script/KzUI.KzPipInterface"))
	TSubclassOf<UUserWidget> PipClass;

	/** How many pips fit in a row before the next one starts. 0 puts them all in one. */
	UPROPERTY(Category = "KzUI|Pips", EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	int32 PipsPerRow = 0;

	/** Space between pips (X) and between rows (Y). */
	UPROPERTY(Category = "KzUI|Pips", EditAnywhere, BlueprintReadOnly)
	FVector2D Spacing = FVector2D(4.0, 4.0);

	/** How many units there are: a pip each, the last one partly full at most if Max isn't whole. */
	UPROPERTY(Category = "KzUI|Pips", EditAnywhere, BlueprintReadWrite, BlueprintSetter = SetMax, meta = (ClampMin = "0"))
	float Max = 3.0f;

	UPROPERTY(Category = "KzUI|Pips", EditAnywhere, BlueprintReadWrite, BlueprintSetter = SetValue, meta = (ClampMin = "0"))
	float Value = 3.0f;

	/** Passed on to every pip, for a value that can't be used until it is back. */
	UPROPERTY(Category = "KzUI|Pips", EditAnywhere, BlueprintReadWrite, BlueprintSetter = SetLocked)
	bool bLocked = false;

	UFUNCTION(Category = "KzUI|Pips", BlueprintCallable)
	void SetMax(float InMax);

	UFUNCTION(Category = "KzUI|Pips", BlueprintCallable)
	void SetValue(float InValue);

	UFUNCTION(Category = "KzUI|Pips", BlueprintCallable)
	void SetLocked(bool bInLocked);

	//~ Begin UWidget Interface
	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
	//~ End UWidget Interface

protected:
	//~ Begin UWidget Interface
	virtual TSharedRef<SWidget> RebuildWidget() override;
	//~ End UWidget Interface

private:
	/** Makes the pips Max needs, laying them out again on bRebuild, and tells each one that changed. */
	void Refresh(bool bRebuild);

	UPROPERTY(Transient)
	FUserWidgetPool PipPool;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UUserWidget>> Pips;

	/** What each pip last showed, below 0 until it shows. */
	TArray<float> Fills;

	bool bShownLocked = false;

	TSharedPtr<SGridPanel> Grid;
};