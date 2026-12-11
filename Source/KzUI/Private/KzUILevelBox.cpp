// Copyright 2026 kirzo

#include "KzUILevelBox.h"

#include "KzSettingsLibrary.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SNullWidget.h"

TSharedRef<SWidget> UKzUILevelBox::RebuildWidget()
{
	LevelBox = SNew(SBox);
	if (UWidget* Content = GetContent())
	{
		LevelBox->SetContent(Content->TakeWidget());
	}

	if (!IsDesignTime())
	{
		if (!SettingChangedHandle.IsValid())
		{
			SettingChangedHandle = UKzSettingsLibrary::OnSettingChanged().AddUObject(this, &UKzUILevelBox::RefreshLevel);
		}
		RefreshLevel();
	}
	return SNew(SBox)[LevelBox.ToSharedRef()];
}

void UKzUILevelBox::OnSlotAdded(UPanelSlot* InSlot)
{
	if (LevelBox.IsValid() && InSlot->Content)
	{
		LevelBox->SetContent(InSlot->Content->TakeWidget());
	}
}

void UKzUILevelBox::OnSlotRemoved(UPanelSlot* InSlot)
{
	if (LevelBox.IsValid())
	{
		LevelBox->SetContent(SNullWidget::NullWidget);
	}
}

void UKzUILevelBox::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	LevelBox.Reset();

	UKzSettingsLibrary::OnSettingChanged().Remove(SettingChangedHandle);
	SettingChangedHandle.Reset();
}

void UKzUILevelBox::RefreshLevel()
{
	if (LevelBox.IsValid())
	{
		LevelBox->SetVisibility(UKzSettingsLibrary::IsUILevelShown(Level) ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed);
	}
}

#if WITH_EDITOR
const FText UKzUILevelBox::GetPaletteCategory()
{
	return INVTEXT("Kz UI");
}
#endif