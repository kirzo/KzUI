// Copyright 2026 kirzo

#pragma once

#include "Components/ContentWidget.h"
#include "GameplayTagContainer.h"
#include "KzUILevelBox.generated.h"

class SBox;

/**
 * Shows its content from a UI level on: the one the player picked in the settings, among the KzUI project settings' UI Levels, has to be
 * Level or one after it. Below it the content collapses; the box's own Visibility still applies on top. Always shown in the designer.
 */
UCLASS(meta = (PrioritizeCategories = "KzUI"))
class KZUI_API UKzUILevelBox : public UContentWidget
{
	GENERATED_BODY()

public:
	/** The first UI level the content shows at. None, or a level outside UI Levels, always shows it. */
	UPROPERTY(Category = "KzUI|UI Level", EditAnywhere, BlueprintReadOnly, meta = (Categories = "UI.Level"))
	FGameplayTag Level;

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
	void RefreshLevel();

	/** Holds the content and collapses by the UI level; the outer box carries the widget's Visibility. */
	TSharedPtr<SBox> LevelBox;

	FDelegateHandle SettingChangedHandle;
};