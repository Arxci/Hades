#include "Hints/ModularHintSchedule.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InputAction.h"
#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "Hints/ModularHint.h"
#include "ModularUIGameplayTags.h"

namespace
{
	/** Seconds from one frame to the next in these tests, and how long a hint takes to leave the screen. */
	constexpr float HintTestFrame = 0.125f;
	constexpr float HintTestGoTime = 0.25f;

	/** Two things that can be so for the player. The hints don't care which tags stand for them. */
	FGameplayTag HasGunTag() { return ModularUIGameplayTags::UI_Message_Pickup; }
	FGameplayTag IsReloadingTag() { return ModularUIGameplayTags::UI_Message_Notice; }
}

BEGIN_DEFINE_SPEC(FModularHintSpec, "ModularUI.Hints", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularHintSchedule> Schedule;
	TArray<TStrongObjectPtr<UModularHint>> Made;

	// The player.
	FGameplayTagContainer PlayerTags;
	TMap<const UInputAction*, float> LastUsed;

	/** Hints there's no way to show, such as without a key on the device in use. */
	TSet<const UModularHint*> CantShow;

	/** There's nowhere to show a hint yet, such as before the HUD is made. */
	bool bNowhere = false;

	float Time = 0.0f;

	/** When the last hint will have left the screen. */
	float GoneAt = 0.0f;

	/** How often a hint has come in. */
	int32 TimesShown = 0;

	/** A hint with an input action of its own for each of its keys, shown while the player has a gun, as soon as they do. */
	UModularHint& MakeHint(const TCHAR* Name, int32 NumKeys = 1);

	/** Gives the hints to the schedule, the most urgent first. */
	void List(std::initializer_list<const UModularHint*> Hints);

	/** One frame. */
	void Step();

	/** So many seconds, frame by frame. */
	void Pass(float Seconds);

	/** One frame in which the player uses a key of the hint. */
	void Use(const UModularHint& Hint, int32 KeyIndex = 0);

	/** Does something to the schedule, then has the screen follow it, as a message feed would. */
	void Do(TFunctionRef<void()> Change);

	/** This hint is the one that shows now, or with null, none does. */
	void TestShown(const TCHAR* When, const UModularHint* Hint);
END_DEFINE_SPEC(FModularHintSpec)

UModularHint& FModularHintSpec::MakeHint(const TCHAR* Name, int32 NumKeys)
{
	UModularHint* Hint = NewObject<UModularHint>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UModularHint::StaticClass(), Name));
	Made.Emplace(Hint);
	for (int32 Index = 0; Index < NumKeys; ++Index)
	{
		FModularMessageKey& Key = Hint->Keys.AddDefaulted_GetRef();
		Key.InputAction = NewObject<UInputAction>(Hint);
		Key.Words = FText::FromString(Name);
	}
	Hint->ShowWhile.MustHaveTags.AddTag(HasGunTag());
	return *Hint;
}

void FModularHintSpec::List(std::initializer_list<const UModularHint*> Hints)
{
	TArray<TObjectPtr<const UModularHint>> Listed;
	for (const UModularHint* Hint : Hints)
	{
		Listed.Add(Hint);
	}
	Schedule->SetHints(Listed);
}

void FModularHintSpec::Do(TFunctionRef<void()> Change)
{
	const UModularHint* Before = Schedule->GetShown();
	Change();
	const UModularHint* Shown = Schedule->GetShown();
	if (Shown && Shown != Before)
	{
		++TimesShown;
		GoneAt = Shown->LongestTime > 0.0f ? Time + Shown->LongestTime + HintTestGoTime : TNumericLimits<float>::Max();
	}
	else if (!Shown && Before)
	{
		GoneAt = FMath::Min(GoneAt, Time + HintTestGoTime);
	}
}

void FModularHintSpec::Step()
{
	Time += HintTestFrame;
	Do([this]()
	{
		FModularHintSchedule::FNow Now;
		Now.Tags = PlayerTags;
		Now.Time = Time;
		Now.DeltaTime = HintTestFrame;
		Now.bLastStillThere = Time < GoneAt;
		Schedule->Update(Now,
			[this](const UInputAction* InputAction) { const float* Used = LastUsed.Find(InputAction); return Used ? *Used : -1.0f; },
			[this](const UModularHint& Hint)
			{
				using ECanShow = FModularHintSchedule::ECanShow;
				return bNowhere ? ECanShow::NotYet : CantShow.Contains(&Hint) ? ECanShow::No : ECanShow::Yes;
			});
	});
}

void FModularHintSpec::Pass(float Seconds)
{
	for (int32 Left = FMath::RoundToInt32(Seconds / HintTestFrame); Left > 0; --Left)
	{
		Step();
	}
}

void FModularHintSpec::Use(const UModularHint& Hint, int32 KeyIndex)
{
	LastUsed.Add(Hint.Keys[KeyIndex].InputAction, Time + HintTestFrame);
	Step();
}

void FModularHintSpec::TestShown(const TCHAR* When, const UModularHint* Hint)
{
	TestEqual(FString::Printf(TEXT("%s, the hint showing"), When), GetNameSafe(Schedule->GetShown()), GetNameSafe(Hint));
}

void FModularHintSpec::Define()
{
	BeforeEach([this]()
	{
		Schedule = MakeUnique<FModularHintSchedule>();
		Schedule->StayAfterUse = 0.0f;
		PlayerTags.Reset();
		LastUsed.Reset();
		CantShow.Reset();
		bNowhere = false;
		Time = 100.0f;
		GoneAt = 0.0f;
		TimesShown = 0;
	});

	AfterEach([this]()
	{
		Schedule.Reset();
		Made.Reset();
	});

	Describe("A hint's moment", [this]()
	{
		It("has to last for Show After before it shows", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Aim"));
			Hint.ShowAfter = 1.0f;
			List({ &Hint });
			Pass(5.0f);
			TestShown(TEXT("Without a gun"), nullptr);

			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			TestShown(TEXT("Just before a second with one"), nullptr);
			Step();
			TestShown(TEXT("After a second with one"), &Hint);
		});

		It("starts over when it was over in between", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Aim"));
			Hint.ShowAfter = 1.0f;
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(0.75f);
			PlayerTags.Reset();
			Step();
			PlayerTags.AddTag(HasGunTag());
			Pass(0.75f);
			TestShown(TEXT("One and a half seconds with a gun in all"), nullptr);
			Pass(0.5f);
			TestShown(TEXT("Over a second at a stretch"), &Hint);
		});

		It("isn't now while the player has a tag they mustn't", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Reload"));
			Hint.ShowWhile.MustNotHaveTags.AddTag(IsReloadingTag());
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			PlayerTags.AddTag(IsReloadingTag());
			Pass(5.0f);
			TestShown(TEXT("While reloading"), nullptr);
			PlayerTags.RemoveTag(IsReloadingTag());
			Step();
			TestShown(TEXT("After that"), &Hint);
		});

		It("isn't now while the player has a tag of No Hints While, even one that's asked for", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Aim"));
			Schedule->NoHintsWhile.AddTag(IsReloadingTag());
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			TestShown(TEXT("Before that"), &Hint);
			PlayerTags.AddTag(IsReloadingTag());
			Step();
			TestShown(TEXT("With the tag"), nullptr);
			Schedule->Ask(Hint);
			Pass(5.0f);
			TestShown(TEXT("Asked for with the tag"), nullptr);
		});

		It("never comes by itself with an empty Show While", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Swim"));
			Hint.ShowWhile = FModularHintTags();
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(5.0f);
			TestShown(TEXT("In the end"), nullptr);
		});

		It("never comes without Keys, which the log warns of once", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Nothing"), /*NumKeys*/ 0);
			AddExpectedMessagePlain(TEXT("has no Keys, so it never shows"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(5.0f);
			Schedule->Ask(Hint);
			Pass(5.0f);
			TestShown(TEXT("In the end"), nullptr);
		});
	});

	Describe("A hint whose keys the player uses", [this]()
	{
		It("goes, and never comes back with Once", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Aim"));
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			TestShown(TEXT("Before that"), &Hint);
			Use(Hint);
			TestShown(TEXT("At once"), nullptr);

			Pass(200.0f);
			PlayerTags.Reset();
			Step();
			PlayerTags.AddTag(HasGunTag());
			Pass(200.0f);
			TestEqual(TEXT("Times it showed"), TimesShown, 1);
		});

		It("never shows if they do it in its moment, before it would", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Aim"));
			Hint.ShowAfter = 2.0f;
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			Use(Hint);
			Pass(200.0f);
			TestEqual(TEXT("Times it showed"), TimesShown, 0);
		});

		It("still shows if they did it before its moment", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Aim"));
			List({ &Hint });
			Pass(1.0f);
			Use(Hint);
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			TestShown(TEXT("In its moment"), &Hint);
		});

		It("is done, too, when using it ends its moment, such as by reloading", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Reload"));
			Hint.ShowWhile.MustNotHaveTags.AddTag(IsReloadingTag());
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			TestShown(TEXT("Before that"), &Hint);

			PlayerTags.AddTag(IsReloadingTag());
			Use(Hint);
			TestShown(TEXT("At once"), nullptr);
			PlayerTags.RemoveTag(IsReloadingTag());
			Pass(200.0f);
			TestEqual(TEXT("Times it showed"), TimesShown, 1);
		});

		It("goes once all of its keys were used, in any order, and in more than one moment", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("AimAndFire"), /*NumKeys*/ 2);
			Hint.LongestTime = 0.0f;
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			Use(Hint, 1);
			Pass(1.0f);
			TestShown(TEXT("With one of two used"), &Hint);

			PlayerTags.Reset();
			Pass(1.0f);
			TestShown(TEXT("With its moment over"), nullptr);
			PlayerTags.AddTag(HasGunTag());
			Pass(100.0f);
			TestShown(TEXT("In the next one"), &Hint);
			Use(Hint, 0);
			TestShown(TEXT("With the other used, too"), nullptr);
			Pass(200.0f);
			TestEqual(TEXT("Times it showed"), TimesShown, 2);
		});

		It("stays for Stay After Use, even with its moment over, so the player sees the keys light up", [this]()
		{
			Schedule->StayAfterUse = 0.5f;
			UModularHint& Hint = MakeHint(TEXT("Reload"));
			Hint.ShowWhile.MustNotHaveTags.AddTag(IsReloadingTag());
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			PlayerTags.AddTag(IsReloadingTag());
			Use(Hint);
			TestShown(TEXT("At once"), &Hint);
			Pass(0.375f);
			TestShown(TEXT("Just before that time is over"), &Hint);
			Step();
			TestShown(TEXT("After it"), nullptr);
		});

		It("goes once keys joined by a plus sign were used together, and not when each was used alone", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Dodge"), /*NumKeys*/ 2);
			Hint.Keys[0].Words = FText::GetEmpty();
			Hint.LongestTime = 0.0f;
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			Use(Hint, 0);
			Pass(5.0f);
			Use(Hint, 1);
			Pass(5.0f);
			TestShown(TEXT("With each used alone"), &Hint);
			Use(Hint, 0);
			Use(Hint, 1);
			TestShown(TEXT("With both used together"), nullptr);
		});

		It("comes back in its next moment without Once, and not before", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Heal"));
			Hint.bOnce = false;
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			Use(Hint);
			Pass(200.0f);
			TestShown(TEXT("In the same moment"), nullptr);

			PlayerTags.Reset();
			Step();
			PlayerTags.AddTag(HasGunTag());
			Step();
			TestShown(TEXT("In the next one"), &Hint);
		});
	});

	Describe("A hint the player leaves unused", [this]()
	{
		It("goes when its Longest Time is up, and comes back after Show Again After, Times Shown Again at most", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Aim"));
			Hint.LongestTime = 10.0f;
			Schedule->ShowAgainAfter = 60.0f;
			Schedule->TimesShownAgain = 3;
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(10.0f);
			TestShown(TEXT("For ten seconds"), &Hint);
			Pass(1.0f);
			TestShown(TEXT("After that"), nullptr);
			Pass(58.0f);
			TestShown(TEXT("Just before a minute is over"), nullptr);
			Pass(2.0f);
			TestShown(TEXT("After a minute"), &Hint);

			Pass(1000.0f);
			TestEqual(TEXT("Times it showed in the end"), TimesShown, 4);
		});

		It("goes when its moment is over, and stays away as long", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Aim"));
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			PlayerTags.Reset();
			Step();
			TestShown(TEXT("At once"), nullptr);
			PlayerTags.AddTag(HasGunTag());
			Pass(59.0f);
			TestShown(TEXT("Just before a minute is over"), nullptr);
			Pass(2.0f);
			TestShown(TEXT("After a minute"), &Hint);
		});

		It("comes back in its next moment at once without Once", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Heal"));
			Hint.bOnce = false;
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			PlayerTags.Reset();
			Pass(1.0f);
			PlayerTags.AddTag(HasGunTag());
			Step();
			TestShown(TEXT("In the next one"), &Hint);
		});
	});

	Describe("Several hints", [this]()
	{
		It("show one at a time, the most urgent at once, and the other again once it has gone", [this]()
		{
			UModularHint& Heal = MakeHint(TEXT("Heal"));
			UModularHint& Aim = MakeHint(TEXT("Aim"));
			Aim.LongestTime = 0.0f;
			Heal.ShowWhile.MustHaveTags.AddTag(IsReloadingTag());
			List({ &Heal, &Aim });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			TestShown(TEXT("With only one that could"), &Aim);

			PlayerTags.AddTag(IsReloadingTag());
			Step();
			TestShown(TEXT("With a more urgent one"), &Heal);

			Use(Heal);
			TestShown(TEXT("While that one goes"), nullptr);
			Pass(1.0f);
			TestShown(TEXT("After it has gone"), &Aim);
		});

		It("leave the one showing alone when a less urgent one could show, too", [this]()
		{
			UModularHint& Heal = MakeHint(TEXT("Heal"));
			UModularHint& Aim = MakeHint(TEXT("Aim"));
			Aim.ShowAfter = 1.0f;
			List({ &Heal, &Aim });
			PlayerTags.AddTag(HasGunTag());
			Pass(3.0f);
			TestShown(TEXT("After three seconds"), &Heal);
		});

		It("go by their order in the list, even with one asked for before there was a list", [this]()
		{
			UModularHint& Heal = MakeHint(TEXT("Heal"));
			UModularHint& Aim = MakeHint(TEXT("Aim"));
			Schedule->Ask(Aim);
			List({ &Heal, &Aim });
			PlayerTags.AddTag(HasGunTag());
			Step();
			TestShown(TEXT("With both of them now"), &Heal);
		});

		It("don't wait for one there's no way to show", [this]()
		{
			UModularHint& Heal = MakeHint(TEXT("Heal"));
			UModularHint& Aim = MakeHint(TEXT("Aim"));
			CantShow.Add(&Heal);
			List({ &Heal, nullptr, &Aim });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			TestShown(TEXT("Without a key for the first"), &Aim);
		});
	});

	Describe("A hint something asks for", [this]()
	{
		It("shows at once, without Show After, and before it would come back", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Aim"));
			Hint.ShowAfter = 5.0f;
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Schedule->Ask(Hint);
			Step();
			TestShown(TEXT("Asked for the first time"), &Hint);

			Pass(20.0f);
			TestShown(TEXT("With its time up"), nullptr);
			Schedule->Ask(Hint);
			Step();
			TestShown(TEXT("Asked for again"), &Hint);
		});

		It("still needs its Show While, and isn't kept for later", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Swim"));
			Schedule->Ask(Hint);
			Pass(1.0f);
			TestShown(TEXT("Without a gun"), nullptr);
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			TestShown(TEXT("With one, later"), nullptr);
		});

		It("waits until there's somewhere to show it, such as a HUD that's made later", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Swim"));
			Hint.ShowWhile = FModularHintTags();
			bNowhere = true;
			Schedule->Ask(Hint);
			Pass(5.0f);
			TestShown(TEXT("With nowhere"), nullptr);
			bNowhere = false;
			Step();
			TestShown(TEXT("With somewhere"), &Hint);
		});

		It("isn't kept for later when there's no way to show it, such as with hints turned off", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Swim"));
			Hint.ShowWhile = FModularHintTags();
			CantShow.Add(&Hint);
			Schedule->Ask(Hint);
			Pass(1.0f);
			CantShow.Reset();
			Pass(5.0f);
			TestShown(TEXT("Once it could show again"), nullptr);
		});

		It("shows with an empty Show While, once each time", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Swim"));
			Hint.ShowWhile = FModularHintTags();
			Schedule->Ask(Hint);
			Step();
			TestShown(TEXT("Asked for"), &Hint);
			Pass(200.0f);
			TestEqual(TEXT("Times it showed"), TimesShown, 1);
			Schedule->Ask(Hint);
			Pass(200.0f);
			TestEqual(TEXT("Times it showed after another"), TimesShown, 2);
		});

		It("doesn't show again with Once, once the player has used its keys", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Aim"));
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			Use(Hint);
			Pass(1.0f);
			Schedule->Ask(Hint);
			Pass(1.0f);
			TestShown(TEXT("Asked for after that"), nullptr);
		});

		It("starts over each time without Once, so keys used before don't count", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Heal"));
			Hint.bOnce = false;
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			Use(Hint);
			Pass(1.0f);
			TestShown(TEXT("Once its key was used"), nullptr);

			Schedule->Ask(Hint);
			Pass(1.0f);
			TestShown(TEXT("Asked for in the same moment"), &Hint);
			Schedule->Ask(Hint);
			Pass(1.0f);
			TestShown(TEXT("Asked for while it shows"), &Hint);
			Use(Hint);
			TestShown(TEXT("Once its key was used again"), nullptr);
		});
	});

	Describe("A hint that's hidden", [this]()
	{
		It("goes at once, and waits as if its time were up", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Aim"));
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			Do([this, &Hint]() { Schedule->Hide(Hint); });
			TestShown(TEXT("At once"), nullptr);
			Pass(59.0f);
			TestShown(TEXT("Just before a minute is over"), nullptr);
			Pass(2.0f);
			TestShown(TEXT("After a minute"), &Hint);
		});

		It("is no longer asked for", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Swim"));
			Hint.ShowWhile = FModularHintTags();
			Schedule->Ask(Hint);
			Do([this, &Hint]() { Schedule->Hide(Hint); });
			Pass(5.0f);
			TestShown(TEXT("In the end"), nullptr);
		});
	});

	It("saves which hints are done, and nothing else, so the others still come after loading", [this]()
	{
		UModularHint& Aim = MakeHint(TEXT("Aim"));
		UModularHint& Light = MakeHint(TEXT("Light"));
		List({ &Aim, &Light });
		PlayerTags.AddTag(HasGunTag());
		Pass(1.0f);
		Use(Aim);
		Pass(1.0f);
		TestShown(TEXT("Before saving"), &Light);

		// As a save system does that writes all of a struct with the Save Game tick.
		TArray<uint8> Saved;
		FMemoryWriter Writer(Saved, /*bIsPersistent*/ true);
		FObjectAndNameAsStringProxyArchive Save(Writer, /*bInLoadIfFindFails*/ false);
		FModularHintSchedule::StaticStruct()->SerializeItem(Save, Schedule.Get(), nullptr);

		// The game starts again: the hints are listed as play begins, then the save is loaded.
		Schedule = MakeUnique<FModularHintSchedule>();
		GoneAt = 0.0f;
		List({ &Aim, &Light });
		FMemoryReader Reader(Saved, /*bIsPersistent*/ true);
		FObjectAndNameAsStringProxyArchive Load(Reader, /*bInLoadIfFindFails*/ false);
		FModularHintSchedule::StaticStruct()->SerializeItem(Load, Schedule.Get(), nullptr);
		TestShown(TEXT("Just loaded"), nullptr);
		Pass(1.0f);
		TestShown(TEXT("After loading"), &Light);
	});

	Describe("Hints turned off", [this]()
	{
		It("go at once, and come back as if nothing had been", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Aim"));
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			CantShow.Add(&Hint);
			Do([this]() { Schedule->HideShown(); });
			TestShown(TEXT("Turned off"), nullptr);
			Pass(5.0f);
			CantShow.Reset();
			Step();
			TestShown(TEXT("Turned on again"), &Hint);
		});

		It("still count the keys the player uses", [this]()
		{
			UModularHint& Hint = MakeHint(TEXT("Aim"));
			CantShow.Add(&Hint);
			List({ &Hint });
			PlayerTags.AddTag(HasGunTag());
			Pass(1.0f);
			Use(Hint);
			CantShow.Reset();
			Pass(200.0f);
			TestEqual(TEXT("Times it showed once they were on again"), TimesShown, 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
