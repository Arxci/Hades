#pragma once

#include "CoreMinimal.h"

#include "Subsystems/GameInstanceSubsystem.h"

#include "ModularUINavigationSubsystem.generated.h"

/**
 * Sets up how keys move focus around the UI while the game runs, as Project Settings > Plugins > Modular UI > Navigation says, such as
 * no Tab navigation so Tab is free for the game. It adjusts the setup already in place, such as one a project gave more keys, rather than
 * replacing it, and only for keys pressed in the game: while the game plays in the editor, the editor's panels keep the setup they had. Puts
 * that setup back once the last game ends, as the editor shares it. Does nothing while every Navigation setting is left on.
 * As the first game starts, it also says in the log when Project Settings > Engine > User Interface > Render Focus Rule isn't Never, as
 * Slate's focus rectangle would then show beside the highlight.
 */
UCLASS()
class MODULARUI_API UModularUINavigationSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	//~ Begin USubsystem Interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	//~ End USubsystem Interface

private:
	/** This game uses Modular UI's navigation setup, shared by every game running, until it ends. */
	bool bUsesNavigationConfig = false;
};
