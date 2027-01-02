#include "Messages/ModularMessageFeed.h"

#include "Algo/AnyOf.h"
#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Messages/ModularMessageEntryWidget.h"
#include "Messages/ModularMessageKeyBar.h"
#include "Messages/ModularMessageSubsystem.h"
#include "ModularUI.h"
#include "ModularUICompile.h"
#include "Widgets/ModularWipeBox.h"

#define LOCTEXT_NAMESPACE "ModularMessageFeed"

namespace
{
	/** What the log calls a message: its title, or else its text, or else its key. */
	FString DescribeForLog(const FModularMessage& Message)
	{
		if (!Message.Title.IsEmpty())
		{
			return Message.Title.ToString();
		}
		return !Message.Body.IsEmpty() ? Message.Body.ToString() : Message.Key.ToString();
	}

	bool HasKeyOf(const FModularMessage& Message, const FModularMessage& Other)
	{
		return !Message.Key.IsNone() && Message.Key == Other.Key && Message.Channel == Other.Channel;
	}

	/** How far through a move of Time seconds it is, easing out: 1 once Time is up, and at once for a Time of 0. */
	float EaseMove(float Elapsed, float Time)
	{
		return Time > 0.0f ? FMath::InterpEaseOut(0.0f, 1.0f, FMath::Clamp(Elapsed / Time, 0.0f, 1.0f), 2.0f) : 1.0f;
	}

	/** How far the place is drawn from where it's laid out now, on screen along the panel. */
	float GetShift(const FModularMessagePlace& Place, float MoveTime)
	{
		return Place.ShiftFrom * (1.0f - EaseMove(Place.ShiftTime, MoveTime));
	}
}

UModularMessageFeed::UModularMessageFeed(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
	, EntryPool(*this)
{
	ShowTransition.Duration = 0.15f;
	ShowTransition.SlideDistance = 12.0f;
	ShowTransition.SlideFrom = EModularUISlide::FromBelow;
	HideTransition.Duration = 0.25f;
	HideTransition.bSlide = false;
}

bool UModularMessageFeed::UsesEntries() const
{
	return EntryClass && EntryPanel;
}

bool UModularMessageFeed::ShowsChannel(const FGameplayTag& Channel) const
{
	return Channels.IsEmpty() || Channel.MatchesAny(Channels);
}

void UModularMessageFeed::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	SingleDisplay.TitleText = TitleText;
	SingleDisplay.MessageText = MessageText;
	SingleDisplay.SetIconImage(IconImage);
	SingleDisplay.CountText = CountText;
	SingleDisplay.KeyBar = KeyBar;
	SingleDisplay.CountFormat = CountFormat;
	SingleDisplay.bHideCountOfOne = bHideCountOfOne;
	SingleDisplay.bKeepIconShape = bKeepIconShape;

	if (EntryClass && !EntryPanel)
	{
		UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s has an Entry Class but no Entry Panel to put entries in, so it shows one message at a time itself."), *GetPathNameSafe(this));
	}
	else if (UsesEntries() && (bNewestFirst || EntryMoveTime > 0.0f) && !MovesEntries())
	{
		UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s has Newest First or an Entry Move Time, but its Entry Panel isn't a Vertical Box or Horizontal Box, so its entries show in the order the panel puts them, and move at once."), *GetPathNameSafe(this));
	}

	// Without entries, the feed's own message shows only while there's one.
	if (!UsesEntries())
	{
		UWidget* Single = GetSingleMessageWidget();
		SingleMotion.Init(*this, *Single, ShowAnimation, HideAnimation, TitleWipe, KeyBar);
		Single->SetVisibility(ESlateVisibility::Collapsed);
	}
}

#if WITH_EDITOR
void UModularMessageFeed::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own: one made from another feed's Blueprint shows that one's, checked as it compiled.
	if (!BlueprintWidgetTree.RootWidget)
	{
		return;
	}

	const UWidget* Panel = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularMessageFeed, EntryPanel));
	if (EntryClass && !Panel)
	{
		CompileLog.Warning(LOCTEXT("EntryClassWithoutPanel", "Entry Class is set, and the designer has no panel named EntryPanel to put entries in, so the feed shows one message at a time in its own widgets instead. Name the panel that holds the entries EntryPanel, such as a Vertical Box, or clear Entry Class."));
	}

	// Moving entries needs entries, in a panel that lays them out one after another.
	const bool bMovesEntries = bNewestFirst || EntryMoveTime > 0.0f;
	if (bMovesEntries && !EntryClass)
	{
		CompileLog.Warning(LOCTEXT("MovesWithoutEntries", "Newest First or Entry Move Time is set, and Entry Class isn't, so the feed shows one message at a time and has no entries to move. Give it an Entry Class, or untick Newest First and set Entry Move Time to 0."));
	}
	else if (bMovesEntries && Panel && !Panel->IsA<UVerticalBox>() && !Panel->IsA<UHorizontalBox>())
	{
		CompileLog.Warning(LOCTEXT("MovesWithoutBox", "Newest First or Entry Move Time is set, and EntryPanel isn't a Vertical Box or Horizontal Box, so the entries show in the order EntryPanel puts them, and move at once. Make EntryPanel a Vertical Box or Horizontal Box, or untick Newest First and set Entry Move Time to 0."));
	}

	// The feed's own message widgets show only without entries; each entry has its own. The settings for them hide with an Entry Class.
	if (EntryClass)
	{
		return;
	}
	const FName OwnParts[] =
	{
		GET_MEMBER_NAME_CHECKED(UModularMessageFeed, TitleText), GET_MEMBER_NAME_CHECKED(UModularMessageFeed, MessageText),
		GET_MEMBER_NAME_CHECKED(UModularMessageFeed, IconImage), GET_MEMBER_NAME_CHECKED(UModularMessageFeed, CountText),
		GET_MEMBER_NAME_CHECKED(UModularMessageFeed, KeyBar)
	};
	const bool bHasOwnPart = Algo::AnyOf(OwnParts, [&BlueprintWidgetTree](const FName Part) { return BlueprintWidgetTree.FindWidget(Part) != nullptr; });
	if (!bHasOwnPart && !GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UModularMessageFeed, OnMessageShown)))
	{
		ModularUI::ReportMissing(*this, StaticClass(), LOCTEXT("ShowsNothing", "Entry Class is empty, and the designer has none of the widgets the feed shows a message in itself, such as a Text Block named TitleText or MessageText, so messages come and nothing of them shows. Set an Entry Class and name a panel EntryPanel, or add a Text Block named MessageText."), CompileLog);
	}
	const UImage* Icon = Cast<UImage>(BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularMessageFeed, IconImage)));
	if (bKeepIconShape && !Icon)
	{
		CompileLog.Warning(LOCTEXT("KeepIconShapeWithoutIcon", "Keep Icon Shape is on, and the designer has no Image named IconImage, so no icon shows to keep its shape. Name the icon's Image IconImage, or untick Keep Icon Shape."));
	}
	else if (bKeepIconShape && (Icon->GetBrush().ImageSize.X <= 0.0f || Icon->GetBrush().ImageSize.Y <= 0.0f))
	{
		CompileLog.Warning(LOCTEXT("KeepIconShapeWithoutSize", "Keep Icon Shape is on, and IconImage's Image Size is 0, so icons have no room to fit inside. Give IconImage's Brush the Image Size icons fit inside, such as 60 by 30."));
	}
	if (bHideCountOfOne && !BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularMessageFeed, CountText)))
	{
		CompileLog.Warning(LOCTEXT("HideCountOfOneWithoutCount", "Hide Count Of One is on, and the designer has no Text Block named CountText, so no count shows at all. Name the count's Text Block CountText, or untick Hide Count Of One."));
	}
}
#endif

UWidget* UModularMessageFeed::GetSingleMessageWidget()
{
	return MessagePanel ? MessagePanel.Get() : this;
}

void UModularMessageFeed::NativeConstruct()
{
	Super::NativeConstruct();

	if (UModularMessageSubsystem* Messages = UModularMessageSubsystem::Get(GetOwningLocalPlayer()))
	{
		Messages->RegisterFeed(*this);
	}
}

void UModularMessageFeed::NativeDestruct()
{
	if (UModularMessageSubsystem* Messages = UModularMessageSubsystem::Get(GetOwningLocalPlayer()))
	{
		Messages->UnregisterFeed(*this);
	}
	Reset();

	// Those that stay until hidden are sent again as the feed registers again.
	Displaced.Reset();

	Super::NativeDestruct();
}

void UModularMessageFeed::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Only runs in frames that draw the feed, so what waits on this ticker stands still in the others.
	if (bWaitWhileHidden)
	{
		DrawnTicker.Tick(InDeltaTime);
	}
}

FTSTicker& UModularMessageFeed::GetTicker()
{
	return bWaitWhileHidden ? DrawnTicker : FTSTicker::GetCoreTicker();
}

void UModularMessageFeed::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);

	EntryPool.ResetPool();
}

void UModularMessageFeed::Reset()
{
	for (FShownMessage& Message : Shown)
	{
		FTSTicker::RemoveTicker(Message.Expiry);
		FTSTicker::RemoveTicker(Message.Telling);
		if (UModularMessageEntryWidget* Entry = Message.Entry.Get())
		{
			Entry->RemoveFromParent();
			EntryPool.Release(Entry);
		}
	}
	Shown.Reset();
	Waiting.Reset();
	ClearPlaces();
	SingleMotion.Stop();
	SingleDisplay.CancelLoad();
	if (!UsesEntries())
	{
		GetSingleMessageWidget()->SetVisibility(ESlateVisibility::Collapsed);
	}
}

float UModularMessageFeed::GetDuration(const FModularMessage& Message) const
{
	const float Duration = Message.Duration < 0.0f ? DefaultDuration : Message.Duration;
	const UModularMessageSubsystem* Messages = UModularMessageSubsystem::Get(GetOwningLocalPlayer());
	return Messages ? Duration * Messages->GetMessageTime() : Duration;
}

bool UModularMessageFeed::IsLasting(const FModularMessage& Message) const
{
	return !Message.Key.IsNone() && GetDuration(Message) <= 0.0f;
}

bool UModularMessageFeed::HasMessage(const FGameplayTag& Channel, FName Key) const
{
	const auto Matches = [&Channel, Key](const FModularMessage& Message) { return Message.Key == Key && Message.Channel == Channel; };
	return Shown.ContainsByPredicate([&Matches](const FShownMessage& Message) { return Matches(Message.Message); })
		|| Waiting.ContainsByPredicate(Matches)
		|| Displaced.ContainsByPredicate(Matches);
}

void UModularMessageFeed::ReceiveMessage(const FModularMessage& Message)
{
	// One with the key of one waiting to come back changes it there, so it comes back as it is now, once what took its place has gone. One
	// that no longer stays until hidden is a new message.
	if (FModularMessage* Kept = Displaced.FindByPredicate([&Message](const FModularMessage& Other) { return HasKeyOf(Message, Other); }))
	{
		if (IsLasting(Message))
		{
			*Kept = Message;
			return;
		}
		Displaced.RemoveAll([&Message](const FModularMessage& Other) { return HasKeyOf(Message, Other); });
	}

	// The same message again, or a new one with the key of one showing, changes the one showing.
	if (FShownMessage* Repeat = FindRepeat(Message))
	{
		if (bMergeRepeats || !Message.Key.IsNone())
		{
			Merge(*Repeat, Message);
			return;
		}
	}

	// Queued, it waits until the one showing has gone.
	if (Mode == EModularMessageFeedMode::Queue && !Shown.IsEmpty())
	{
		Wait(Message);
		return;
	}

	// One at a time, the newest at once: the one showing goes, and comes back once this one has gone if it stays until hidden. Without
	// entries, there's one place to show it, so the one there, showing or going, makes way at once.
	if (!UsesEntries())
	{
		for (const FShownMessage& Other : Shown)
		{
			if (!Other.bHiding)
			{
				UE_LOG(LogModularUI, Verbose, TEXT("[Modular UI] %s: \"%s\" goes: a newer message took its place."), *GetName(), *DescribeForLog(Other.Message));
				Displace(Other);
			}
		}
		if (!Shown.IsEmpty())
		{
			Reset();
		}
	}
	else if (Mode == EModularMessageFeedMode::Replace)
	{
		TArray<int32> Showing;
		for (const FShownMessage& Other : Shown)
		{
			Displace(Other);
			Showing.Add(Other.Id);
		}
		for (const int32 Id : Showing)
		{
			Hide(Id, TEXT("a newer message took its place"));
		}
	}

	Show(Message);

	// Too many at once: the oldest of the lowest priority goes early, and comes back once there's room if it stays until hidden.
	while (Mode == EModularMessageFeedMode::Stack && UsesEntries() && CountShowing() > FMath::Max(1, MaxShown))
	{
		const FShownMessage* Oldest = nullptr;
		for (const FShownMessage& Other : Shown)
		{
			if (!Other.bHiding && (!Oldest || Other.Message.Priority < Oldest->Message.Priority))
			{
				Oldest = &Other;
			}
		}
		if (!Oldest)
		{
			break;
		}
		Displace(*Oldest);
		Hide(Oldest->Id, TEXT("more than Max Shown were showing"));
	}
}

void UModularMessageFeed::ReceiveHide(const FGameplayTag& Channel, FName Key)
{
	const auto Matches = [&Channel, Key](const FModularMessage& Message) { return Message.Key == Key && Message.Channel == Channel; };
	Waiting.RemoveAll(Matches);
	Displaced.RemoveAll(Matches);

	TArray<int32> Matching;
	for (const FShownMessage& Message : Shown)
	{
		if (Matches(Message.Message))
		{
			Matching.Add(Message.Id);
		}
	}
	for (const int32 Id : Matching)
	{
		Hide(Id, TEXT("Hide Message was called for its key"));
	}
}

void UModularMessageFeed::ReceiveClear(const FGameplayTag& Channel)
{
	const auto Matches = [&Channel](const FModularMessage& Message) { return Message.Channel.MatchesTag(Channel); };
	Waiting.RemoveAll(Matches);
	Displaced.RemoveAll(Matches);

	TArray<int32> Matching;
	for (const FShownMessage& Message : Shown)
	{
		if (Matches(Message.Message))
		{
			Matching.Add(Message.Id);
		}
	}
	for (const int32 Id : Matching)
	{
		Hide(Id, TEXT("its channel was cleared"));
	}
}

void UModularMessageFeed::ClearMessages()
{
	Waiting.Reset();
	Displaced.Reset();
	TArray<int32> All;
	for (const FShownMessage& Message : Shown)
	{
		All.Add(Message.Id);
	}
	for (const int32 Id : All)
	{
		Hide(Id, TEXT("the feed was cleared"));
	}
}

UModularMessageFeed::FShownMessage* UModularMessageFeed::FindShown(int32 Id)
{
	return Shown.FindByPredicate([Id](const FShownMessage& Message) { return Message.Id == Id; });
}

UModularMessageFeed::FShownMessage* UModularMessageFeed::FindRepeat(const FModularMessage& Message)
{
	return Shown.FindByPredicate([&Message](const FShownMessage& Other) { return !Other.bHiding && Message.IsRepeatOf(Other.Message); });
}

int32 UModularMessageFeed::CountShowing() const
{
	int32 Count = 0;
	for (const FShownMessage& Message : Shown)
	{
		Count += Message.bHiding ? 0 : 1;
	}
	return Count;
}

void UModularMessageFeed::Show(const FModularMessage& Message)
{
	const int32 Id = ++NextId;
	if (UsesEntries())
	{
		UModularMessageEntryWidget* Entry = EntryPool.GetOrCreateInstance<UModularMessageEntryWidget>(EntryClass);
		if (!Entry)
		{
			return;
		}
		if (MovesEntries())
		{
			AddPlace(*Entry);
		}
		else
		{
			EntryPanel->AddChild(Entry);
		}
		Entry->SetVisibility(ESlateVisibility::HitTestInvisible);
		Entry->SetMessage(Message, /*bMerged*/ false);
		Entry->PlayShow(GetTicker());
		if (MovesEntries())
		{
			MakeRoom(*Entry);
		}

		FShownMessage& New = Shown.AddDefaulted_GetRef();
		New.Id = Id;
		New.Message = Message;
		New.Entry = Entry;
	}
	else
	{
		SingleDisplay.Show(Message);
		GetSingleMessageWidget()->SetVisibility(ESlateVisibility::HitTestInvisible);
		SingleMotion.PlayShow(ShowTransition, GetTicker());

		FShownMessage& New = Shown.AddDefaulted_GetRef();
		New.Id = Id;
		New.Message = Message;
	}

	const float Duration = GetDuration(Message);
	UE_LOG(LogModularUI, Verbose, TEXT("[Modular UI] %s shows \"%s\" %s."), *GetName(), *DescribeForLog(Message),
		Duration > 0.0f ? *FString::Printf(TEXT("for %.2f s"), Duration) : TEXT("until it's hidden or replaced"));

	StartExpiry(Shown.Last());
	TellShown(Shown.Last());
}

void UModularMessageFeed::Merge(FShownMessage& Into, const FModularMessage& Repeat)
{
	// Counts add up for repeats; a keyed message otherwise takes the place of the one showing.
	FModularMessage Merged = Repeat;
	if (bMergeRepeats && Into.Message.Count > 0 && Repeat.Count > 0)
	{
		Merged.Count = Into.Message.Count + Repeat.Count;
	}
	Into.Message = Merged;

	if (UModularMessageEntryWidget* Entry = Into.Entry.Get())
	{
		Entry->SetMessage(Merged, /*bMerged*/ true);

		// Its new size at once, such as for a longer count, so those seen beside it move with it this frame rather than the next.
		UWidget* Box = MovesEntries() ? Entry->GetParent() : nullptr;
		if (Box)
		{
			Box->ForceLayoutPrepass();
			ArrangePlaces(0.0f);
		}
	}
	else if (!UsesEntries())
	{
		SingleDisplay.Show(Merged);
	}
	StartExpiry(Into);
	TellShown(Into);
}

void UModularMessageFeed::TellShown(FShownMessage& Message)
{
	const int32 Id = Message.Id;
	if (!bWaitWhileHidden)
	{
		CallOnMessageShown(Id);
		return;
	}

	// One that came in off the screen, and then again, is only told of once, as it is by then.
	FTSTicker::RemoveTicker(Message.Telling);
	Message.Telling = DrawnTicker.AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, Id](float)
	{
		CallOnMessageShown(Id);
		return false;
	}));
}

void UModularMessageFeed::CallOnMessageShown(int32 Id)
{
	FShownMessage* Message = FindShown(Id);
	if (!Message)
	{
		return;
	}
	Message->Telling = FTSTicker::FDelegateHandle();

	// Copied, as what's called can send or hide a message.
	const FModularMessage Told = Message->Message;
	const bool bMerged = Message->bTold;
	Message->bTold = true;
	OnMessageShown(Told, bMerged);
}

void UModularMessageFeed::StartExpiry(FShownMessage& Message)
{
	FTSTicker::RemoveTicker(Message.Expiry);
	Message.Expiry = FTSTicker::FDelegateHandle();

	const float Duration = GetDuration(Message.Message);
	if (Duration <= 0.0f)
	{
		return;
	}

	// In real time, so it goes while the game is paused too.
	const int32 Id = Message.Id;
	Message.Expiry = GetTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, Id](float)
	{
		if (FShownMessage* Expired = FindShown(Id))
		{
			Expired->Expiry = FTSTicker::FDelegateHandle();
		}
		Hide(Id, TEXT("its time was up"));
		return false;
	}), Duration);
}

void UModularMessageFeed::Displace(const FShownMessage& Message)
{
	// Only one that stays until hidden by its key comes back: one that times out has had its time, and one without a key could never go.
	if (Message.bHiding || !IsLasting(Message.Message))
	{
		return;
	}
	const FModularMessage& Kept = Message.Message;
	Displaced.RemoveAll([&Kept](const FModularMessage& Other) { return HasKeyOf(Kept, Other); });
	Displaced.Add(Kept);
}

void UModularMessageFeed::Hide(int32 Id, const TCHAR* Why)
{
	FShownMessage* Message = FindShown(Id);
	if (!Message || Message->bHiding)
	{
		return;
	}

	Message->bHiding = true;
	FTSTicker::RemoveTicker(Message->Expiry);
	Message->Expiry = FTSTicker::FDelegateHandle();
	FTSTicker::RemoveTicker(Message->Telling);
	Message->Telling = FTSTicker::FDelegateHandle();
	const FModularMessage Hidden = Message->Message;
	const bool bTold = Message->bTold;
	UModularMessageEntryWidget* Entry = Message->Entry.Get();
	UE_LOG(LogModularUI, Verbose, TEXT("[Modular UI] %s: \"%s\" goes: %s."), *GetName(), *DescribeForLog(Hidden), Why);

	const TWeakObjectPtr<ThisClass> WeakThis = this;
	TFunction<void()> OnHidden = [WeakThis, Id]()
	{
		if (ThisClass* Feed = WeakThis.Get())
		{
			Feed->RemoveShown(Id);
			Feed->ShowNextWaiting();
		}
	};

	if (Entry)
	{
		Entry->PlayHide(MoveTemp(OnHidden));
	}
	else if (!UsesEntries())
	{
		SingleMotion.PlayHide(bHideReversesShow, HideTransition, MoveTemp(OnHidden));
	}
	else
	{
		OnHidden();
	}
	if (bTold)
	{
		OnMessageHidden(Hidden);
	}
}

void UModularMessageFeed::RemoveShown(int32 Id)
{
	const int32 Index = Shown.IndexOfByPredicate([Id](const FShownMessage& Message) { return Message.Id == Id; });
	if (Index == INDEX_NONE)
	{
		return;
	}

	FTSTicker::RemoveTicker(Shown[Index].Expiry);
	if (UModularMessageEntryWidget* Entry = Shown[Index].Entry.Get())
	{
		if (MovesEntries())
		{
			ClosePlace(*Entry);
		}
		else
		{
			Entry->RemoveFromParent();
		}
		EntryPool.Release(Entry);
	}
	Shown.RemoveAt(Index);

	if (!UsesEntries() && Shown.IsEmpty())
	{
		GetSingleMessageWidget()->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UModularMessageFeed::Wait(const FModularMessage& Message)
{
	// A keyed one takes the place of one waiting with its key. Higher priorities wait ahead of lower ones, in the order they came.
	if (!Message.Key.IsNone())
	{
		Waiting.RemoveAll([&Message](const FModularMessage& Other) { return Other.Key == Message.Key && Other.Channel == Message.Channel; });
	}
	const int32 Before = Waiting.IndexOfByPredicate([&Message](const FModularMessage& Other) { return Other.Priority < Message.Priority; });
	Waiting.Insert(Message, Before == INDEX_NONE ? Waiting.Num() : Before);

	while (Waiting.Num() > FMath::Max(0, MaxWaiting))
	{
		Waiting.Pop();
	}
}

void UModularMessageFeed::ShowNextWaiting()
{
	if (!Waiting.IsEmpty())
	{
		if (Shown.IsEmpty())
		{
			const FModularMessage Next = Waiting[0];
			Waiting.RemoveAt(0);
			Show(Next);
		}
		return;
	}

	// Then one a newer message took the place of, the newest first, once nothing shows, or in a stack, once there's room.
	const bool bRoom = Mode == EModularMessageFeedMode::Stack && UsesEntries() ? CountShowing() < FMath::Max(1, MaxShown) : Shown.IsEmpty();
	if (bRoom && !Displaced.IsEmpty())
	{
		const FModularMessage Back = Displaced.Pop();
		UE_LOG(LogModularUI, Verbose, TEXT("[Modular UI] %s: \"%s\" comes back, as what took its place has gone."), *GetName(), *DescribeForLog(Back));
		Show(Back);
	}
}

// Entries the feed moves itself
//
// Each entry is in a Size Box of its own at the end of Entry Panel, which lays them out the oldest first: a panel only puts a new child first
// once it's built again, which would end the entries' motion. So Newest First moves each to where it's seen with a render translation, and
// a new entry makes room for itself as seen, those after it moving along as it does, while the panel lays it out at its full size at once,
// so its content is never squashed. An entry gone leaves its empty box to close up, shrinking, and those after it follow. As the panel grows,
// it can move on screen, such as one placed at the bottom of the screen, which moves up: as an entry comes in, the others are kept where they
// were seen, and move to their new places from there.
bool UModularMessageFeed::MovesEntries() const
{
	return UsesEntries() && (bNewestFirst || EntryMoveTime > 0.0f) && (EntryPanel->IsA<UVerticalBox>() || EntryPanel->IsA<UHorizontalBox>());
}

bool UModularMessageFeed::IsEntryPanelVertical() const
{
	return EntryPanel && EntryPanel->IsA<UVerticalBox>();
}

float UModularMessageFeed::GetAlongPanel(const FVector2D& Size) const
{
	return static_cast<float>(IsEntryPanelVertical() ? Size.Y : Size.X);
}

void UModularMessageFeed::AddPlace(UModularMessageEntryWidget& Entry)
{
	// Where things were drawn before the panel changes, to learn from how it moves.
	WatchEntryPanel();

	USizeBox* Box = !FreeBoxes.IsEmpty() ? FreeBoxes.Pop().Get() : nullptr;
	if (!Box && WidgetTree)
	{
		Box = WidgetTree->ConstructWidget<USizeBox>();
	}
	if (!Box)
	{
		EntryPanel->AddChild(&Entry);
		return;
	}
	Box->ClearWidthOverride();
	Box->ClearHeightOverride();
	Box->SetRenderTranslation(FVector2D::ZeroVector);
	Box->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Box->AddChild(&Entry);
	EntryPanel->AddChild(Box);

	FModularMessagePlace& Place = Places.AddDefaulted_GetRef();
	Place.Box = Box;
	StartArranging();
}

void UModularMessageFeed::MakeRoom(UModularMessageEntryWidget& Entry)
{
	// Its size now it shows what it says, rather than once the panel is next drawn.
	UWidget* NewBox = Entry.GetParent();
	if (!NewBox || !Places.ContainsByPredicate([NewBox](const FModularMessagePlace& Place) { return Place.Box.Get() == NewBox; }))
	{
		return;
	}
	NewBox->ForceLayoutPrepass();
	const float NewSize = GetAlongPanel(NewBox->GetDesiredSize());

	// The panel grows to hold it, and those already in it move on screen with the side it grows from, so they're drawn where they were.
	for (FModularMessagePlace& Place : Places)
	{
		if (Place.Box.Get() != NewBox)
		{
			Place.ShiftFrom = GetShift(Place, EntryMoveTime) - StartShift * NewSize;
			Place.ShiftTime = 0.0f;
		}
	}
	ArrangePlaces(0.0f);
}

void UModularMessageFeed::ClosePlace(UModularMessageEntryWidget& Entry)
{
	UPanelWidget* Box = Entry.GetParent();
	const int32 Index = Box ? Places.IndexOfByPredicate([Box](const FModularMessagePlace& Place) { return Place.Box.Get() == Box; }) : INDEX_NONE;

	// The room it took, before its entry goes from it, to close up from.
	const float Size = Box ? GetAlongPanel(Box->GetDesiredSize()) : 0.0f;
	Entry.RemoveFromParent();
	if (Index == INDEX_NONE)
	{
		return;
	}

	if (EntryMoveTime <= 0.0f)
	{
		RemovePlace(Index);
	}
	else
	{
		FModularMessagePlace& Place = Places[Index];
		Place.ClosingTime = 0.0f;
		Place.ClosingFrom = Size;
	}
	ArrangePlaces(0.0f);
}

void UModularMessageFeed::ArrangePlaces(float DeltaTime)
{
	if (!EntryPanel)
	{
		return;
	}
	WatchEntryPanel();

	for (int32 Index = Places.Num() - 1; Index >= 0; --Index)
	{
		FModularMessagePlace& Place = Places[Index];
		Place.Age += DeltaTime;
		Place.ShiftTime += DeltaTime;
		if (Place.ClosingTime >= 0.0f)
		{
			Place.ClosingTime += DeltaTime;
			if (Place.ClosingTime >= EntryMoveTime)
			{
				RemovePlace(Index);
			}
		}
	}

	// A closing box shrinks in the layout; a new one is laid out at its full size at once, but makes room for itself as seen.
	const bool bVertical = IsEntryPanelVertical();
	TArray<ModularUI::FMessageListPlace, TInlineAllocator<8>> List;
	List.SetNum(Places.Num());
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		const FModularMessagePlace& Place = Places[Index];
		ModularUI::FMessageListPlace& Item = List[Index];
		if (Place.ClosingTime >= 0.0f)
		{
			Item.LayoutSize = Place.ClosingFrom * (1.0f - EaseMove(Place.ClosingTime, EntryMoveTime));
			Item.ShownSize = Item.LayoutSize;
			if (bVertical)
			{
				Place.Box->SetHeightOverride(Item.LayoutSize);
			}
			else
			{
				Place.Box->SetWidthOverride(Item.LayoutSize);
			}
		}
		else
		{
			Item.LayoutSize = GetAlongPanel(Place.Box->GetDesiredSize());
			Item.ShownSize = Item.LayoutSize * EaseMove(Place.Age, EntryMoveTime);
		}
		Item.Carry = GetShift(Place, EntryMoveTime) * LayoutSign;
	}

	TArray<float> Offsets;
	ModularUI::GetMessageListOffsets(List, bNewestFirst, Offsets);
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		const double Along = Offsets[Index] * LayoutSign;
		const FVector2D Translation = bVertical ? FVector2D(0.0, Along) : FVector2D(Along, 0.0);
		USizeBox* Box = Places[Index].Box;
		if (!Box->GetRenderTransform().Translation.Equals(Translation, 0.01))
		{
			Box->SetRenderTranslation(Translation);
		}
	}
}

void UModularMessageFeed::WatchEntryPanel()
{
	// Which way a Horizontal Box lays entries out, from two drawn one after the other: rightward, or leftward, right to left. The entries
	// start from its right side then, which moves as far as its left side does, and as far again as the panel grows.
	if (!IsEntryPanelVertical())
	{
		bool bHasPrevious = false;
		double PreviousLeft = 0.0;
		for (const FModularMessagePlace& Place : Places)
		{
			const FGeometry& Geometry = Place.Box->GetCachedGeometry();
			if (Geometry.GetLocalSize().X * Geometry.Scale <= 0.5)
			{
				continue;
			}
			const double Left = Geometry.GetAbsolutePosition().X;
			if (bHasPrevious && !FMath::IsNearlyEqual(Left, PreviousLeft, 0.5))
			{
				const float Sign = Left > PreviousLeft ? 1.0f : -1.0f;
				if (Sign != LayoutSign)
				{
					StartShift = FMath::Clamp(StartShift + (LayoutSign - Sign) * 0.5f, -1.0f, 1.0f);
					LayoutSign = Sign;
					LastScale = 0.0f;
				}
				break;
			}
			bHasPrevious = true;
			PreviousLeft = Left;
		}
	}

	// How far the side the entries start from moved on screen as the panel last changed size, from where it was last drawn. Only a move its
	// growing can account for: one further than it grew had another cause too, such as a panel drawn for the first time.
	const FGeometry& Geometry = EntryPanel->GetCachedGeometry();
	const float Scale = Geometry.Scale;
	const double Size = GetAlongPanel(FVector2D(Geometry.GetLocalSize())) * Scale;
	const double Start = GetAlongPanel(FVector2D(Geometry.GetAbsolutePosition())) + (LayoutSign < 0.0f ? Size : 0.0);
	if (FMath::IsNearlyEqual(Scale, LastScale))
	{
		const double Grown = Size - LastPanelSize;
		const double Moved = Start - LastPanelStart;
		if (FMath::Abs(Grown) >= 1.0 && FMath::Abs(Moved) <= FMath::Abs(Grown) + 0.5)
		{
			StartShift = static_cast<float>(FMath::Clamp(Moved / Grown, -1.0, 1.0));
		}
	}
	LastPanelStart = Start;
	LastPanelSize = Size;
	LastScale = Scale;
}

void UModularMessageFeed::RemovePlace(int32 Index)
{
	if (USizeBox* Box = Places[Index].Box)
	{
		Box->ClearChildren();
		Box->RemoveFromParent();
		FreeBoxes.Add(Box);
	}
	Places.RemoveAt(Index);
}

void UModularMessageFeed::ClearPlaces()
{
	for (int32 Index = Places.Num() - 1; Index >= 0; --Index)
	{
		RemovePlace(Index);
	}
	if (ArrangeTicker.IsValid())
	{
		FTSTicker::RemoveTicker(ArrangeTicker);
		ArrangeTicker = FTSTicker::FDelegateHandle();
	}
}

void UModularMessageFeed::StartArranging()
{
	// In real time, as the messages are, so entries move while the game is paused too.
	if (!ArrangeTicker.IsValid())
	{
		ArrangeTicker = GetTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaTime)
		{
			return TickArranging(DeltaTime);
		}));
	}
}

bool UModularMessageFeed::TickArranging(float DeltaTime)
{
	ArrangePlaces(DeltaTime);
	if (Places.IsEmpty())
	{
		ArrangeTicker = FTSTicker::FDelegateHandle();
		return false;
	}
	return true;
}

#undef LOCTEXT_NAMESPACE
