// Copyright 2026 kirzo

#include "KzPlacementBox.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CanvasPanelSlot.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SNullWidget.h"

TSharedRef<SWidget> UKzPlacementBox::RebuildWidget()
{
	MyBox = SNew(SBox);
	if (UWidget* Content = GetContent())
	{
		MyBox->SetContent(Content->TakeWidget());
	}

	if (!IsDesignTime() && !PostActorTickHandle.IsValid())
	{
		PostActorTickHandle = FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &UKzPlacementBox::OnWorldPostActorTick);
	}
	return MyBox.ToSharedRef();
}

void UKzPlacementBox::OnSlotAdded(UPanelSlot* InSlot)
{
	if (MyBox.IsValid() && InSlot->Content)
	{
		MyBox->SetContent(InSlot->Content->TakeWidget());
	}
}

void UKzPlacementBox::OnSlotRemoved(UPanelSlot* InSlot)
{
	if (MyBox.IsValid())
	{
		MyBox->SetContent(SNullWidget::NullWidget);
	}
}

void UKzPlacementBox::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	MyBox.Reset();

	FWorldDelegates::OnWorldPostActorTick.Remove(PostActorTickHandle);
	PostActorTickHandle.Reset();
}

void UKzPlacementBox::OnWorldPostActorTick(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
	if (World != GetWorld())
	{
		return;
	}

	const APlayerController* Player = GetOwningPlayer();
	const AActor* ViewTarget = Player && Player->PlayerCameraManager ? Player->PlayerCameraManager->GetViewTarget() : nullptr;
	const UKzScreenPlacementComponent* Component = ViewTarget ? ViewTarget->FindComponentByClass<UKzScreenPlacementComponent>() : nullptr;
	ApplyPlacement(Component ? Component->Placements.Find(Placement) : nullptr);
}

void UKzPlacementBox::ApplyPlacement(const FKzScreenPlacement* NewPlacement)
{
	UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Slot);
	if (!CanvasSlot)
	{
		return;
	}

	if (!NewPlacement)
	{
		if (Applied.IsSet())
		{
			CanvasSlot->SetLayout(LaidOutLayout.GetValue());
			Applied.Reset();
		}
		return;
	}

	if (Applied.IsSet() && Applied.GetValue() == *NewPlacement)
	{
		return;
	}

	if (!LaidOutLayout.IsSet())
	{
		LaidOutLayout = CanvasSlot->GetLayout();
	}

	// The size stays as laid out: only where it is anchored changes
	FAnchorData Layout = LaidOutLayout.GetValue();
	Layout.Anchors = FAnchors(static_cast<float>(NewPlacement->Position.X), static_cast<float>(NewPlacement->Position.Y));
	Layout.Alignment = NewPlacement->Alignment;
	Layout.Offsets.Left = 0.0f;
	Layout.Offsets.Top = 0.0f;
	CanvasSlot->SetLayout(Layout);
	Applied = *NewPlacement;
}

#if WITH_EDITOR
const FText UKzPlacementBox::GetPaletteCategory()
{
	return INVTEXT("Kz UI");
}
#endif