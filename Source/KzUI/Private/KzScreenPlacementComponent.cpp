// Copyright 2026 kirzo

#include "KzScreenPlacementComponent.h"

#if WITH_EDITOR
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "SceneView.h"

void UKzScreenPlacementComponent::DrawPreviews(UCanvas* Canvas, APlayerController* Player)
{
	// The actor the viewport is locked to: Sequencer's camera cut before a piloted actor
	const FSceneView* View = Canvas ? Canvas->SceneView : nullptr;
	const AActor* ViewActor = View ? View->ViewActor.Get() : nullptr;
	const UKzScreenPlacementComponent* Component = ViewActor ? ViewActor->FindComponentByClass<UKzScreenPlacementComponent>() : nullptr;
	if (!Component)
	{
		return;
	}

	// The camera's own area, inside the bars of a constrained aspect ratio; sizes scale from 1080p like UMG's
	const FIntRect Rect = View->UnscaledViewRect;
	const float Scale = Rect.Height() / 1080.0f;
	const FLinearColor Color = FLinearColor::Yellow;
	constexpr float CrossSize = 12.0f;

	for (const TPair<FGameplayTag, FKzScreenPlacement>& Entry : Component->Placements)
	{
		const FKzScreenPlacement& Placement = Entry.Value;
		const FVector2D Point(Rect.Min.X + Placement.Position.X * Rect.Width(), Rect.Min.Y + Placement.Position.Y * Rect.Height());
		const FVector2D Size = Placement.PreviewSize * Scale;
		const FVector2D TopLeft = Point - Size * Placement.Alignment;

		FCanvasBoxItem Box(TopLeft, Size);
		Box.SetColor(Color);
		Box.LineThickness = 2.0f;
		Canvas->DrawItem(Box);

		Canvas->K2_DrawLine(Point - FVector2D(CrossSize, 0.0), Point + FVector2D(CrossSize, 0.0), 2.0f, Color);
		Canvas->K2_DrawLine(Point - FVector2D(0.0, CrossSize), Point + FVector2D(0.0, CrossSize), 2.0f, Color);

		Canvas->SetDrawColor(Color.ToFColor(true));
		Canvas->DrawText(GEngine->GetSmallFont(), Entry.Key.ToString(), static_cast<float>(TopLeft.X), static_cast<float>(TopLeft.Y) - 16.0f);
	}
}
#endif