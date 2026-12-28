// Copyright 2026 kirzo

#include "KzUserWidget.h"
#include "KzHUD.h"
#include "KzPromptWidget.h"
#include "KzUIInputSettings.h"
#include "KzUIInputSubsystem.h"
#include "KzUISoundTheme.h"
#include "KzWidgetSwitcher.h"

#include "Blueprint/GameViewportSubsystem.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

/** ZOrder of the nearest widget up the outer chain that sits in the viewport: the screen Widget is part of. */
static int32 GetViewportZOrder(const UUserWidget* Widget)
{
	for (const UUserWidget* Current = Widget; Current; Current = Current->GetTypedOuter<UUserWidget>())
	{
		if (Current->IsInViewport())
		{
			const UGameViewportSubsystem* Subsystem = UGameViewportSubsystem::Get();
			return Subsystem ? Subsystem->GetWidgetSlot(Current).ZOrder : 0;
		}
	}
	return 0;
}

/** The KzHUD of the widget's player, if it has one that is not being torn down with its map. */
static AKzHUD* GetOwningKzHUD(const UUserWidget* Widget)
{
	const APlayerController* PlayerController = Widget->GetOwningPlayer();
	AKzHUD* HUD = PlayerController ? PlayerController->GetHUD<AKzHUD>() : nullptr;
	return IsValid(HUD) ? HUD : nullptr;
}

#define ADD_INPUT_CALLBACKS(Type) \
	CanHandleInputFunc.Add(EKzUIInputType::Type, [this]() { return CanHandle##Type##Input(); }); \
	InputTriggered.Add(EKzUIInputType::Type, [this](bool bHandled) { Type##InputTriggered(bHandled); }); \
	InputHeld.Add(EKzUIInputType::Type, [this](bool bHandled, float Time) { Type##InputHeld(bHandled, Time); }); \
	InputReleased.Add(EKzUIInputType::Type, [this](bool bHandled, bool bCancelled) { Type##InputReleased(bHandled, bCancelled); });

UKzUserWidget::UKzUserWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);

	ContinuousInputMask =
		(1 << (uint8)EKzUIInputType::Down) |
		(1 << (uint8)EKzUIInputType::Up) |
		(1 << (uint8)EKzUIInputType::Left) |
		(1 << (uint8)EKzUIInputType::Right) |
		(1 << (uint8)EKzUIInputType::Previous) |
		(1 << (uint8)EKzUIInputType::Next);

	ADD_INPUT_CALLBACKS(Back);
	ADD_INPUT_CALLBACKS(Accept);
	ADD_INPUT_CALLBACKS(Down);
	ADD_INPUT_CALLBACKS(Up);
	ADD_INPUT_CALLBACKS(Left);
	ADD_INPUT_CALLBACKS(Right);
	ADD_INPUT_CALLBACKS(Previous);
	ADD_INPUT_CALLBACKS(Next);
	ADD_INPUT_CALLBACKS(Start);
	ADD_INPUT_CALLBACKS(Select);
}

#undef ADD_INPUT_CALLBACKS

bool UKzUserWidget::Initialize()
{
	if (!Super::Initialize())
	{
		return false;
	}

	// Named slots with default content are not registered as slot content, so WidgetTree->ForEachWidget
	// misses them (see UUserWidget::GetContentForSlot). Done before any Slate exists: re-parenting
	// constructed content would destruct and construct it again
	if (!IsDesignTime())
	{
		TArray<FName> SlotNames;
		GetSlotNames(SlotNames);

		for (FName SlotName : SlotNames)
		{
			UPanelWidget* AsPanel = Cast<UPanelWidget>(GetWidgetFromName(SlotName));
			UWidget* Content = AsPanel ? AsPanel->GetChildAt(0) : nullptr;
			if (Content && !GetContentForSlot(SlotName))
			{
				SetContentForSlot(SlotName, Content);
			}
		}
	}
	return true;
}

void UKzUserWidget::NativeConstruct()
{
	SetInputEnabled(bStartWithInputEnabled);

	// Blueprint Construct runs before OnActivated, which may rely on what it set up
	Super::NativeConstruct();

	// Pages of a KzWidgetSwitcher register when the switcher activates them, not on construct
	bool bOnActivePage = true;
	UKzWidgetSwitcher::FindOwningSwitcher(this, bOnActivePage);
	if (bOnActivePage)
	{
		if (UKzUIInputSubsystem* Subsystem = UKzUIInputSubsystem::Get(GetOwningLocalPlayer()))
		{
			Subsystem->RegisterWidget(this);
		}
		Activate();
	}
}

void UKzUserWidget::Activate()
{
	bActive = true;
	if (AKzHUD* HUD = bPauseWhileOpen ? GetOwningKzHUD(this) : nullptr)
	{
		HUD->PushPause(this);
	}
	OnActivated();
}

void UKzUserWidget::Deactivate()
{
	if (bActive)
	{
		bActive = false;
		if (AKzHUD* HUD = bPauseWhileOpen ? GetOwningKzHUD(this) : nullptr)
		{
			HUD->RemovePause(this);
		}
		OnDeactivated();
	}
}

void UKzUserWidget::OnActivated()
{
	ReceiveOnActivated();
}

void UKzUserWidget::OnDeactivated()
{
	ReceiveOnDeactivated();
}

bool UKzUserWidget::SwitchTab(bool bForward, bool bRepeat)
{
	bool bOnActivePage = true;
	UKzWidgetSwitcher* Switcher = UKzWidgetSwitcher::FindOwningSwitcher(this, bOnActivePage);
	if (!Switcher || !bOnActivePage || Switcher->Mode != EKzUISwitcherMode::Tabs)
	{
		return false;
	}

	// The repeats of a held shoulder are taken but do not keep cycling
	if (!bRepeat && bForward)
	{
		Switcher->NextPage();
	}
	else if (!bRepeat)
	{
		Switcher->PreviousPage();
	}
	return true;
}

void UKzUserWidget::NativeDestruct()
{
	// Removals that skip RemoveFromParent, like clearing the panel that holds the widget, still close the modal chain
	ReleaseModalLinks(false);
	Deactivate();

	// A widget added again later starts with no press in flight
	ClearInput();

	if (UKzUIInputSubsystem* Subsystem = UKzUIInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		Subsystem->UnregisterWidget(this);
	}
	Super::NativeDestruct();
}

FReply UKzUserWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	FReply Reply = FReply::Unhandled();
	if (IsInputEnabled())
	{
		const FKey Key = InKeyEvent.GetKey();
		const EKzUIInputType Input = GetInputFromKey(Key);
		if (Input != EKzUIInputType::None)
		{
			// Only inputs the widget actually handled are consumed; rejected ones bubble, though Slate keeps navigation keys
			if (ProcessInputPressed(Input, Key, InKeyEvent.IsRepeat()) == EKzUIInputResult::Handled)
			{
				Reply = FReply::Handled();
			}
			// A tab page leaves the Previous/Next it does not handle to its switcher, one tab per press
			else if ((Input == EKzUIInputType::Previous || Input == EKzUIInputType::Next) && SwitchTab(Input == EKzUIInputType::Next, InKeyEvent.IsRepeat()))
			{
				Reply = FReply::Handled();
			}
		}
	}
	if (bAllowNativeOnKeyDownCall)
	{
		const FReply NativeReply = Super::NativeOnKeyDown(InGeometry, InKeyEvent);
		return Reply.IsEventHandled() ? Reply : NativeReply;
	}
	return Reply;
}

FReply UKzUserWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	FReply Reply = FReply::Unhandled();
	if (IsInputEnabled())
	{
		// The press decides which input a key releases, even if the mapping changed while it was held
		const FKey Key = InKeyEvent.GetKey();
		EKzUIInputType Input = EKzUIInputType::None;
		for (const auto& Pair : InputPressedState)
		{
			if (Pair.Value.Keys.Contains(Key))
			{
				Input = Pair.Key;
				break;
			}
		}
		if (Input == EKzUIInputType::None)
		{
			Input = GetInputFromKey(Key);
		}

		if (Input != EKzUIInputType::None)
		{
			if (ProcessInputReleased(Input, Key) == EKzUIInputResult::Handled)
			{
				Reply = FReply::Handled();
			}
		}
	}
	if (bAllowNativeOnKeyUpCall)
	{
		const FReply NativeReply = Super::NativeOnKeyUp(InGeometry, InKeyEvent);
		return Reply.IsEventHandled() ? Reply : NativeReply;
	}
	return Reply;
}

void UKzUserWidget::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);

	// The release of an in-flight press goes to the new focus owner, so the next press would be swallowed as a repeat.
	// The focus path and not the focused leaf, because a clicked button inside the widget becomes the leaf
	ClearInput();
}

FNavigationReply UKzUserWidget::NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply)
{
	// Slate turns every navigation key this widget leaves unhandled into a focus move that would
	// carry the player's focus to whatever focusable widget lies that way
	return IsInputEnabled() ? FNavigationReply::Stop() : Super::NativeOnNavigation(MyGeometry, InNavigationEvent, InDefaultReply);
}

FCursorReply UKzUserWidget::NativeOnCursorQuery(const FGeometry& InGeometry, const FPointerEvent& InCursorEvent)
{
	// Covers the moments the game viewport has neither the focus nor the mouse, when it would show its default arrow
	return UKzUIInputSettings::Get()->bSupportsMouse ? Super::NativeOnCursorQuery(InGeometry, InCursorEvent) : FCursorReply::Cursor(EMouseCursor::None);
}

void UKzUserWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	// Input taken away mid press (console opened, suspended, a child took over) cancels it
	if (!IsInputEnabled())
	{
		ClearInput();
		Super::NativeTick(MyGeometry, InDeltaTime);
		return;
	}

	for (EKzUIInputType Input : TEnumRange<EKzUIInputType>())
	{
		const FKzUIInputPressedState* State = InputPressedState.Find(Input);
		if (!State)
		{
			continue;
		}

		const float HeldTime = State->GetHeldTime();

		// Unsupported inputs are tracked for chords but fire nothing
		if (!SupportsInput(Input))
		{
			continue;
		}

		// Blueprint events may clear the input or remove the widget, so the state is looked up again after each
		const bool bHandled = CanHandleAnyInput() && CanHandleInput(Input);
		AnyInputHeld(Input, bHandled, HeldTime);
		if (!IsInputPressed(Input))
		{
			continue;
		}

		InputHeld[Input](bHandled, HeldTime);
		FireHoldIfDue(Input);
	}

	Super::NativeTick(MyGeometry, InDeltaTime);
}

void UKzUserWidget::RemoveFromParent()
{
	RemoveFromStack(false);
}

void UKzUserWidget::RemoveFromStack(bool bPropagate)
{
	// UPanelWidget::AddChild also calls RemoveFromParent to detach a widget before adding it: that is not a removal
	const bool bOnScreen = GetParent() || IsInViewport();
	if (bOnScreen && !IsDesignTime() && !HasAnyFlags(RF_ClassDefaultObject | RF_BeginDestroyed))
	{
		// A switcher page closes by handing control back to the switcher, not by removing itself.
		// Propagating, or as a tab, it removes the screen hosting the switcher instead
		bool bOnActivePage = true;
		if (UKzWidgetSwitcher* Switcher = UKzWidgetSwitcher::FindOwningSwitcher(this, bOnActivePage))
		{
			UKzUserWidget* Screen = bPropagate || Switcher->Mode == EKzUISwitcherMode::Tabs ? Switcher->GetOwningScreen() : nullptr;
			if (Screen)
			{
				Screen->RemoveFromStack(bPropagate);
			}
			else if (bOnActivePage)
			{
				Switcher->GoBack();
			}
			return;
		}

		Deactivate();
		ReceiveOnRemoveFromParent();
		OnRemovedFromParent.Broadcast(this, bPropagate);
		SetInputEnabled(false);
		ReleaseModalLinks(bPropagate);
	}
	Super::RemoveFromParent();
}

UKzUserWidget* UKzUserWidget::CreateDynamicChild(TSubclassOf<UKzUserWidget> ContentClass, int32 ZOrder, bool bHideWhileOpen)
{
	UKzUserWidget* Content = CreateDynamicChildInstance(ContentClass);
	AddDynamicChild(Content, ZOrder, bHideWhileOpen);
	return Content;
}

UKzUserWidget* UKzUserWidget::CreateDynamicChildInstance(TSubclassOf<UKzUserWidget> ContentClass)
{
	UKzUserWidget* Content = ContentClass ? CreateWidget<UKzUserWidget>(this, ContentClass.Get()) : nullptr;
	if (Content)
	{
		Content->SetOwningLocalPlayer(GetOwningLocalPlayer());
	}
	return Content;
}

void UKzUserWidget::AddDynamicChild(UKzUserWidget* Content, int32 ZOrder, bool bHideWhileOpen)
{
	if (Content == nullptr)
	{
		return;
	}

	// The player's own part of a split screen, and above the owner's screen: at the same ZOrder the last one added draws on top,
	// and an owner that opens the child while it is constructing reaches the screen after it
	ZOrder = FMath::Max(ZOrder, GetViewportZOrder(this) + 1);
	if (Content->GetOwningLocalPlayer())
	{
		Content->AddToPlayerScreen(ZOrder);
	}
	else
	{
		Content->AddToViewport(ZOrder);
	}

	// A child that closed itself while constructing never becomes the modal
	if (!Content->IsInViewport())
	{
		return;
	}

	AttachChild(Content);

	// IsSet guards replacing one hiding child with another: the visibility to restore is
	// the one from before the first of them
	if (bHideWhileOpen && !VisibilityBeforeChild.IsSet())
	{
		VisibilityBeforeChild = GetVisibility();
		SetVisibility(ESlateVisibility::Collapsed);
	}

	OnAddChild(Content);
}

UKzPromptWidget* UKzUserWidget::ShowPrompt(FText Message, FText ConfirmMessage, FText CancelMessage, FKzUIPromptResultDelegate OnResult, bool bDefaultToCancel, float AutoCancelTime, TSubclassOf<UKzPromptWidget> ClassOverride)
{
	const TSubclassOf<UKzPromptWidget> PromptClass = UKzPromptWidget::GetPromptClass(ClassOverride);
	UKzPromptWidget* Prompt = PromptClass ? CreateWidget<UKzPromptWidget>(this, PromptClass) : nullptr;
	if (!Prompt)
	{
		return nullptr;
	}
	Prompt->SetOwningLocalPlayer(GetOwningLocalPlayer());
	Prompt->Setup(Message, ConfirmMessage, CancelMessage, OnResult, bDefaultToCancel, AutoCancelTime);
	AddDynamicChild(Prompt);
	return Prompt;
}

UKzUserWidget* UKzUserWidget::CreateSlottedDynamicChild(UPanelWidget* Panel, TSubclassOf<UKzUserWidget> ContentClass)
{
	if (!Panel)
	{
		return nullptr;
	}

	UKzUserWidget* Content = CreateDynamicChildInstance(ContentClass);
	AddSlottedDynamicChild(Panel, Content);
	return Content;
}

void UKzUserWidget::AddSlottedDynamicChild(UPanelWidget* Panel, UKzUserWidget* Content)
{
	if (Content == nullptr || Panel == nullptr)
	{
		return;
	}

	UPanelSlot* ReturnSlot = Panel->AddChild(Content);
	if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(ReturnSlot))
	{
		CanvasSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		CanvasSlot->SetOffsets(FMargin());
	}

	// A child that closed itself while constructing never becomes the modal
	if (Content->GetParent() != Panel)
	{
		return;
	}

	AttachChild(Content);
	OnAddChild(Content);
}

void UKzUserWidget::AttachChild(UKzUserWidget* Content)
{
	// The replaced child leaves without OnChildRemoved: the hidden visibility and the focus carry over to the new one
	UKzUserWidget* OldChild = ChildWidget;
	if (OldChild && OldChild != Content)
	{
		DetachChild();
		OldChild->RemoveFromStack(false);
	}

	ChildWidget = Content;
	Content->ModalOwner = this;

	// The stack picks the widget: a child without input of its own (a tab host) passes the focus to its active page
	if (UKzUIInputSubsystem* Subsystem = UKzUIInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		Subsystem->FocusTopWidget();
	}
	else
	{
		Content->SetFocus();
	}
}

void UKzUserWidget::ReleaseModalLinks(bool bPropagate)
{
	if (UKzUserWidget* Child = ChildWidget)
	{
		DetachChild();
		Child->RemoveFromStack(false);
	}

	if (UKzUserWidget* Owner = ModalOwner.Get())
	{
		ModalOwner.Reset();
		Owner->OnChildRemoved(this, bPropagate);
	}
}

void UKzUserWidget::OnAddChild(UKzUserWidget* Child)
{
	ReceiveOnAddChild(Child);
}

void UKzUserWidget::ClearChild()
{
	if (ChildWidget != nullptr)
	{
		ChildWidget->RemoveFromStack(false);
	}
}

void UKzUserWidget::DetachChild()
{
	if (ChildWidget != nullptr)
	{
		ChildWidget->ModalOwner.Reset();
		ChildWidget = nullptr;
		ClearInput();
	}
}

void UKzUserWidget::OnChildRemoved(UKzUserWidget* Child, bool bPropagate)
{
	DetachChild();

	if (VisibilityBeforeChild.IsSet())
	{
		SetVisibility(VisibilityBeforeChild.GetValue());
		VisibilityBeforeChild.Reset();
	}

	if (bPropagate)
	{
		RemoveFromStack(true);
	}
	else
	{
		SetFocus();
		ReceiveOnChildRemoved(Child);
	}
}

void UKzUserWidget::SetInputEnabled(const bool bNewEnabled)
{
	if (bInputEnabled != bNewEnabled)
	{
		bInputEnabled = bNewEnabled;

		if (bInputEnabled)
		{
			// A widget switched on later than its construct may now be the one that should hold the focus
			if (UKzUIInputSubsystem* Subsystem = UKzUIInputSubsystem::Get(GetOwningLocalPlayer()))
			{
				Subsystem->FocusTopWidget();
			}
		}
		else
		{
			ClearInput();
		}
	}
}

bool UKzUserWidget::IsInputEnabled() const
{
	// While the console is open its keys must bubble through to the game viewport untouched
	if (!bInputEnabled || ChildWidget != nullptr || UKzUIInputSubsystem::IsConsoleActive())
	{
		return false;
	}

	const UKzUIInputSubsystem* Subsystem = UKzUIInputSubsystem::Get(GetOwningLocalPlayer());
	return !Subsystem || !Subsystem->IsInputSuspended();
}

void UKzUserWidget::ClearInput()
{
	// Cleared before firing so the events see the input already gone, and moved out because a
	// Released handler may clear the input again
	TMap<EKzUIInputType, FKzUIInputPressedState> ClearedState = MoveTemp(InputPressedState);
	InputPressedState.Empty();
	ConsumedContinuousKeys.Empty();
	LastTapTime.Empty();

	// Losing the input cancels every in-flight press: notify so pending feedback can be undone
	for (const auto& Pair : ClearedState)
	{
		if (SupportsInput(Pair.Key))
		{
			FireInputReleased(Pair.Key, true);
		}
	}
}

bool UKzUserWidget::SupportsInput(const EKzUIInputType Input) const
{
	return InputMask & (1 << (uint8)Input);
}

void UKzUserWidget::SetInputSupport(const EKzUIInputType Input, const bool bIsSupported)
{
	if (bIsSupported)
	{
		InputMask |= (1 << (uint8)Input);
	}
	else
	{
		InputMask &= ~(1 << (uint8)Input);
	}
}

bool UKzUserWidget::IsInputPressed(const EKzUIInputType Input) const
{
	return InputPressedState.Contains(Input);
}

float UKzUserWidget::GetInputHeldTime(const EKzUIInputType Input) const
{
	return IsInputPressed(Input) ? InputPressedState[Input].GetHeldTime() : 0.0f;
}

float UKzUserWidget::GetInputHoldProgress(const EKzUIInputType Input) const
{
	const FKzUIInputPressedState* State = InputPressedState.Find(Input);
	if (!State)
	{
		return 0.0f;
	}

	const FKzUIInputTriggerConfig* Trigger = FindTriggerConfig(Input);
	if (Trigger && Trigger->Trigger == EKzUIInputTrigger::Hold && Trigger->HoldTime > 0.0f)
	{
		return FMath::Clamp(State->GetHeldTime() / Trigger->HoldTime, 0.0f, 1.0f);
	}
	return 1.0f;
}

const FKzUIInputTriggerConfig* UKzUserWidget::FindTriggerConfig(EKzUIInputType Input) const
{
	if (const FKzUIInputTriggerConfig* Override = TriggerOverrides.Find(Input))
	{
		return Override;
	}

	const FKzUIInputData* Data = UKzUIInputSettings::Get()->InputMap.Find(Input);
	return Data ? &Data->TriggerConfig : nullptr;
}

EKzUIInputDevice UKzUserWidget::GetGamepadDevice() const
{
	const UKzUIInputSubsystem* Subsystem = UKzUIInputSubsystem::Get(GetOwningLocalPlayer());
	return Subsystem ? Subsystem->GetGamepadDevice() : UKzUIInputSubsystem::GetPlatformGamepadDevice();
}

const FKzUIInputDefinition* UKzUserWidget::FindInputDefinition(EKzUIInputType Input) const
{
	if (const FKzUIInputDefinition* Override = InputMapOverrides.Find(Input))
	{
		return Override;
	}
	return UKzUIInputSettings::Get()->FindInputDefinition(Input, GetGamepadDevice());
}

EKzUIInputType UKzUserWidget::GetInputFromKey(const FKey& Key) const
{
	// The preprocessor tracks the pad before the key gets here, so a pad key resolves with its own family
	for (const auto& Pair : UKzUIInputSettings::Get()->InputMap)
	{
		if (IsInputMappedToKey(Pair.Key, Key))
		{
			return Pair.Key;
		}
	}
	return EKzUIInputType::None;
}

bool UKzUserWidget::IsInputMappedToKey(EKzUIInputType Input, const FKey& Key) const
{
	const FKzUIInputDefinition* Definition = FindInputDefinition(Input);
	return Definition && Definition->Contains(Key);
}

void UKzUserWidget::ResetInputMap(EKzUIInputType Input)
{
	InputMapOverrides.Remove(Input);
	TriggerOverrides.Remove(Input);
}

void UKzUserWidget::OverrideInputMap(const EKzUIInputType Input, TArray<FKey> Keys)
{
	InputMapOverrides.Add(Input, FKzUIInputDefinition(Keys));
	InputPressedState.Remove(Input);
}

void UKzUserWidget::OverrideInputTrigger(const EKzUIInputType Input, const FKzUIInputTriggerConfig& Config)
{
	TriggerOverrides.Add(Input, Config);
	InputPressedState.Remove(Input);
}

EKzUIInputResult UKzUserWidget::ProcessInputPressed(const EKzUIInputType Input, const FKey& Key, bool bRepeat)
{
	// Continuous inputs repeat on every key event and keep plain Press semantics
	if (ContinuousInputMask & (1 << (uint8)Input))
	{
		const EKzUIInputResult Result = SupportsInput(Input) ? FireInputTriggered(Input) : EKzUIInputResult::Ignored;

		// Only the first key down decides who owns the key: repeats may belong to a press the game already has
		if (!bRepeat && Result == EKzUIInputResult::Handled)
		{
			ConsumedContinuousKeys.Add(Key);
		}
		else if (!bRepeat)
		{
			ConsumedContinuousKeys.Remove(Key);
		}
		return Result;
	}

	// A repeat can never start a press: its original key down went to a previous focus owner
	if (bRepeat && !IsInputPressed(Input))
	{
		return EKzUIInputResult::Ignored;
	}

	// Track the pressed state of every discrete input, supported or not: chords query other inputs
	const bool bWasPressed = IsInputPressed(Input);
	FKzUIInputPressedState& State = InputPressedState.FindOrAdd(Input);
	State.Keys.AddUnique(Key);

	// Repeats and extra keys of a held input go wherever its first press went
	if (bWasPressed)
	{
		const EKzUIInputResult Result = State.bConsumed ? EKzUIInputResult::Handled : EKzUIInputResult::Ignored;

		// Repeats also check the hold, for widgets that do not tick
		if (SupportsInput(Input))
		{
			FireHoldIfDue(Input);
		}
		return Result;
	}
	State.StartTime = FSlateApplication::Get().GetCurrentTime();
	if (!SupportsInput(Input))
	{
		return EKzUIInputResult::Ignored;
	}

	const FKzUIInputTriggerConfig* Trigger = FindTriggerConfig(Input);
	switch (Trigger ? Trigger->Trigger : EKzUIInputTrigger::Press)
	{
		case EKzUIInputTrigger::DoubleTap:
		{
			const double* LastTap = LastTapTime.Find(Input);
			if (LastTap && State.StartTime - *LastTap <= Trigger->TapInterval)
			{
				LastTapTime.Remove(Input);
				State.bTriggerFired = true;
				return FirePressTriggered(Input);
			}
			// The first tap is not consumed: the key keeps working for the game
			LastTapTime.Add(Input, State.StartTime);
			return EKzUIInputResult::Unhandled;
		}
		case EKzUIInputTrigger::Chord:
		{
			for (EKzUIInputType Required : Trigger->RequiredInputs)
			{
				// Modifiers must already be held; an incomplete chord bubbles to the game
				if (!IsInputPressed(Required))
				{
					return EKzUIInputResult::Unhandled;
				}
			}
			State.bTriggerFired = true;
			return FirePressTriggered(Input);
		}
		case EKzUIInputTrigger::Hold:
		{
			// Not consumed: NativeTick fires once the input has been held HoldTime seconds
			return EKzUIInputResult::Unhandled;
		}
		default:
		{
			State.bTriggerFired = true;
			return FirePressTriggered(Input);
		}
	}
}

float FKzUIInputPressedState::GetHeldTime() const
{
	return static_cast<float>(FSlateApplication::Get().GetCurrentTime() - StartTime);
}

void UKzUserWidget::FireHoldIfDue(const EKzUIInputType Input)
{
	FKzUIInputPressedState* State = InputPressedState.Find(Input);
	const FKzUIInputTriggerConfig* Trigger = FindTriggerConfig(Input);
	if (State && Trigger && Trigger->Trigger == EKzUIInputTrigger::Hold && !State->bTriggerFired && State->GetHeldTime() >= Trigger->HoldTime)
	{
		State->bTriggerFired = true;
		FireInputTriggered(Input);
	}
}

EKzUIInputResult UKzUserWidget::FirePressTriggered(const EKzUIInputType Input)
{
	const EKzUIInputResult Result = FireInputTriggered(Input);

	// Looked up again: the Triggered events may have cleared the input
	if (FKzUIInputPressedState* State = InputPressedState.Find(Input))
	{
		State->bConsumed = Result == EKzUIInputResult::Handled;
	}
	return Result;
}

EKzUIInputResult UKzUserWidget::ProcessInputReleased(const EKzUIInputType Input, const FKey& Key)
{
	if (ContinuousInputMask & (1 << (uint8)Input))
	{
		const bool bWasConsumed = ConsumedContinuousKeys.Remove(Key) > 0;
		if (!SupportsInput(Input))
		{
			return EKzUIInputResult::Ignored;
		}

		// A key held since before the widget took the input must still come up in the game
		FireInputReleased(Input, false);
		return bWasConsumed ? EKzUIInputResult::Handled : EKzUIInputResult::Unhandled;
	}

	if (!IsInputPressed(Input))
	{
		return EKzUIInputResult::Ignored;
	}

	FKzUIInputPressedState& State = InputPressedState[Input];
	State.Keys.Remove(Key);
	const bool bConsumed = State.bConsumed;
	if (State.Keys.Num() > 0)
	{
		return bConsumed ? EKzUIInputResult::Handled : EKzUIInputResult::Ignored;
	}

	InputPressedState.Remove(Input);
	if (!SupportsInput(Input))
	{
		return EKzUIInputResult::Ignored;
	}

	// Released always fires so a cancelled pending trigger can undo its feedback, but the key up goes
	// wherever its key down went: the game sees both halves of a press or neither
	FireInputReleased(Input, false);
	return bConsumed ? EKzUIInputResult::Handled : EKzUIInputResult::Unhandled;
}

EKzUIInputResult UKzUserWidget::FireInputTriggered(const EKzUIInputType Input)
{
	const bool bHandled = CanHandleAnyInput() && CanHandleInput(Input);

	if (!bPlaySoundOnlyHandled || bHandled)
	{
		PlayInputSound(Input);
	}

	AnyInputTriggered(Input, bHandled);

	// Any Input Triggered may have removed the widget or opened a child over it
	if (IsInputEnabled())
	{
		InputTriggered[Input](bHandled);
	}
	return bHandled ? EKzUIInputResult::Handled : EKzUIInputResult::Unhandled;
}

EKzUIInputResult UKzUserWidget::FireInputReleased(const EKzUIInputType Input, bool bCancelled)
{
	const bool bHandled = CanHandleAnyInput() && CanHandleInput(Input);

	AnyInputReleased(Input, bHandled, bCancelled);
	InputReleased[Input](bHandled, bCancelled);
	return bHandled ? EKzUIInputResult::Handled : EKzUIInputResult::Unhandled;
}

UKzUISoundTheme* UKzUserWidget::GetSoundTheme() const
{
	const UKzUIInputSubsystem* Subsystem = UKzUIInputSubsystem::Get(GetOwningLocalPlayer());
	return Subsystem ? Subsystem->GetSoundTheme() : nullptr;
}

void UKzUserWidget::PlayInputSound(EKzUIInputType Input)
{
	USoundBase* Sound = InputSoundOverrides.FindRef(Input);
	if (!Sound)
	{
		if (const UKzUISoundTheme* Theme = GetSoundTheme())
		{
			Sound = Theme->InputSounds.FindRef(Input);
		}
	}
	if (Sound)
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}

bool UKzUserWidget::CanHandleInput(EKzUIInputType Input)
{
	return CanHandleInputFunc[Input]();
}