#include "ModularUIGameplayTags.h"

namespace ModularUIGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_Layer_Game, "UI.Layer.Game", "The layer under the rest: the HUD and what the player plays through.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_Layer_GameMenu, "UI.Layer.GameMenu", "Menus that belong to play, such as an inventory or a map.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_Layer_Menu, "UI.Layer.Menu", "Menus over the game, such as the pause menu or settings.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_Layer_Modal, "UI.Layer.Modal", "The top layer: popups that must be answered, such as context menus and dialogs.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_Message, "UI.Message", "Message channels. A message feed shows the channels it lists, and their children.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_Message_Hint, "UI.Message.Hint", "Which key does what, one at a time, such as a key's icon and \"Reload\". A Modular Hint Component sends its hints here.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_Message_Notice, "UI.Message.Notice", "A short line on what just happened, or why it didn't, such as \"It's locked.\"");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_Message_Pickup, "UI.Message.Pickup", "What the player picked up, several at once, each going by itself.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_Message_Objective, "UI.Message.Objective", "What the player has to do next, one at a time, such as \"Find a way out\".");
}
