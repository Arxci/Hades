#include "HudTestTypes.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_CallFunction.h"
#include "K2Node_Event.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Logging/TokenizedMessage.h"
#include "Materials/Material.h"
#include "Misc/AutomationTest.h"
#include "MovieScene.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "WidgetBlueprint.h"


namespace
{
	/** Puts a widget in the designer, and nothing else. */
	template <typename T>
	void AddToDesigner(UWidgetBlueprint& Blueprint, const FString& WidgetName)
	{
		T* Widget = Blueprint.WidgetTree->ConstructWidget<T>(T::StaticClass(), FName(*WidgetName));
		Blueprint.WidgetTree->RootWidget = Widget;
		Blueprint.OnVariableAdded(Widget->GetFName());
	}

	/** Makes an animation that moves nothing. */
	void AddAnimation(UWidgetBlueprint& Blueprint, const FString& AnimationName)
	{
		UWidgetAnimation* Animation = NewObject<UWidgetAnimation>(&Blueprint, FName(*AnimationName), RF_Transactional);
		Animation->MovieScene = NewObject<UMovieScene>(Animation, FName(*AnimationName), RF_Transactional);
		Blueprint.Animations.Add(Animation);
		Blueprint.OnVariableAdded(Animation->GetFName());
	}

	/** Places an event in the event graph, and calls something from it. */
	void UseEvent(UWidgetBlueprint& Blueprint, UClass* EventClass, FName EventName)
	{
		UEdGraph* Graph = Blueprint.UbergraphPages[0];
		int32 NodePosition = 0;
		UK2Node_Event* Event = FKismetEditorUtilities::AddDefaultEventNode(&Blueprint, Graph, EventName, EventClass, NodePosition);
		checkf(Event, TEXT("%s has no event %s."), *EventClass->GetName(), *EventName.ToString());

		// It's grayed out, like the events of a new Blueprint, until something is connected to it.
		Event->SetEnabledState(ENodeEnabledState::Enabled);

		FGraphNodeCreator<UK2Node_CallFunction> NodeCreator(*Graph);
		UK2Node_CallFunction* Call = NodeCreator.CreateNode(false);
		Call->SetFromFunction(UUserWidget::StaticClass()->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(UUserWidget, StopAllAnimations)));
		NodeCreator.Finalize();
		Event->FindPinChecked(UEdGraphSchema_K2::PN_Then)->MakeLinkTo(Call->GetExecPin());
	}
}


BEGIN_DEFINE_SPEC(FModularWidgetCompilingSpec, "ModularWeapons.UI.Compiling", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** What the editor says as it compiles a Blueprint. */
	struct FSaid
	{
		TArray<FString> Errors;
		TArray<FString> Warnings;
		TArray<FString> Notes;
	};

	/** One of the three widgets. */
	struct FKind
	{
		/** The plugin's class, and one that a game made from it in C++. */
		UClass* PluginClass = nullptr;
		UClass* OwnClass = nullptr;

		/** What its parts are called, and what makes one of them in a Blueprint. */
		TArray<FString> PartNames;
		void (*AddPart)(UWidgetBlueprint& Blueprint, const FString& PartName) = nullptr;

		FName EventName;
	};

	/** The tests that all three have. */
	void DescribeKind(const FString& KindName, const FKind& Kind);

	/** A Widget Blueprint with an empty designer, in memory only. */
	UWidgetBlueprint& MakeBlueprint(UClass* ParentClass);

	FSaid Compile(UWidgetBlueprint& Blueprint);

	void TestNoWarning(const FString& When, const FSaid& Said);

	/** Whether a message says what a part has to be called, as in the header or as the editor shows it: TopLine or Top Line. */
	static bool NamesAPart(const FString& Message, const FKind& Kind);

	/** Whether there's a note that a hit marker shows some hits and not the others. */
	static bool SaysOnlyZonesShow(const FSaid& Said);

	TArray<TStrongObjectPtr<UWidgetBlueprint>> Blueprints;

END_DEFINE_SPEC(FModularWidgetCompilingSpec)

UWidgetBlueprint& FModularWidgetCompilingSpec::MakeBlueprint(UClass* ParentClass)
{
	const FName UniqueName = MakeUniqueObjectName(GetTransientPackage(), UWidgetBlueprint::StaticClass(), TEXT("HudTestBlueprint"));
	UWidgetBlueprint* Blueprint = CastChecked<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(ParentClass, GetTransientPackage(), UniqueName, BPTYPE_Normal,
		UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
	Blueprints.Emplace(Blueprint);
	return *Blueprint;
}

FModularWidgetCompilingSpec::FSaid FModularWidgetCompilingSpec::Compile(UWidgetBlueprint& Blueprint)
{
	FCompilerResultsLog Results;
	Results.SetSilentMode(true);
	FKismetEditorUtilities::CompileBlueprint(&Blueprint, EBlueprintCompileOptions::SkipGarbageCollection, &Results);

	FSaid Said;
	for (const TSharedRef<FTokenizedMessage>& Message : Results.Messages)
	{
		const EMessageSeverity::Type Severity = Message->GetSeverity();
		TArray<FString>& SameSeverity = Severity == EMessageSeverity::Error ? Said.Errors : Severity == EMessageSeverity::Info ? Said.Notes : Said.Warnings;
		SameSeverity.Add(Message->ToText().ToString());
	}
	TestEqual(TEXT("The errors"), FString::Join(Said.Errors, TEXT(" + ")), FString());
	return Said;
}

void FModularWidgetCompilingSpec::TestNoWarning(const FString& When, const FSaid& Said)
{
	TestEqual(FString::Printf(TEXT("%s: the warnings"), *When), FString::Join(Said.Warnings, TEXT(" + ")), FString());
}

bool FModularWidgetCompilingSpec::NamesAPart(const FString& Message, const FKind& Kind)
{
	const FString WithoutSpaces = Message.Replace(TEXT(" "), TEXT(""));
	return Kind.PartNames.ContainsByPredicate([&WithoutSpaces](const FString& PartName) { return WithoutSpaces.Contains(PartName); });
}

void FModularWidgetCompilingSpec::DescribeKind(const FString& KindName, const FKind& Kind)
{
	Describe(KindName, [this, Kind]()
	{
		It("that shows nothing gets one warning, which says what to name its parts", [this, Kind]()
		{
			const FSaid Said = Compile(MakeBlueprint(Kind.PluginClass));
			if (TestEqual(TEXT("How many warnings"), Said.Warnings.Num(), 1))
			{
				TestTrue(FString::Printf(TEXT("It names a part: %s"), *Said.Warnings[0]), NamesAPart(Said.Warnings[0], Kind));
			}
		});

		It("with any one of its parts gets no warning", [this, Kind]()
		{
			for (const FString& PartName : Kind.PartNames)
			{
				UWidgetBlueprint& Blueprint = MakeBlueprint(Kind.PluginClass);
				Kind.AddPart(Blueprint, PartName);
				TestNoWarning(PartName, Compile(Blueprint));
			}
		});

		It("that uses its event instead gets no warning", [this, Kind]()
		{
			UWidgetBlueprint& Blueprint = MakeBlueprint(Kind.PluginClass);
			UseEvent(Blueprint, Kind.PluginClass, Kind.EventName);
			TestNoWarning(Kind.EventName.ToString(), Compile(Blueprint));
		});

		It("made from another one gets no warning for its own empty designer", [this, Kind]()
		{
			UWidgetBlueprint& Parent = MakeBlueprint(Kind.PluginClass);
			Kind.AddPart(Parent, Kind.PartNames[0]);
			TestNoWarning(TEXT("The one it's made from"), Compile(Parent));

			TestNoWarning(TEXT("The one made from it"), Compile(MakeBlueprint(Parent.GeneratedClass)));
		});

		It("made from one that only uses the event gets no warning for its own empty designer", [this, Kind]()
		{
			UWidgetBlueprint& Parent = MakeBlueprint(Kind.PluginClass);
			UseEvent(Parent, Kind.PluginClass, Kind.EventName);
			TestNoWarning(TEXT("The one it's made from"), Compile(Parent));

			TestNoWarning(TEXT("The one made from it"), Compile(MakeBlueprint(Parent.GeneratedClass)));
		});

		It("made from a game's own C++ class gets a note instead of the warning, which says when that's fine", [this, Kind]()
		{
			const FSaid Said = Compile(MakeBlueprint(Kind.OwnClass));
			TestNoWarning(TEXT("The game's own"), Said);

			// Unreal itself has a note for every part that isn't there, so the name of a part isn't enough.
			TestTrue(TEXT("A note names a part and the C++ class"), Said.Notes.ContainsByPredicate([&Kind](const FString& Note)
			{
				return NamesAPart(Note, Kind) && Note.Contains(TEXT("C++ class"));
			}));
		});
	});
}

bool FModularWidgetCompilingSpec::SaysOnlyZonesShow(const FSaid& Said)
{
	return Said.Notes.ContainsByPredicate([](const FString& Note) { return Note.Contains(TEXT("only a hit in a zone")) && Note.Contains(TEXT("HitAnimation")); });
}

void FModularWidgetCompilingSpec::Define()
{
	BeforeEach([this]()
	{
		// Unreal compiles a new Blueprint as it's made, before anything can be put in it, and logs the warning then too. Only the second time counts.
		AddExpectedMessagePlain(TEXT("[Compiler]"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, -1);
	});

	AfterEach([this]()
	{
		for (const TStrongObjectPtr<UWidgetBlueprint>& Blueprint : Blueprints)
		{
			Blueprint->ClearFlags(RF_Public | RF_Standalone);
		}
		Blueprints.Empty();
	});

	FKind Crosshair;
	Crosshair.PluginClass = UModularCrosshairWidget::StaticClass();
	Crosshair.OwnClass = UHudTestOwnCrosshair::StaticClass();
	Crosshair.PartNames = { TEXT("Dot"), TEXT("TopLine"), TEXT("BottomLine"), TEXT("LeftLine"), TEXT("RightLine"), TEXT("Reticle") };
	Crosshair.AddPart = [](UWidgetBlueprint& Blueprint, const FString& PartName) { AddToDesigner<UImage>(Blueprint, PartName); };
	Crosshair.EventName = TEXT("OnCrosshairShownChanged");
	DescribeKind(TEXT("A crosshair"), Crosshair);

	Describe("A crosshair's Reticle Material", [this]()
	{
		It("gets a warning without a Reticle, and none with one", [this]()
		{
			for (const TCHAR* PartName : { TEXT("Dot"), TEXT("Reticle") })
			{
				UWidgetBlueprint& Blueprint = MakeBlueprint(UModularCrosshairWidget::StaticClass());
				AddToDesigner<UImage>(Blueprint, PartName);
				TestNoWarning(PartName, Compile(Blueprint));

				const FObjectProperty* Property = FindFProperty<FObjectProperty>(Blueprint.GeneratedClass, TEXT("ReticleMaterial"));
				Property->SetObjectPropertyValue_InContainer(Blueprint.GeneratedClass->GetDefaultObject(), UMaterial::GetDefaultMaterial(MD_Surface));
				const FSaid Said = Compile(Blueprint);
				const bool bHasReticle = FCString::Strcmp(PartName, TEXT("Reticle")) == 0;
				if (TestEqual(FString::Printf(TEXT("%s: how many warnings"), PartName), Said.Warnings.Num(), bHasReticle ? 0 : 1) && !bHasReticle)
				{
					TestTrue(FString::Printf(TEXT("It names the setting: %s"), *Said.Warnings[0]), Said.Warnings[0].Contains(TEXT("Reticle Material")));
				}
			}
		});
	});

	FKind HitMarker;
	HitMarker.PluginClass = UModularHitMarkerWidget::StaticClass();
	HitMarker.OwnClass = UHudTestOwnHitMarker::StaticClass();
	HitMarker.PartNames = { TEXT("HitAnimation"), TEXT("ZoneAnimation") };
	HitMarker.AddPart = [](UWidgetBlueprint& Blueprint, const FString& PartName) { AddAnimation(Blueprint, PartName); };
	HitMarker.EventName = TEXT("OnHitLanded");
	DescribeKind(TEXT("A hit marker"), HitMarker);

	Describe("A hit marker's note that only hits in zones show", [this]()
	{
		It("comes with Zone Animation alone", [this]()
		{
			UWidgetBlueprint& Blueprint = MakeBlueprint(UModularHitMarkerWidget::StaticClass());
			AddAnimation(Blueprint, TEXT("ZoneAnimation"));
			TestTrue(TEXT("It came"), SaysOnlyZonesShow(Compile(Blueprint)));
		});

		It("doesn't come with Hit Animation alone, which every hit plays then", [this]()
		{
			UWidgetBlueprint& Blueprint = MakeBlueprint(UModularHitMarkerWidget::StaticClass());
			AddAnimation(Blueprint, TEXT("HitAnimation"));
			TestFalse(TEXT("It came"), SaysOnlyZonesShow(Compile(Blueprint)));
		});

		It("doesn't come when On Hit Landed shows the others", [this]()
		{
			UWidgetBlueprint& Blueprint = MakeBlueprint(UModularHitMarkerWidget::StaticClass());
			AddAnimation(Blueprint, TEXT("ZoneAnimation"));
			UseEvent(Blueprint, UModularHitMarkerWidget::StaticClass(), TEXT("OnHitLanded"));
			TestFalse(TEXT("It came"), SaysOnlyZonesShow(Compile(Blueprint)));
		});
	});

	FKind AmmoCounter;
	AmmoCounter.PluginClass = UModularWeaponAmmoWidget::StaticClass();
	AmmoCounter.OwnClass = UHudTestOwnAmmo::StaticClass();
	AmmoCounter.PartNames = { TEXT("AmmoText") };
	AmmoCounter.AddPart = [](UWidgetBlueprint& Blueprint, const FString& PartName) { AddToDesigner<UTextBlock>(Blueprint, PartName); };
	AmmoCounter.EventName = TEXT("OnAmmoShown");
	DescribeKind(TEXT("An ammo counter"), AmmoCounter);
}

#endif
