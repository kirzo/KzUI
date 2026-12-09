// Copyright 2026 kirzo

#pragma once

#include "Components/TextBlock.h"
#include "KzSelectableWidgetInterface.h"
#include "KzUIIconSource.h"
#include "KzUITypes.h"
#include "KzWidgetStyle.h"
#include "KzTextBlock.generated.h"

class IBreakIterator;
class STextBlock;
class SWrapBox;
class UKzInputIcon;
class UKzTextBlockStyle;
class UKzTextStyle;
class UKzUIIconTheme;
class UKzUIInputSubsystem;

/**
 * TextBlock with inline input icons: tokens in the text ({Accept}, a custom icon of the theme, a key
 * like {SpaceBar}, or anything an icon source type takes) are replaced by a KzInputIcon, so prompts
 * follow the active icon theme and input device. Unknown tokens render as literal text. Property
 * bindings on Text are not supported.
 *
 * When a style set is assigned, it drives the inherited text appearance properties per widget
 * state (normal/hovered/selected/disabled); states arrive through IKzSelectableWidgetInterface.
 * A state change blends into the new look and plays its motions; colour and shadow are only
 * written while blending, so their setters and UMG animations apply the rest of the time.
 */
UCLASS(meta = (PrioritizeCategories = "Style Icon Selection"))
class KZUI_API UKzTextBlock : public UTextBlock, public IKzSelectableWidgetInterface
{
	GENERATED_BODY()

public:
	/** Per-state looks driving the text appearance. Null keeps the plain TextBlock properties. */
	UPROPERTY(Category = Style, EditAnywhere, BlueprintReadOnly)
	TSubclassOf<UKzTextBlockStyle> Style;

	/** Per-widget replacements for complete states of the style set. */
	UPROPERTY(Category = Style, EditAnywhere, BlueprintReadOnly)
	TMap<EKzUIWidgetState, TSubclassOf<UKzTextStyle>> StateOverrides;

#if WITH_EDITORONLY_DATA
	/** State shown in the designer. */
	UPROPERTY(Category = Style, EditAnywhere)
	EKzUIWidgetState PreviewState = EKzUIWidgetState::Normal;
#endif

	/** Whether this text can be directly selected as a navigation option. Linked selection ignores this. */
	UPROPERTY(Category = Selection, EditAnywhere, BlueprintReadOnly)
	bool bSelectable = false;

	/** Widgets of the same tree that take this text's hover and selection, like the ornaments or the pointer of an option. */
	UPROPERTY(Category = Selection, EditAnywhere, BlueprintReadOnly, meta = (GetOptions = "GetLinkableWidgetNames"))
	TArray<FName> LinkedWidgets;

	/** Non-empty makes the option unavailable: still hovered and navigated through, but Accept does nothing, and it takes the Disabled style. */
	UPROPERTY(Category = Selection, EditAnywhere, BlueprintReadOnly)
	FText UnavailableReason;

	/** Tint the icons with ColorAndOpacity as well. */
	UPROPERTY(Category = Icon, EditAnywhere)
	bool bApplyColorToIcons = false;

#if WITH_EDITORONLY_DATA
	/** Device the icons are previewed for in the designer. */
	UPROPERTY(Category = Icon, EditAnywhere)
	EKzUIInputDevice PreviewDevice = EKzUIInputDevice::Keyboard;
#endif

	/** Size the icons to the text line height. */
	UPROPERTY(Category = Icon, EditAnywhere)
	bool bAutoIconSize = true;

	/** Forced icon size. 0 = natural size from the icon theme. */
	UPROPERTY(Category = Icon, EditAnywhere, meta = (EditCondition = "!bAutoIconSize"))
	FVector2D IconSize = FVector2D::ZeroVector;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UKzInputIcon>> GeneratedIcons;

	bool bHovered = false;

	bool bSelected = false;

	UPROPERTY(Transient)
	TSubclassOf<UKzTextStyle> LookOverride;

	FKzStyleAnimator Animator;

	TSharedPtr<SWrapBox> MyBox;

	/** Display string and icon theme the content was last built from: setting the same text again rebuilds nothing. */
	FString BuiltSource;

	TWeakObjectPtr<const UKzUIIconTheme> BuiltTheme;

	TWeakObjectPtr<UKzUIInputSubsystem> BoundSubsystem;

	FDelegateHandle TextRevisionHandle;

	TSharedPtr<IBreakIterator> LineBreaker;

	/** Build state: the next slot starts a new line after a line break. */
	bool bNextOnNewLine = false;

	/** Build state: whether any slot was added, so empty text still takes a line. */
	bool bHasSlots = false;

public:
	/** Icons generated for the current text, in order of appearance. They survive hover, selection and device changes, and are regenerated when the text, the icon theme, the culture or the wrapping settings change. */
	UFUNCTION(Category = "KzUI", BlueprintPure)
	TArray<UKzInputIcon*> GetIcons() const;

	/** First generated icon of the given input, or null. */
	UFUNCTION(Category = "KzUI", BlueprintPure)
	UKzInputIcon* GetIcon(EKzUIInputType Input) const;

	/** First generated icon of the given custom token, or null. */
	UFUNCTION(Category = "KzUI", BlueprintPure)
	UKzInputIcon* GetCustomIcon(FName Token) const;

	/** Replaces the style set and refreshes the appearance. */
	UFUNCTION(Category = "KzUI", BlueprintCallable)
	void SetStyle(TSubclassOf<UKzTextBlockStyle> NewStyle);

	/** Shows Look instead of the state's own, blending into it. None goes back to the state's look. */
	UFUNCTION(Category = "KzUI", BlueprintCallable)
	void SetLookOverride(TSubclassOf<UKzTextStyle> Look);

	/** Empty makes the option available again. */
	UFUNCTION(Category = "KzUI", BlueprintCallable)
	void SetUnavailableReason(const FText& Reason);

	//~ Begin UTextBlock Interface
	virtual void SetText(FText InText) override;
	//~ End UTextBlock Interface

	//~ Begin UWidget Interface
	virtual void SetIsEnabled(bool bInIsEnabled) override;
	//~ End UWidget Interface

	//~ Begin IKzSelectableWidgetInterface
	virtual bool IsSelectable_Implementation() const override { return bSelectable; }
	virtual void SetIsSelectable_Implementation(bool bNewSelectable) override;
	virtual FText GetUnavailableReason_Implementation() const override { return UnavailableReason; }
	virtual void OnSelect_Implementation() override;
	virtual void OnDeselect_Implementation() override;
	virtual void OnHovered_Implementation() override;
	virtual void OnUnhovered_Implementation() override;
	virtual TArray<UWidget*> GetLinkedSelectables_Implementation() const override;
	//~ End IKzSelectableWidgetInterface

	//~ Begin UWidget Interface
	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	//~ End UWidget Interface

	//~ Begin UTextLayoutWidget Interface
	virtual void OnJustificationChanged(ETextJustify::Type InJustification) override;
	virtual void OnAutoWrapTextChanged(bool InAutoWrapText) override;
	virtual void OnWrapTextAtChanged(float InWrapTextAt) override;
	//~ End UTextLayoutWidget Interface

private:
	/** Takes the look of the current state, blending into it with bAnimate. */
	void ApplyStyle(bool bAnimate);

	/** Writes the animator's pose: colour and shadow with bColors, transform and opacity always. */
	void ApplyPose(bool bColors);

	EKzUIWidgetState GetWidgetState() const;
	const UKzTextStyle* ResolveLook(EKzUIWidgetState State) const;

	UFUNCTION()
	TArray<FName> GetLinkableWidgetNames() const;

	void RebuildContent();
	void AddTextSegment(FString& Pending);
	void AddTextBlock(const FString& Word);

	/** STextBlock with this widget's live font, colour and shadow. */
	TSharedRef<STextBlock> MakeTextWidget(const TAttribute<FText>& InText);
	void AddIcon(TInstancedStruct<FKzUIIconSource> IconSource, FName Variation, int32 SpacesBefore, int32 SpacesAfter);
	const UKzUIIconTheme* GetActiveIconTheme() const;

	/** Height of a line in the current font, which the icons follow. */
	float GetLineHeight() const;

	/** Returns whether the next slot starts a new line, and records that a slot was added. */
	bool TakeNewLine();

	/** Only a change of icon theme rebuilds: custom tokens are recognized against it. Icons refresh themselves on device changes. */
	UFUNCTION()
	void OnInputDeviceChanged(EKzUIInputDevice InputDevice);

	void OnTextRevisionChanged();
};