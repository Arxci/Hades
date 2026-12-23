#pragma once

#include "CoreMinimal.h"

#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"

#include "ModularHitTypes.h"

#include "ModularHitReceiverComponent.generated.h"

class AActor;
class UModularHitReceiverComponent;
class UPrimitiveComponent;


/** A part of a target where hits count for more or less, such as a head or a breastplate. */
USTRUCT(BlueprintType)
struct MODULARDAMAGE_API FModularHitZone
{
	GENERATED_BODY()

	/** Names the zone, such as Hit.Zone.Head, for bonuses and reactions that only count there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit Zone")
	FGameplayTag Zone;

	/** The zone's bones, such as head. Every bone under one of them is in the zone too, until another zone's bone takes over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit Zone")
	TArray<FName> Bones;

	/**
	 * The zone's components, by name or component tag, such as a helmet's mesh. One that comes from C++ has its name in brackets, such as
	 * CharacterMesh0 for a Character's Mesh. Only the actor's own count, not those of an actor it carries. They come before Bones.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit Zone")
	TArray<FName> Components;

	/** Multiplies the amounts of a hit that lands here, such as 2 for a head or 0.5 for armor. 0 takes all of them away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit Zone", meta = (ClampMin = "0"))
	float Multiplier = 1.0f;
};


DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FModularHitReceivedSignature, UModularHitReceiverComponent*, Receiver, const FModularHit&, Hit);


/**
 * Lets an actor have hit zones, change or refuse a hit, and react to one. Optional: whoever has an ability system can be hit without it.
 * An actor without an ability system needs it to be hit at all, such as a window, a barrel or soil. Effects do nothing there, so react to
 * On Hit Received.
 */
UCLASS(Blueprintable, ClassGroup = (Damage), meta = (BlueprintSpawnableComponent))
class MODULARDAMAGE_API UModularHitReceiverComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UModularHitReceiverComponent();

	UFUNCTION(BlueprintPure, Category = "Hits", meta = (DefaultToSelf = "Actor"))
	static UModularHitReceiverComponent* FindHitReceiver(const AActor* Actor);

	/** The zone of Hit Zones a place on the actor is in, and what it multiplies amounts by. Empty and 1 outside every zone. */
	UFUNCTION(BlueprintPure, Category = "Hits")
	FGameplayTag GetHitZone(const FHitResult& HitResult, float& Multiplier) const;

	/**
	 * Asked before a hit does anything, with every amount worked out. Change the hit, such as with Scale Hit Damage for a block or a shield, or
	 * return false to refuse it, such as for a parry: then no effect is applied and On Hit Received doesn't fire. Takes every hit as it is
	 * unless overridden.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Hits", meta = (BlueprintProtected = "true"))
	bool ModifyHit(UPARAM(ref) FModularHit& Hit);

	/**
	 * A hit landed, just after its effects were applied: once for each hit, however many rays it has. For a sound, a flinch, or breaking a
	 * window. Doesn't fire when one of its effects destroyed the actor.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Hits")
	FModularHitReceivedSignature OnHitReceived;

	/** Whether one of Hit Zones names a component of the actor. */
	bool IsInHitZone(const UPrimitiveComponent& Component) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

protected:
	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	//~ End UActorComponent Interface

	/** Where hits count for more or less. A hit outside every zone counts as it is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hits", meta = (TitleProperty = "Zone"))
	TArray<FModularHitZone> HitZones;
};
