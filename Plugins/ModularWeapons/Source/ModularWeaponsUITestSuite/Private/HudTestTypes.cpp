#include "HudTestTypes.h"

#include "AbilitySystemComponent.h"
#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/PanelWidget.h"
#include "Components/SphereComponent.h"
#include "Components/TextBlock.h"
#include "GameplayTagsManager.h"
#include "Layout/Geometry.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MovieScene.h"
#include "Rendering/DrawElements.h"
#include "Sections/MovieSceneFloatSection.h"
#include "Styling/WidgetStyle.h"
#include "Tracks/MovieSceneFloatTrack.h"
#include "Widgets/SLeafWidget.h"

#include "ModularWeapon.h"


namespace HudTestTags
{
	FGameplayTag Rounds;
	FGameplayTag Ammo_Handgun;
	FGameplayTag Ammo_Rifle;
	FGameplayTag Ammo_Arrow;
	FGameplayTag Type_Handgun;
	FGameplayTag Aiming;
	FGameplayTag Stunned;
	FGameplayTag Zone_Head;
	FGameplayTag Zone_Chest;
	FGameplayTag Zone_Arm;

	void AddTags()
	{
		UGameplayTagsManager& Manager = UGameplayTagsManager::Get();
		Rounds = Manager.AddNativeGameplayTag(TEXT("HudTest.Rounds"));
		Ammo_Handgun = Manager.AddNativeGameplayTag(TEXT("HudTest.Ammo.Handgun"));
		Ammo_Rifle = Manager.AddNativeGameplayTag(TEXT("HudTest.Ammo.Rifle"));
		Ammo_Arrow = Manager.AddNativeGameplayTag(TEXT("HudTest.Ammo.Arrow"));
		Type_Handgun = Manager.AddNativeGameplayTag(TEXT("HudTest.Type.Handgun"));
		Aiming = Manager.AddNativeGameplayTag(TEXT("HudTest.Aiming"));
		Stunned = Manager.AddNativeGameplayTag(TEXT("HudTest.Stunned"));
		Zone_Head = Manager.AddNativeGameplayTag(TEXT("HudTest.Zone.Head"));
		Zone_Chest = Manager.AddNativeGameplayTag(TEXT("HudTest.Zone.Chest"));
		Zone_Arm = Manager.AddNativeGameplayTag(TEXT("HudTest.Zone.Arm"));
	}
}


namespace
{
	/** What a Blueprint event was called with. The event itself has no body in C++, so this is how a test hears of it. */
	template <typename T>
	const T& GetEventParameter(const UFunction& Event, const void* Parameters, const TCHAR* ParameterName)
	{
		const FProperty* Property = Event.FindPropertyByName(FName(ParameterName));
		checkf(Property, TEXT("%s has no %s."), *Event.GetName(), ParameterName);
		return *Property->ContainerPtrToValuePtr<T>(Parameters);
	}

	/** Puts a widget in the middle of a panel, as large as it is. */
	void AddToMiddle(UPanelWidget& Panel, UWidget& Widget)
	{
		UPanelSlot* PanelSlot = Panel.AddChild(&Widget);
		if (UOverlaySlot* OverlaySlot = Cast<UOverlaySlot>(PanelSlot))
		{
			OverlaySlot->SetHorizontalAlignment(HAlign_Center);
			OverlaySlot->SetVerticalAlignment(VAlign_Center);
		}
		else if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(PanelSlot))
		{
			CanvasSlot->SetAnchors(FAnchors(0.5f, 0.5f));
			CanvasSlot->SetAlignment(FVector2D(0.5, 0.5));
			CanvasSlot->SetPosition(FVector2D::ZeroVector);
			CanvasSlot->SetAutoSize(true);
		}
	}

	UHudTestPart* MakeCenteredPart(UWidgetTree& Tree, UPanelWidget& Panel, const TCHAR* PartName, const FVector2D& PartSize)
	{
		UHudTestPart* Part = Tree.ConstructWidget<UHudTestPart>(UHudTestPart::StaticClass(), FName(PartName));
		Part->Size = PartSize;
		AddToMiddle(Panel, *Part);
		return Part;
	}
}


/** Takes up the room of its part, and tells the part each time it's painted. */
class SHudTestPart : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SHudTestPart) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, UHudTestPart* InPart)
	{
		Part = InPart;
	}

	//~ Begin SWidget Interface
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
	{
		return Part.IsValid() ? Part->Size : FVector2D::ZeroVector;
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		if (Part.IsValid())
		{
			Part->NotePainted(AllottedGeometry, InWidgetStyle.GetColorAndOpacityTint());
		}
		return LayerId;
	}
	//~ End SWidget Interface

private:
	TWeakObjectPtr<UHudTestPart> Part;
};


bool UHudTestWeaponComponent::HasListeners() const
{
	return OnWeaponEquipped.IsBound() || OnWeaponDrawn.IsBound() || OnWeaponPutAway.IsBound() || OnWeaponUnequipped.IsBound() || OnActionStarted.IsBound()
		|| OnActionEnded.IsBound() || OnAttack.IsBound() || OnHit.IsBound() || OnAmmoChanged.IsBound() || OnEmpty.IsBound();
}


void UHudTestHitReceiver::AddZone(FGameplayTag Zone, FName ComponentName, float Multiplier)
{
	FModularHitZone& HitZone = HitZones.AddDefaulted_GetRef();
	HitZone.Zone = Zone;
	HitZone.Components.Add(ComponentName);
	HitZone.Multiplier = Multiplier;
}

bool UHudTestHitReceiver::ModifyHit_Implementation(FModularHit& Hit)
{
	if (bImmune)
	{
		Hit.Scale(EModularHitType::Damage, 0.0f);
	}
	return true;
}


AHudTestPawn::AHudTestPawn()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Receiver = CreateDefaultSubobject<UModularHitReceiverComponent>(TEXT("Receiver"));
}

void AHudTestPawn::AddWeaponComponent()
{
	Weapons = NewObject<UHudTestWeaponComponent>(this);
	Weapons->RegisterComponent();
}

UAbilitySystemComponent* AHudTestPawn::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

void AHudTestPawn::BeginPlay()
{
	Super::BeginPlay();
	Receiver->OnHitReceived.AddDynamic(this, &AHudTestPawn::HandleHitReceived);
}

void AHudTestPawn::HandleHitReceived(UModularHitReceiverComponent* HitReceiver, const FModularHit& Hit)
{
	++HitsTaken;
}


AHudTestPlayerState::AHudTestPlayerState()
{
	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
}

UAbilitySystemComponent* AHudTestPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}


AHudTestTarget::AHudTestTarget()
{
	Legs = CreateDefaultSubobject<USphereComponent>(TEXT("Legs"));
	RootComponent = Legs;

	Head = CreateDefaultSubobject<USphereComponent>(TEXT("Head"));
	Head->SetupAttachment(Legs);
	Chest = CreateDefaultSubobject<USphereComponent>(TEXT("Chest"));
	Chest->SetupAttachment(Legs);
	Arm = CreateDefaultSubobject<USphereComponent>(TEXT("Arm"));
	Arm->SetupAttachment(Legs);

	Receiver = CreateDefaultSubobject<UHudTestHitReceiver>(TEXT("Receiver"));
	Receiver->AddZone(HudTestTags::Zone_Head, TEXT("Head"), 2.0f);
	Receiver->AddZone(HudTestTags::Zone_Chest, TEXT("Chest"), 1.0f);
	Receiver->AddZone(HudTestTags::Zone_Arm, TEXT("Arm"), 0.5f);
}

void AHudTestTarget::BeginPlay()
{
	Super::BeginPlay();
	Receiver->OnHitReceived.AddDynamic(this, &AHudTestTarget::HandleHitReceived);
}

void AHudTestTarget::HandleHitReceived(UModularHitReceiverComponent* HitReceiver, const FModularHit& Hit)
{
	if (bDiesOfHits)
	{
		Destroy();
	}
}


int32 UHudTestPart::ScreenPaints = 0;

float UHudTestPart::GetSeenOpacity() const
{
	return PaintedAt == ScreenPaints ? Tint.A : 0.0f;
}

void UHudTestPart::NotePainted(const FGeometry& Geometry, const FLinearColor& InTint)
{
	// The four corners, because a line can be turned.
	const FVector2D LocalSize = Geometry.GetLocalSize();
	const FVector2D TopLeft = Geometry.LocalToAbsolute(FVector2D::ZeroVector);
	const FVector2D TopRight = Geometry.LocalToAbsolute(FVector2D(LocalSize.X, 0.0));
	const FVector2D BottomLeft = Geometry.LocalToAbsolute(FVector2D(0.0, LocalSize.Y));
	const FVector2D BottomRight = Geometry.LocalToAbsolute(LocalSize);

	Box = FBox2D(ForceInit);
	Box += TopLeft;
	Box += TopRight;
	Box += BottomLeft;
	Box += BottomRight;
	Tint = InTint;
	PaintedAt = ScreenPaints;
}

void UHudTestPart::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	MyPart.Reset();
}

TSharedRef<SWidget> UHudTestPart::RebuildWidget()
{
	MyPart = SNew(SHudTestPart, this);
	return MyPart.ToSharedRef();
}


void UHudTestFinder::NativeOnWeaponComponentChanged(UModularWeaponComponent* OldComponent, UModularWeaponComponent* NewComponent)
{
	Super::NativeOnWeaponComponentChanged(OldComponent, NewComponent);

	FChange& Change = Told.AddDefaulted_GetRef();
	Change.From = OldComponent;
	Change.To = NewComponent;
}


void UHudTestCrosshair::MakeParts(TSubclassOf<UPanelWidget> PanelClass)
{
	UPanelWidget* Panel = WidgetTree->ConstructWidget<UPanelWidget>(PanelClass, TEXT("Panel"));
	WidgetTree->RootWidget = Panel;

	Dot = MakeCenteredPart(*WidgetTree, *Panel, TEXT("Dot"), FVector2D(4.0, 4.0));
	TopLine = MakeCenteredPart(*WidgetTree, *Panel, TEXT("TopLine"), FVector2D(4.0, 12.0));
	BottomLine = MakeCenteredPart(*WidgetTree, *Panel, TEXT("BottomLine"), FVector2D(4.0, 12.0));
	LeftLine = MakeCenteredPart(*WidgetTree, *Panel, TEXT("LeftLine"), FVector2D(12.0, 4.0));
	RightLine = MakeCenteredPart(*WidgetTree, *Panel, TEXT("RightLine"), FVector2D(12.0, 4.0));
}

void UHudTestCrosshair::MakeReticle(UMaterialInterface& Material)
{
	UOverlay* Panel = WidgetTree->ConstructWidget<UOverlay>();
	WidgetTree->RootWidget = Panel;

	FSlateBrush Brush;
	Brush.SetResourceObject(&Material);
	Brush.SetImageSize(FVector2D(512.0, 512.0));
	Reticle = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Reticle"));
	Reticle->SetBrush(Brush);
	AddToMiddle(*Panel, *Reticle);
}

double UHudTestCrosshair::GetReticleNumber(const TCHAR* ParameterName) const
{
	return CastChecked<UMaterialInstanceDynamic>(Reticle->GetBrush().GetResourceObject())->K2_GetScalarParameterValue(ParameterName);
}

void UHudTestCrosshair::ProcessEvent(UFunction* Function, void* Parameters)
{
	static const FName ShownChanged(TEXT("OnCrosshairShownChanged"));
	if (Function && Function->GetFName() == ShownChanged)
	{
		Told.Add(GetEventParameter<bool>(*Function, Parameters, TEXT("bNowShown")));
	}
	Super::ProcessEvent(Function, Parameters);
}


void UHudTestHitMarker::MakeMarks()
{
	UOverlay* Panel = WidgetTree->ConstructWidget<UOverlay>();
	WidgetTree->RootWidget = Panel;
	BodyMark = MakeCenteredPart(*WidgetTree, *Panel, TEXT("BodyMark"), FVector2D(20.0, 20.0));
	ZoneMark = MakeCenteredPart(*WidgetTree, *Panel, TEXT("ZoneMark"), FVector2D(30.0, 30.0));
	BodyMark->SetRenderOpacity(0.0f);
	ZoneMark->SetRenderOpacity(0.0f);
}

UWidgetAnimation* UHudTestHitMarker::MakeAnimation(const TCHAR* AnimationName, float Seconds, const UHudTestPart& Mark)
{
	UWidgetAnimation* Animation = NewObject<UWidgetAnimation>(this, FName(AnimationName));
	UMovieScene* MovieScene = NewObject<UMovieScene>(Animation, TEXT("MovieScene"));
	Animation->MovieScene = MovieScene;
	const FFrameNumber End = MovieScene->GetTickResolution().AsFrameNumber(Seconds);
	MovieScene->SetPlaybackRange(TRange<FFrameNumber>(FFrameNumber(0), End));

	// As the designer does it: the animation knows the mark by its name, and has a track for one of its settings.
	FWidgetAnimationBinding& Binding = Animation->AnimationBindings.AddDefaulted_GetRef();
	Binding.WidgetName = Mark.GetFName();
	Binding.AnimationGuid = MovieScene->AddPossessable(Mark.GetName(), Mark.GetClass());

	UMovieSceneFloatTrack* Track = MovieScene->AddTrack<UMovieSceneFloatTrack>(Binding.AnimationGuid);
	Track->SetPropertyNameAndPath(TEXT("RenderOpacity"), TEXT("RenderOpacity"));
	UMovieSceneFloatSection* Section = CastChecked<UMovieSceneFloatSection>(Track->CreateNewSection());
	Section->SetRange(TRange<FFrameNumber>::All());
	Section->GetChannel().AddLinearKey(FFrameNumber(0), 1.0f);
	Section->GetChannel().AddLinearKey(End, 0.5f);
	Track->AddSection(*Section);
	return Animation;
}

void UHudTestHitMarker::PassTime(float Seconds)
{
	// An animation only begins as it's evaluated for the first time, and one that hasn't begun doesn't move on.
	FlushAnimations();
	TickActionsAndAnimation(Seconds);
	FlushAnimations();
}

int32 UHudTestHitMarker::CountStarts(const UWidgetAnimation* Animation) const
{
	int32 Starts = 0;
	for (const TWeakObjectPtr<const UWidgetAnimation>& Each : Started)
	{
		Starts += Each == Animation ? 1 : 0;
	}
	return Starts;
}

void UHudTestHitMarker::ProcessEvent(UFunction* Function, void* Parameters)
{
	static const FName HitLanded(TEXT("OnHitLanded"));
	if (Function && Function->GetFName() == HitLanded)
	{
		Told.Add(GetEventParameter<FModularHit>(*Function, Parameters, TEXT("Hit")).Target.Get());
	}
	Super::ProcessEvent(Function, Parameters);
}

void UHudTestHitMarker::OnAnimationStarted_Implementation(const UWidgetAnimation* Animation)
{
	Super::OnAnimationStarted_Implementation(Animation);
	Started.Add(Animation);
}


void UHudTestAmmo::MakeText()
{
	AmmoText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("AmmoText"));
	WidgetTree->RootWidget = AmmoText;
}

FString UHudTestAmmo::Read() const
{
	return IsVisible() ? AmmoText->GetText().ToString() : FString();
}

void UHudTestAmmo::ProcessEvent(UFunction* Function, void* Parameters)
{
	static const FName AmmoShown(TEXT("OnAmmoShown"));
	if (Function && Function->GetFName() == AmmoShown)
	{
		FRounds& Rounds = Told.AddDefaulted_GetRef();
		Rounds.Weapon = GetEventParameter<UModularWeapon*>(*Function, Parameters, TEXT("Weapon"));
		Rounds.Loaded = GetEventParameter<int32>(*Function, Parameters, TEXT("Rounds"));
		Rounds.Size = GetEventParameter<int32>(*Function, Parameters, TEXT("MagazineSize"));
		Rounds.Spare = GetEventParameter<int32>(*Function, Parameters, TEXT("Spare"));
	}
	Super::ProcessEvent(Function, Parameters);
}
