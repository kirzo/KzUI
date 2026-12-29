// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Kismet/KismetMathLibrary.h"
#include "KzUITypes.h"
#include "Slate/WidgetTransform.h"
#include "Styling/SlateColor.h"
#include "Templates/SubclassOf.h"
#include "KzWidgetStyle.generated.h"

class FActiveTimerHandle;
class SWidget;
class UCurveFloat;
class UWidget;

/** How a widget blends into a look from the one it had. */
USTRUCT(BlueprintType)
struct KZUI_API FKzUITransition
{
	GENERATED_BODY()

	/** Seconds the blend takes. 0 switches at once. */
	UPROPERTY(Category = Transition, EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0, Units = "Seconds"))
	float Time = 0.0f;

	/** Replaces Easing: maps the blend's time (0-1) to its weight, which may pass 1 for an overshoot. */
	UPROPERTY(Category = Transition, EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UCurveFloat> Curve;

	UPROPERTY(Category = Transition, EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "Curve == nullptr", EditConditionHides))
	TEnumAsByte<EEasingFunc::Type> Easing = EEasingFunc::EaseOut;

	UPROPERTY(Category = Transition, EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 1, EditCondition = "Curve == nullptr && (Easing == EEasingFunc::EaseIn || Easing == EEasingFunc::EaseOut || Easing == EEasingFunc::EaseInOut)", EditConditionHides))
	float BlendExp = 2.0f;

	UPROPERTY(Category = Transition, EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 1, EditCondition = "Curve == nullptr && Easing == EEasingFunc::Step", EditConditionHides))
	int32 Steps = 2;

	/** Updates per second, for a choppy hand-animated feel. 0 updates every frame. */
	UPROPERTY(Category = Transition, EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0))
	float FramesPerSecond = 0.0f;

	/** Weight of the blend at InTime seconds, which a Curve may take past 1. 1 once it has ended. */
	float GetWeight(double InTime) const;
};

/** Shape of a motion's cycle, from rest to the peak pose. */
UENUM(BlueprintType)
enum class EKzUIWaveform : uint8
{
	/** Eases out to the peak and back. */
	Sine,
	/** Out to the peak and back at constant speed. */
	Triangle,
	/** Out to the peak at constant speed, then back to rest at once. */
	Sawtooth,
	/** Half the cycle at rest, half at the peak. */
	Square,
};

/** A loop between rest and a peak pose, played on top of a look. */
USTRUCT(BlueprintType)
struct KZUI_API FKzUIMotion
{
	GENERATED_BODY()

	UPROPERTY(Category = Motion, EditAnywhere, BlueprintReadOnly)
	EKzUIWaveform Waveform = EKzUIWaveform::Sine;

	/** Seconds from rest to the peak and back. */
	UPROPERTY(Category = Motion, EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0.01, Units = "Seconds"))
	float Period = 1.0f;

	/** Seconds held at rest after each cycle, for a nudge every so often. */
	UPROPERTY(Category = Motion, EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0, Units = "Seconds"))
	float Rest = 0.0f;

	/** Point of the cycle it starts at. */
	UPROPERTY(Category = Motion, EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0, ClampMax = 1))
	float Phase = 0.0f;

	/** Updates per second, for a choppy hand-animated feel. 0 updates every frame. */
	UPROPERTY(Category = Motion, EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0))
	float FramesPerSecond = 0.0f;

	/** Pose at the peak: translation, shear and angle add to the look's, scale multiplies it. */
	UPROPERTY(Category = Motion, EditAnywhere, BlueprintReadOnly)
	FWidgetTransform Transform;

	/** Opacity multiplier at the peak. */
	UPROPERTY(Category = Motion, EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0, ClampMax = 1))
	float Opacity = 1.0f;
};

/**
 * One look of a widget: transform, opacity and looping motions, blended in when the widget enters a state that uses
 * it. Designers subclass it in Blueprint and cascade through class inheritance. It applies inside the widget, on top
 * of the widget's own render transform and opacity, so a mirrored widget mirrors its looks too.
 */
UCLASS(Abstract, Blueprintable, BlueprintType)
class KZUI_API UKzWidgetStyle : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Category = Transform, EditDefaultsOnly, BlueprintReadOnly)
	FWidgetTransform Transform;

	/** Point the look scales and rotates around, as a fraction of the widget's size. */
	UPROPERTY(Category = Transform, EditDefaultsOnly, BlueprintReadOnly)
	FVector2D Pivot = FVector2D(0.5, 0.5);

	UPROPERTY(Category = Transform, EditDefaultsOnly, BlueprintReadOnly, meta = (ClampMin = 0, ClampMax = 1))
	float Opacity = 1.0f;

	/** Loops played together while the look is on. */
	UPROPERTY(Category = Motion, EditDefaultsOnly, BlueprintReadOnly)
	TArray<FKzUIMotion> Motions;

	/** How a widget blends into this look. */
	UPROPERTY(Category = Transition, EditDefaultsOnly, BlueprintReadOnly, meta = (ShowOnlyInnerProperties))
	FKzUITransition Transition;
};

/** Per-state looks for a KzImage or a KzProgressBar. A text look also gives its colour, as the image's tint or the bar's fill. Unset states fall back to Normal. Subclasses may override individual states. */
UCLASS(Abstract, Blueprintable, BlueprintType)
class KZUI_API UKzWidgetStyleSet : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Category = States, EditDefaultsOnly, BlueprintReadOnly)
	TSubclassOf<UKzWidgetStyle> Normal;

	UPROPERTY(Category = States, EditDefaultsOnly, BlueprintReadOnly)
	TSubclassOf<UKzWidgetStyle> Hovered;

	UPROPERTY(Category = States, EditDefaultsOnly, BlueprintReadOnly)
	TSubclassOf<UKzWidgetStyle> Selected;

	UPROPERTY(Category = States, EditDefaultsOnly, BlueprintReadOnly)
	TSubclassOf<UKzWidgetStyle> Disabled;

	/** The look of State, or Normal's when it has none. */
	const UKzWidgetStyle* GetLook(EKzUIWidgetState State) const;
};

/** What a look shows at one moment. Color and shadow come from text looks only; Color stays unspecified otherwise. */
struct FKzStylePose
{
	FWidgetTransform Transform;
	FVector2D Pivot = FVector2D(0.5, 0.5);
	float Opacity = 1.0f;
	FSlateColor Color = FSlateColor::UseForeground();
	FLinearColor ShadowColor = FLinearColor::Transparent;
	FVector2D ShadowOffset = FVector2D::ZeroVector;

	/** Sets the transform and opacity as Widget's render state. While bMoving with a transform, pixel snapping is off so the motion glides instead of stepping a pixel at a time; at rest the content snaps again for sharpness. */
	void ApplyTo(SWidget& Widget, bool bMoving) const;
};

/** Blends a widget between looks and plays their motions, ticking on a Slate active timer only while something moves. */
class FKzStyleAnimator
{
public:
	/** Blends from the current pose into InLook along its transition, or switches at once with bSnap. The current look again changes nothing unless snapping, which keeps its motions running. */
	void SetLook(const UKzWidgetStyle* InLook, bool bSnap);

	/** Ticks on Widget while the look blends or moves, calling ApplyPose each frame with whether the blend moved. Nothing runs once Owner is gone. */
	void Play(SWidget& Widget, const UObject* Owner, TFunction<void(bool bBlending)> ApplyPose);

	/** Stops ticking, for when the widget it ticks on is released. */
	void Stop();

	/** Puts a styled widget's content in a box: Owner's own render transform, opacity and visibility go to the box, the looks to the content. */
	static TSharedRef<SWidget> WrapContent(const UWidget* Owner, const TSharedRef<SWidget>& Content);

	const UKzWidgetStyle* GetLook() const { return Look.Get(); }
	const FKzStylePose& GetPose() const { return Pose; }

	/** Whether the pose still changes: the look blends in or has motions. */
	bool IsMoving() const;

private:
	bool IsBlending() const;
	void Evaluate();

	TWeakObjectPtr<const UKzWidgetStyle> Look;
	FKzStylePose From;
	FKzStylePose Pose;
	double LookTime = 0.0;
	float BlendTime = 0.0f;
	TSharedPtr<FActiveTimerHandle> Timer;
	TWeakPtr<SWidget> TimerWidget;
};