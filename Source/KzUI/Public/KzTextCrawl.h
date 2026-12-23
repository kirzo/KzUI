// Copyright 2026 kirzo

#pragma once

#include "Components/Widget.h"
#include "Framework/Text/TextLayout.h"
#include "GameplayTagContainer.h"
#include "Layout/Margin.h"
#include "Templates/SubclassOf.h"
#include "KzTextCrawl.generated.h"

class SVerticalBox;
class UKzTextBlock;
class UKzTextBlockStyle;
struct FGeometry;

/** A paragraph of a text crawl. */
USTRUCT(BlueprintType)
struct FKzTextCrawlParagraph
{
	GENERATED_BODY()

	UPROPERTY(Category = "KzUI|Text Crawl", EditAnywhere, BlueprintReadWrite, meta = (MultiLine = true))
	FText Text;

	/** What the paragraph is, such as a title or a name. The crawl's Styles say how each kind looks. */
	UPROPERTY(Category = "KzUI|Text Crawl", EditAnywhere, BlueprintReadWrite)
	FGameplayTagContainer Tags;

	/** How long the paragraph takes to read, for the crawl's Constant Speed. */
	UPROPERTY(Category = "KzUI|Text Crawl", EditAnywhere, BlueprintReadWrite, meta = (ClampMin = 0, Units = "Seconds"))
	float Duration = 0.0f;
};

/** How a text crawl shows one kind of paragraph. */
USTRUCT(BlueprintType)
struct FKzTextCrawlStyle
{
	GENERATED_BODY()

	/** The paragraph being read takes its Selected look; without one, nothing sets it apart. */
	UPROPERTY(Category = "KzUI|Text Crawl", EditAnywhere, BlueprintReadWrite)
	TSubclassOf<UKzTextBlockStyle> Style;

	UPROPERTY(Category = "KzUI|Text Crawl", EditAnywhere, BlueprintReadWrite)
	TEnumAsByte<ETextJustify::Type> Justification = ETextJustify::Left;

	/** Space around the paragraph. */
	UPROPERTY(Category = "KzUI|Text Crawl", EditAnywhere, BlueprintReadWrite)
	FMargin Padding = FMargin(0.0f, 0.0f, 0.0f, 24.0f);
};

/**
 * Scrolls paragraphs of text up through its area: a letter that follows the voice reading it, or credits that last as long as their music.
 * It has no clock of its own: whoever feeds it says how far it is, with Set Paragraph Progress or Set Progress, and the text glides there.
 * The background and any fade at the edges belong to the widget that holds it.
 */
UCLASS(meta = (PrioritizeCategories = "KzUI"))
class KZUI_API UKzTextCrawl : public UWidget
{
	GENERATED_BODY()

public:
	UKzTextCrawl(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(Category = "KzUI|Text Crawl", EditAnywhere, BlueprintReadOnly, meta = (TitleProperty = "Text"))
	TArray<FKzTextCrawlParagraph> Paragraphs;

	/** For paragraphs with no tag in Styles. */
	UPROPERTY(Category = "KzUI|Text Crawl", EditAnywhere, BlueprintReadOnly)
	FKzTextCrawlStyle DefaultStyle;

	/** The style of each kind of paragraph, by its tag. A tag not listed takes its parent's. */
	UPROPERTY(Category = "KzUI|Text Crawl", EditAnywhere, BlueprintReadOnly)
	TMap<FGameplayTag, FKzTextCrawlStyle> Styles;

	/** Height the text is read at, from 0 at the top to 1 at the bottom. */
	UPROPERTY(Category = "KzUI|Text Crawl", EditAnywhere, BlueprintReadWrite, meta = (ClampMin = 0, ClampMax = 1))
	float ReadingHeight = 0.55f;

	/**
	 * With Set Paragraph Progress, the text goes at one speed from the first line to the last, and only the look of the paragraph being read follows the voice. Needs the Duration of the paragraphs.
	 * Off, each paragraph goes at the pace of its voice, and the space between two is crossed in the Smoothing Time.
	 */
	UPROPERTY(Category = "KzUI|Text Crawl", EditAnywhere, BlueprintReadWrite)
	bool bConstantSpeed = true;

	/** Time the text takes to catch up with its progress, which evens out any change of pace. 0 follows it exactly. */
	UPROPERTY(Category = "KzUI|Text Crawl", EditAnywhere, BlueprintReadWrite, meta = (ClampMin = 0, Units = "Seconds"))
	float SmoothingTime = 0.6f;

#if WITH_EDITORONLY_DATA
	/** Progress shown in the designer, as in Set Progress. */
	UPROPERTY(Category = "KzUI|Text Crawl", EditAnywhere, meta = (ClampMin = 0, ClampMax = 1))
	float PreviewProgress = 0.5f;
#endif

	/** Replaces the text and starts over. At Constant Speed it shows with the first line already at the reading height; otherwise it comes up from below the bottom edge. */
	UFUNCTION(Category = "KzUI|Text Crawl", BlueprintCallable)
	void SetParagraphs(const TArray<FKzTextCrawlParagraph>& NewParagraphs);

	/** Says which paragraph is being read and how far through it the voice is, from 0 to 1. Without Constant Speed, its first line is at the reading height at 0 and its last at 1. */
	UFUNCTION(Category = "KzUI|Text Crawl", BlueprintCallable)
	void SetParagraphProgress(int32 Index, float Progress);

	/** Goes through the whole text at an even pace: all of it below the bottom edge at 0, and past the top at 1. For credits. */
	UFUNCTION(Category = "KzUI|Text Crawl", BlueprintCallable)
	void SetProgress(float Progress);

	//~ Begin UWidget Interface
	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
	//~ End UWidget Interface

protected:
	//~ Begin UWidget Interface
	virtual TSharedRef<SWidget> RebuildWidget() override;
	//~ End UWidget Interface

private:
	void RebuildTexts();
	const FKzTextCrawlStyle& FindStyle(const FKzTextCrawlParagraph& Paragraph) const;

	/** Moves the text towards its progress and returns how far down its top is. */
	float Advance(const FGeometry& Geometry, float DeltaTime);

	/** Sets the paragraph at Index apart as the one being read; none with INDEX_NONE. */
	void SetReadParagraph(int32 Index);

	/** One per paragraph. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UKzTextBlock>> Texts;

	/** The space around each text. */
	TArray<FMargin> Paddings;

	TSharedPtr<SVerticalBox> Column;

	/** The paragraph CurrentProgress goes through, or INDEX_NONE for the whole text. */
	int32 FollowedParagraph = INDEX_NONE;

	float CurrentProgress = 0.0f;

	int32 ReadParagraph = INDEX_NONE;

	/** Width the texts were last wrapped to. */
	float WrapWidth = 0.0f;

	/** How far down the top of the text is; unset until it first shows. */
	TOptional<float> Offset;

	float Velocity = 0.0f;
};