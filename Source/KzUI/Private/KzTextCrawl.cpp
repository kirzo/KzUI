// Copyright 2026 kirzo

#include "KzTextCrawl.h"

#include "Algo/BinarySearch.h"
#include "KzSelectableWidgetInterface.h"
#include "KzTextBlock.h"
#include "KzTextStyle.h"
#include "Layout/ArrangedChildren.h"
#include "Layout/Geometry.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"

/** Lays its content out at its full height, as far down as OnAdvance says each frame. */
class SKzTextCrawl : public SCompoundWidget
{
public:
	DECLARE_DELEGATE_RetVal_TwoParams(float, FOnAdvance, const FGeometry&, float);

	SLATE_BEGIN_ARGS(SKzTextCrawl) {}
		SLATE_EVENT(FOnAdvance, OnAdvance)
		SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		OnAdvance = InArgs._OnAdvance;
		ChildSlot
		[
			InArgs._Content.Widget
		];
	}

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
	{
		const float NewOffset = OnAdvance.IsBound() ? OnAdvance.Execute(AllottedGeometry, InDeltaTime) : 0.0f;
		const bool bMoving = NewOffset != Offset;

		// Snapped to whole pixels, a slow crawl moves in steps; at rest the text snaps again for sharpness
		SetPixelSnapping(bMoving ? EWidgetPixelSnapping::Disabled : EWidgetPixelSnapping::Inherit);
		if (bMoving)
		{
			Offset = NewOffset;
			Invalidate(EInvalidateWidgetReason::Layout);
		}
	}

	virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override
	{
		const TSharedRef<SWidget>& Content = ChildSlot.GetWidget();
		ArrangedChildren.AddWidget(AllottedGeometry.MakeChild(Content, FVector2f(0.0f, Offset), FVector2f(AllottedGeometry.GetLocalSize().X, Content->GetDesiredSize().Y)));
	}

private:
	FOnAdvance OnAdvance;
	float Offset = 0.0f;
};

UKzTextCrawl::UKzTextCrawl(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetVisibilityInternal(ESlateVisibility::HitTestInvisible);
	SetClipping(EWidgetClipping::ClipToBounds);
}

void UKzTextCrawl::SetParagraphs(const TArray<FKzTextCrawlParagraph>& NewParagraphs)
{
	Paragraphs = NewParagraphs;
	FollowedParagraph = INDEX_NONE;
	CurrentProgress = 0.0f;
	Offset.Reset();
	RebuildTexts();
}

void UKzTextCrawl::SetParagraphProgress(int32 Index, float Progress)
{
	if (Paragraphs.IsValidIndex(Index))
	{
		FollowedParagraph = Index;
		CurrentProgress = FMath::Clamp(Progress, 0.0f, 1.0f);
	}
}

void UKzTextCrawl::SetProgress(float Progress)
{
	FollowedParagraph = INDEX_NONE;
	CurrentProgress = FMath::Clamp(Progress, 0.0f, 1.0f);
}

TSharedRef<SWidget> UKzTextCrawl::RebuildWidget()
{
	// The texts are built by SynchronizeProperties, which TakeWidget calls right after this
	return SNew(SKzTextCrawl)
		.OnAdvance_UObject(this, &UKzTextCrawl::Advance)
		[
			SAssignNew(Column, SVerticalBox)
		];
}

void UKzTextCrawl::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	RebuildTexts();
}

void UKzTextCrawl::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);

	for (UKzTextBlock* Text : Texts)
	{
		if (Text)
		{
			Text->ReleaseSlateResources(bReleaseChildren);
		}
	}
	Texts.Reset();
	Column.Reset();
}

void UKzTextCrawl::RebuildTexts()
{
	if (!Column.IsValid())
	{
		return;
	}

	Column->ClearChildren();
	for (UKzTextBlock* Text : Texts)
	{
		if (Text)
		{
			Text->ReleaseSlateResources(true);
		}
	}
	Texts.Reset();
	Paddings.Reset();
	ReadParagraph = INDEX_NONE;
	WrapWidth = 0.0f;

	for (const FKzTextCrawlParagraph& Paragraph : Paragraphs)
	{
		const FKzTextCrawlStyle& Style = FindStyle(Paragraph);

		// The outer must be the WidgetTree: UWidget resolves its owning player through its direct outer
		UKzTextBlock* Text = NewObject<UKzTextBlock>(GetOuter());
#if WITH_EDITOR
		// Generated widgets do not inherit the designer flags
		Text->SetDesignerFlags(GetDesignerFlags());
#endif
		Text->SetText(Paragraph.Text);
		Text->SetStyle(Style.Style);
		Text->SetJustification(Style.Justification);
		Texts.Add(Text);
		Paddings.Add(Style.Padding);

		Column->AddSlot()
		.AutoHeight()
		.Padding(Style.Padding)
		[
			Text->TakeWidget()
		];
	}
}

const FKzTextCrawlStyle& UKzTextCrawl::FindStyle(const FKzTextCrawlParagraph& Paragraph) const
{
	for (const FGameplayTag& Tag : Paragraph.Tags)
	{
		for (FGameplayTag Kind = Tag; Kind.IsValid(); Kind = Kind.RequestDirectParent())
		{
			if (const FKzTextCrawlStyle* Style = Styles.Find(Kind))
			{
				return *Style;
			}
		}
	}
	return DefaultStyle;
}

float UKzTextCrawl::Advance(const FGeometry& Geometry, float DeltaTime)
{
	const FVector2f Size = Geometry.GetLocalSize();

	// Wrapped here instead of by each text: those out of sight are never ticked, and their heights place the ones that show
	if (Size.X != WrapWidth && Column.IsValid())
	{
		WrapWidth = Size.X;
		for (int32 Index = 0; Index < Texts.Num(); ++Index)
		{
			Texts[Index]->SetWrapTextAt(FMath::Max(1.0f, WrapWidth - Paddings[Index].GetTotalSpaceAlong<Orient_Horizontal>()));
		}
		Column->SlatePrepass(Geometry.Scale);
	}

	TArray<float, TInlineAllocator<32>> Tops;
	float Bottom = 0.0f;
	for (int32 Index = 0; Index < Texts.Num(); ++Index)
	{
		Tops.Add(Bottom + Paddings[Index].Top);
		Bottom = Tops.Last() + static_cast<float>(Texts[Index]->GetDesiredSize().Y) + Paddings[Index].Bottom;
	}

	float Progress = CurrentProgress;
#if WITH_EDITOR
	if (IsDesignTime())
	{
		Progress = PreviewProgress;
	}
#endif

	const float ReadingY = ReadingHeight * Size.Y;
	const bool bFollows = Texts.IsValidIndex(FollowedParagraph);

	float ReadTime = 0.0f;
	float TotalTime = 0.0f;
	for (int32 Index = 0; bFollows && bConstantSpeed && Index < Paragraphs.Num(); ++Index)
	{
		TotalTime += Paragraphs[Index].Duration;
		ReadTime += Index < FollowedParagraph ? Paragraphs[Index].Duration : (Index == FollowedParagraph ? Paragraphs[Index].Duration * Progress : 0.0f);
	}
	const bool bAtConstantSpeed = TotalTime > 0.0f;

	float Target = FMath::Lerp(Size.Y, -Bottom, Progress);
	if (bAtConstantSpeed)
	{
		Target = ReadingY - FMath::Lerp(Tops[0], Bottom - Paddings.Last().Bottom, ReadTime / TotalTime);
	}
	else if (bFollows)
	{
		Target = ReadingY - Tops[FollowedParagraph] - static_cast<float>(Texts[FollowedParagraph]->GetDesiredSize().Y) * Progress;
	}

	if (IsDesignTime())
	{
		Offset = Target;
	}
	else
	{
		if (!Offset.IsSet())
		{
			Offset = bAtConstantSpeed ? Target : Size.Y;
			Velocity = 0.0f;
		}
		FMath::CriticallyDampedSmoothing(Offset.GetValue(), Velocity, Target, 0.0f, DeltaTime, SmoothingTime);

		// The curve never quite arrives, so close enough is there
		if (FMath::IsNearlyEqual(Offset.GetValue(), Target, 0.05f) && FMath::Abs(Velocity) < 0.05f)
		{
			Offset = Target;
			Velocity = 0.0f;
		}
	}

	const float ReadAt = ReadingY - Offset.GetValue();
	SetReadParagraph(bFollows ? FollowedParagraph : (ReadAt < Bottom ? Algo::UpperBound(Tops, ReadAt) - 1 : INDEX_NONE));
	return Offset.GetValue();
}

void UKzTextCrawl::SetReadParagraph(int32 Index)
{
	if (Index == ReadParagraph)
	{
		return;
	}

	if (Texts.IsValidIndex(ReadParagraph))
	{
#if WITH_EDITOR
		Texts[ReadParagraph]->PreviewState = EKzUIWidgetState::Normal;
#endif
		IKzSelectableWidgetInterface::Execute_OnDeselect(Texts[ReadParagraph]);
	}

	ReadParagraph = Index;
	if (Texts.IsValidIndex(ReadParagraph))
	{
#if WITH_EDITOR
		Texts[ReadParagraph]->PreviewState = EKzUIWidgetState::Selected;
#endif
		IKzSelectableWidgetInterface::Execute_OnSelect(Texts[ReadParagraph]);
	}
}

#if WITH_EDITOR
const FText UKzTextCrawl::GetPaletteCategory()
{
	return INVTEXT("Kz UI");
}
#endif