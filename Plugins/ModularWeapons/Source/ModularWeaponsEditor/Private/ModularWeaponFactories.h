#pragma once

#include "CoreMinimal.h"

#include "Factories/Factory.h"

#include "ModularWeaponFactories.generated.h"

class UModularWeaponDefinition;


/**
 * Lists a starting point for a weapon asset in the Content Browser's Add menu, under Weapons.
 * It fills in the parts and usual numbers of that kind of weapon. A tag of the project, such as Item.Stat.Damage, is filled in when the project
 * has one with that name. Data validation says what's left to pick.
 */
UCLASS(Abstract)
class UModularWeaponFactory : public UFactory
{
	GENERATED_BODY()

public:
	UModularWeaponFactory();

	//~ Begin UFactory Interface
	virtual UObject* FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn) override;
	virtual FText GetDisplayName() const override { return DisplayName; }
	virtual FText GetToolTip() const override { return ToolTip; }
	virtual uint32 GetMenuCategories() const override;
	//~ End UFactory Interface

protected:
	virtual void SetUp(UModularWeaponDefinition& Weapon) const {}

	FText DisplayName;
	FText ToolTip;
};


UCLASS()
class UModularWeaponFactory_Gun : public UModularWeaponFactory
{
	GENERATED_BODY()

public:
	UModularWeaponFactory_Gun();

protected:
	virtual void SetUp(UModularWeaponDefinition& Weapon) const override;
};


UCLASS()
class UModularWeaponFactory_Shotgun : public UModularWeaponFactory
{
	GENERATED_BODY()

public:
	UModularWeaponFactory_Shotgun();

protected:
	virtual void SetUp(UModularWeaponDefinition& Weapon) const override;
};


UCLASS()
class UModularWeaponFactory_Bow : public UModularWeaponFactory
{
	GENERATED_BODY()

public:
	UModularWeaponFactory_Bow();

protected:
	virtual void SetUp(UModularWeaponDefinition& Weapon) const override;
};


UCLASS()
class UModularWeaponFactory_Melee : public UModularWeaponFactory
{
	GENERATED_BODY()

public:
	UModularWeaponFactory_Melee();

protected:
	virtual void SetUp(UModularWeaponDefinition& Weapon) const override;
};


UCLASS()
class UModularWeaponFactory_Thrown : public UModularWeaponFactory
{
	GENERATED_BODY()

public:
	UModularWeaponFactory_Thrown();

protected:
	virtual void SetUp(UModularWeaponDefinition& Weapon) const override;
};


UCLASS()
class UModularWeaponFactory_Empty : public UModularWeaponFactory
{
	GENERATED_BODY()

public:
	UModularWeaponFactory_Empty();
};
