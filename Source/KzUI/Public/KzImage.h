// Copyright 2026 kirzo

#pragma once

#include "Components/Image.h"
#include "Engine/LatentActionManager.h"
#include "KzSelectableWidgetInterface.h"
#include "KzWidgetStyle.h"
#include "KzImage.generated.h"

class UKzImage;
class UKzUIFlipbook;
class UMaterialInterface;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKzImageSignature, UKzImage*, Image);

/**
 * UImage with soft-texture streaming helpers (hide-while-streaming, load queries, latent wait)
 * and optional flipbook playback. Looping flipbooks play automatically, synced to a global
 * clock so every instance of the same flipbook stays in phase.
 *
 * A style set gives it per-state looks (transform, opacity, loops, and the colour of a text look as
 * its tint). It is never an option itself: states arrive from the option it belongs to, a
 * KzOptionWidget row or a KzTextBlock's Linked Widgets.
 */
UCLASS(meta = (PrioritizeCategories = "Image Style"))
class KZUI_API UKzImage : public UImage, public IKzSelectableWidgetInterface
{
	GENERATED_BODY()

public:
	/** Per-state looks. Null leaves the image as it is. */
	UPROPERTY(Category = Style, EditAnywhere, BlueprintReadOnly)
	TSubclassOf<UKzWidgetStyleSet> Style;

#if WITH_EDITORONLY_DATA
	/** State shown in the designer. */
	UPROPERTY(Category = Style, EditAnywhere)
	EKzUIWidgetState PreviewState = EKzUIWidgetState::Normal;
#endif

	/** Hide the brush while a soft texture is streaming in. */
	UPROPERTY(Category = Image, EditAnywhere, BlueprintReadWrite)
	bool bHideWhenStreaming = false;

	/** Flipbook driving the brush. Null shows the plain brush. */
	UPROPERTY(Category = Image, EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UKzUIFlipbook> Flipbook;

	UPROPERTY(Category = Image, BlueprintAssignable)
	FKzImageSignature ImageStreamingComplete;

	/** Broadcast when a non-looping flipbook reaches its last frame. */
	UPROPERTY(Category = Image, BlueprintAssignable)
	FKzImageSignature OnFlipbookFinished;

private:
	bool bPlayingFlipbook = false;
	float PlaybackTime = 0.0f;
	int32 LastAppliedFrame = INDEX_NONE;

	/** Brush size before a flipbook resized it to its frames, given back when the flipbook goes. */
	FVector2D SizeBeforeFlipbook = FVector2D::ZeroVector;

	/** Draw type hidden by bHideWhenStreaming, given back once the texture arrives. */
	TEnumAsByte<ESlateBrushDrawType::Type> DrawAsBeforeStreaming = ESlateBrushDrawType::Image;

	bool bHovered = false;

	bool bSelected = false;

	FKzStyleAnimator Animator;

protected:
	//~ Begin UWidget Interface
	virtual TSharedRef<SWidget> RebuildWidget() override;

public:
	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void SetIsEnabled(bool bInIsEnabled) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
	//~ End UWidget Interface

	//~ Begin IKzSelectableWidgetInterface
	virtual bool IsSelectable_Implementation() const override { return false; }
	virtual void OnSelect_Implementation() override;
	virtual void OnDeselect_Implementation() override;
	virtual void OnHovered_Implementation() override;
	virtual void OnUnhovered_Implementation() override;
	//~ End IKzSelectableWidgetInterface

	/** Replaces the style set and shows its look at once. */
	UFUNCTION(Category = "KzUI|Image", BlueprintCallable)
	void SetStyle(TSubclassOf<UKzWidgetStyleSet> NewStyle);

protected:
	//~ Begin UImage Interface
	virtual void SetBrushFromSoftTexture(TSoftObjectPtr<UTexture2D> SoftTexture, bool bMatchSize = false) override;
	virtual void OnImageStreamingComplete(TSoftObjectPtr<UObject> LoadedSoftObject) override;
	//~ End UImage Interface

public:
	/** Sets the image from a texture, a material or a flipbook. */
	UFUNCTION(Category = "KzUI|Image", BlueprintCallable)
	void SetImage(UObject* Image);

	/** Sets a scalar parameter on the brush's dynamic material, creating the instance on demand; does nothing on a texture or flipbook brush. A KzInputIcon variation keeps its instance across device changes, so the value survives there; any other new image starts from the material defaults. */
	UFUNCTION(Category = "KzUI|Image", BlueprintCallable)
	void SetMaterialScalarParameter(FName ParameterName, float Value);

	UFUNCTION(Category = "KzUI|Image", BlueprintCallable)
	void SetFlipbook(UKzUIFlipbook* NewFlipbook);

	/** Restarts flipbook playback; only needed for non-looping flipbooks or after Stop. */
	UFUNCTION(Category = "KzUI|Image", BlueprintCallable)
	void Play();

	/** Stops flipbook playback and shows the first frame. */
	UFUNCTION(Category = "KzUI|Image", BlueprintCallable)
	void Stop();

	/** Stops playback and shows the given frame. */
	UFUNCTION(Category = "KzUI|Image", BlueprintCallable)
	void SetCurrentFrame(int32 Frame);

	UFUNCTION(Category = "KzUI|Image", BlueprintPure)
	bool IsPlaying() const { return bPlayingFlipbook; }

	void TickFlipbook(double CurrentTime, float DeltaSeconds);

	/** Copies the brush or flipbook, the in-flight streaming request and the visibility to another image. */
	UFUNCTION(Category = "KzUI|Image", BlueprintCallable)
	virtual void CopyTo(UKzImage* Other);

	UFUNCTION(Category = "KzUI|Image", BlueprintPure)
	virtual bool AreBrushTexturesLoaded() const;

	UFUNCTION(Category = "KzUI|Image", BlueprintCallable)
	virtual void ClearTextures();

	UFUNCTION(Category = "KzUI|Image", BlueprintPure)
	virtual bool IsStreaming() const;

	UFUNCTION(Category = "KzUI|Image", BlueprintCallable, meta = (Latent, LatentInfo = "LatentInfo", WorldContext = "WorldContextObject"))
	static void WaitUntilBrushTexturesAreLoaded(const UObject* WorldContextObject, const TArray<UKzImage*>& Images, FLatentActionInfo LatentInfo);

private:
	void RefreshFlipbook();
	void ApplyFlipbookFrame(int32 Frame);

	/** Takes the look of the current state, blending into it with bAnimate. */
	void ApplyStyle(bool bAnimate);

	/** Writes the animator's pose: a text look's colour as the tint with bColors, transform and opacity always. */
	void ApplyPose(bool bColors);
};