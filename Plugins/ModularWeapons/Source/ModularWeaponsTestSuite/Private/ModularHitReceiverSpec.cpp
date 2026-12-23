#include "ModularHitReceiverComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "ModularDamageTestTypes.h"
#include "ModularDamageTestWorld.h"

BEGIN_DEFINE_SPEC(FModularHitReceiverSpec, "ModularDamage.HitReceiver", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** Gives an actor the mesh of a person that comes with Unreal, whose bones are named as its mannequin's. */
	UPrimitiveComponent& AddMesh(AActor& Actor)
	{
		USkeletalMeshComponent* Mesh = NewObject<USkeletalMeshComponent>(&Actor, TEXT("Mesh"));
		Mesh->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP.TutorialTPP")));
		Mesh->RegisterComponent();
		return *Mesh;
	}

	/** Tests the hit zone of a place, and what it multiplies amounts by. */
	void TestZone(const FString& What, const UModularHitReceiverComponent& Receiver, const FHitResult& HitResult, FGameplayTag Zone, float ZoneMultiplier)
	{
		float Multiplier = 0.0f;
		TestEqual(What, Receiver.GetHitZone(HitResult, Multiplier).ToString(), Zone.ToString());
		TestEqual(What + TEXT(", its multiplier"), Multiplier, ZoneMultiplier, 0.001f);
	}

	TUniquePtr<FModularDamageTestWorld> World;
END_DEFINE_SPEC(FModularHitReceiverSpec)

void FModularHitReceiverSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FModularDamageTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("A hit zone", [this]()
	{
		It("takes in its bones, and every bone under them, until another zone's bone takes over", [this]()
		{
			AActor& Target = World->AddActor();
			UPrimitiveComponent& Mesh = AddMesh(Target);
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Target, {
				World->MakeZone(ModularDamageTestTags::Zone_Body, 0.5f, { TEXT("pelvis") }, {}),
				World->MakeZone(ModularDamageTestTags::Zone_Head, 2.0f, { TEXT("neck_01") }, {})
			});

			TestZone(TEXT("The neck"), Receiver, World->MakeRay(Mesh, 0.0f, TEXT("neck_01")), ModularDamageTestTags::Zone_Head, 2.0f);
			TestZone(TEXT("The head, under the neck"), Receiver, World->MakeRay(Mesh, 0.0f, TEXT("head")), ModularDamageTestTags::Zone_Head, 2.0f);
			TestZone(TEXT("A foot, far under the pelvis"), Receiver, World->MakeRay(Mesh, 0.0f, TEXT("foot_l")), ModularDamageTestTags::Zone_Body, 0.5f);
			TestZone(TEXT("The root, above both"), Receiver, World->MakeRay(Mesh, 0.0f, TEXT("root")), FGameplayTag(), 1.0f);
			TestZone(TEXT("No bone"), Receiver, World->MakeRay(Mesh), FGameplayTag(), 1.0f);
			TestZone(TEXT("No place at all"), Receiver, FHitResult(), FGameplayTag(), 1.0f);
		});

		It("takes in its components by name or by tag, whatever bone was hit", [this]()
		{
			AActor& Target = World->AddActor();
			UPrimitiveComponent& Mesh = AddMesh(Target);
			UPrimitiveComponent& Helmet = World->AddBox(Target, FVector::ZeroVector, FVector(20.0));
			Helmet.ComponentTags.Add(TEXT("Metal"));
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Target, {
				World->MakeZone(ModularDamageTestTags::Zone_Head, 2.0f, { TEXT("head") }, { TEXT("Metal") }),
				World->MakeZone(ModularDamageTestTags::Zone_Body, 0.5f, {}, { TEXT("Mesh") })
			});

			TestZone(TEXT("A helmet, by its tag"), Receiver, World->MakeRay(Helmet), ModularDamageTestTags::Zone_Head, 2.0f);
			TestZone(TEXT("The mesh, by its name, although its head was hit"), Receiver, World->MakeRay(Mesh, 0.0f, TEXT("head")), ModularDamageTestTags::Zone_Body, 0.5f);
		});

		It("doesn't take in another actor's component of the same name", [this]()
		{
			AActor& Target = World->AddActor();
			AActor& Arrow = World->AddActor();
			UPrimitiveComponent& Head = World->AddBox(Target, FVector::ZeroVector, FVector(20.0), TEXT("BlockAllDynamic"), TEXT("Head"));
			UPrimitiveComponent& ArrowHead = World->AddBox(Arrow, FVector::ZeroVector, FVector(5.0), TEXT("BlockAllDynamic"), TEXT("Head"));
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Target, { World->MakeZone(ModularDamageTestTags::Zone_Head, 2.0f, {}, { TEXT("Head") }) });

			TestZone(TEXT("The target's head"), Receiver, World->MakeRay(Head), ModularDamageTestTags::Zone_Head, 2.0f);
			TestZone(TEXT("The head of an arrow in the target"), Receiver, World->MakeRay(ArrowHead), FGameplayTag(), 1.0f);
		});
	});

	Describe("On Begin Play", [this]()
	{
		It("warns about a bone that none of the meshes has", [this]()
		{
			AActor& Target = World->AddActor();
			AddMesh(Target);
			AddExpectedMessagePlain(TEXT("names the bone Tail, but none of its skeletal meshes has one"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			World->AddReceiver(Target, { World->MakeZone(ModularDamageTestTags::Zone_Head, 2.0f, { TEXT("head"), TEXT("Tail") }, {}) });
		});

		It("warns about a bone no hit can name, as neither it nor one under it has a physics body", [this]()
		{
			AActor& Target = World->AddActor();
			AddMesh(Target);
			AddExpectedMessagePlain(TEXT("names the bone index_03_l, but the mesh's Physics Asset has no body on it or under it"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			World->AddReceiver(Target, { World->MakeZone(ModularDamageTestTags::Zone_Body, 2.0f, { TEXT("spine_01"), TEXT("index_03_l") }, {}) });
		});

		It("warns about a second Hit Receiver, as only the first is asked", [this]()
		{
			AActor& Target = World->AddCharacter();
			const UModularTestHitReceiver& First = World->AddReceiver(Target);
			AddExpectedMessagePlain(TEXT("has more than one Hit Receiver, and only the first is asked about hits"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			World->AddReceiver(Target);
			TestTrue(TEXT("The first is the one that is found"), UModularHitReceiverComponent::FindHitReceiver(&Target) == &First);
		});

		It("says nothing about bones without a mesh to look at", [this]()
		{
			World->AddReceiver(World->AddActor(), { World->MakeZone(ModularDamageTestTags::Zone_Head, 2.0f, { TEXT("Tail") }, {}) });
		});
	});

#if WITH_EDITOR
	Describe("Data validation", [this]()
	{
		It("warns about a zone without a tag, one without a place, and a name in two zones", [this]()
		{
			UModularTestHitReceiver* Receiver = NewObject<UModularTestHitReceiver>(GetTransientPackage());
			Receiver->SetHitZones({
				World->MakeZone(FGameplayTag(), 2.0f, { TEXT("head") }, { TEXT("Helmet") }),
				World->MakeZone(ModularDamageTestTags::Zone_Body, 1.0f, {}, {}),
				World->MakeZone(ModularDamageTestTags::Zone_Head, 2.0f, { TEXT("neck"), TEXT("head") }, { TEXT("Helmet") })
			});

			FDataValidationContext Context;
			Receiver->IsDataValid(Context);
			TArray<FText> Warnings;
			TArray<FText> Errors;
			Context.SplitIssues(Warnings, Errors);
			TestEqual(TEXT("Errors"), Errors.Num(), 0);
			if (TestEqual(TEXT("Warnings"), Warnings.Num(), 4))
			{
				TestTrue(TEXT("The first zone has no tag"), Warnings[0].ToString().StartsWith(TEXT("Hit Zone 0 has no tag")));
				TestTrue(TEXT("The body has no place"), Warnings[1].ToString().StartsWith(TEXT("Hit.Test.Zone.Body has no Bones and no Components")));
				TestTrue(TEXT("Two zones name the head"), Warnings[2].ToString().StartsWith(TEXT("Hit Zone 0 and Hit.Test.Zone.Head both name head")));
				TestTrue(TEXT("Two zones name the helmet"), Warnings[3].ToString().StartsWith(TEXT("Hit Zone 0 and Hit.Test.Zone.Head both name Helmet")));
			}
		});

		It("has nothing to say about zones that are set up well", [this]()
		{
			UModularTestHitReceiver* Receiver = NewObject<UModularTestHitReceiver>(GetTransientPackage());
			Receiver->SetHitZones({
				World->MakeZone(ModularDamageTestTags::Zone_Body, 1.0f, { TEXT("pelvis") }, {}),
				World->MakeZone(ModularDamageTestTags::Zone_Head, 2.0f, { TEXT("head") }, { TEXT("Helmet") })
			});

			FDataValidationContext Context;
			TestTrue(TEXT("It's valid"), Receiver->IsDataValid(Context) == EDataValidationResult::Valid);
			TestEqual(TEXT("Warnings and errors"), Context.GetIssues().Num(), 0);
		});
	});
#endif // WITH_EDITOR
}

#endif // WITH_DEV_AUTOMATION_TESTS
