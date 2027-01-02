#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Input/HittestGrid.h"
#include "Misc/AutomationTest.h"
#include "Rendering/DrawElements.h"
#include "Tests/AutomationCommon.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "Widgets/SVirtualWindow.h"

#include "Data/InventoryContainerLayout.h"
#include "Data/InventoryItemDefinition.h"
#include "Data/InventoryStackRules.h"
#include "InventoryComponent.h"

/** A small world with the first player on the machine, who has the keyboard, and whose pawn has a bag. What they see goes before the world. */
class FInventoryUITestPlayer
{
public:
	explicit FInventoryUITestPlayer(FAutomationTestBase& InTest, EInventoryContainerType BagType = EInventoryContainerType::List) : Test(InTest)
	{
		verify(World.CreateTestWorld(EWorldType::Game) && World.BeginPlayInTestWorld());

		// The game counts the player among its own, and through the viewport they find the game. Common UI binds actions only for one who does.
		UGameInstance* Game = GetWorld().GetGameInstance();
		UGameViewportClient* Viewport = NewObject<UGameViewportClient>(GEngine);
		Viewport->Init(GEngine->GetWorldContextFromWorldChecked(&GetWorld()), Game);
		LocalPlayer.Reset(NewObject<ULocalPlayer>(GEngine));
		Game->AddLocalPlayer(LocalPlayer.Get(), FPlatformUserId::CreateFromInternalId(0));
		LocalPlayer->ViewportClient = Viewport;

		// Nothing shows in the viewport, so the controller's tick, which reads input from there, stays off.
		Controller = GetWorld().SpawnActor<APlayerController>();
		Controller->SetActorTickEnabled(false);
		Controller->SetPlayer(LocalPlayer.Get());

		Pawn = GetWorld().SpawnActor<APawn>();
		Inventory = NewObject<UInventoryComponent>(Pawn);
		Layout = NewObject<UInventoryContainerLayout>(Pawn);
		Layout->Type = BagType;
		Layout->Slots.SetNum(BagType == EInventoryContainerType::Slots ? 4 : 0);
		FindFProperty<FArrayProperty>(UInventoryComponent::StaticClass(), TEXT("Containers"))->ContainerPtrToValuePtr<TArray<FInventoryContainerConfig>>(Inventory)
			->AddDefaulted_GetRef().Layout = Layout;
		Inventory->RegisterComponent();
		Controller->Possess(Pawn);
	}

	~FInventoryUITestPlayer()
	{
		// A widget holds on to the world, so it goes first.
		Screen.Reset();
		Shown.Reset();
		GetWorld().GetGameInstance()->RemoveLocalPlayer(LocalPlayer.Get());
		LocalPlayer.Reset();
		World.DestroyTestWorld(true);
		World.ForwardErrorMessages(&Test);
	}
	UE_NONCOPYABLE(FInventoryUITestPlayer);

	/** A kind of item, of which so many go in one stack. */
	UInventoryItemDefinition* Define(const TCHAR* Name, const FIntPoint& Size = FIntPoint(1, 1), int32 MaxStackSize = 1)
	{
		UInventoryItemDefinition* Definition = NewObject<UInventoryItemDefinition>(Inventory);
		Definition->DisplayName = FText::FromString(Name);
		Definition->Size = Size;
		Definition->StackRules = NewObject<UInventoryStackRules>(Definition);
		Definition->StackRules->MaxStackSize = MaxStackSize;
		return Definition;
	}

	/** Puts a new item into the bag, so many of it, in one stack. */
	FInventoryItemHandle Give(UInventoryItemDefinition& Definition, int32 Count = 1)
	{
		TArray<FInventoryItemHandle> Added;
		Test.TestEqual(FString::Printf(TEXT("The %s fits"), *Definition.DisplayName.ToString()),
			Inventory->AddItem(FInventoryItemSpec(&Definition, Count), /*bAllowPartial*/ false, Added), Count);
		return Added.IsEmpty() ? FInventoryItemHandle() : Added.Last();
	}

	FInventoryItemHandle Give(const TCHAR* Name, const FIntPoint& Size = FIntPoint(1, 1), int32 Count = 1) { return Give(*Define(Name, Size, Count), Count); }

	/** Puts a widget on the player's screen. */
	TSharedRef<SWidget> Show(UUserWidget& Widget)
	{
		Shown.Reset(&Widget);
		Widget.SetPlayerContext(FLocalPlayerContext(Controller));
		Widget.Initialize();
		Screen = Widget.TakeWidget();
		return Screen.ToSharedRef();
	}

	/** Draws a widget once, in the top left of the screen and as big as it wants to be, so it knows where it is. */
	static void Draw(const TSharedRef<SWidget>& Widget)
	{
		Widget->SlatePrepass(1.0f);
		const FVector2D Size = Widget->GetDesiredSize();
		FHittestGrid HittestGrid;
		HittestGrid.SetHittestArea(FVector2D::ZeroVector, Size);
		FSlateWindowElementList Elements(SNew(SVirtualWindow).Size(Size));
		const FPaintArgs PaintArgs(nullptr, HittestGrid, FVector2D::ZeroVector, FPlatformTime::Seconds(), /*DeltaTime*/ 0.0f);
		Widget->Paint(PaintArgs, FGeometry::MakeRoot(Size, FSlateLayoutTransform()), FSlateRect(FVector2D::ZeroVector, Size), Elements, 0, FWidgetStyle(), true);
	}

	UWorld& GetWorld() const { return *World.GetTestWorld(); }
	ULocalPlayer& GetLocalPlayer() const { return *LocalPlayer; }

	APlayerController* Controller = nullptr;
	APawn* Pawn = nullptr;
	UInventoryComponent* Inventory = nullptr;

	/** What the bag is like. */
	UInventoryContainerLayout* Layout = nullptr;

private:
	FAutomationTestBase& Test;
	FTestWorldWrapper World;
	TStrongObjectPtr<ULocalPlayer> LocalPlayer;
	TStrongObjectPtr<UUserWidget> Shown;
	TSharedPtr<SWidget> Screen;
};


/** Gives an object one of its settings, or a widget one of its named parts, as the editor does. */
template<typename ObjectType>
void SetInventoryUITestObject(ObjectType& Object, const TCHAR* Name, UObject* Value)
{
	FindFProperty<FObjectProperty>(Object.GetClass(), Name)->SetObjectPropertyValue_InContainer(&Object, Value);
}

#endif // WITH_DEV_AUTOMATION_TESTS
