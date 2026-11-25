// Copyright 2026 kirzo

#include "KzProgressBar.h"

#include "Widgets/Notifications/SProgressBar.h"

TSharedRef<SWidget> UKzProgressBar::RebuildWidget()
{
	// The looks move the inner bar, so the widget's own render transform and opacity stay free for the designer and UMG animations
	return FKzStyleAnimator::WrapContent(this, Super::RebuildWidget());
}

void UKzProgressBar::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	ApplyStyle(false);
}

void UKzProgressBar::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Animator.Stop();
}

void UKzProgressBar::SetIsEnabled(bool bInIsEnabled)
{
	const bool bChanged = GetIsEnabled() != bInIsEnabled;
	Super::SetIsEnabled(bInIsEnabled);

	if (bChanged)
	{
		ApplyStyle(true);
	}
}

#if WITH_EDITOR
const FText UKzProgressBar::GetPaletteCategory()
{
	return INVTEXT("Kz UI");
}
#endif

void UKzProgressBar::OnSelect_Implementation()
{
	bSelected = true;
	ApplyStyle(true);
}

void UKzProgressBar::OnDeselect_Implementation()
{
	bSelected = false;
	ApplyStyle(true);
}

void UKzProgressBar::OnHovered_Implementation()
{
	bHovered = true;
	ApplyStyle(true);
}

void UKzProgressBar::OnUnhovered_Implementation()
{
	bHovered = false;
	ApplyStyle(true);
}

void UKzProgressBar::SetStyle(TSubclassOf<UKzWidgetStyleSet> NewStyle)
{
	Style = NewStyle;
	ApplyStyle(false);
}

void UKzProgressBar::ApplyStyle(bool bAnimate)
{
	EKzUIWidgetState State = bHovered ? EKzUIWidgetState::Hovered : (bSelected ? EKzUIWidgetState::Selected : EKzUIWidgetState::Normal);
#if WITH_EDITOR
	if (IsDesignTime())
	{
		State = PreviewState;
	}
#endif
	if (!GetIsEnabled())
	{
		State = EKzUIWidgetState::Disabled;
	}

	Animator.SetLook(Style ? GetDefault<UKzWidgetStyleSet>(Style)->GetLook(State) : nullptr, !bAnimate);
	ApplyPose(true);

	if (MyProgressBar.IsValid())
	{
		Animator.Play(*MyProgressBar, this, [this](bool bBlending) { ApplyPose(bBlending); });
	}
}

void UKzProgressBar::ApplyPose(bool bColors)
{
	// A text look gives the fill its colour, written only while blending so the fill setter works the rest of the time
	const FKzStylePose& Pose = Animator.GetPose();
	if (bColors && Pose.Color.IsColorSpecified())
	{
		SetFillColorAndOpacity(Pose.Color.GetSpecifiedColor());
	}

	if (MyProgressBar.IsValid())
	{
		Pose.ApplyTo(*MyProgressBar, Animator.IsMoving());
	}
}