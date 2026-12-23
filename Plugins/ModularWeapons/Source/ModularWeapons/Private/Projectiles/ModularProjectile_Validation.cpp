#include "Projectiles/ModularProjectile.h"

#if WITH_EDITOR

#include "Components/MeshComponent.h"
#include "Engine/SimpleConstructionScript.h"
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "ModularProjectile"


bool AModularProjectile::HasFuse() const
{
	return WhenItHits == EModularProjectileImpact::Explode || Explosion.AfterSeconds > 0.0f || Explosion.WhenNear > 0.0f;
}

EDataValidationResult AModularProjectile::IsDataValid(FDataValidationContext& Context) const
{
	// For its class. One in a level has the same.
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		const bool bAnswersImpact = GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(AModularProjectile, OnImpact));
		if (WhenItHits == EModularProjectileImpact::Disappear && (HasFuse() || Explosion.Radius > 0.0f) && !bAnswersImpact)
		{
			Context.AddWarning(LOCTEXT("ExplosionTooLate", "Its When It Hits is Disappear, so it's gone without its Explosion at the first thing it touches, the floor included. Set When It Hits to Explode, or to Stick or Bounce for After Seconds, When Near or a Blueprint to set it off. To do something else then, use the event On Impact."));
		}
		// The others can be meant, so they're only said.
		else if (HasFuse() && Explosion.Radius <= 0.0f)
		{
			Context.AddMessage(EMessageSeverity::Info, LOCTEXT("ExplosionWithoutRadius", "Its Explosion has a Radius of 0, so it only explodes for a weapon that sets Explosion Radius on its Projectile delivery. For any other, set the Radius."));
		}
		else if (!HasFuse() && Explosion.Radius > 0.0f)
		{
			Context.AddMessage(EMessageSeverity::Info, LOCTEXT("ExplosionWithoutFuse", "Its Explosion has a Radius, so only the explosion does its Hit Effects, and only a Blueprint that calls Explode sets that off, or, for one that sticks, the loss of what it's in. For anything else, set When It Hits to Explode, or set After Seconds or When Near."));
		}

		ForEachComponentOfActorClassDefault<UMeshComponent>(GetClass(), [&Context](const UMeshComponent* Mesh)
		{
			if (Mesh->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
			{
				FString Name = Mesh->GetName();
				Name.RemoveFromEnd(USimpleConstructionScript::ComponentTemplateNameSuffix);
				Context.AddWarning(FText::Format(LOCTEXT("MeshWithCollision", "Its mesh {0} has collision of its own, which others bump into and the projectile doesn't hit with. Set its Collision Presets to NoCollision, as Collision is there for that."), FText::FromString(Name)));
			}
			return true;
		});
	}

	return CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
}

#undef LOCTEXT_NAMESPACE

#endif // WITH_EDITOR
