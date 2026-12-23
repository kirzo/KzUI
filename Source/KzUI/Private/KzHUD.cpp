// Copyright 2026 kirzo

#include "KzHUD.h"
#include "KzPromptWidget.h"
#include "KzUIInputSettings.h"

#include "Algo/AnyOf.h"
#include "Blueprint/UserWidget.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	bool HasLiveSource(const TSet<TWeakObjectPtr<UObject>>& Sources)
	{
		return Algo::AnyOf(Sources, [](const TWeakObjectPtr<UObject>& Source) { return Source.IsValid(); });
	}
}

AKzHUD* AKzHUD::Get(const UObject* WorldContextObject)
{
	const APlayerController* PlayerController = UGameplayStatics::GetPlayerController(WorldContextObject, 0);
	return PlayerController ? PlayerController->GetHUD<AKzHUD>() : nullptr;
}

void AKzHUD::BeginPlay()
{
	Super::BeginPlay();

	for (const FKzHUDWidget& Entry : Widgets)
	{
		if (Entry.Class)
		{
			AddToLayer(CreateWidget<UUserWidget>(GetOwningPlayerController(), Entry.Class), Entry.Layer);
		}
	}
}

void AKzHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FTSTicker::RemoveTicker(FadeTicker);
	FadeTicker.Reset();

	Super::EndPlay(EndPlayReason);
}

void AKzHUD::AddToLayer(UUserWidget* Widget, FGameplayTag Layer)
{
	if (!Widget)
	{
		return;
	}

	// A widget created without an owning player can't go on a player's screen
	if (!Widget->GetOwningPlayer())
	{
		Widget->SetOwningPlayer(GetOwningPlayerController());
	}
	Widget->AddToPlayerScreen(UKzUIInputSettings::Get()->GetLayer(Layer).ZOrder);

	FLayerWidget& Entry = LayerWidgets.Add_GetRef({ Widget, Layer });

	// Joining a hidden layer, it starts hidden instead of fading out
	if (IsLayerHidden(Layer))
	{
		Entry.Alpha = 0.0f;
		Entry.ShownOpacity = Widget->GetRenderOpacity();
		Entry.ShownVisibility = Widget->GetVisibility();
		Widget->SetVisibility(ESlateVisibility::Collapsed);
	}
	RefreshLayers();
}

void AKzHUD::PushLayerHidden(FGameplayTag Layer, UObject* Source)
{
	HiddenLayers.FindOrAdd(Layer).Add(Source);
	RefreshLayers();
}

void AKzHUD::RemoveLayerHidden(FGameplayTag Layer, UObject* Source)
{
	if (TSet<TWeakObjectPtr<UObject>>* Sources = HiddenLayers.Find(Layer))
	{
		Sources->Remove(Source);
	}
	RefreshLayers();
}

bool AKzHUD::IsLayerHidden(FGameplayTag Layer) const
{
	for (const TPair<FGameplayTag, TSet<TWeakObjectPtr<UObject>>>& Hidden : HiddenLayers)
	{
		if (Layer.MatchesTag(Hidden.Key) && HasLiveSource(Hidden.Value))
		{
			return true;
		}
	}
	return false;
}

void AKzHUD::PushPause(UObject* Source)
{
	PauseSources.Add(Source);

	// A host's pause would stop everyone, and a client's does nothing
	if (GetNetMode() == NM_Standalone)
	{
		UGameplayStatics::SetGamePaused(this, true);
	}
}

void AKzHUD::RemovePause(UObject* Source)
{
	PauseSources.Remove(Source);

	if (GetNetMode() == NM_Standalone)
	{
		// The pause is the world's: another local player's request keeps it
		bool bRequested = false;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It && !bRequested; ++It)
		{
			const APlayerController* PlayerController = It->Get();
			const AKzHUD* HUD = PlayerController ? PlayerController->GetHUD<AKzHUD>() : nullptr;
			bRequested = HUD && HasLiveSource(HUD->PauseSources);
		}
		UGameplayStatics::SetGamePaused(this, bRequested);
	}
}

UKzPromptWidget* AKzHUD::ShowPrompt(FText Message, FText ConfirmMessage, FText CancelMessage, FKzUIPromptResultDelegate OnResult, FGameplayTag Layer, bool bDefaultToCancel, float AutoCancelTime, TSubclassOf<UKzPromptWidget> ClassOverride)
{
	const TSubclassOf<UKzPromptWidget> PromptClass = UKzPromptWidget::GetPromptClass(ClassOverride);
	UKzPromptWidget* Prompt = PromptClass ? CreateWidget<UKzPromptWidget>(GetOwningPlayerController(), PromptClass) : nullptr;
	if (!Prompt)
	{
		return nullptr;
	}
	Prompt->Setup(Message, ConfirmMessage, CancelMessage, OnResult, bDefaultToCancel, AutoCancelTime);
	AddToLayer(Prompt, Layer.IsValid() ? Layer : Kz::Tags::UI::MenuLayer);
	return Prompt;
}

UUserWidget* AKzHUD::GetWidget(TSubclassOf<UUserWidget> Class) const
{
	for (const FLayerWidget& Entry : LayerWidgets)
	{
		UUserWidget* Widget = Entry.Widget.Get();
		if (Widget && Widget->IsInViewport() && Class && Widget->IsA(Class))
		{
			return Widget;
		}
	}
	return nullptr;
}

void AKzHUD::RefreshLayers()
{
	// A widget removed from the screen leaves its layer
	LayerWidgets.RemoveAll([](const FLayerWidget& Entry) { return !Entry.Widget.IsValid() || !Entry.Widget->IsInViewport(); });

	if (StepFades(0.0f) && !FadeTicker.IsValid())
	{
		FadeTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &AKzHUD::TickFades));
	}
}

bool AKzHUD::StepFades(float DeltaTime)
{
	bool bFading = false;
	for (FLayerWidget& Entry : LayerWidgets)
	{
		UUserWidget* Widget = Entry.Widget.Get();
		const bool bLayerHidden = IsLayerHidden(Entry.Layer);
		if (!Widget || Entry.Alpha == (bLayerHidden ? 0.0f : 1.0f))
		{
			continue;
		}

		if (Entry.Alpha == 1.0f)
		{
			Entry.ShownOpacity = Widget->GetRenderOpacity();
		}
		if (Entry.ShownVisibility.IsSet())
		{
			Widget->SetVisibility(Entry.ShownVisibility.GetValue());
			Entry.ShownVisibility.Reset();
		}

		const FKzUILayer& Layer = UKzUIInputSettings::Get()->GetLayer(Entry.Layer);
		// Hidden before it was ever drawn, as on the map's first tick, it starts hidden instead of fading out
		const bool bNeverDrawn = Widget->GetCachedGeometry().GetLocalSize().IsZero();
		const float Time = bLayerHidden ? (bNeverDrawn ? 0.0f : Layer.FadeOutTime) : Layer.FadeInTime;
		const float Step = Time > 0.0f ? DeltaTime / Time : 1.0f;
		Entry.Alpha = bLayerHidden ? FMath::Max(Entry.Alpha - Step, 0.0f) : FMath::Min(Entry.Alpha + Step, 1.0f);
		Widget->SetRenderOpacity(Entry.ShownOpacity * Entry.Alpha);

		if (Entry.Alpha == 0.0f)
		{
			Entry.ShownVisibility = Widget->GetVisibility();
			Widget->SetVisibility(ESlateVisibility::Collapsed);
		}
		bFading |= Entry.Alpha != (bLayerHidden ? 0.0f : 1.0f);
	}
	return bFading;
}

bool AKzHUD::TickFades(float DeltaTime)
{
	if (StepFades(DeltaTime))
	{
		return true;
	}
	FadeTicker.Reset();
	return false;
}
