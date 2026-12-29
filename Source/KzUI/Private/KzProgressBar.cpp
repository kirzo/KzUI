// Copyright 2026 kirzo

#include "KzProgressBar.h"

#include "Math/Box2D.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Notifications/SProgressBar.h"

namespace
{
	/** The part of a bar its fill takes at Fraction, over a bar of size 1. */
	FBox2f GetProgressFillBox(EProgressBarFillType::Type FillType, float Fraction)
	{
		if (GSlateFlowDirection == EFlowDirection::RightToLeft)
		{
			if (FillType == EProgressBarFillType::LeftToRight)
			{
				FillType = EProgressBarFillType::RightToLeft;
			}
			else if (FillType == EProgressBarFillType::RightToLeft)
			{
				FillType = EProgressBarFillType::LeftToRight;
			}
		}

		const float Start = 0.5f - 0.5f * Fraction;
		const float End = 0.5f + 0.5f * Fraction;
		switch (FillType)
		{
			case EProgressBarFillType::RightToLeft:					return FBox2f(FVector2f(1.0f - Fraction, 0.0f), FVector2f(1.0f, 1.0f));
			case EProgressBarFillType::TopToBottom:					return FBox2f(FVector2f(0.0f, 0.0f), FVector2f(1.0f, Fraction));
			case EProgressBarFillType::BottomToTop:					return FBox2f(FVector2f(0.0f, 1.0f - Fraction), FVector2f(1.0f, 1.0f));
			case EProgressBarFillType::FillFromCenter:				return FBox2f(FVector2f(Start, Start), FVector2f(End, End));
			case EProgressBarFillType::FillFromCenterHorizontal:	return FBox2f(FVector2f(Start, 0.0f), FVector2f(End, 1.0f));
			case EProgressBarFillType::FillFromCenterVertical:		return FBox2f(FVector2f(0.0f, Start), FVector2f(1.0f, End));
			default:												return FBox2f(FVector2f(0.0f, 0.0f), FVector2f(Fraction, 1.0f));
		}
	}
}

/** A progress bar that also draws what it has just lost. It ticks only from a loss until it has fallen. */
class SKzProgressBar : public SProgressBar
{
public:
	SLATE_BEGIN_ARGS(SKzProgressBar) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const UKzProgressBar* InOwner)
	{
		SProgressBar::Construct(SProgressBar::FArguments());
		Owner = InOwner;
	}

	void SnapLoss()
	{
		Shown.Reset();
		Invalidate(EInvalidateWidgetReason::Paint);
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		LayerId = SProgressBar::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

		// Losses are found while drawing, so they count from when they're seen, whoever sets the percent
		const_cast<SKzProgressBar*>(this)->UpdateLoss();

		const UKzProgressBar* Bar = Owner.Get();
		if (!Bar || Loss <= Shown.Get(Loss))
		{
			return LayerId;
		}

		const FBox2f Whole = GetProgressFillBox(Bar->GetBarFillType(), Loss);
		const FBox2f Kept = GetProgressFillBox(Bar->GetBarFillType(), Shown.GetValue());

		// The image goes where the fill's would, and only what the fill no longer covers shows it
		const FVector2f Size = AllottedGeometry.GetLocalSize();
		const FPaintGeometry ImageGeometry = Bar->GetBarFillStyle() == EProgressBarFillStyle::Scale
			? AllottedGeometry.ToPaintGeometry(Whole.GetSize() * Size, FSlateLayoutTransform(Whole.Min * Size))
			: AllottedGeometry.ToPaintGeometry();
		const FBox2f Parts[] =
		{
			FBox2f(Whole.Min, FVector2f(Kept.Min.X, Whole.Max.Y)),
			FBox2f(FVector2f(Kept.Max.X, Whole.Min.Y), Whole.Max),
			FBox2f(FVector2f(Kept.Min.X, Whole.Min.Y), FVector2f(Kept.Max.X, Kept.Min.Y)),
			FBox2f(FVector2f(Kept.Min.X, Kept.Max.Y), FVector2f(Kept.Max.X, Whole.Max.Y))
		};

		const FSlateBrush& Image = Bar->GetWidgetStyle().FillImage;
		const FLinearColor Color = InWidgetStyle.GetColorAndOpacityTint() * Bar->LossColor * Image.GetTint(InWidgetStyle);
		const ESlateDrawEffect DrawEffects = ShouldBeEnabled(bParentEnabled) ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect;
		const FVector2f Padding = FVector2f(Bar->GetBorderPadding());
		const FVector2f InnerSize = Size - Padding * 2.0f;

		++LayerId;
		for (const FBox2f& Part : Parts)
		{
			const FSlateClippingZone Clip(AllottedGeometry.MakeChild(Part.GetSize() * InnerSize, FSlateLayoutTransform(Padding + Part.Min * InnerSize)));
			if (!Clip.HasZeroArea())
			{
				OutDrawElements.PushClip(Clip);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId, ImageGeometry, &Image, DrawEffects, Color);
				OutDrawElements.PopClip();
			}
		}
		return LayerId;
	}

private:
	/** Takes the bar's percent, starting a loss when it dropped since it was last drawn. */
	void UpdateLoss()
	{
		const UKzProgressBar* Bar = Owner.Get();
		if (!Bar)
		{
			return;
		}

		const float Current = FMath::Clamp(Bar->PercentDelegate.IsBound() ? Bar->PercentDelegate.Execute() : Bar->GetPercent(), 0.0f, 1.0f);
		if (!Bar->bShowLoss || Bar->UseMarquee() || !Shown.IsSet())
		{
			Loss = Current;
		}
		else if (Current < Shown.GetValue())
		{
			LossFrom = Loss;
			LossTime = 0.0;
			if (!Timer.IsValid())
			{
				Timer = RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateSP(this, &SKzProgressBar::TickLoss));
			}
		}
		Loss = FMath::Max(Loss, Current);
		Shown = Current;
	}

	EActiveTimerReturnType TickLoss(double InCurrentTime, float InDeltaTime)
	{
		const UKzProgressBar* Bar = Owner.Get();
		if (!Bar || !Shown.IsSet())
		{
			return EActiveTimerReturnType::Stop;
		}

		LossTime += InDeltaTime;
		const double FallTime = LossTime - Bar->LossHold;
		if (FallTime < 0.0)
		{
			return EActiveTimerReturnType::Continue;
		}

		// It only ever falls: a gain meanwhile covers part of it for good
		const float Kept = Shown.GetValue();
		Loss = FMath::Clamp(FMath::Lerp(LossFrom, Kept, Bar->LossFall.GetWeight(FallTime)), Kept, FMath::Max(Loss, Kept));
		Invalidate(EInvalidateWidgetReason::Paint);
		return FallTime < Bar->LossFall.Time ? EActiveTimerReturnType::Continue : EActiveTimerReturnType::Stop;
	}

	TWeakObjectPtr<const UKzProgressBar> Owner;

	/** The percent last drawn. Unset takes the next one with no loss. */
	TOptional<float> Shown;

	/** Where the lost part ends, the same as Shown when there is none. */
	float Loss = 0.0f;

	/** Where it ended when it was last lost. */
	float LossFrom = 0.0f;

	/** Seconds since then. */
	double LossTime = 0.0;

	TWeakPtr<FActiveTimerHandle> Timer;
};

UKzProgressBar::UKzProgressBar(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	LossFall.Time = 0.25f;
}

TSharedRef<SWidget> UKzProgressBar::RebuildWidget()
{
	MyProgressBar = SNew(SKzProgressBar, this);

	// The looks move the inner bar, so the widget's own render transform and opacity stay free for the designer and UMG animations
	return FKzStyleAnimator::WrapContent(this, MyProgressBar.ToSharedRef());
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

void UKzProgressBar::SnapLoss()
{
	if (MyProgressBar.IsValid())
	{
		StaticCastSharedPtr<SKzProgressBar>(MyProgressBar)->SnapLoss();
	}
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