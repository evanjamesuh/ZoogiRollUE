#pragma once
// Oct 31 (Evan: "I don't want a card system. I'd rather a P5 arrangement like this" + "I don't wanna see cards, decor, graveyard ...
// the red/black that appear on screen, comment bubbles appear, the actions tied to the player like that I can just tap easily").
// P5-STYLE COMMAND MENU for the human's turn in the turn-based modes (Classic, 2v2, Story missions): slanted red / black / white
// command plates fanned around the active Zoogi (projected from the world every frame), one tap = do it:
//   ATTACK (aim the normal shot) / SKILL (the old card effects as skills with an SP = card-energy cost, text rows only) / GUARD /
//   ITEM / SUPERPOWER / SHOWTIME (Awaken when the charge is full, with a SHOWTIME splash).
// Plus a jagged speech bubble from a portrait, the target name tag and a party strip (portraits, score, SP). No card hand, deck,
// discard or graveyard is drawn while it is on. The card system still runs underneath (skills = MenuAction CardPlay).
// Self-contained viewport overlay (ZoogiP5Command.cpp: own ticker, no game-mode hooks). Keys 1-6 / Esc (back).
//   -ZoogiOldCards (or -ZoogiCardHandUI / -ZoogiOldMenu) = the previous card UI.  -ZoogiP5CmdTest = scripted capture run.
#include "CoreMinimal.h"

class AZoogiGameMode;
class AZoogiBall; // b318

namespace ZoogiP5Cmd
{
	/** The P5 command menu replaces every card visual (default on with the P5 style). */
	ZOOGIROLL_API bool On();
	/** True while the command menu is on screen (other HUD bits can step aside). */
	ZOOGIROLL_API bool Showing();
	/** b77 (Evan: "selecting skill buttons should not move the player camera - taps pass through the menu"): a menu press is
	 *  held (or just ended) - the game ignores that touch */
	ZOOGIROLL_API bool InputBlocked();
	/** Oct 31 b46 (Evan): tapping the locked target again cancels the launch - bring the command menu back for this turn. */
	ZOOGIROLL_API void Reopen();
	/** b67 (Evan): cancelling a skill target pick brings the menu back on the SKILL list so another skill can be chosen. */
	ZOOGIROLL_API void BackToSkills();
	/** b79 (Evan: "after FIRE the skill menu should hide to the SKILL button so people can see the effect"): fold to the SKILL button */
	ZOOGIROLL_API void ToSkillButton();
	/** b67 (Evan: "the CPU must play as a real person would"): the CPU's turn opens the same command menu, its cursor walks
	 *  SKILL -> its cards -> ATTACK, then its skills go through the target pick. True while that is on screen (the CPU waits to aim).
	 *  -ZoogiCpuInstant = the old instant CPU. */
	ZOOGIROLL_API bool CpuHold(AZoogiGameMode* G);
	/** b318: a mid-roll action (IMPULSE, a CPU skill) - keep this Zoogi's roll speed and reopen the REACTION pause after it (b279 path) */
	ZOOGIROLL_API void KeepRoll(AZoogiGameMode* G, AZoogiBall* B);
	/** b366 (Evan: "Guard should be visible and selectable during rolls"): the GUARD pad shown while any Zoogi rolls.
	 *  0 = hidden, 1 = shown but not ready (SP / already set), 2 = ready. -ZoogiNoRollGuard = off. */
	ZOOGIROLL_API int32 RollGuardState(AZoogiGameMode* G);
	/** b409 (Evan: "if I choose to activate wall I want to see it rise during the pause"): true while a WALL cast in the REACTION pause
	 *  is shown rising - the world runs (time 1) and every marble is held in place; then the pause carries on. -ZoogiNoWallShow = off. */
	ZOOGIROLL_API bool WallShowOn(AZoogiGameMode* G);
	/** b366: press it - the human's GUARD (ice wall / sapphire wall pick, 2 SP on FIRE, or a GUARD card). */
	ZOOGIROLL_API bool RollGuardPress(AZoogiGameMode* G);
	/** b400 (Evan): Chapter 9 SUPERPOWER - several selected skills open the SKILL list, one fires straight away. False = not handled. */
	ZOOGIROLL_API bool Ch9Superpower(AZoogiGameMode* G);
	/** b400: Chapter 9 and the human has selected skills in hand (the SUPERPOWER button lights) */
	ZOOGIROLL_API bool Ch9HasSkills(AZoogiGameMode* G);
	/** b401 (Evan): ITEM is its own rectangular button beside the MENU button. 0 = hidden, 1 = shown but nothing to use, 2 = ready */
	ZOOGIROLL_API int32 ItemButtonState(AZoogiGameMode* G);
	/** b401: the ITEM button was pressed - the command menu opens on the item list */
	ZOOGIROLL_API bool OpenItems(AZoogiGameMode* G);
}
