#include "Projectiles/ModularProjectile.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/World.h"
#include "K2Node_CallFunction.h"
#include "K2Node_Event.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularProjectileTestWorld.h"
#include "ModularValidationTest.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponDelivery.h"
#include "Parts/ModularWeaponTrigger.h"

BEGIN_DEFINE_SPEC(FModularProjectileValidationSpec, "ModularWeapons.ProjectileValidation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularProjectileTestWorld> World;

	/** A weapon that launches projectiles, with nothing wrong, and what it's made of. */
	UModularWeaponDefinition* Weapon = nullptr;
	UModularWeaponAction_Attack* Attack = nullptr;
	UModularWeaponDelivery_Projectile* Delivery = nullptr;

	/** Makes it anew, with this trigger. */
	template <typename T>
	void MakeWellMade()
	{
		Weapon = &World->MakeLauncher(TEXT("Bow"));
		Attack = CastChecked<UModularWeaponAction_Attack>(Weapon->Actions[0]);
		Attack->Trigger = &World->MakePart<T>(*Attack);
		Delivery = CastChecked<UModularWeaponDelivery_Projectile>(Attack->Delivery);
	}

	/** Makes a Blueprint of the test's projectile that does something in one of its events. */
	TSubclassOf<AModularTestProjectile> MakeBlueprint(FName EventName);

	TArray<TStrongObjectPtr<UBlueprint>> Blueprints;
END_DEFINE_SPEC(FModularProjectileValidationSpec)

TSubclassOf<AModularTestProjectile> FModularProjectileValidationSpec::MakeBlueprint(FName EventName)
{
	const FName Name = MakeUniqueObjectName(GetTransientPackage(), UBlueprint::StaticClass(), TEXT("BP_TestProjectile"));
	UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(AModularTestProjectile::StaticClass(), GetTransientPackage(), Name, BPTYPE_Normal);
	Blueprints.Emplace(Blueprint);

	int32 NodePosition = 0;
	UEdGraph* Graph = Blueprint->UbergraphPages[0];
	UK2Node_Event* Event = FKismetEditorUtilities::AddDefaultEventNode(Blueprint, Graph, EventName, AModularProjectile::StaticClass(), NodePosition);
	checkf(Event, TEXT("A projectile has no event %s."), *EventName.ToString());

	// It's grayed out, like the events of a new Blueprint, until something is connected to it.
	Event->SetEnabledState(ENodeEnabledState::Enabled);
	FGraphNodeCreator<UK2Node_CallFunction> NodeCreator(*Graph);
	UK2Node_CallFunction* Call = NodeCreator.CreateNode(false);
	Call->SetFromFunction(AActor::StaticClass()->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(AActor, ForceNetUpdate)));
	NodeCreator.Finalize();
	Event->FindPinChecked(UEdGraphSchema_K2::PN_Then)->MakeLinkTo(Call->GetExecPin());

	FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::SkipGarbageCollection);
	return *Blueprint->GeneratedClass;
}

void FModularProjectileValidationSpec::Define()
{
	using namespace ModularValidationTest;

	BeforeEach([this]()
	{
		World = MakeUnique<FModularProjectileTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
		Blueprints.Reset();
	});

	Describe("An attack with a Projectile", [this]()
	{
		It("has nothing wrong when it's well made", [this]()
		{
			MakeWellMade<UModularWeaponTrigger_Charge>();
			Delivery->bChargeChangesSpeed = true;
			Delivery->Speed = 4000.0f;
			TestNothing(*this, TEXT("A bow"), *Weapon);

			FModularTestProjectileSettings Settings;
			Settings.WhenItHits = EModularProjectileImpact::Bounce;
			Settings.Explosion.Radius = 400.0f;
			Settings.Explosion.AfterSeconds = 3.0f;
			World->SetProjectiles(Settings);
			MakeWellMade<UModularWeaponTrigger_Press>();
			Attack->Costs.Add(&World->MakePart<UModularWeaponCost_UseUp>(*Attack));
			Attack->HitEffects.AddDefaulted_GetRef().Amount = 5.0f;
			Attack->HitEffects[1].Who = EModularHitWho::User;
			Delivery->UpwardAngle = 10.0f;
			TestNothing(*this, TEXT("A grenade that hurts its user less"), *Weapon);
		});

		It("needs a Projectile, a Count and a speed", [this]()
		{
			MakeWellMade<UModularWeaponTrigger_Press>();
			Delivery->Projectile.Reset();
			TestOneThing(*this, TEXT("Warning"), TEXT("Its Projectile is empty"), *Weapon);

			MakeWellMade<UModularWeaponTrigger_Press>();
			Delivery->Count = 0.0f;
			TestOneThing(*this, TEXT("Warning"), TEXT("Count is 0"), *Weapon);

			FModularTestProjectileSettings Settings;
			Settings.InitialSpeed = 0.0f;
			World->SetProjectiles(Settings);
			MakeWellMade<UModularWeaponTrigger_Press>();
			TestOneThing(*this, TEXT("Warning"), TEXT("Speed is 0"), *Weapon);
			Delivery->Speed = 1.0f;
			TestNothing(*this, TEXT("One that is only dropped"), *Weapon);
		});

		It("only changes its speed by charge with a trigger that charges", [this]()
		{
			MakeWellMade<UModularWeaponTrigger_Press>();
			Delivery->bChargeChangesSpeed = true;
			TestOneThing(*this, TEXT("Warning"), TEXT("Charge Changes Speed does nothing"), *Weapon);
			MakeWellMade<UModularWeaponTrigger_Hold>();
			Delivery->bChargeChangesSpeed = true;
			TestOneThing(*this, TEXT("Warning"), TEXT("Charge Changes Speed does nothing"), *Weapon);
			MakeWellMade<UModularWeaponTrigger_Burst>();
			Delivery->bChargeChangesSpeed = true;
			TestOneThing(*this, TEXT("Warning"), TEXT("Charge Changes Speed does nothing"), *Weapon);
		});

		It("needs something that sets its explosion off", [this]()
		{
			MakeWellMade<UModularWeaponTrigger_Press>();
			Delivery->ExplosionRadius = 300.0f;
			TestOneThing(*this, TEXT("Warning"), TEXT("Explosion Radius leaves the Hit Effects to the explosion"), *Weapon);

			FModularTestProjectileSettings Settings;
			Settings.WhenItHits = EModularProjectileImpact::Stick;
			Settings.Explosion.AfterSeconds = 3.0f;
			World->SetProjectiles(Settings);
			TestNothing(*this, TEXT("With After Seconds"), *Weapon);
			Settings.Explosion.AfterSeconds = 0.0f;
			Settings.Explosion.WhenNear = 200.0f;
			World->SetProjectiles(Settings);
			TestNothing(*this, TEXT("With When Near"), *Weapon);
			Settings.Explosion.WhenNear = 0.0f;
			Settings.WhenItHits = EModularProjectileImpact::Explode;
			World->SetProjectiles(Settings);
			TestNothing(*this, TEXT("With When It Hits on Explode"), *Weapon);
		});

		It("has no Hit cue, as the projectile has an Impact Cue of its own", [this]()
		{
			MakeWellMade<UModularWeaponTrigger_Press>();
			Attack->Cues.Hit = ModularTargetTestTags::Cue_Hit;
			TestOneThing(*this, TEXT("Warning"), TEXT("The Hit cue doesn't play for a Projectile"), *Weapon);
		});

		It("needs Hit Effects, unless the projectile's Blueprint does something itself, such as a smoke grenade", [this]()
		{
			MakeWellMade<UModularWeaponTrigger_Press>();
			Attack->HitEffects.Reset();
			TestOneThing(*this, TEXT("Warning"), TEXT("It has no Hit Effects"), *Weapon);
			for (const FName EventName : { TEXT("OnImpact"), TEXT("OnExploded") })
			{
				Delivery->Projectile = MakeBlueprint(EventName);
				TestNothing(*this, *FString::Printf(TEXT("One with %s"), *EventName.ToString()), *Weapon);
			}
		});

		It("can only do something to its user by an explosion", [this]()
		{
			MakeWellMade<UModularWeaponTrigger_Press>();
			Attack->HitEffects.AddDefaulted_GetRef().Amount = 5.0f;
			Attack->HitEffects[1].Who = EModularHitWho::User;
			TestOneThing(*this, TEXT("Warning"), TEXT("Hit Effect 1 is only for the user"), *Weapon);
		});
	});

	Describe("A projectile", [this]()
	{
		It("has nothing wrong when it's well made", [this]()
		{
			const AModularTestProjectile& Defaults = *GetDefault<AModularTestProjectile>();
			TestNothing(*this, TEXT("An arrow"), Defaults);

			FModularTestProjectileSettings Settings;
			Settings.WhenItHits = EModularProjectileImpact::Bounce;
			Settings.Explosion.Radius = 400.0f;
			Settings.Explosion.AfterSeconds = 3.0f;
			World->SetProjectiles(Settings);
			TestNothing(*this, TEXT("A grenade"), Defaults);

			Settings.Explosion.AfterSeconds = 0.0f;
			Settings.Explosion.WhenNear = 200.0f;
			World->SetProjectiles(Settings);
			TestNothing(*this, TEXT("A mine"), Defaults);
		});

		It("has a mesh without collision", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.bMeshCollides = true;
			World->SetProjectiles(Settings);
			TestOneThing(*this, TEXT("Warning"), TEXT("Its mesh Mesh has collision of its own"), *GetDefault<AModularTestProjectile>());

			// A Blueprint keeps its components elsewhere, and a mesh that a designer adds there has collision at first.
			Settings.bMeshCollides = false;
			World->SetProjectiles(Settings);
			const FName Name = MakeUniqueObjectName(GetTransientPackage(), UBlueprint::StaticClass(), TEXT("BP_TestArrow"));
			UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(AModularTestProjectile::StaticClass(), GetTransientPackage(), Name, BPTYPE_Normal);
			Blueprints.Emplace(Blueprint);
			Blueprint->SimpleConstructionScript->AddNode(Blueprint->SimpleConstructionScript->CreateNode(UStaticMeshComponent::StaticClass(), TEXT("Shaft")));
			FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::SkipGarbageCollection);
			TestOneThing(*this, TEXT("Warning"), TEXT("Its mesh Shaft has collision of its own"), *Blueprint->GeneratedClass->GetDefaultObject());
		});

		It("doesn't disappear before its explosion, unless its Blueprint does something else in On Impact", [this]()
		{
			struct FCase
			{
				float Radius;
				float AfterSeconds;
				float WhenNear;
			};
			for (const FCase& Case : { FCase{ 300.0f, 0.0f, 0.0f }, FCase{ 300.0f, 3.0f, 0.0f }, FCase{ 300.0f, 0.0f, 200.0f }, FCase{ 0.0f, 3.0f, 0.0f } })
			{
				FModularTestProjectileSettings Settings;
				Settings.Explosion.Radius = Case.Radius;
				Settings.Explosion.AfterSeconds = Case.AfterSeconds;
				Settings.Explosion.WhenNear = Case.WhenNear;
				World->SetProjectiles(Settings);
				TestOneThing(*this, TEXT("Warning"), TEXT("it's gone without its Explosion at the first thing it touches"), *GetDefault<AModularTestProjectile>());
			}

			FModularTestProjectileSettings Settings;
			Settings.Explosion.Radius = 300.0f;
			Settings.Explosion.AfterSeconds = 3.0f;
			World->SetProjectiles(Settings);
			TestNothing(*this, TEXT("One with On Impact"), *GetDefault<AModularTestProjectile>(MakeBlueprint(TEXT("OnImpact"))));
			TestOneThing(*this, TEXT("Warning"), TEXT("it's gone without its Explosion at the first thing it touches"), *GetDefault<AModularTestProjectile>(MakeBlueprint(TEXT("OnExploded"))));
		});

		It("gets a note when something sets off an explosion without a Radius", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.WhenItHits = EModularProjectileImpact::Explode;
			World->SetProjectiles(Settings);
			TestOneThing(*this, TEXT("Info"), TEXT("Its Explosion has a Radius of 0"), *GetDefault<AModularTestProjectile>());
		});

		It("gets a note when nothing sets off its explosion", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.WhenItHits = EModularProjectileImpact::Stick;
			Settings.Explosion.Radius = 300.0f;
			World->SetProjectiles(Settings);
			TestOneThing(*this, TEXT("Info"), TEXT("only a Blueprint that calls Explode sets that off"), *GetDefault<AModularTestProjectile>());
		});

		It("says so when it has no Hit Effects in the game, unless its Blueprint does something itself", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.WhenItHits = EModularProjectileImpact::Explode;
			Settings.Explosion.Radius = 300.0f;
			Settings.Explosion.AfterSeconds = 0.1f;
			World->SetProjectiles(Settings);
			AModularTestProjectile& Dud = World->Spawn(World->Eyes);
			UWorld& GameWorld = *Dud.GetWorld();
			AddExpectedMessagePlain(TEXT("has no Hit Effects, so it does nothing"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			Dud.Explode();

			const TSubclassOf<AModularTestProjectile> Smoke = MakeBlueprint(TEXT("OnExploded"));
			World->TakeTold();
			TestNotNull(TEXT("The smoke grenade"), GameWorld.SpawnActor<AModularTestProjectile>(Smoke));
			World->TickFor(0.5);
			TestEqual(TEXT("What the smoke grenade told"), World->TakeEvents(), TEXT("explodes at 200"));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
