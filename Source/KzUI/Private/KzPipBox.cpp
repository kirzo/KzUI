// Copyright 2026 kirzo

#include "KzPipBox.h"

#include "Blueprint/UserWidget.h"
#include "KzPipInterface.h"
#include "Widgets/Layout/SGridPanel.h"

UKzPipBox::UKzPipBox(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
	, PipPool(*this)
{
	SetVisibilityInternal(ESlateVisibility::SelfHitTestInvisible);
}

void UKzPipBox::SetMax(float InMax)
{
	Max = FMath::Max(InMax, 0.0f);
	Refresh(false);
}

void UKzPipBox::SetValue(float InValue)
{
	Value = FMath::Max(InValue, 0.0f);
	Refresh(false);
}

void UKzPipBox::SetLocked(bool bInLocked)
{
	bLocked = bInLocked;
	Refresh(false);
}

TSharedRef<SWidget> UKzPipBox::RebuildWidget()
{
	Grid = SNew(SGridPanel);
	Refresh(true);
	return Grid.ToSharedRef();
}

void UKzPipBox::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	// In the designer the layout itself may have changed
	Refresh(IsDesignTime());
}

void UKzPipBox::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);

	PipPool.ReleaseAllSlateResources();
	Grid.Reset();
}

void UKzPipBox::Refresh(bool bRebuild)
{
	if (!Grid.IsValid())
	{
		return;
	}

	// A pip that holds this box would build itself forever
	const UUserWidget* Owner = GetTypedOuter<UUserWidget>();
	const bool bValidClass = PipClass && PipClass->ImplementsInterface(UKzPipInterface::StaticClass()) && !(Owner && PipClass->IsChildOf(Owner->GetClass()));
	const int32 Count = bValidClass ? FMath::CeilToInt(Max) : 0;

	if (bRebuild || Count != Pips.Num())
	{
		Grid->ClearChildren();
		PipPool.ReleaseAll();
		Pips.Reset();
		Fills.Reset();

		for (int32 Index = 0; Index < Count; ++Index)
		{
			UUserWidget* Pip = PipPool.GetOrCreateInstance(PipClass);
			if (!Pip)
			{
				break;
			}

			const int32 Column = PipsPerRow > 0 ? Index % PipsPerRow : Index;
			const int32 Row = PipsPerRow > 0 ? Index / PipsPerRow : 0;
			Grid->AddSlot(Column, Row)
				.Padding(FMargin(Column > 0 ? static_cast<float>(Spacing.X) : 0.0f, Row > 0 ? static_cast<float>(Spacing.Y) : 0.0f, 0.0f, 0.0f))
				[
					Pip->TakeWidget()
				];
			Pips.Add(Pip);
			Fills.Add(-1.0f);
		}
	}

	const float Shown = FMath::Min(Value, Max);
	for (int32 Index = 0; Index < Pips.Num(); ++Index)
	{
		const float Fill = FMath::Clamp(Shown - Index, 0.0f, 1.0f);
		if (Fill != Fills[Index] || bLocked != bShownLocked)
		{
			IKzPipInterface::Execute_OnPipChanged(Pips[Index], Fill, Fills[Index] < 0.0f ? Fill : Fills[Index], bLocked);
			Fills[Index] = Fill;
		}
	}
	bShownLocked = bLocked;
}

#if WITH_EDITOR
const FText UKzPipBox::GetPaletteCategory()
{
	return INVTEXT("Kz UI");
}
#endif