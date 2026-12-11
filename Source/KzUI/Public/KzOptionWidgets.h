// Copyright 2026 kirzo

#pragma once

#include "Blueprint/UserWidget.h"
#include "KzSelectableWidgetInterface.h"
#include "KzSettingsLibrary.h"
#include "Styling/SlateBrush.h"
#include "KzOptionWidgets.generated.h"

class UImage;
class UProgressBar;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKzSpinnerValueChangedSignature, int32, Index, FText, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKzSliderValueChangedSignature, float, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKzToggleChangedSignature, bool, bChecked);

/**
 * Base for interactive option rows of a navigable menu: selectable, propagates hover and
 * selection to its inner selectable widgets, and can claim inputs while hovered.
 */
UCLASS(Abstract, meta = (PrioritizeCategories = "KzUI"))
class KZUI_API UKzOptionWidget : public UUserWidget, public IKzSelectableWidgetInterface
{
	GENERATED_BODY()

public:
	UPROPERTY(Category = "KzUI|Option", EditAnywhere)
	bool bSelectable = true;

	/** Non-empty makes the row unavailable ("Requires a restart"): still hovered and navigated through, but its inputs do nothing. Its inner KzTextBlocks take the Disabled style. */
	UPROPERTY(Category = "KzUI|Option", EditAnywhere, BlueprintReadOnly)
	FText UnavailableReason;

	/** Empty makes the row available again. */
	UFUNCTION(Category = "KzUI|Option", BlueprintCallable)
	void SetUnavailableReason(const FText& Reason);

	/** With a bound Setting: apply and save each change once the value rests for a moment, so holding a direction applies once. Applying also applies whatever other rows have staged. Off, changes are only staged until UKzSettingsLibrary::ApplySettings (confirm-on-exit flows); discard them by reverting the rows. */
	UPROPERTY(Category = "KzUI|Option", EditAnywhere)
	bool bApplyImmediately = true;

	/** Restores the value captured at construction, notifying through the usual change events. */
	UFUNCTION(Category = "KzUI|Option", BlueprintCallable, BlueprintNativeEvent)
	void Revert();
	virtual void Revert_Implementation() {}

	/** Whether the value differs from the one captured at construction. */
	UFUNCTION(Category = "KzUI|Option", BlueprintCallable, BlueprintNativeEvent)
	bool HasChanges() const;
	virtual bool HasChanges_Implementation() const { return false; }

	/** Re-reads the bound value and re-baselines the change snapshot. Runs on construct and every time the owning screen becomes active. */
	UFUNCTION(Category = "KzUI|Option", BlueprintCallable, BlueprintNativeEvent)
	void Resync();
	virtual void Resync_Implementation() {}

	//~ Begin IKzSelectableWidgetInterface
	virtual bool IsSelectable_Implementation() const override { return bSelectable; }
	virtual void SetIsSelectable_Implementation(bool bNewSelectable) override;
	virtual FText GetUnavailableReason_Implementation() const override { return UnavailableReason; }
	virtual bool CanBeSelected_Implementation() const override { return false; }
	virtual TArray<UWidget*> GetLinkedSelectables_Implementation() const override;
	//~ End IKzSelectableWidgetInterface

protected:
	/** Clicked with the mouse, steps the value down (spinner and slider). */
	UPROPERTY(Category = "KzUI", BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UWidget> PreviousArrow;

	/** Clicked with the mouse, steps the value up (spinner and slider). */
	UPROPERTY(Category = "KzUI", BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UWidget> NextArrow;

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	/** Whether the mouse may act on the row: the game supports it, the row is available and its navigable widget takes input. */
	bool CanUseMouse() const;

	/** Moves the value by Delta steps for the mouse wheel and arrows. Returns whether it changed. */
	virtual bool StepValue(int32 Delta) { return false; }

	/** StepValue with the owning navigable widget's hover sound when it acted, as a key step would sound. */
	bool StepByMouse(int32 Delta);

	/** With bApplyImmediately, applies the settings once the value has rested for a moment. */
	void ScheduleApply();

	/** Shows the bound setting's current engine value without moving the revert point. Runs whenever any setting changes through UKzSettingsLibrary, so a row follows what another row changed. */
	virtual void ShowCurrentSetting() {}

	/** The change this row scheduled was just applied. */
	virtual void OnSettingsApplied() {}

	/** Makes the row unavailable when the system cannot use its setting (HDR without an HDR display), unless it already has a reason. */
	void MarkUnsupported(EKzUIStandardSetting Setting);

private:
	/** Seconds left before the scheduled apply; negative with none pending. */
	float ApplyCountdown = -1.0f;

	FDelegateHandle SettingChangedHandle;
};

/** Option row that cycles a list of values with Left/Right while hovered. Bind ValueText to display the current value. */
UCLASS(Abstract, meta = (PrioritizeCategories = "KzUI"))
class KZUI_API UKzSpinner : public UKzOptionWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(Category = "KzUI|Spinner", EditAnywhere, BlueprintReadOnly)
	TArray<FText> Values;

	UPROPERTY(Category = "KzUI|Spinner", EditAnywhere, BlueprintReadOnly)
	int32 SelectedIndex = 0;

	UPROPERTY(Category = "KzUI|Spinner", EditAnywhere)
	bool bWrap = false;

	/** Index-shaped setting to auto-populate from and apply to (Resolution, WindowMode, Quality, FrameRateLimit, Language, UI Level, or VSync and HDR as two options). */
	UPROPERTY(Category = "KzUI|Spinner", EditAnywhere)
	EKzUIStandardSetting Setting = EKzUIStandardSetting::None;

	/** Scalability group this row drives. */
	UPROPERTY(Category = "KzUI|Spinner", EditAnywhere, meta = (EditCondition = "Setting == EKzUIStandardSetting::Quality", EditConditionHides))
	EKzUIQualitySetting QualitySetting = EKzUIQualitySetting::Overall;

	/** Shown while no value is selected, e.g. mixed quality levels. The next step lands on a real value. */
	UPROPERTY(Category = "KzUI|Spinner", EditAnywhere)
	FText CustomText;

	/** Seconds a Resolution or WindowMode row that applies immediately gives the player to keep the new video mode, in a prompt opened on the owning screen; out of time or cancelled, it reverts. 0 applies without asking. */
	UPROPERTY(Category = "KzUI|Spinner", EditAnywhere, meta = (ClampMin = 0, EditCondition = "Setting == EKzUIStandardSetting::Resolution || Setting == EKzUIStandardSetting::WindowMode", EditConditionHides))
	float VideoConfirmTime = 15.0f;

	/** A {Seconds} argument counts down. */
	UPROPERTY(Category = "KzUI|Spinner", EditAnywhere, meta = (EditCondition = "Setting == EKzUIStandardSetting::Resolution || Setting == EKzUIStandardSetting::WindowMode", EditConditionHides))
	FText VideoConfirmMessage;

	UPROPERTY(Category = "KzUI|Spinner", EditAnywhere, meta = (EditCondition = "Setting == EKzUIStandardSetting::Resolution || Setting == EKzUIStandardSetting::WindowMode", EditConditionHides))
	FText VideoKeepText;

	UPROPERTY(Category = "KzUI|Spinner", EditAnywhere, meta = (EditCondition = "Setting == EKzUIStandardSetting::Resolution || Setting == EKzUIStandardSetting::WindowMode", EditConditionHides))
	FText VideoRevertText;

	UPROPERTY(Category = "KzUI|Events", BlueprintAssignable)
	FKzSpinnerValueChangedSignature OnValueChanged;

protected:
	/** Displays the current value. */
	UPROPERTY(Category = "KzUI", BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ValueText;

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;

	//~ Begin IKzSelectableWidgetInterface
	virtual bool WantsInput_Implementation(EKzUIInputType Input) const override;
	virtual bool HandleInput_Implementation(EKzUIInputType Input) override;
	//~ End IKzSelectableWidgetInterface

	virtual void ShowCurrentSetting() override;

public:
	UKzSpinner(const FObjectInitializer& ObjectInitializer);

	virtual void Revert_Implementation() override;
	virtual bool HasChanges_Implementation() const override { return SelectedIndex != InitialIndex; }
	virtual void Resync_Implementation() override;

	/** An invalid NewIndex leaves the spinner unset, displaying CustomText until the first step. */
	UFUNCTION(Category = "KzUI|Spinner", BlueprintCallable)
	void SetValues(const TArray<FText>& NewValues, int32 NewIndex = 0);

	UFUNCTION(Category = "KzUI|Spinner", BlueprintCallable)
	void SetSelectedIndex(int32 NewIndex);

	UFUNCTION(Category = "KzUI|Spinner", BlueprintPure)
	FText GetSelectedValue() const;

	UFUNCTION(Category = "KzUI|Spinner", BlueprintCallable)
	void Next();

	UFUNCTION(Category = "KzUI|Spinner", BlueprintCallable)
	void Previous();

	UFUNCTION(Category = "KzUI|Spinner", BlueprintImplementableEvent, meta = (DisplayName = "On Value Changed"))
	void ReceiveOnValueChanged(int32 Index, const FText& Value);

	/** A step changed the value in the given direction. Handy for arrow feedback animations. */
	UFUNCTION(Category = "KzUI|Spinner", BlueprintImplementableEvent, meta = (DisplayName = "On Stepped"))
	void ReceiveOnStepped(bool bForward);

protected:
	virtual void OnSettingsApplied() override;
	virtual bool StepValue(int32 Delta) override { return Step(Delta); }

private:
	UFUNCTION()
	void OnVideoModeAnswered(bool bKeep);

	bool Step(int32 Delta);

	void RefreshValueText();

	int32 InitialIndex = 0;

	/** What a Revert to an initial value outside the options puts back. */
	FKzUISettingState InitialState;
};

/** Option row that adjusts a normalized value with Left/Right while hovered. Bind Bar and/or ValueText to display it. */
UCLASS(Abstract, meta = (PrioritizeCategories = "KzUI"))
class KZUI_API UKzSlider : public UKzOptionWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(Category = "KzUI|Slider", EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0, ClampMax = 1))
	float Value = 1.0f;

	UPROPERTY(Category = "KzUI|Slider", EditAnywhere, meta = (ClampMin = 0.01, ClampMax = 1))
	float Step = 0.1f;

	/** Value-shaped engine setting to auto-populate from and apply to (ResolutionScale, Gamma, Volume). */
	UPROPERTY(Category = "KzUI|Slider", EditAnywhere)
	EKzUIStandardSetting Setting = EKzUIStandardSetting::None;

	/** Volume channel of the KzUI project settings this row drives. */
	UPROPERTY(Category = "KzUI|Slider", EditAnywhere, meta = (GetOptions = "GetVolumeChannelNames", EditCondition = "Setting == EKzUIStandardSetting::Volume", EditConditionHides))
	FName VolumeChannel;

	UPROPERTY(Category = "KzUI|Events", BlueprintAssignable)
	FKzSliderValueChangedSignature OnValueChanged;

protected:
	/** Displays the value as a filled bar. */
	UPROPERTY(Category = "KzUI", BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> Bar;

	/** Displays the value as a percentage. */
	UPROPERTY(Category = "KzUI", BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ValueText;

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;

	//~ Begin IKzSelectableWidgetInterface
	virtual bool WantsInput_Implementation(EKzUIInputType Input) const override;
	virtual bool HandleInput_Implementation(EKzUIInputType Input) override;
	//~ End IKzSelectableWidgetInterface

	virtual void ShowCurrentSetting() override;
	virtual bool StepValue(int32 Delta) override;

	/** Pressing on the Bar starts a drag that sets the value under the cursor, snapped to Step. */
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;

public:
	virtual void Revert_Implementation() override { SetValue(InitialValue); }
	virtual bool HasChanges_Implementation() const override { return !FMath::IsNearlyEqual(Value, InitialValue, UE_KINDA_SMALL_NUMBER); }
	virtual void Resync_Implementation() override;

	UFUNCTION(Category = "KzUI|Slider", BlueprintCallable)
	void SetValue(float NewValue);

	UFUNCTION(Category = "KzUI|Slider", BlueprintImplementableEvent, meta = (DisplayName = "On Value Changed"))
	void ReceiveOnValueChanged(float NewValue);

private:
	void RefreshValueVisuals();

	/** The bound setting's value: a volume channel's for Volume. */
	float ReadSetting() const;

	UFUNCTION()
	TArray<FName> GetVolumeChannelNames() const;

	/** Sets the value from the cursor's position along the Bar. */
	void DragTo(const FPointerEvent& MouseEvent);

	float InitialValue = 1.0f;

	bool bDragging = false;
};

/** Option row that flips a boolean with Accept while hovered. For Left/Right adjustment use a two-option UKzSpinner instead. Bind ValueText and/or ValueImage to display the state. */
UCLASS(Abstract, meta = (PrioritizeCategories = "KzUI"))
class KZUI_API UKzToggle : public UKzOptionWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(Category = "KzUI|Toggle", EditAnywhere, BlueprintReadOnly)
	bool bChecked = false;

	UPROPERTY(Category = "KzUI|Toggle", EditAnywhere)
	FText CheckedText;

	UPROPERTY(Category = "KzUI|Toggle", EditAnywhere)
	FText UncheckedText;

	UPROPERTY(Category = "KzUI|Toggle", EditAnywhere)
	FSlateBrush CheckedBrush;

	UPROPERTY(Category = "KzUI|Toggle", EditAnywhere)
	FSlateBrush UncheckedBrush;

	/** Bool-shaped engine setting to auto-populate from and apply to (VSync, HDR). */
	UPROPERTY(Category = "KzUI|Toggle", EditAnywhere)
	EKzUIStandardSetting Setting = EKzUIStandardSetting::None;

	UPROPERTY(Category = "KzUI|Events", BlueprintAssignable)
	FKzToggleChangedSignature OnCheckedChanged;

protected:
	/** Displays the current state as text. */
	UPROPERTY(Category = "KzUI", BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ValueText;

	/** Displays the current state as an image. */
	UPROPERTY(Category = "KzUI", BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UImage> ValueImage;

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;

	//~ Begin IKzSelectableWidgetInterface
	virtual bool WantsInput_Implementation(EKzUIInputType Input) const override;
	virtual bool HandleInput_Implementation(EKzUIInputType Input) override;
	//~ End IKzSelectableWidgetInterface

	virtual void ShowCurrentSetting() override;

public:
	UKzToggle(const FObjectInitializer& ObjectInitializer);

	virtual void Revert_Implementation() override { SetChecked(bInitialChecked); }
	virtual bool HasChanges_Implementation() const override { return bChecked != bInitialChecked; }
	virtual void Resync_Implementation() override;

	UFUNCTION(Category = "KzUI|Toggle", BlueprintCallable)
	void SetChecked(bool bNewChecked);

	UFUNCTION(Category = "KzUI|Toggle", BlueprintImplementableEvent, meta = (DisplayName = "On Checked Changed"))
	void ReceiveOnCheckedChanged(bool bNewChecked);

private:
	void RefreshValueVisuals();

	bool bInitialChecked = false;
};