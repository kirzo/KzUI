// Copyright 2026 kirzo

#include "KzWidgetStyle.h"
#include "KzTextStyle.h"

#include "Components/Widget.h"
#include "Curves/CurveFloat.h"
#include "Types/SlateEnums.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SWidget.h"

const UKzWidgetStyle* UKzWidgetStyleSet::GetLook(EKzUIWidgetState State) const
{
	TSubclassOf<UKzWidgetStyle> LookClass;
	switch (State)
	{
		case EKzUIWidgetState::Hovered:		LookClass = Hovered; break;
		case EKzUIWidgetState::Selected:	LookClass = Selected; break;
		case EKzUIWidgetState::Disabled:	LookClass = Disabled; break;
		default:							break;
	}
	if (!LookClass)
	{
		LookClass = Normal;
	}
	return LookClass ? GetDefault<UKzWidgetStyle>(LookClass) : nullptr;
}

void FKzStylePose::ApplyTo(SWidget& Widget, bool bMoving) const
{
	const bool bIdentity = Transform.IsIdentity();
	Widget.SetRenderTransform(bIdentity ? TOptional<FSlateRenderTransform>() : TOptional<FSlateRenderTransform>(Transform.ToSlateRenderTransform()));
	Widget.SetRenderTransformPivot(Pivot);
	Widget.SetRenderOpacity(FMath::Clamp(Opacity, 0.0f, 1.0f));

	// A colour or opacity blend moves nothing, so only a transform unsnaps: unsnapped, text at rest would soften
	Widget.SetPixelSnapping(bMoving && !bIdentity ? EWidgetPixelSnapping::Disabled : EWidgetPixelSnapping::Inherit);
}

namespace
{
	/** Time held on its last frame, for animations updated at a fixed rate. */
	double QuantizeTime(double Time, float FramesPerSecond)
	{
		return FramesPerSecond > 0.0f ? FMath::FloorToDouble(Time * FramesPerSecond) / FramesPerSecond : Time;
	}

	/** Weight of the peak pose at a point of the cycle, from 0 at rest to 1 at the peak. */
	float SampleWave(EKzUIWaveform Waveform, float Cycle)
	{
		switch (Waveform)
		{
			case EKzUIWaveform::Triangle:	return 1.0f - FMath::Abs(2.0f * Cycle - 1.0f);
			case EKzUIWaveform::Sawtooth:	return Cycle;
			case EKzUIWaveform::Square:		return Cycle < 0.5f ? 0.0f : 1.0f;
			default:						return 0.5f - 0.5f * FMath::Cos(UE_TWO_PI * Cycle);
		}
	}

	FKzStylePose GetLookPose(const UKzWidgetStyle* Look, double Time)
	{
		FKzStylePose Result;
		if (!Look)
		{
			return Result;
		}

		Result.Transform = Look->Transform;
		Result.Pivot = Look->Pivot;
		Result.Opacity = Look->Opacity;
		if (const UKzTextStyle* TextLook = Cast<UKzTextStyle>(Look))
		{
			Result.Color = TextLook->Color;
			Result.ShadowColor = TextLook->ShadowColor;
			Result.ShadowOffset = TextLook->ShadowOffset;
		}

		for (const FKzUIMotion& Motion : Look->Motions)
		{
			const double CycleTime = FMath::Fmod(QuantizeTime(Time, Motion.FramesPerSecond) + Motion.Phase * Motion.Period, double(Motion.Period + Motion.Rest));
			const float Weight = CycleTime < Motion.Period ? SampleWave(Motion.Waveform, float(CycleTime / Motion.Period)) : 0.0f;

			Result.Transform.Translation += Motion.Transform.Translation * Weight;
			Result.Transform.Scale *= FMath::Lerp(FVector2D::UnitVector, Motion.Transform.Scale, Weight);
			Result.Transform.Shear += Motion.Transform.Shear * Weight;
			Result.Transform.Angle += Motion.Transform.Angle * Weight;
			Result.Opacity *= FMath::Lerp(1.0f, Motion.Opacity, Weight);
		}
		return Result;
	}

	FKzStylePose BlendPoses(const FKzStylePose& A, const FKzStylePose& B, float Alpha)
	{
		FKzStylePose Result = B;
		Result.Transform.Translation = FMath::Lerp(A.Transform.Translation, B.Transform.Translation, Alpha);
		Result.Transform.Scale = FMath::Lerp(A.Transform.Scale, B.Transform.Scale, Alpha);
		Result.Transform.Shear = FMath::Lerp(A.Transform.Shear, B.Transform.Shear, Alpha);
		Result.Transform.Angle = FMath::Lerp(A.Transform.Angle, B.Transform.Angle, Alpha);
		Result.Pivot = FMath::Lerp(A.Pivot, B.Pivot, Alpha);
		Result.Opacity = FMath::Lerp(A.Opacity, B.Opacity, Alpha);

		// A colour taken from the widget's foreground has no value to blend from, so it switches at once
		if (A.Color.IsColorSpecified() && B.Color.IsColorSpecified())
		{
			Result.Color = FSlateColor(FMath::Lerp(A.Color.GetSpecifiedColor(), B.Color.GetSpecifiedColor(), Alpha));
		}
		Result.ShadowColor = FMath::Lerp(A.ShadowColor, B.ShadowColor, Alpha);
		Result.ShadowOffset = FMath::Lerp(A.ShadowOffset, B.ShadowOffset, Alpha);
		return Result;
	}
}

void FKzStyleAnimator::SetLook(const UKzWidgetStyle* InLook, bool bSnap)
{
	if (InLook == Look.Get() && !bSnap)
	{
		return;
	}

	if (InLook != Look.Get())
	{
		LookTime = 0.0;
	}

	// A blend that is cut short starts the next one from wherever it got to
	From = Pose;
	Look = InLook;

	// Snapping is a blend that already ended
	BlendTime = bSnap && InLook ? InLook->Transition.Time : 0.0f;
	Evaluate();
}

bool FKzStyleAnimator::IsBlending() const
{
	const UKzWidgetStyle* Current = Look.Get();
	return Current && BlendTime < Current->Transition.Time;
}

bool FKzStyleAnimator::IsMoving() const
{
	const UKzWidgetStyle* Current = Look.Get();
	return Current && (BlendTime < Current->Transition.Time || !Current->Motions.IsEmpty());
}

void FKzStyleAnimator::Evaluate()
{
	const UKzWidgetStyle* Current = Look.Get();
	const FKzStylePose Target = GetLookPose(Current, LookTime);
	if (!Current || BlendTime >= Current->Transition.Time)
	{
		Pose = Target;
		return;
	}

	const FKzUITransition& Transition = Current->Transition;
	const float Linear = float(QuantizeTime(BlendTime, Transition.FramesPerSecond)) / Transition.Time;
	const float Alpha = Transition.Curve ? Transition.Curve->GetFloatValue(Linear) : float(UKismetMathLibrary::Ease(0.0, 1.0, Linear, Transition.Easing, Transition.BlendExp, Transition.Steps));
	Pose = BlendPoses(From, Target, Alpha);
}

void FKzStyleAnimator::Play(SWidget& Widget, const UObject* Owner, TFunction<void(bool bBlending)> ApplyPose)
{
	if (Timer.IsValid() || !IsMoving())
	{
		return;
	}

	const TWeakObjectPtr<const UObject> WeakOwner(Owner);
	TimerWidget = Widget.AsShared();
	Timer = Widget.RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateLambda([this, WeakOwner, ApplyPose = MoveTemp(ApplyPose)](double, float DeltaTime)
		{
			// The animator lives in its owner, so nothing of it is touched once the owner is gone
			if (!WeakOwner.IsValid())
			{
				return EActiveTimerReturnType::Stop;
			}

			const bool bBlending = IsBlending();
			LookTime += DeltaTime;
			BlendTime += DeltaTime;
			Evaluate();
			ApplyPose(bBlending);

			if (IsMoving())
			{
				return EActiveTimerReturnType::Continue;
			}
			Timer.Reset();
			TimerWidget.Reset();
			return EActiveTimerReturnType::Stop;
		}
	));
}

void FKzStyleAnimator::Stop()
{
	if (const TSharedPtr<SWidget> Widget = TimerWidget.Pin(); Widget && Timer)
	{
		Widget->UnRegisterActiveTimer(Timer.ToSharedRef());
	}
	Timer.Reset();
	TimerWidget.Reset();
}

TSharedRef<SWidget> FKzStyleAnimator::WrapContent(const UWidget* Owner, const TSharedRef<SWidget>& Content)
{
	// A self-only hit test invisibility on the box would still let the content be hit
	const TWeakObjectPtr<const UWidget> WeakOwner(Owner);
	Content->SetVisibility(TAttribute<EVisibility>::CreateLambda([WeakOwner]()
		{
			return WeakOwner.IsValid() && WeakOwner->GetVisibility() == ESlateVisibility::Visible ? EVisibility::Visible : EVisibility::HitTestInvisible;
		}
	));
	return SNew(SBox)
		[
			Content
		];
}