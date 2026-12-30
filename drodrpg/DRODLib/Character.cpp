// $Id: Character.cpp 10219 2012-05-21 13:18:56Z mrimer $

/* ***** BEGIN LICENSE BLOCK *****
 * Version: MPL 1.1
 *
 * The contents of this file are subject to the Mozilla Public License Version
 * 1.1 (the "License"); you may not use this file except in compliance with
 * the License. You may obtain a copy of the License at
 * http://www.mozilla.org/MPL/
 *
 * Software distributed under the License is distributed on an "AS IS" basis,
 * WITHOUT WARRANTY OF ANY KIND, either express or implied. See the License
 * for the specific language governing rights and limitations under the
 * License.
 *
 * The Original Code is Deadly Rooms of Death.
 *
 * The Initial Developer of the Original Code is
 * Caravel Software.
 * Portions created by the Initial Developer are Copyright (C) 1995, 1996,
 * 1997, 2000, 2001, 2002, 2005 Caravel Software. All Rights Reserved.
 *
 * Contributor(s):
 *
 * ***** END LICENSE BLOCK ***** */

#ifdef WIN32
#pragma warning(disable:4786)
#endif

#include "Character.h"
#include "BuildUtil.h"
#include "Combat.h"
#include "Db.h"
#include "DbHolds.h"
#include "EvilEye.h"
#include "Phoenix.h"
#include "Swordsman.h"
#include "../Texts/MIDs.h"

#include <BackEndLib/Base64.h>
#include <BackEndLib/Ports.h>
#include <BackEndLib/Files.h>

//*****************************************************************************
#define NO_LABEL (-1)

#define NO_OVERRIDE (UINT(-9999))

const UINT MAX_ANSWERS = 9;

//Literals used to query and store values for the NPC in the packed vars object.
//DO NOT CHANGE
#define commandStr "Commands"
#define idStr "id"
#define initialIdStr "initialId"
#define numCommandsStr "NumCommands"
#define scriptIDstr "ScriptID"
#define startLineStr "StartLine"
#define scriptDoneStr "ScriptDone"
#define visibleStr "visible"
#define equipTypeStr "equipType"
#define jumpStackStr "jumpStack"

#define EachAttackStr "EachAttack"
#define EachDefendStr "EachDefend"
#define EachUseStr "EachUse"
#define EachVictoryStr "EachVictory"

#define ParamXStr "XParam"
#define ParamYStr "YParam"
#define ParamWStr "WParam"
#define ParamHStr "HParam"
#define ParamFStr "FParam"

#define MonsterHPMultStr "MonsterHPMultiplier"
#define MonsterATKMultStr "MonsterATKMultiplier"
#define MonsterDEFMultStr "MonsterDEFMultiplier"
#define MonsterGRMultStr "MonsterGRMultiplier"
#define MonsterXPMultStr "MonsterXPMultiplier"

#define ItemMultStr "ItemMultiplier"
#define ItemHPMultStr "ItemHPMultiplier"
#define ItemATKMultStr "ItemATKMultiplier"
#define ItemDEFMultStr "ItemDEFMultiplier"
#define ItemGRMultStr "ItemGRMultiplier"
#define ItemShovelMultStr "ItemShovelMultiplier"

#define SpawnTypeStr "SpawnType"
#define WeaknessStr "Weakness"
#define TooltipStr "Tooltip"

#define TurnDelayStr "TurnDelay"
#define XRelStr "XRel"
#define YRelStr "YRel"
#define MovingRelativeStr "MovingRel"
#define ExitRoomOStr "ExitO"
#define VulnerableStr "Vulnerable"
#define MissionCriticalStr "MissCrit"
#define SafeToPlayerStr "SafeToPlayer"
#define SwordSafeToPlayerStr "SwSafeToPlayer"
#define DefeatedStr "Defeated"
#define ShowStatChangesStr "SStatChanges"
#define InvisibleInspectableStr "InvisibleInspectable"
#define SwordStr "Sword"
#define RestartScriptOnEntranceStr "RestartOnEntrance"
#define GlobalStr "Global"
#define ExecuteScriptOnCombatStr "ESOC"

#define AttackAdjacentStr "AttackAdj"
#define AttackInFrontStr "AttackInFront"
#define AttackInFrontWhenBackIsTurnedStr "AttackInFrontWhenBackIsTurned"
#define FaceTargetStr "FaceTarget"
#define RayGunStr "RayGun"
#define RayBlockingStr "RayBlocking"
#define SurprisedFromBehindStr "SurprisedFromBehind"
#define FaceAwayFromTargetStr "FaceAwayFromTarget"
#define GoblinWeaknessStr "GoblinWeakness"
#define SerpentWeaknessStr "SerpentWeakness"
#define MetalStr "Metal"
#define LuckyGRStr "Lucky"
#define LuckyXPStr "LuckyXP"
#define BriarStr "Briar"
#define NoEnemyDefenseStr "NoEnemyDEF"
#define AttackFirstStr "AttackFirst"
#define AttackLastStr "AttackLast"
#define MovementIQStr "MoveIQ"
#define DropTrapdoorsStr "DropTrapdoors"
#define MoveIntoSwordsStr "MoveIntoSwords"
#define PushObjectsStr "PushObjects"
#define SpawnEggsStr "SpawnEggs"
#define RemovesSwordStr "RemovesSword"
#define ExplosiveKegSafeStr "ExplosiveSafe"
#define CutTarAnywhereStr "CutTarAnywhere"
#define MovementTypeStr "MovementType"
#define WallMirrorSafeStr "WallMirrorSafe"
#define HotTileImmuneStr "HotTileImmune"
#define FiretrapImmuneStr "FiretrapImmune"
#define MistImmuneStr "MistImmune"
#define WallDwellingStr "WallDwelling"

#define SKIP_WHITESPACE(str, index) while (iswspace(str[index])) ++index

//*****************************************************************************
inline bool isVarCharValid(WCHAR wc)
{
	return iswalnum(wc) || wc == W_t('_');
}

void LogParseError(const WCHAR* pwStr, const char* message)
{
	CFiles f;
	string str = UnicodeToUTF8(pwStr);
	str += ": ";
	str += message;
	f.AppendErrorLog(str.c_str());
}

//*****************************************************************************
inline bool multWithClamp(int& val, const int operand)
//Multiplies two integers, ensuring the product doesn't overflow.
//
//Returns: false if actual result can't be given (i.e. value overflowed), otherwise true
{
	const double newVal = (double)val * operand;
	if (newVal > INT_MAX)
	{
		val = INT_MAX;
		return false;
	}
	if (newVal < INT_MIN)
	{
		val = INT_MIN;
		return false;
	}
	val *= operand;
	return true;
}

//*****************************************************************************
inline bool bCommandHasData(const UINT eCommand)
//Returns: whether this script command has a data record attached to it
{
	switch (eCommand)
	{
		case CCharacterCommand::CC_AmbientSound:
		case CCharacterCommand::CC_AmbientSoundAt:
		case CCharacterCommand::CC_PlayVideo:
		case CCharacterCommand::CC_SetMusic:
		case CCharacterCommand::CC_ImageOverlay:
		case CCharacterCommand::CC_WorldMapMusic:
		case CCharacterCommand::CC_WorldMapImage:
			return true;
		default:
			return false;
	}
}

std::function<bool(int, int)> getComparator(ScriptVars::Comp comparison) {
	switch (comparison) {
	case ScriptVars::Equals:
	default:
		return [](int lhs, int rhs) { return lhs == rhs; };
	case ScriptVars::Greater:
		return [](int lhs, int rhs) { return lhs > rhs; };
	case ScriptVars::Less:
		return [](int lhs, int rhs) { return lhs < rhs; };
	case ScriptVars::GreaterThanOrEqual:
		return [](int lhs, int rhs) { return lhs >= rhs; };
	case ScriptVars::LessThanOrEqual:
		return [](int lhs, int rhs) { return lhs <= rhs; };
	case ScriptVars::Inequal:
		return [](int lhs, int rhs) { return lhs != rhs; };
	}
}

//
//Public methods.
//

//*****************************************************************************
CCharacter::CCharacter(
//Constructor.
//
//Params:
	CCurrentGame *pSetCurrentGame)   //(in)   If NULL (default) then
									//    class can only be used for
									//    accessing data, and not
									//    for game processing.
	: CPlayerDouble(M_CHARACTER, pSetCurrentGame,
			9999)   //put last in process sequence so all cue events will have
					  //occurred and can be detected by the time Process() is called
	, pCustomChar(NULL)
	, dwScriptID(0)
	, wIdentity(M_NONE)
	, wInitialIdentity(M_NONE)
	, wLogicalIdentity(M_NONE)
	, bVisible(false)
	, bInvisibleInspectable(false) , bHideDefaultDescriptions(false)
	, bScriptDone(false), bReplaced(false), bGlobal(false)
	, bYesNoQuestion(false)
	, bPlayerTouchedMe(false)
	, bAttacked(false)
	, equipType(ScriptFlag::NotEquipment)
	, movementIQ(SmartDiagonalOnly)
	, bMovementChanged(false)
	, worldMapID(0)

	, wCurrentCommandIndex(0)
	, wTurnDelay(0)
	, wLastSO(NO_ORIENTATION), wSO(NO_ORIENTATION)
	, wXRel(0), wYRel(0)
	, bMovingRelative(false)
	, wExitingRoomO(NO_ORIENTATION)

	, bVulnerable(true)
	, bMissionCritical(false)
	, bSafeToPlayer(false)
	, bSwordSafeToPlayer(false)
	, bDefeated(false)
	, bShowStatChanges(true)
	, bGhostImage(false)
	, bRestartScriptOnRoomEntrance(false)
	, bExecuteScriptOnCombat(true)

	, bAttackAdjacent(false)
	, bAttackInFront(false)
	, bAttackInFrontWhenBackIsTurned(false)
	, bFaceAwayFromTarget(false)
	, bFaceTarget(false)
	, bHasRayGun(false)
	, bHasRayBlocking(false)
	, bSurprisedFromBehind(false)
	, bGoblinWeakness(false)
	, bSerpentWeakness(false)
	, bMetal(false), bLuckyGR(false), bLuckyXP(false), bBriar(false), bNoEnemyDEF(false)
	, bAttackFirst(false), bAttackLast(false)
	, bDropTrapdoors(false), bMoveIntoSwords(false), bPushObjects(false), bSpawnEggs(false)
	, bRemovesSword(false) , bExplosiveSafe(false), bMinimapTreasure(false), bCutTarAnywhere(false)
	, bWallMirrorSafe(false), bHotTileImmune(false), bFiretrapImmune(false), bMistImmune(false)
	, bWallDwelling(false)

	, wJumpLabel(0)
	, bWaitingForCueEvent(false)
	, bIfBlock(false)
	, bIfConditionFailed(false)
	, bIfNot(false)
	, eachAttackLabelIndex(NO_LABEL), eachDefendLabelIndex(NO_LABEL), eachUseLabelIndex(NO_LABEL)
	, eachVictoryLabelIndex(NO_LABEL)
	, bIsDefaultScript(false)
	, customSpeechColor(0)
	, wLastSpeechLineNumber(0)

	, sword(NPC_DEFAULT_SWORD)
	, paramX(NO_OVERRIDE), paramY(NO_OVERRIDE), paramW(NO_OVERRIDE), paramH(NO_OVERRIDE), paramF(NO_OVERRIDE)
	, monsterHPmult(100), monsterATKmult(100), monsterDEFmult(100), monsterGRmult(100), monsterXPmult(100)
	, itemMult(100), itemHPmult(100), itemATKmult(100), itemDEFmult(100), itemGRmult(100), itemShovelMult(100)
	, wSpawnType(-1)
{
}

//*****************************************************************************
void CCharacter::ChangeHold(
//Call this when a character is being moved from an old hold to a new hold.
	const CDbHold* pSrcHold, //may be NULL.  This indicates character is copied within the same hold.
	CDbHold* pDestHold,
	CImportInfo& info, //(in/out) media copy info
	const bool bGetNewScriptID) //[default=true]
{
	ASSERT(pDestHold);

	if (bGetNewScriptID)
		this->dwScriptID = pDestHold->GetNewScriptID();

	ChangeHoldForCommands(this->commands, pSrcHold, pDestHold, info, true);

	SyncCustomCharacterData(pSrcHold, pDestHold, info);
}

//*****************************************************************************
void CCharacter::SyncCustomCharacterData(
	const CDbHold* pSrcHold,
	CDbHold* pDestHold,
	CImportInfo& info)
{
	SyncCustomCharacterData(this->wLogicalIdentity, pSrcHold, pDestHold, info);
	this->wInitialIdentity = this->wLogicalIdentity;
}

//Returns: whether something was changed
void CCharacter::SyncCustomCharacterData(
	UINT& wLogicalIdentity,
	const CDbHold* pSrcHold,
	CDbHold* pDestHold,
	CImportInfo& info)
{
	if (pSrcHold)
	{
		const HoldCharacter *pCustomChar = pSrcHold->GetCharacterConst(wLogicalIdentity);
		if (pCustomChar)
		{
			//Match on character name.
			UINT charID = pDestHold->GetCharacterID(pCustomChar->charNameText.c_str());
			if (!charID)
			{
				//Copy custom character data to new hold.
				charID = pDestHold->AddCharacter(pCustomChar->charNameText.c_str());
				ASSERT(charID);
				HoldCharacter *pDestCustomChar = pDestHold->GetCharacter(charID);
				ASSERT(pDestCustomChar);
				pDestCustomChar->animationSpeed = pCustomChar->animationSpeed;
				pDestCustomChar->wType = pCustomChar->wType;
				pDestCustomChar->dwDataID_Avatar = pCustomChar->dwDataID_Avatar;
				pDestCustomChar->dwDataID_Tiles = pCustomChar->dwDataID_Tiles;
				pDestCustomChar->ExtraVars = pCustomChar->ExtraVars;
				pDestCustomChar->ExtraVars.SetVar(initialIdStr, charID);

				pSrcHold->CopyCustomCharacterData(*pDestCustomChar, pDestHold, info);
			}
			wLogicalIdentity = charID;
		}
	}
}

void SyncEntranceID(CImportInfo& info, UINT& entranceID)
{
	if (entranceID && entranceID != (UINT)EXIT_PRIOR_LOCATION) {
		PrimaryKeyMap::const_iterator newID = info.EntranceIDMap.find(entranceID);
		if (newID != info.EntranceIDMap.end()) {
			entranceID = newID->second;
		} else {
			entranceID = 0; //end hold
		}
	}
}

void CCharacter::ChangeHoldForCommands(
   COMMAND_VECTOR& commands,
   const CDbHold* pOldHold, CDbHold* pNewHold,
   CImportInfo& info,
   bool bUpdateSpeech)
{
	const bool bDifferentHold = pOldHold && pOldHold->dwHoldID != pNewHold->dwHoldID;

	for (UINT wIndex=0; wIndex<commands.size(); ++wIndex)
	{
		CCharacterCommand& c = commands[wIndex];
		if (bDifferentHold)
		{
			//Merge script vars and IDs from a different source hold.
			switch (c.command)
			{
				case CCharacterCommand::CC_WaitForVar:
				case CCharacterCommand::CC_VarSet:
				case CCharacterCommand::CC_VarSetAt:
				case CCharacterCommand::CC_ArrayVarSet:
				case CCharacterCommand::CC_ArrayVarSetAt:
				case CCharacterCommand::CC_ClearArrayVar:
				case CCharacterCommand::CC_WaitForArrayEntry:
				case CCharacterCommand::CC_CountArrayEntries:
				case CCharacterCommand::CC_PushToArrayVar:
				case CCharacterCommand::CC_PopFromArrayVar:
				case CCharacterCommand::CC_ArrayVarRange:
				{
					//Update var refs.
					UINT wRef = c.getVarID();
					const bool bArray = c.IsArrayCommand();
					if ((!bArray && wRef >= (UINT)ScriptVars::FirstPredefinedVar) ||
						(bArray && wRef >= (UINT)ScriptVars::FirstPredefinedArrayVar))
						break; //predefined var IDs remain the same

					const WCHAR *pVarName = pOldHold->GetVarName(wRef);
					UINT uVarID = pNewHold->GetVarID(pVarName);
					if (!uVarID && pVarName)
					{
						//A var with this (valid) name doesn't exist in the
						//destination hold -- add one.
						uVarID = pNewHold->AddVar(pVarName);
					}
					//Update the var ID to match the ID of the var with this
					//name in the destination hold.
					c.setVarID(uVarID);
				}
				break;
				case CCharacterCommand::CC_AmbientSound:
				case CCharacterCommand::CC_AmbientSoundAt:
				case CCharacterCommand::CC_PlayVideo:
				case CCharacterCommand::CC_ImageOverlay:
					//Make a copy of the media object in the new hold.
					CDbData::CopyObject(info, c.w, pNewHold->dwHoldID);
				break;
				case CCharacterCommand::CC_SetMusic:
					CDbData::CopyObject(info, c.w, pNewHold->dwHoldID);
				break;
				case CCharacterCommand::CC_SetNPCAppearance:
				case CCharacterCommand::CC_SetPlayerAppearance:
					SyncCustomCharacterData(c.x, pOldHold, pNewHold, info);
					break;
				case CCharacterCommand::CC_GenerateEntity:
					SyncCustomCharacterData(c.h, pOldHold, pNewHold, info);
					break;

				case CCharacterCommand::CC_Equipment:
				{
					//Sync character data if the command is using reference equipment
					ScriptFlag::TransactionType trans = (ScriptFlag::TransactionType)c.w;
					if (trans == ScriptFlag::Trade || trans == ScriptFlag::QueryStatus ||
						trans == ScriptFlag::Generate) {
						SyncCustomCharacterData(c.y, pOldHold, pNewHold, info);
					}
				}
				break;

				case CCharacterCommand::CC_LevelEntrance:
					SyncEntranceID(info, c.x);
				break;

				case CCharacterCommand::CC_Speech:
					if (c.pSpeech)
						SyncCustomCharacterData(c.pSpeech->wCharacter, pOldHold, pNewHold, info);
				break;

				case CCharacterCommand::CC_WorldMapMusic:
					CDbData::CopyObject(info, c.y, pNewHold->dwHoldID);
				break;
				case CCharacterCommand::CC_WorldMapIcon:
					SyncCustomCharacterData(c.h, pOldHold, pNewHold, info);
					SyncEntranceID(info, c.w);
				break;
				case CCharacterCommand::CC_WorldMapImage:
					CDbData::CopyObject(info, c.h, pNewHold->dwHoldID);
					SyncEntranceID(info, c.w);
				break;

				case CCharacterCommand::CC_WaitForEntityType:
				case CCharacterCommand::CC_WaitForNotEntityType:
				case CCharacterCommand::CC_CountEntityType:
					SyncCustomCharacterData(c.flags, pOldHold, pNewHold, info);
				break;

				default: break;
			}
		}

		//Point all data objects to the destination hold.
		if (c.pSpeech && bUpdateSpeech)
		{
			CDbDatum *pSound = (CDbDatum*)c.pSpeech->GetSound();
			if (pSound)
			{
				pSound->dwHoldID = pNewHold->dwHoldID;
				pSound->Update();
			}
		}
	}
}

//*****************************************************************************
WSTRING CCharacter::getPredefinedVar(const UINT varIndex) const
{
	WSTRING wstr;
	if (ScriptVars::IsStringVar(ScriptVars::Predefined(varIndex))) {
		wstr = getPredefinedVarString(varIndex);
	}
	else {
		WCHAR wIntText[20];
		const UINT val = getPredefinedVarInt(varIndex);
		wstr = _itoW(int(val), wIntText, 10);
	}
	return wstr;
}

//*****************************************************************************
UINT CCharacter::getPredefinedVarInt(const UINT varIndex) const
//Returns: the value of the predefined var with this relative index
{
	ASSERT(this->pCurrentGame);
	ASSERT(varIndex >= (UINT)ScriptVars::FirstPredefinedVar);
	switch (varIndex)
	{
		case (UINT)ScriptVars::P_MONSTER_HP:
			return this->HP;
		case (UINT)ScriptVars::P_MONSTER_ATK:
			return this->ATK;
		case (UINT)ScriptVars::P_MONSTER_DEF:
			return this->DEF;
		case (UINT)ScriptVars::P_MONSTER_GOLD:
			return this->GOLD;
		case (UINT)ScriptVars::P_MONSTER_XP:
			return this->XP;
		case (UINT)ScriptVars::P_MONSTER_COLOR:
			return this->color;
		case (UINT)ScriptVars::P_MONSTER_SWORD:
			return this->sword;
		case (UINT)ScriptVars::P_MONSTER_HUE:
			return this->hue;
		case (UINT)ScriptVars::P_MONSTER_SATURATION:
			return this->saturation;

		//Room position.
		case (UINT)ScriptVars::P_MONSTER_X:
			return this->wX;
		case (UINT)ScriptVars::P_MONSTER_Y:
			return this->wY;
		case (UINT)ScriptVars::P_MONSTER_O:
			return this->wO;

		//Script parameter overrides.
		case (UINT)ScriptVars::P_SCRIPT_X:
			return this->paramX;
		case (UINT)ScriptVars::P_SCRIPT_Y:
			return this->paramY;
		case (UINT)ScriptVars::P_SCRIPT_W:
			return this->paramW;
		case (UINT)ScriptVars::P_SCRIPT_H:
			return this->paramH;
		case (UINT)ScriptVars::P_SCRIPT_F:
			return this->paramF;

		//Local statistic modifiers
		case (UINT)ScriptVars::P_SCRIPT_MONSTER_HP_MULT:
			return this->monsterHPmult;
		case (UINT)ScriptVars::P_SCRIPT_MONSTER_ATK_MULT:
			return this->monsterATKmult;
		case (UINT)ScriptVars::P_SCRIPT_MONSTER_DEF_MULT:
			return this->monsterDEFmult;
		case (UINT)ScriptVars::P_SCRIPT_MONSTER_GOLD_MULT:
			return this->monsterGRmult;
		case (UINT)ScriptVars::P_SCRIPT_MONSTER_XP_MULT:
			return this->monsterXPmult;

		case (UINT)ScriptVars::P_SCRIPT_ITEM_MULT:
			return this->itemMult;
		case (UINT)ScriptVars::P_SCRIPT_ITEM_HP_MULT:
			return this->itemHPmult;
		case (UINT)ScriptVars::P_SCRIPT_ITEM_ATK_MULT:
			return this->itemATKmult;
		case (UINT)ScriptVars::P_SCRIPT_ITEM_DEF_MULT:
			return this->itemDEFmult;
		case (UINT)ScriptVars::P_SCRIPT_ITEM_GR_MULT:
			return this->itemGRmult;
		case (UINT)ScriptVars::P_SCRIPT_ITEM_SHOVEL_MULT:
			return this->itemShovelMult;

		//Spawn type
		case (UINT)ScriptVars::P_SCRIPT_MONSTER_SPAWN:
			return this->wSpawnType;

		//Hidden global values
		case (UINT)ScriptVars::P_TOTALTIME:
			return 0;

		default:
			return this->pCurrentGame->getVar(ScriptVars::Predefined(varIndex));
	}
}

//*****************************************************************************
WSTRING CCharacter::getPredefinedVarString(const UINT varIndex) const
//Returns: the value of the predefined var with this relative index
{
	ASSERT(this->pCurrentGame);
	ASSERT(varIndex >= (UINT)ScriptVars::FirstPredefinedVar);
	switch (varIndex)
	{
		case (UINT)ScriptVars::P_MONSTER_NAME:
			return this->customName;
		case (UINT)ScriptVars::P_MONSTER_CUSTOM_WEAKNESS:
			return this->customWeakness;
		case (UINT)ScriptVars::P_MONSTER_CUSTOM_DESCRIPTION:
			return this->customDescription;
		default:
			ASSERT(!"getPredefinedStringVar val not supported");
			return WSTRING();
	}
}

//*****************************************************************************
UINT CCharacter::getPredefinedArrayValue(
	const ScriptVars::PredefinedArray var, //[in] array identifier
	const int arrayIndex //[in] array index
) const
//Returns: value of character data interfaced by predefined array var.
{
	ASSERT(ScriptVars::IsCharacterPredefinedArray(var));

	switch (var)
	{
		case ScriptVars::PA_Monster_XY:
		{
			switch (arrayIndex) {
				case 0: return this->wX;
				case 1: return this->wY;
				default: return 0;
			}
		}
		case ScriptVars::PA_Monster_Stats:
		{
			//Map index to stat type value
			ScriptFlag::StatType stat = ScriptFlag::StatType(arrayIndex);
			switch (stat) {
				case ScriptFlag::HP: return this->HP;
				case ScriptFlag::ATK: return this->ATK;
				case ScriptFlag::DEF: return this->DEF;
				case ScriptFlag::GOLD: return this->GOLD;
				case ScriptFlag::XP: return this->XP;
				case ScriptFlag::Color: return this->color;
				case ScriptFlag::Hue: return this->hue;
				case ScriptFlag::Saturation: return this->saturation;
				default: return 0;
			}
		}
		case ScriptVars::PA_MyScript:
		{
			switch (arrayIndex)
			{
				case 0: return this->paramX;
				case 1: return this->paramY;
				case 2: return this->paramW;
				case 3: return this->paramH;
				case 4: return this->paramF;
				default: return 0;
			}
		}
		case ScriptVars::PA_Monster_Speech_Color:
		{
			switch (arrayIndex)
			{
				case 0: return (this->customSpeechColor >> 16) & 255; //red
				case 1: return (this->customSpeechColor >> 8) & 255; //green
				case 2: return this->customSpeechColor & 255; //blue
				default: return 0;
			}
		}
		default: return 0;
	}
}

//*****************************************************************************
map<int, int> CCharacter::getPredefinedArray(const CCurrentGame* pGame,
	const ScriptVars::PredefinedArray var) const
//Return: Map containing all values interfaced by specified predefined array.
{
	map<int, int> array;
	switch (var)
	{
		case ScriptVars::PA_Player_XY:
			array[0] = pGame->pPlayer->wX;
			array[1] = pGame->pPlayer->wY;
		break;
		case ScriptVars::PA_Monster_XY:
			array[0] = this->wX;
			array[1] = this->wY;
		break;
		case ScriptVars::PA_Player_Stats:
		{
			const PlayerStats& ps = pGame->pPlayer->st;
			//Map index to stat type value
			array[ScriptFlag::HP] = ps.HP;
			array[ScriptFlag::ATK] = ps.ATK;
			array[ScriptFlag::DEF] = ps.DEF;
			array[ScriptFlag::GOLD] = ps.GOLD;
			array[ScriptFlag::XP] = ps.XP;
			array[ScriptFlag::Color] = ps.color;
			array[ScriptFlag::Hue] = ps.hue;
			array[ScriptFlag::Saturation] = ps.saturation;
		}
		break;
		case ScriptVars::PA_Monster_Stats:
			//Map index to stat type value
			array[ScriptFlag::HP] = this->HP;
			array[ScriptFlag::ATK] = this->ATK;
			array[ScriptFlag::DEF] = this->DEF;
			array[ScriptFlag::GOLD] = this->GOLD;
			array[ScriptFlag::XP] = this->XP;
			array[ScriptFlag::Color] = this->color;
			array[ScriptFlag::Hue] = this->hue;
			array[ScriptFlag::Saturation] = this->saturation;
		break;
		case ScriptVars::PA_MyScript:
			array[0] = this->paramX;
			array[1] = this->paramY;
			array[2] = this->paramW;
			array[3] = this->paramH;
			array[4] = this->paramF;
		break;
		case ScriptVars::PA_Monster_Speech_Color:
			array[0] = (this->customSpeechColor >> 16) & 255; //red
			array[1] = (this->customSpeechColor >> 8) & 255; //green
			array[2] = this->customSpeechColor & 255; //blue
		break;
	}

	return array;
}

//*****************************************************************************
int CCharacter::getArrayValue(
	const ScriptArrayMap& scriptArrays, //[in] map of variable ids to script arrays
	const UINT& varId, //[in] id of script array to read
	const int arrayIndex //[in] index of value to get
)
//Returns: the value at the given index in the specified script array.
//If the value has not been set, a default value of 0 is returned.
{
	if (!ScriptVars::IsIndexInArrayRange(arrayIndex)) {
		return 0; //Out of range value is always 0
	}

	ScriptArrayMap::const_iterator array = scriptArrays.find(varId);

	if (array == scriptArrays.end()) {
		return 0; //Array hasn't been initialized yet, so return 0 as default.
	}

	map<int, int>::const_iterator value = array->second.find(arrayIndex);
	if (value == array->second.end()) {
		return 0; //Value hasn't been set yet, so return 0 as default.
	}

	return value->second;
}

//*****************************************************************************
bool CCharacter::setPredefinedVarInt(const UINT varIndex, const UINT val, CCueEvents& CueEvents)
//Sets the value of the predefined var with this relative index to the specified value
//Returns: false if command cannot be allowed to execute (e.g., killing player on turn 0), otherwise true
{
	ASSERT(varIndex >= (UINT)ScriptVars::FirstPredefinedVar);
	switch (varIndex)
	{
		case (UINT)ScriptVars::P_MONSTER_HP:
			if ((int)val > 0) //guard against negative HP (only allow up to max int)
				this->HP = val;
			else
				this->HP = 0;

			//When HP is set to a positive value, the defeated flag is reset so the NPC-monster can fight again.
			if (this->HP > 0)
				this->bDefeated = false;
		break;
		case (UINT)ScriptVars::P_MONSTER_ATK:
			this->ATK = val;
		break;
		case (UINT)ScriptVars::P_MONSTER_DEF:
			this->DEF = val;
		break;
		case (UINT)ScriptVars::P_MONSTER_GOLD:
			this->GOLD = val;
		break;
		case (UINT)ScriptVars::P_MONSTER_XP:
			this->XP = val;
		break;
		case (UINT)ScriptVars::P_MONSTER_COLOR:
			this->color = val;
		break;
		case (UINT)ScriptVars::P_MONSTER_SWORD:
			this->sword = val;
		break;
		case (UINT)ScriptVars::P_MONSTER_HUE:
			this->SetHue(val);
		break;
		case (UINT)ScriptVars::P_MONSTER_SATURATION:
			this->SetSaturation(val);
		break;

		//Room position.
		case (UINT)ScriptVars::P_PLAYER_X:
			const_cast<CCurrentGame*>(this->pCurrentGame)->TeleportPlayer(val, this->pCurrentGame->pPlayer->wY, CueEvents);
		break;
		case (UINT)ScriptVars::P_PLAYER_Y:
			const_cast<CCurrentGame*>(this->pCurrentGame)->TeleportPlayer(this->pCurrentGame->pPlayer->wX, val, CueEvents);
		break;
		case (UINT)ScriptVars::P_PLAYER_O:
			if (IsValidOrientation(val) && val != NO_ORIENTATION)
				this->pCurrentGame->pPlayer->wO = val;
		break;
		case (UINT)ScriptVars::P_MONSTER_X:
		{
			//Ensure square is valid and available.
			const CDbRoom& room = *(this->pCurrentGame->pRoom);
			if (room.IsValidColRow(val, this->wY) &&
					(!IsVisible() || (!room.GetMonsterAtSquare(val, this->wY) &&
					!this->pCurrentGame->IsPlayerAt(val, this->wY))))
			{
				this->wPrevX = this->wX;
				TeleportCharacter(val, this->wY, CueEvents);
			}
		}
		break;
		case (UINT)ScriptVars::P_MONSTER_Y:
		{
			//Ensure square is valid and available.
			const CDbRoom& room = *(this->pCurrentGame->pRoom);
			if (room.IsValidColRow(this->wX, val) &&
					(!IsVisible() || (!room.GetMonsterAtSquare(this->wX, val) &&
					!this->pCurrentGame->IsPlayerAt(this->wX, val))))
			{
				this->wPrevY = this->wY;
				TeleportCharacter(this->wX, val, CueEvents);
			}
		}
		break;
		case (UINT)ScriptVars::P_MONSTER_O:
			if (IsValidOrientation(val) && val != NO_ORIENTATION)
				this->wO = val;
		break;

		//Script parameter overrides.
		case (UINT)ScriptVars::P_SCRIPT_X:
			this->paramX = val;
		break;
		case (UINT)ScriptVars::P_SCRIPT_Y:
			this->paramY = val;
		break;
		case (UINT)ScriptVars::P_SCRIPT_W:
			this->paramW = val;
		break;
		case (UINT)ScriptVars::P_SCRIPT_H:
			this->paramH = val;
		break;
		case (UINT)ScriptVars::P_SCRIPT_F:
			this->paramF = val;
		break;

		//Local statistic modifiers
		case (UINT)ScriptVars::P_SCRIPT_MONSTER_HP_MULT:
			this->monsterHPmult = val;
		break;
		case (UINT)ScriptVars::P_SCRIPT_MONSTER_ATK_MULT:
			this->monsterATKmult = val;
		break;
		case (UINT)ScriptVars::P_SCRIPT_MONSTER_DEF_MULT:
			this->monsterDEFmult = val;
		break;
		case (UINT)ScriptVars::P_SCRIPT_MONSTER_GOLD_MULT:
			this->monsterGRmult = val;
		break;
		case (UINT)ScriptVars::P_SCRIPT_MONSTER_XP_MULT:
			this->monsterXPmult = val;
		break;

		case (UINT)ScriptVars::P_SCRIPT_ITEM_MULT:
			this->itemMult = val;
		break;
		case (UINT)ScriptVars::P_SCRIPT_ITEM_HP_MULT:
			this->itemHPmult = val;
		break;
		case (UINT)ScriptVars::P_SCRIPT_ITEM_ATK_MULT:
			this->itemATKmult = val;
		break;
		case (UINT)ScriptVars::P_SCRIPT_ITEM_DEF_MULT:
			this->itemDEFmult = val;
		break;
		case (UINT)ScriptVars::P_SCRIPT_ITEM_GR_MULT:
			this->itemGRmult = val;
		break;
		case (UINT)ScriptVars::P_SCRIPT_ITEM_SHOVEL_MULT:
			this->itemShovelMult = val;
		break;

		//Spawn type
		case (UINT)ScriptVars::P_SCRIPT_MONSTER_SPAWN:
			this->wSpawnType = val;
		break;

		//Combat enemy stats.
		case (UINT)ScriptVars::P_ENEMY_HP:
		case (UINT)ScriptVars::P_ENEMY_ATK:
		case (UINT)ScriptVars::P_ENEMY_DEF:
		case (UINT)ScriptVars::P_ENEMY_GOLD:
		case (UINT)ScriptVars::P_ENEMY_XP:
		{
			//Do nothing if there is no current combat enemy.
			if (!this->pCurrentGame->InCombat())
				break;
			CCombat *pCombat = this->pCurrentGame->pCombat;
			ASSERT(pCombat);
			CMonster *pMonster = pCombat->pMonster;
			ASSERT(pMonster);
			bool bRefreshCombat = false;
			switch (varIndex)
			{
				case (UINT)ScriptVars::P_ENEMY_HP: pMonster->HP = (int)val > 0 ? val : 0; break;
				case (UINT)ScriptVars::P_ENEMY_ATK:
					pMonster->ATK = val;
					bRefreshCombat = true;
				break;
				case (UINT)ScriptVars::P_ENEMY_DEF:
					pMonster->DEF = val;
					bRefreshCombat = true;
				break;
				case (UINT)ScriptVars::P_ENEMY_GOLD: pMonster->GOLD = val; break;
				case (UINT)ScriptVars::P_ENEMY_XP: pMonster->XP = val; break;
			}

			if (bRefreshCombat)
				pCombat->InitMonsterStats(false);
		}
		break;

		//Player equipment values.
		case (UINT)ScriptVars::P_WEAPON_ATK:
		case (UINT)ScriptVars::P_WEAPON_DEF:
		case (UINT)ScriptVars::P_WEAPON_GR:
		case (UINT)ScriptVars::P_ARMOR_ATK:
		case (UINT)ScriptVars::P_ARMOR_DEF:
		case (UINT)ScriptVars::P_ARMOR_GR:
		case (UINT)ScriptVars::P_ACCESSORY_ATK:
		case (UINT)ScriptVars::P_ACCESSORY_DEF:
		case (UINT)ScriptVars::P_ACCESSORY_GR:
		{
			UINT type = 0;
			switch (varIndex)
			{
				case (UINT)ScriptVars::P_WEAPON_ATK: case (UINT)ScriptVars::P_WEAPON_DEF:
				case (UINT)ScriptVars::P_WEAPON_GR: type = ScriptFlag::Weapon; break;
				case (UINT)ScriptVars::P_ARMOR_ATK:	case (UINT)ScriptVars::P_ARMOR_DEF:
				case (UINT)ScriptVars::P_ARMOR_GR: type = ScriptFlag::Armor; break;
				case (UINT)ScriptVars::P_ACCESSORY_ATK: case (UINT)ScriptVars::P_ACCESSORY_DEF:
				case (UINT)ScriptVars::P_ACCESSORY_GR: type = ScriptFlag::Accessory; break;
			}
			CCharacter* pCharacter = this->pCurrentGame->getCustomEquipment(type);
			if (!pCharacter)
				break; //only custom equipment may have its values modified
			switch (varIndex)
			{
				case (UINT)ScriptVars::P_WEAPON_ATK: case (UINT)ScriptVars::P_ARMOR_ATK:
				case (UINT)ScriptVars::P_ACCESSORY_ATK: pCharacter->ATK = val; break;
				case (UINT)ScriptVars::P_WEAPON_DEF: case (UINT)ScriptVars::P_ARMOR_DEF:
				case (UINT)ScriptVars::P_ACCESSORY_DEF: pCharacter->DEF = val; break;
				case (UINT)ScriptVars::P_WEAPON_GR: case (UINT)ScriptVars::P_ARMOR_GR:
				case (UINT)ScriptVars::P_ACCESSORY_GR: pCharacter->GOLD = val; break;
			}
		}
		break;

		case (UINT)ScriptVars::P_PLAYER_HUE:
		{
			CCurrentGame* pGame = const_cast<CCurrentGame*>(this->pCurrentGame);
			pGame->pPlayer->SetHue(val);
		}
		break;
		case (UINT)ScriptVars::P_PLAYER_SATURATION:
		{
			CCurrentGame* pGame = const_cast<CCurrentGame*>(this->pCurrentGame);
			pGame->pPlayer->SetSaturation(val);
		}
		break;

		case (UINT)ScriptVars::P_MONSTER_NAME:
		case (UINT)ScriptVars::P_MONSTER_CUSTOM_WEAKNESS:
		case (UINT)ScriptVars::P_MONSTER_CUSTOM_DESCRIPTION:
			//string vars
		break;

		//Stat modifications that may display the change as a special effect.
		default:
		{
			CSwordsman &p = *(const_cast<CCurrentGame*>(this->pCurrentGame)->pPlayer);
			PlayerStats& st = p.st;

			//Bounds checks
			UINT newVal = val;
			switch (varIndex)
			{
				case (UINT)ScriptVars::P_YKEY:
				case (UINT)ScriptVars::P_GKEY:
				case (UINT)ScriptVars::P_BKEY:
				case (UINT)ScriptVars::P_SKEY:
				case (UINT)ScriptVars::P_SHOVEL:
					if (int(val) < 0)
						newVal = 0;
				break;
				default: break;
			}

			if (this->bShowStatChanges)
			{
				const UINT oldVal = st.getVar(ScriptVars::Predefined(varIndex));
				int delta = int(newVal) - int(oldVal);
				CombatEffectType type = CET_NODAMAGE;
				CCurrentGame* pGame = const_cast<CCurrentGame*>(this->pCurrentGame);
				CBaseGameLogger* logger = pGame->GetLogger();
				switch (varIndex)
				{
					case (UINT)ScriptVars::P_HP:
						if (int(newVal) <= 0 && this->pCurrentGame->wTurnNo == 0) //forbid killing player on turn 0 (avoids respawn loop)
							return false;
						type = delta < 0 ? CET_HARM : CET_HEAL;
						logger->scriptChangeHP(delta, this->pCurrentGame->wTurnNo);
						if (delta < 0)
							delta = -delta;
					break;
					case (UINT)ScriptVars::P_ATK:
						type = CET_ATK;
						logger->scriptChangeATK(delta, this->pCurrentGame->wTurnNo);
					break;
					case (UINT)ScriptVars::P_DEF:
						type = CET_DEF;
						logger->scriptChangeDEF(delta, this->pCurrentGame->wTurnNo);
					break;
					case (UINT)ScriptVars::P_GOLD:
						type = CET_GOLD;
						logger->scriptChangeGR(delta, this->pCurrentGame->wTurnNo);
					break;
					case (UINT)ScriptVars::P_XP:
						type = CET_XP;
						logger->scriptChangeXP(delta, this->pCurrentGame->wTurnNo);
					break;
					case (UINT)ScriptVars::P_YKEY:
						type = CET_YKEY;
						logger->scriptChangeYKey(delta, this->pCurrentGame->wTurnNo);
					break;
					case (UINT)ScriptVars::P_GKEY:
						type = CET_GKEY;
						logger->scriptChangeGKey(delta, this->pCurrentGame->wTurnNo);
					break;
					case (UINT)ScriptVars::P_BKEY:
						type = CET_BKEY;
						logger->scriptChangeBKey(delta, this->pCurrentGame->wTurnNo);
					break;
					case (UINT)ScriptVars::P_SKEY:
						type = CET_SKEY;
						logger->scriptChangeSKey(delta, this->pCurrentGame->wTurnNo);
					break;
					case (UINT)ScriptVars::P_SHOVEL:
						type = CET_SHOVEL;
						logger->scriptChangeShovels(delta, this->pCurrentGame->wTurnNo);
					break;
					case (UINT)ScriptVars::P_MONSTER_ATK_MULT:
					case (UINT)ScriptVars::P_MONSTER_DEF_MULT:
					case (UINT)ScriptVars::P_MONSTER_HP_MULT:
					case (UINT)ScriptVars::P_MONSTER_GOLD_MULT:
					case (UINT)ScriptVars::P_MONSTER_XP_MULT:
					case (UINT)ScriptVars::P_ITEM_MULT:
					case (UINT)ScriptVars::P_ITEM_HP_MULT:
					case (UINT)ScriptVars::P_ITEM_ATK_MULT:
					case (UINT)ScriptVars::P_ITEM_DEF_MULT:
					case (UINT)ScriptVars::P_ITEM_GR_MULT:
					case (UINT)ScriptVars::P_ITEM_SHOVEL_MULT:
					case (UINT)ScriptVars::P_HOTTILE:
					case (UINT)ScriptVars::P_EXPLOSION:
					case (UINT)ScriptVars::P_BEAM:
					case (UINT)ScriptVars::P_FIRETRAP:
					case (UINT)ScriptVars::P_MUD_SPAWN:
					case (UINT)ScriptVars::P_TAR_SPAWN:
					case (UINT)ScriptVars::P_GEL_SPAWN:
					case (UINT)ScriptVars::P_QUEEN_SPAWN:
					case (UINT)ScriptVars::P_SCORE_HP:
					case (UINT)ScriptVars::P_SCORE_ATK:
					case (UINT)ScriptVars::P_SCORE_DEF:
					case (UINT)ScriptVars::P_SCORE_YKEY:
					case (UINT)ScriptVars::P_SCORE_GKEY:
					case (UINT)ScriptVars::P_SCORE_BKEY:
					case (UINT)ScriptVars::P_SCORE_SKEY:
					case (UINT)ScriptVars::P_SCORE_GOLD:
					case (UINT)ScriptVars::P_SCORE_XP:
					case (UINT)ScriptVars::P_SCORE_SHOVEL:
					case (UINT)ScriptVars::P_MUD_SWAP:
					case (UINT)ScriptVars::P_TAR_SWAP:
					case (UINT)ScriptVars::P_GEL_SWAP:
					case (UINT)ScriptVars::P_RETURN_X:
					case (UINT)ScriptVars::P_RETURN_Y:
					case (UINT)ScriptVars::P_PLAYER_COLOR:
						//display nothing
					break;

					case (UINT)ScriptVars::P_SWORD:
						if (!const_cast<CCurrentGame*>(this->pCurrentGame)->IsEquipmentValid(newVal, ScriptFlag::Weapon))
							return true;
						break;

					case (UINT)ScriptVars::P_SHIELD:
						if (!const_cast<CCurrentGame*>(this->pCurrentGame)->IsEquipmentValid(newVal, ScriptFlag::Armor))
							return true;
						break;

					case (UINT)ScriptVars::P_ACCESSORY:
						if (!const_cast<CCurrentGame*>(this->pCurrentGame)->IsEquipmentValid(newVal, ScriptFlag::Accessory))
							return true;
						break;

					case (UINT)ScriptVars::P_SPEED:
					case (UINT)ScriptVars::P_TOTALMOVES:
					case (UINT)ScriptVars::P_TOTALTIME:
					case (UINT)ScriptVars::P_LEVEL_MULT:
					case (UINT)ScriptVars::P_ROOM_X:
					case (UINT)ScriptVars::P_ROOM_Y:
					case (UINT)ScriptVars::P_TOTAL_ATK:
					case (UINT)ScriptVars::P_TOTAL_DEF:
						//cannot alter
					break;

					default:
						ASSERT(!"Unsupported var display");
					break;
				}
				if (type != CET_NODAMAGE && delta != 0)
				{
					//If player is in room, show stat changes where player is.
					//Otherwise, show them where this NPC is.
					CEntity *pEntity;
					if (p.IsInRoom())
						pEntity = &p;
					else pEntity = this;

					CueEvents.Add(CID_EntityAffected, new CCombatEffect(pEntity, type, delta), true);
				}
			}

			//Check for special things that need to happen as a result of altering
			//these vars.
			CCurrentGame *pGame = const_cast<CCurrentGame*>(this->pCurrentGame);
			switch (varIndex)
			{
				case (UINT)ScriptVars::P_HP:
					if (int(newVal) <= 0) {
						CueEvents.Add(CID_MonsterKilledPlayer); //player died
						newVal = 0;
					}
					st.setVar(ScriptVars::Predefined(varIndex), newVal);
				break;

				default:
					pGame->ProcessCommandSetVar(CueEvents, varIndex, newVal);
				break;
			}
		}
		break;
	}
	return true;
}

//*****************************************************************************
void CCharacter::setPredefinedVarString(
	const UINT varIndex, const WSTRING val,
	CCueEvents& CueEvents)
	//Sets the value of the predefined var with this relative index to the specified value
{
//	CCurrentGame* pGame = const_cast<CCurrentGame*>(this->pCurrentGame);

	ASSERT(varIndex >= (UINT)ScriptVars::FirstPredefinedVar);
	switch (varIndex)
	{
	case (UINT)ScriptVars::P_MONSTER_NAME:
		this->customName = val;
		break;
	case (UINT)ScriptVars::P_MONSTER_CUSTOM_WEAKNESS:
		this->customWeakness = val;
		break;
	case (UINT)ScriptVars::P_MONSTER_CUSTOM_DESCRIPTION:
		this->customDescription = val;
		break;
	}
}

//*****************************************************************************
void CCharacter::setPredefinedArray(
	const ScriptVars::PredefinedArray var,
	CCurrentGame* pGame,
	map<int, int>& array,
	CCueEvents& CueEvents)
//Sets the value of the predefined var with this relative index to the specified value
{
	switch (var)
	{
		case ScriptVars::PA_Player_XY:
			pGame->TeleportPlayer(array[0], array[1], CueEvents, true);
		break;
		case ScriptVars::PA_Monster_XY:
		{
			//Ensure square is valid and available.
			UINT tX = array[0];
			UINT tY = array[1];
			const CDbRoom& room = *(pGame->pRoom);
			if (room.IsValidColRow(tX, tY) &&
				(!IsVisible() || (!room.GetMonsterAtSquare(tX, tY) &&
					!this->pCurrentGame->IsPlayerAt(tX, tY))))
			{
				this->wPrevX = this->wX;
				this->wPrevY = this->wY;
				TeleportCharacter(tX, tY, CueEvents);
			}
		}
		break;
		case ScriptVars::PA_Player_Stats:
		{
			//Map index to stat type value
			//Route through setPredefinedVarInt to get game effects
			setPredefinedVarInt(ScriptVars::P_HP, array[ScriptFlag::HP], CueEvents);
			setPredefinedVarInt(ScriptVars::P_ATK, array[ScriptFlag::ATK], CueEvents);
			setPredefinedVarInt(ScriptVars::P_DEF, array[ScriptFlag::DEF], CueEvents);
			setPredefinedVarInt(ScriptVars::P_GOLD, array[ScriptFlag::GOLD], CueEvents);
			setPredefinedVarInt(ScriptVars::P_XP, array[ScriptFlag::XP], CueEvents);
			setPredefinedVarInt(ScriptVars::P_PLAYER_COLOR, array[ScriptFlag::Color], CueEvents);
			setPredefinedVarInt(ScriptVars::P_PLAYER_HUE, array[ScriptFlag::Hue], CueEvents);
			setPredefinedVarInt(ScriptVars::P_PLAYER_SATURATION, array[ScriptFlag::Saturation], CueEvents);
		}
		break;
		case ScriptVars::PA_Monster_Stats:
			//Map index to stat type value
			//Route setting HP through setPredefinedVarInt to get death handling
			setPredefinedVarInt(ScriptVars::P_MONSTER_HP, array[ScriptFlag::HP], CueEvents);
			this->ATK = array[ScriptFlag::ATK];
			this->DEF = array[ScriptFlag::DEF];
			this->GOLD = array[ScriptFlag::GOLD];
			this->XP = array[ScriptFlag::XP];
			this->color = array[ScriptFlag::Color];
			this->hue = array[ScriptFlag::Hue];
			this->saturation = array[ScriptFlag::Saturation];
		break;
		case ScriptVars::PA_MyScript:
			this->paramX = array[0];
			this->paramY = array[1];
			this->paramW = array[2];
			this->paramH = array[3];
			this->paramF = array[4];
		break;
		case ScriptVars::PA_Monster_Speech_Color:
		{
			//Rebuild color value
			UINT r = min((UINT)array[0], 255U);
			UINT g = min((UINT)array[1], 255U);
			UINT b = min((UINT)array[2], 255U);
			this->customSpeechColor = (r << 16) + (g << 8) + b;
		}
		break;
	}
}

//*****************************************************************************
bool CCharacter::HasSpecialDeath() const
//Returns: whether NPC's monster type has special death behavior
{
	switch (GetResolvedIdentity())
	{
		case M_FEGUNDO:
		case M_ROCKGOLEM:
			return true;
		default: return false;
	}
}

//*****************************************************************************
void CCharacter::ReflectX(CDbRoom *pRoom)
//Update script commands to work properly when the room is reflected horizontally (about the x-axis).
{
	CMonster::ReflectX(pRoom);
	for (COMMAND_VECTOR::iterator command = this->commands.begin();
			command != this->commands.end(); ++command)
	{
		switch (command->command)
		{
			case CCharacterCommand::CC_ActivateItemAt:
			case CCharacterCommand::CC_AppearAt:
			case CCharacterCommand::CC_MoveTo:
			case CCharacterCommand::CC_Speech:
			case CCharacterCommand::CC_WaitForDoorTo:
			case CCharacterCommand::CC_GameEffect:
			case CCharacterCommand::CC_SetMonsterVar:
			case CCharacterCommand::CC_SetMonsterName:
			case CCharacterCommand::CC_VarSetAt:
			case CCharacterCommand::CC_WaitForOpenTile:
			case CCharacterCommand::CC_SetWallLight:
			case CCharacterCommand::CC_AttackTile:
				command->x = (pRoom->wRoomCols-1) - command->x;
			break;
			case CCharacterCommand::CC_WaitForRect:
			case CCharacterCommand::CC_WaitForNotRect:
			case CCharacterCommand::CC_BuildTile:
			case CCharacterCommand::CC_WaitForItem:
			case CCharacterCommand::CC_WaitForWeapon:
			case CCharacterCommand::CC_WaitForItemGroup:
			case CCharacterCommand::CC_WaitForNotItemGroup:
			case CCharacterCommand::CC_SetDarkness:
			case CCharacterCommand::CC_SetCeilingLight:
			case CCharacterCommand::CC_WaitForEntityType:
			case CCharacterCommand::CC_WaitForNotEntityType:
			case CCharacterCommand::CC_CountEntityType:
			case CCharacterCommand::CC_CountItem:
			case CCharacterCommand::CC_CountItemGroup:
				command->x = (pRoom->wRoomCols-1) - command->x - command->w;
			break;

			case CCharacterCommand::CC_FaceDirection:
			case CCharacterCommand::CC_WaitForPlayerToFace:
			case CCharacterCommand::CC_WaitForPlayerToMove:
			case CCharacterCommand::CC_WaitForOpenMove:
				if (IsValidOrientation(command->x))
					command->x = nGetO(-nGetOX(command->x),nGetOY(command->x));
				else
					command->x = command->x == CMD_C ? CMD_CC : CMD_C;
			break;

			case CCharacterCommand::CC_GenerateEntity:
				command->x = (pRoom->wRoomCols-1) - command->x;
				if (IsValidOrientation(command->w))
					command->w = nGetO(-nGetOX(command->w),nGetOY(command->w));
				else
					command->w = command->w == CMD_C ? CMD_CC : CMD_C;
			break;

			case CCharacterCommand::CC_MoveRel:
				command->x = (UINT)(-((int)command->x));
			break;
			default:	break;
		}
	}
}

//*****************************************************************************
void CCharacter::ReflectY(CDbRoom *pRoom)
//Update script commands to work properly when the room is reflected vertically (about the y-axis).
{
	CMonster::ReflectY(pRoom);
	for (COMMAND_VECTOR::iterator command = this->commands.begin();
			command != this->commands.end(); ++command)
	{
		switch (command->command)
		{
			case CCharacterCommand::CC_ActivateItemAt:
			case CCharacterCommand::CC_AppearAt:
			case CCharacterCommand::CC_MoveTo:
			case CCharacterCommand::CC_Speech:
			case CCharacterCommand::CC_WaitForDoorTo:
			case CCharacterCommand::CC_GameEffect:
			case CCharacterCommand::CC_SetMonsterVar:
			case CCharacterCommand::CC_SetMonsterName:
			case CCharacterCommand::CC_VarSetAt:
			case CCharacterCommand::CC_WaitForOpenTile:
			case CCharacterCommand::CC_SetWallLight:
			case CCharacterCommand::CC_AttackTile:
				command->y = (pRoom->wRoomRows-1) - command->y;
			break;
			case CCharacterCommand::CC_WaitForRect:
			case CCharacterCommand::CC_WaitForNotRect:
			case CCharacterCommand::CC_BuildTile:
			case CCharacterCommand::CC_WaitForItem:
			case CCharacterCommand::CC_WaitForWeapon:
			case CCharacterCommand::CC_WaitForItemGroup:
			case CCharacterCommand::CC_WaitForNotItemGroup:
			case CCharacterCommand::CC_SetDarkness:
			case CCharacterCommand::CC_SetCeilingLight:
			case CCharacterCommand::CC_WaitForEntityType:
			case CCharacterCommand::CC_WaitForNotEntityType:
			case CCharacterCommand::CC_CountEntityType:
			case CCharacterCommand::CC_CountItem:
			case CCharacterCommand::CC_CountItemGroup:
				command->y = (pRoom->wRoomRows-1) - command->y - command->h;
			break;

			case CCharacterCommand::CC_FaceDirection:
			case CCharacterCommand::CC_WaitForPlayerToFace:
			case CCharacterCommand::CC_WaitForPlayerToMove:
			case CCharacterCommand::CC_WaitForOpenMove:
				if (IsValidOrientation(command->x))
					command->x = nGetO(nGetOX(command->x),-nGetOY(command->x));
				else
					command->x = command->x == CMD_C ? CMD_CC : CMD_C;
			break;

			case CCharacterCommand::CC_GenerateEntity:
				command->y = (pRoom->wRoomRows-1) - command->y;
				if (IsValidOrientation(command->w))
					command->w = nGetO(nGetOX(command->w),-nGetOY(command->w));
				else
					command->w = command->w == CMD_C ? CMD_CC : CMD_C;
			break;

			case CCharacterCommand::CC_MoveRel:
				command->y = (UINT)(-((int)command->y));
			break;
			default:	break;
		}
	}
}

//*****************************************************************************
void CCharacter::RotateClockwise(CDbRoom *pRoom)
//Update script commands to work properly when the room is rotated 90 degrees clockwise.
{
	CMonster::RotateClockwise(pRoom);
	int wNewX, wNewW;
	for (COMMAND_VECTOR::iterator command = this->commands.begin();
			command != this->commands.end(); ++command)
	{
		switch (command->command)
		{
			case CCharacterCommand::CC_AppearAt:
			case CCharacterCommand::CC_MoveTo:
			case CCharacterCommand::CC_Speech:
			case CCharacterCommand::CC_ActivateItemAt:
			case CCharacterCommand::CC_WaitForDoorTo:
			case CCharacterCommand::CC_GameEffect:
			case CCharacterCommand::CC_SetMonsterVar:
			case CCharacterCommand::CC_SetMonsterName:
			case CCharacterCommand::CC_VarSetAt:
			case CCharacterCommand::CC_WaitForOpenTile:
			case CCharacterCommand::CC_SetWallLight:
			case CCharacterCommand::CC_AttackTile:
				wNewX = (pRoom->wRoomRows-1) - command->y;
				command->y = command->x;
				command->x = wNewX;
			break;
			case CCharacterCommand::CC_WaitForRect:
			case CCharacterCommand::CC_WaitForNotRect:
			case CCharacterCommand::CC_BuildTile:
			case CCharacterCommand::CC_WaitForItem:
			case CCharacterCommand::CC_WaitForWeapon:
			case CCharacterCommand::CC_WaitForItemGroup:
			case CCharacterCommand::CC_WaitForNotItemGroup:
			case CCharacterCommand::CC_SetDarkness:
			case CCharacterCommand::CC_SetCeilingLight:
			case CCharacterCommand::CC_WaitForEntityType:
			case CCharacterCommand::CC_WaitForNotEntityType:
			case CCharacterCommand::CC_CountEntityType:
			case CCharacterCommand::CC_CountItem:
			case CCharacterCommand::CC_CountItemGroup:
				//SW corner of rectangle will become the new NW corner after rotation.
				wNewX = (pRoom->wRoomRows-1) - (command->y + command->h);
				command->y = command->x;
				command->x = wNewX;
				//Width and height are switched.
				wNewW = command->h;
				command->h = command->w;
				command->w = wNewW;
			break;

			case CCharacterCommand::CC_FaceDirection:
			case CCharacterCommand::CC_WaitForPlayerToFace:
			case CCharacterCommand::CC_WaitForPlayerToMove:
			case CCharacterCommand::CC_WaitForOpenMove:
				if (IsValidOrientation(command->x))
					command->x = nNextCO(nNextCO(command->x));
			break;

			case CCharacterCommand::CC_GenerateEntity:
				wNewX = (pRoom->wRoomRows-1) - command->y;
				command->y = command->x;
				command->x = wNewX;
				if (IsValidOrientation(command->w))
					command->w = nNextCO(nNextCO(command->w));
			break;

			case CCharacterCommand::CC_MoveRel:
				wNewX = -(int)command->y;
				command->y = command->x;
				command->x = wNewX;
			break;
			default:	break;
		}
	}
}

//*****************************************************************************
CMonster* CCharacter::Replicate() const
//Make duplicate objects for the command vector.
{
	CCharacter *pCharacter = new CCharacter(*this);
	pCharacter->dwScriptID = this->dwScriptID; //must be reassigned correctly later
	for (COMMAND_VECTOR::iterator command = pCharacter->commands.begin();
			command != pCharacter->commands.end(); ++command)
	{
		if (command->pSpeech)
		{
			//Duplicate speech/sound data records for saving to DB.
			CDbSpeech *pSpeech = new CDbSpeech(*(command->pSpeech), true);
			ASSERT(pSpeech);
			const CDbDatum *pSound = command->pSpeech->GetSound();
			if (pSound)
			{
				CDbDatum *pNewData = new CDbDatum(*pSound, true);
				ASSERT(pNewData);
				pSpeech->SetSound(pNewData);
			}
			delete command->pSpeech;
			command->pSpeech = pSpeech;
		}
	}
	return pCharacter;
}

//*****************************************************************************
bool CCharacter::ResetLevelExits()
//Returns: whether any level exit commands were reset
{
	bool bUpdated = false;
	for (COMMAND_VECTOR::iterator command = this->commands.begin();
			command != this->commands.end(); ++command)
	{
		if (command->command == CCharacterCommand::CC_LevelEntrance)
		{
			command->x = 0;
			command->y = 0;
			bUpdated = true;
		}
	}
	return bUpdated;
}

//*****************************************************************************
void CCharacter::Defeat()
//Call this when the NPC is defeated (i.e. killed by anything except falling).
{
	this->bDefeated = true;
	this->HP = 0; //indicates defeat
	ASSERT(!IsCombatable()); //shouldn't be able to fight NPC again after defeat
}

//*****************************************************************************
bool CCharacter::OnStabbed(CCueEvents &CueEvents, const UINT /*wX*/, const UINT /*wY*/)
//This is called when the NPC is defeated in combat.
//
//Returns: whether character was killed
{
	Defeat();

	if (!IsVulnerable()) //if not vulnerable, NPC doesn't die on defeat
		return false;

	CueEvents.Add(CID_MonsterDiedFromStab, this);
	return true;
}

//*****************************************************************************
bool CCharacter::IsValidExpression(
//Parses an expression to determine its syntactical validity.
//See ::parseExpression for supported grammar
//
//Returns: whether the expression is valid
//
//Params:
	const WCHAR *pwStr, UINT& index, CDbHold *pHold,
	const char closingChar) //[default=0] if set, indicates that the specified character (e.g., close paren) can mark the end of this (nested) expression
{
	ASSERT(pwStr);
	ASSERT(pHold);
	SKIP_WHITESPACE(pwStr, index);

	if (pwStr[index] == W_t('+') || pwStr[index] == W_t('-'))
		++index;

	if (!IsValidTerm(pwStr, index, pHold))
		return false;

	SKIP_WHITESPACE(pwStr, index);
	while (pwStr[index]!=0)
	{
		//Parse another term.
		if (pwStr[index] == W_t('+') || pwStr[index] == W_t('-'))
			++index;
		else if (closingChar && pwStr[index] == W_t(closingChar)) //closing nested expression
			return true; //caller will parse the closing character
		else
			return false; //invalid symbol between terms

		if (!IsValidTerm(pwStr, index, pHold))
			return false;
	}

	return true;
}

//*****************************************************************************
bool CCharacter::IsValidTerm(const WCHAR *pwStr, UINT& index, CDbHold *pHold)
//Returns: whether a term in an expression is valid
{
	if (!IsValidFactor(pwStr, index, pHold))
		return false;

	while (pwStr[index]!=0)
	{
		//Parse another term.
		SKIP_WHITESPACE(pwStr, index);

		if (pwStr[index] == W_t('*') || pwStr[index] == W_t('/') || pwStr[index] == W_t('%'))
			++index;
		else
			//no more factors in this term
			return true;

		if (!IsValidFactor(pwStr, index, pHold))
			return false;
	}

	return true;
}

//*****************************************************************************
//
// factor = var | number | "(" expression ")" | primitive "(" comma-separated expressions as input parameters ")"
//
bool CCharacter::IsValidFactor(const WCHAR *pwStr, UINT& index, CDbHold *pHold)
//Returns: whether a factor in an expression is valid
{
	SKIP_WHITESPACE(pwStr, index);

	//A nested expression?
	if (pwStr[index] == W_t('('))
	{
		++index;
		if (!IsValidExpression(pwStr, index, pHold, ')')) //recursive call
			return false;
		if (pwStr[index] != W_t(')')) //should be parsing the close parenthesis at this point
			return false; //missing close parenthesis

		++index;
		return true;
	}

	//Number?
	if (iswdigit(pwStr[index]))
	{
		//Parse past digits.
		++index;
		while (iswdigit(pwStr[index]))
			++index;

		if (iswalpha(pwStr[index])) //i.e. of form <digits><alphas>
			return false; //invalid var name

		return true;
	}

	//Variable identifier?
	if (pwStr[index] == W_t('_') || iswalpha(pwStr[index])) //valid first char
	{
		//Find spot where var identifier ends.
		int endIndex = index + 1;
		while (isVarCharValid(pwStr[endIndex]))
			++endIndex;

		const WSTRING wVarName(pwStr + index, endIndex - index);

		//Continue parsing after identifier
		index = endIndex;

		//Is it a predefined var?
		const ScriptVars::Predefined eVar = ScriptVars::parsePredefinedVar(wVarName);
		if (eVar != ScriptVars::P_NoVar)
			return true;

		//Is it a hold var?
		if (pHold->GetVarID(wVarName.c_str()))
			return true;

		//Is it a function primitive?
		ScriptVars::PrimitiveType ePrimitive = ScriptVars::parsePrimitive(wVarName);
		if (ePrimitive != ScriptVars::NoPrimitive)
			return IsValidPrimitiveParameters(ePrimitive, pwStr, index, pHold);

		//Unrecognized identifier.
		return false;
	}
	else if (pwStr[index] == W_t('#') || pwStr[index] == W_t(':')) {
		//Check that array variable has index
		//Find spot where var identifier ends.
		int endIndex = index + 1;
		int spcTrail = 0;
		while (isVarCharValid(pwStr[endIndex]))
		{
			if (pwStr[endIndex] == W_t(' '))
				++spcTrail;
			else
				spcTrail = 0;
			++endIndex;
		}

		const WSTRING wVarName(pwStr + index, endIndex - index - spcTrail);
		index = endIndex;

		//Is it a hold var or predefined array?
		if (!pHold->GetVarID(wVarName.c_str()) &&
			ScriptVars::parsePredefinedArrayVar(wVarName) == ScriptVars::PA_NoVar)
			return false;

		if (pwStr[index] != W_t('['))
			return false;
		++index;

		if (!IsValidExpression(pwStr, index, pHold, ']')) //recursive call
			return false;
		if (pwStr[index] != W_t(']')) //should be parsing the close bracket at this point
			return false; //missing close bracket

		++index;

		return true;
	}

	//Invalid identifier
	return false;
}

//*****************************************************************************
bool CCharacter::IsValidPrimitiveParameters(
	ScriptVars::PrimitiveType ePrimitive,
	const WCHAR* pwStr, UINT& index, CDbHold* pHold)
{
	SKIP_WHITESPACE(pwStr, index);

	//Parse arguments surrounded by parens
	if (pwStr[index] != W_t('('))
		return false;
	++index;

	SKIP_WHITESPACE(pwStr, index);

	UINT numArgs = 0;
	if (pwStr[index] != W_t(')'))
	{
		UINT lookaheadIndex = index;
		while (IsValidExpression(pwStr, lookaheadIndex, pHold, ',')) //recursive call
		{
			index = lookaheadIndex;
			if (pwStr[index] != W_t(','))
				return false;

			++index;
			++numArgs;
			lookaheadIndex = index;
		}

		//no more commas; parse final argument
		if (!IsValidExpression(pwStr, index, pHold, ')')) //recursive call
			return false;
		++numArgs;
	}

	if (pwStr[index] != W_t(')')) //should be parsing the close parenthesis at this point
		return false; //missing close parenthesis
	++index;

	//Confirm correct parameter count for this primitive
	if (numArgs != ScriptVars::getPrimitiveRequiredParameters(ePrimitive))
		return false;

	return true;
}

//*****************************************************************************
int CCharacter::parseExpression(
//Parse and evaluate a simple nested expression for the grammar
//
// expression = ["+"|"-"] term {("+"|"-") term}
//
//Params:
	const WCHAR *pwStr, UINT& index, CCurrentGame *pGame, CCharacter *pNPC, //[default=NULL]
	const char closingChar) //[default=0] if set, indicates that the specified character (e.g., close paren) can mark the end of this (nested) expression
{
	ASSERT(pwStr);
	ASSERT(pGame);
	SKIP_WHITESPACE(pwStr, index);

	bool bAdd = true; //otherwise subtract
	if (pwStr[index] == W_t('+'))
		++index;
	else if (pwStr[index] == W_t('-'))
	{
		bAdd = false;
		++index;
	}

	const int term = parseTerm(pwStr, index, pGame, pNPC);
	int val = (bAdd ? term : -term);

	SKIP_WHITESPACE(pwStr, index);
	while (pwStr[index]!=0)
	{
		//Parse another term.
		if (pwStr[index] == W_t('+'))
		{
			bAdd = true;
			++index;
		}
		else if (pwStr[index] == W_t('-'))
		{
			bAdd = false;
			++index;
		}
		else if (closingChar && pwStr[index] == W_t(closingChar)) //closing nested expression
			return val; //caller will parse the closing character
		else
		{
			//parse error -- return the current value
			LogParseError(pwStr + index, "Parse error (bad symbol)");
			return val;
		}

		const int term = parseTerm(pwStr, index, pGame, pNPC);
		val += (bAdd ? term : -term);
	}

	return val;
}

//*****************************************************************************
//Parse and evaluate a term in an expression.
//
// term = factor {("*"|"/"|"%") factor}
//
int CCharacter::parseTerm(const WCHAR *pwStr, UINT& index, CCurrentGame *pGame, CCharacter *pNPC)
{
	int val = parseFactor(pwStr, index, pGame, pNPC);

	while (pwStr[index]!=0)
	{
		//Parse another term.
		SKIP_WHITESPACE(pwStr, index);

		bool bMultiply;
		bool bMod = false;
		if (pwStr[index] == W_t('*'))
		{
			bMultiply = true;
			++index;
		}
		else if (pwStr[index] == W_t('/'))
		{
			bMultiply = false;
			++index;
		}
		else if (pwStr[index] == W_t('%'))
		{
			bMod = true;
			++index;
		} else {
			//no more factors in this term -- return result
			return val;
		}

		const int factor = parseFactor(pwStr, index, pGame, pNPC);
		if (bMod)
		{
			if (factor) //no mod by zero
				val = val % factor;
		}
		else if (bMultiply)
			val *= factor;
		else {
			if (factor) //no divide by zero
				val /= factor;
		}
	}

	return val;
}

//*****************************************************************************
int CCharacter::parseNestedExpression(const WCHAR* pwStr, UINT& index, CCurrentGame* pGame, CCharacter* pNPC)
//Parse and evaluate a nested expression.
{
	ASSERT(pwStr[index] == W_t('('));
	++index; //pass left paren

	int val = parseExpression(pwStr, index, pGame, pNPC, ')'); //recursive call
	SKIP_WHITESPACE(pwStr, index);
	if (pwStr[index] == W_t(')'))
		++index;
	else
	{
		//parse error -- return the current value
		LogParseError(pwStr, "Parse error (missing close parenthesis)");
	}
	return val;
}

//*****************************************************************************
int CCharacter::parseNumber(const WCHAR* pwStr, UINT& index)
{
	ASSERT(iswdigit(pwStr[index]));

	const int val = _Wtoi(pwStr + index);

	//Parse past digits.
	++index;
	while (iswdigit(pwStr[index]))
		++index;

	if (iswalpha(pwStr[index])) //i.e. of form <digits><alphas>
	{
		//Invalid var name -- skip to end of it and return zero value.
		while (isVarCharValid(pwStr[index]))
			++index;

		LogParseError(pwStr, "Parse error (invalid var name)");

		return 0;
	}

	return val;
}

//*****************************************************************************
int CCharacter::parseFactor(const WCHAR *pwStr, UINT& index, CCurrentGame *pGame, CCharacter *pNPC)
//Parse and evaluate a factor in an expression.
{
	SKIP_WHITESPACE(pwStr, index);

	//A nested expression?
	if (pwStr[index] == W_t('('))
		return parseNestedExpression(pwStr, index, pGame, pNPC);

	//Number?
	if (iswdigit(pwStr[index]))
		return parseNumber(pwStr, index);

	//Variable identifier?
	if (pwStr[index] == W_t('_') || iswalpha(pwStr[index])) //valid first char
	{
		//Find spot where var identifier ends.
		int endIndex = index + 1;
		while (isVarCharValid(pwStr[endIndex]))
			++endIndex;

		const WSTRING wVarName(pwStr + index, endIndex - index);

		//Continue parsing after identifier
		index = endIndex;

		//Is it a predefined var?
		const ScriptVars::Predefined eVar = ScriptVars::parsePredefinedVar(wVarName);
		if (eVar != ScriptVars::P_NoVar)
		{
			if (!ScriptVars::IsStringVar(eVar)) {
				if (pNPC)
					return int(pNPC->getPredefinedVarInt(eVar));

				return pGame->getVar(eVar);
			}
		}

		//Is it a local hold var?
		if (pGame->pHold->GetVarID(wVarName.c_str())) {
			char* varName = pGame->pHold->getVarAccessToken(wVarName.c_str());
			const UNPACKEDVARTYPE vType = pGame->stats.GetVarType(varName);
			if (vType == UVT_int || vType == UVT_unknown) //valid int type
			{
				return pGame->stats.GetVar(varName, (int)0);
			}
		}

		//Is it a function primitive?
		ScriptVars::PrimitiveType ePrimitive = ScriptVars::parsePrimitive(wVarName);
		if (ePrimitive != ScriptVars::NoPrimitive)
			return parsePrimitive(ePrimitive, pwStr, index, pGame, pNPC);

		//else: unrecognized identifier -- just return a zero value below
	}
	else if (pwStr[index] == W_t('#') || pwStr[index] == W_t(':')) {
		//Parse array index, then look up the value if the index if valid
		//Find spot where var identifier ends.
		int endIndex = index + 1;
		int spcTrail = 0;
		while (isVarCharValid(pwStr[endIndex]))
		{
			if (pwStr[endIndex] == W_t(' '))
				++spcTrail;
			else
				spcTrail = 0;
			++endIndex;
		}

		const WSTRING wVarName(pwStr + index, endIndex - index - spcTrail);
		index = endIndex;

		ASSERT(pwStr[index] == W_t('['));
		++index; //pass left bracket

		int arrayIndex = parseExpression(pwStr, index, pGame, pNPC, ']'); //recursive call
		SKIP_WHITESPACE(pwStr, index);
		if (pwStr[index] == W_t(']'))
			++index;
		else
		{
			//parse error -- return the current value
			LogParseError(pwStr, "Parse error (missing close bracket)");
		}

		//Is it a predefined array var?
		const ScriptVars::PredefinedArray eVar = ScriptVars::parsePredefinedArrayVar(wVarName);
		if (eVar != ScriptVars::PA_NoVar) {
			if (ScriptVars::IsCharacterPredefinedArray(eVar)) {
				if (!pNPC) {
					return 0;
				}

				return pNPC->getPredefinedArrayValue(eVar, arrayIndex);
			}

			return pGame->getPredefinedArrayValue(eVar, arrayIndex);
		}

		UINT varId = pGame->pHold->GetVarID(wVarName.c_str());
		ScriptArrayMap& scriptArrays = pGame->scriptArrays;
		return getArrayValue(scriptArrays, varId, arrayIndex);
	}

	//Invalid identifier
	LogParseError(pwStr, "Parse error(invalid var name)");

	return 0;
}

//*****************************************************************************
//Parses and evaluates a primitive function call in the context of the game object.
//
//Returns: calculated value from call to primitive
int CCharacter::parsePrimitive(
	ScriptVars::PrimitiveType ePrimitive,
	const WCHAR* pwStr, UINT& index, CCurrentGame* pGame, CCharacter* pNPC)
{
	SKIP_WHITESPACE(pwStr, index);

	ASSERT(pwStr[index] == W_t('('));
	++index; //pass left paren

	SKIP_WHITESPACE(pwStr, index);

	vector<int> params;

	if (pwStr[index] != W_t(')')) {
		UINT lookaheadIndex = index;
		while (IsValidExpression(pwStr, lookaheadIndex, pGame->pHold, ',')) //recursive call
		{
			params.push_back(parseExpression(pwStr, index, pGame, pNPC, ',')); //recursive call
			ASSERT(pwStr[index] == W_t(','));
			++index;
			lookaheadIndex = index;
		}

		//no more commas; parse final argument
		params.push_back(parseExpression(pwStr, index, pGame, pNPC, ')')); //recursive call
	}

	if (pwStr[index] == W_t(')')) {
		++index;
	} else {
		LogParseError(pwStr, "Parse error in primitive parameter list (missing close parenthesis)");
	}

	if (params.size() == ScriptVars::getPrimitiveRequiredParameters(ePrimitive))
		return pGame->EvalPrimitive(ePrimitive, params);

	LogParseError(pwStr, "Parse error in primitive parameter list (incorrect argument count)");
	return 0;
}

//***************************************************************************************
bool CCharacter::HasUnansweredQuestion(CCueEvents &CueEvents) const
{
	for (const CAttachableObject *pObj = CueEvents.GetFirstPrivateData(CID_MonsterSpoke);
			pObj != NULL; pObj = CueEvents.GetNextPrivateData())
	{
		const CMonsterMessage *pMessage = DYN_CAST(const CMonsterMessage*, const CAttachableObject*, pObj);
		if (pMessage->pSender == this)
			return true;
	}

	return false;
}

//*****************************************************************************
bool CCharacter::IsCommandTypeIn(
//Returns: If a command of the given type is in the given range (inclusive)
	const int startIndex,
	const int endIndex,
	const CCharacterCommand::CharCommand command
) const
{
	ASSERT(startIndex < commands.size());
	ASSERT(endIndex < commands.size());

	for (int i = startIndex; i <= endIndex; ++i) {
		if (this->commands[i].command == command) {
			return true;
		}
	}

	return false;
}

//*****************************************************************************
void CCharacter::Process(
//Process a character for movement.
//
//Params:
	const int nLastCommand,   //(in) Last player command.
	CCueEvents &CueEvents)  //(in/out) Accepts pointer to a cues object that will be populated
							//with codes indicating events that happened that may correspond to
							//sound or graphical effects.
{
//If executing a command normally, calling this will end the character's turn.
//If the command was being evaluated as an If conditional, continue processing the next command.
#define STOP_COMMAND {if (!this->wJumpLabel) goto Finish; bIfConditionFailed = true; bProcessNextCommand=true; break;}

//Call this one instead if evaluating the condition took a turn and no more commands should be executed now.
#define STOP_DONECOMMAND {if (!this->wJumpLabel) goto Finish; bIfConditionFailed = true; break;}

	//Only character monsters taking up a single tile are implemented.
	ASSERT(!bIsSerpent(GetResolvedIdentity()));

	//Being outside of a wall is instantly lethal for wall-dwellers
	if (IsWallDwelling()) {
		if (KillIfOutsideWall(CueEvents)) {
			return;
		}
	}

	//Skip script execution if no commands to play.
	if (this->wCurrentCommandIndex >= this->commands.size())
		goto Finish;

	{ //scoping
	CCurrentGame *pGame = const_cast<CCurrentGame*>(this->pCurrentGame);
	if (HasUnansweredQuestion(CueEvents) || pGame->HasUnansweredQuestion(this)) //don't execute further commands until current question is answered
		goto Finish;

	//If disabled, don't execute any script commands during combat.
	if (!this->bExecuteScriptOnCombat && pGame->InCombat() &&
			!this->bGlobal) //...this doesn't affect global scripts
	{
		pGame->bContinueCutScene = true; //cut scenes can keep going
		goto Finish; //just process persistent monster-like behaviors
	}

	CDbRoom& room = *(pGame->pRoom);
	CSwordsman& player = *pGame->pPlayer;

	// Some commands should not have side effects when previewing a room remotely
	const bool bRoomBeingDisplayedOnly = pGame->IsRoomBeingDisplayedOnly();

	// Don't process a character script when previewing a room if the script is marked as ended
	// This prevents removed characters from coming back when previewing the room you are currently in
	if (bRoomBeingDisplayedOnly && this->bScriptDone)
		goto Finish;

	//Keep track of swordsman's orientation on previous and current turn.
	this->wLastSO = this->wSO;
	this->wSO = player.wO;
	if (this->wLastSO == NO_ORIENTATION) this->wLastSO = this->wSO;   //init before first turn

	//On player room entrance, as a preprocessing step, execute commands that
	//don't require a turn to execute (e.g., visibility, gotos, etc.).
	bool bExecuteNoMoveCommands = pGame->ExecutingNoMoveCommands();

	this->bWaitingForCueEvent = this->bIfBlock = this->bIfConditionFailed = this->bIfNot = false;
	this->wSwordMovement = NO_ORIENTATION;
	this->wJumpLabel = 0;

	//Simple infinite loop checking.
	UINT wTurnCount = 0, wVarSets = 0;

	UINT px, py, pw, ph, pflags;  //command parameters

	bool bProcessNextCommand;     //true if next command should be initiated this turn
	do {
		if (this->wTurnDelay)
		{
			//Skip turn.
			--this->wTurnDelay;
			pGame->bContinueCutScene = true;
			goto Finish;
		}

		//Stop if no more commands to play.
		if (this->wCurrentCommandIndex >= this->commands.size())
			goto Finish;

		bProcessNextCommand = false;

		//While script commands are still executing, any cut scene playing may continue.
		pGame->bContinueCutScene = true;

		CCharacterCommand& command = this->commands[this->wCurrentCommandIndex];
		switch (command.command)
		{
			case CCharacterCommand::CC_Appear:
			{
				//Appear at current square.
				bProcessNextCommand = true;

				if (this->bVisible)
					break; //already in room
				if (this->bGlobal)
					break; //can't appear when running as a global script
				if (this->equipType != ScriptFlag::NotEquipment)
					break; //can't appear as inventory equipment

				const UINT identity = GetResolvedIdentity();
				if (identity >= CHARACTER_TYPES)
					break;	//nothing to show -- can't appear

				//Ensure square is available before appearing.
				ASSERT(room.IsValidColRow(this->wX, this->wY));
				if (room.GetMonsterAtSquare(this->wX, this->wY) != NULL ||
						pGame->IsPlayerAt(this->wX, this->wY))
					STOP_COMMAND;

				//Place character on starting square.
				this->bVisible = true;
				SetSwordSheathed();
				ASSERT(!room.pMonsterSquares[room.ARRAYINDEX(this->wX,this->wY)]);
				room.pMonsterSquares[room.ARRAYINDEX(this->wX,this->wY)] = this;

				//Check for stepping on pressure plate.
				if (room.GetOSquare(this->wX, this->wY) == T_PRESSPLATE && !IsFlying())
					room.ActivateOrb(this->wX, this->wY, CueEvents, OAT_PressurePlate);

				bExecuteNoMoveCommands = true;	//allow executing commands that don't require moves immediately
			}
			break;
			case CCharacterCommand::CC_AppearAt:
			{
				//Appear at square (x,y).
				bProcessNextCommand = true;

				if (this->bVisible)
					break; //already in room
				if (this->bGlobal)
					break; //can't appear when running as a global script
				if (this->equipType != ScriptFlag::NotEquipment)
					break; //can't appear as inventory equipment

				const UINT identity = GetResolvedIdentity();
				if (identity >= CHARACTER_TYPES)
					break;	//nothing to show -- can't appear

				//Ensure square is available before appearing.
				getCommandXY(command, px, py);
				if (!room.IsValidColRow(px,py) ||
						room.GetMonsterAtSquare(px, py) != NULL ||
						pGame->IsPlayerAt(px, py))
					STOP_COMMAND;

				//Place character on starting square.
				this->bVisible = true;
				this->wPrevX = this->wX = px;
				this->wPrevY = this->wY = py;
				ASSERT(!room.pMonsterSquares[room.ARRAYINDEX(this->wX,this->wY)]);
				room.pMonsterSquares[room.ARRAYINDEX(this->wX,this->wY)] = this;
				SetSwordSheathed();

				//Check for stepping on pressure plate.
				if (room.GetOSquare(this->wX, this->wY) == T_PRESSPLATE && !IsFlying())
					room.ActivateOrb(this->wX, this->wY, CueEvents, OAT_PressurePlate);

				bExecuteNoMoveCommands = true;	//allow executing commands that don't require moves immediately
			}
			break;
			case CCharacterCommand::CC_Disappear:
			{
				//Remove character from room (i.e. remove from view and action,
				//but script keeps running).
				bProcessNextCommand = true;

				if (!this->bVisible)
					break; //not in room

				Disappear();
				bExecuteNoMoveCommands = true;	//allow executing commands that don't require moves immediately
			}
			break;

			case CCharacterCommand::CC_MoveTo:
			{
				//Move to square (x,y) or target set in flags.
				//If w is set, then forbid turning while moving.
				//If h is set, then take only a single step before advancing to next command.
				//However, if the NPC is not visible, then a coord change to the destination occurs instantly.
				if (bExecuteNoMoveCommands && IsVisible())
				{
					//If the move is used as an If condition, back up to the If
					//so the check is performed for real next turn.
					if (this->wJumpLabel)
						--this->wCurrentCommandIndex;
					goto Finish;
				}

				//Move toward square (x,y) or target set by flags.
				UINT wDestX, wDestY;
				getCommandParams(command, px, py, pw, ph, pflags);
				wDestX = px;
				wDestY = py;
				if (!room.IsValidColRow(px,py))
				{
					bProcessNextCommand = true;
					break;
				}
				if (pflags)
				{
					CCoord *pDest = NULL;
					if ((pflags & ScriptFlag::PLAYER) != 0)
						pDest = (CCoord*)&player;
					else if ((pflags & ScriptFlag::HALPH) != 0)
						pDest = room.GetMonsterOfType(M_HALPH);
					else if ((pflags & ScriptFlag::MONSTER) != 0)
						pDest = room.pFirstMonster;
					else if ((pflags & ScriptFlag::NPC) != 0)
						pDest = room.GetMonsterOfType(M_CHARACTER);
					else if ((pflags & ScriptFlag::PDOUBLE) != 0)
					{
						if (!(pDest = room.GetMonsterOfType(M_MIMIC)))
							if (!(pDest = room.GetMonsterOfType(M_DECOY)))
								pDest = room.GetMonsterOfType(M_CLONE);
					}
					else if ((pflags & ScriptFlag::SELF) != 0)
						break; //always at this position by definition
					else if ((pflags & ScriptFlag::SLAYER) != 0)
						pDest = room.GetMonsterOfType(M_SLAYER);
					else if ((pflags & ScriptFlag::BEETHRO) != 0)
					{
						if (player.wAppearance == M_BEETHRO)
							pDest = (CCoord*)&player;
						else
							pDest = room.GetMonsterOfType(M_BEETHRO);
					}
					if (!pDest)
						STOP_COMMAND;

					wDestX = pDest->wX;
					wDestY = pDest->wY;
				}

				//When not visible, go to destination instantly.
				if (!IsVisible())
				{
					this->wX = wDestX;
					this->wY = wDestY;

					CCoordSet coords(this->wX, this->wY);
					coords.insert(wDestX, wDestY);
					room.Plot(coords); //update room
				}

				if (this->wX == wDestX && this->wY == wDestY)
				{
					//At destination -- done with this command.
					bProcessNextCommand = true;
					break;
				}
				int dxFirst, dyFirst, dx, dy;
				GetDirectMovement(wDestX, wDestY, dxFirst, dyFirst, dx, dy,
						this->movementIQ, true);
				if (!dx && !dy)
				{
					if (ph)
					{
						//If single step, then advance to next command when can't move
						if (!pw)  //allow turning to face the intended direction
						{
							if (!bEntityHasSword(GetResolvedIdentity())) //only if w/o a sword
								SetOrientation(dxFirst,dyFirst);
						}
						break;
					}
					STOP_COMMAND;
				}

				//If monster type has a sword, then it must rotate slowly, and
				//it can't move on the same turn it is rotating.
				const bool bAllowTurning = !pw;
				if (bAllowTurning)
					if (bEntityHasSword(GetResolvedIdentity()) && HasSword())
					{
						const UINT wOldO = this->wO;
						if (MakeSlowTurn(nGetO(dx, dy))) //toward desired direction
						{
							this->wSwordMovement = CSwordsman::GetSwordMovement(
									this->wO == nNextCO(wOldO) ? CMD_C : CMD_CC, this->wO);
							if (ph)  //single step?
								break;
							STOP_DONECOMMAND;
						}
					}

				MoveCharacter(dx, dy, bAllowTurning, CueEvents);

				//Repeat command until arrived at destination.
				if (ph)  //single step?
					break;
				if (this->wX != px || this->wY != py)
					STOP_DONECOMMAND;
			}
			break;
			case CCharacterCommand::CC_MoveRel:
			{
				//Move (x,y) relative to current position. If w is set, then forbid turning while moving.
				//If h is set, then take only a single step before advancing to next command.
				//However, if the NPC is not visible, then a coord change to the destination occurs instantly.
				if (bExecuteNoMoveCommands && IsVisible())
				{
					//If the move is used as an If condition, back up to the If
					//so the check is performed for real next turn.
					if (this->wJumpLabel)
						--this->wCurrentCommandIndex;
					goto Finish;
				}

				//Move relative (x,y).
				getCommandRect(command, px, py, pw, ph);
				if (!this->bMovingRelative)
				{
					//Get relative vector first time this very command is invoked.
					this->wExitingRoomO = NO_ORIENTATION; //none by default
					if (!px && !py)
					{
						//Relative movement is zero -- nothing to do.
						bProcessNextCommand = true;
						break;
					}
					int nXDest = (int)this->wX + (int)px;
					int nYDest = (int)this->wY + (int)py;
					if (nXDest < 0)
					{
						this->wExitingRoomO = W;
						nXDest = 0;
					}
					else if (nXDest >= (int)room.wRoomCols)
					{
						this->wExitingRoomO = E;
						nXDest = room.wRoomCols - 1;
					}
					if (nYDest < 0)
					{
						nYDest = 0;
						this->wExitingRoomO = N;
					}
					else if (nYDest >= (int)room.wRoomRows)
					{
						nYDest = room.wRoomRows - 1;
						this->wExitingRoomO = S;
					}

					//When not visible, go to destination instantly.
					if (!IsVisible() && this->wExitingRoomO == NO_ORIENTATION)
					{
						this->wX = nXDest;
						this->wY = nYDest;

						CCoordSet coords(this->wX, this->wY);
						coords.insert(nXDest, nYDest);
						room.Plot(coords); //update room
						break;
					}

					this->wXRel = nXDest;
					this->wYRel = nYDest;
					this->bMovingRelative = true;
				}
				int dxFirst, dyFirst, dx, dy;
				GetDirectMovement(this->wXRel, this->wYRel, dxFirst, dyFirst, dx, dy,
						this->movementIQ, true);
				if (!dx && !dy)
				{
					if (ph && IsVisible())
					{
						//If single step, then advance to next command when can't move
						if (!pw)  //allow turning to face the intended direction
						{
							if (!bEntityHasSword(GetResolvedIdentity())) //only if w/o a sword
								SetOrientation(dxFirst,dyFirst);
						}
						this->bMovingRelative = false;
						break;
					}

					//If NPC is to cause a room exit (only when player role is NONE)
					//then the zero movement delta chosen above indicates the NPC
					//may be ready to exit the room.
					if (this->wExitingRoomO != NO_ORIENTATION &&
							//NPC can only force a room exit when player is not in room
							player.wIdentity == M_NONE)
					{
						//Exit if already at room edge.
						bool bExit = false;
						switch (this->wExitingRoomO)
						{
							case N:
								bExit = this->wY == 0;
							break;
							case W:
								bExit = this->wX == 0;
							break;
							case S:
								bExit = this->wY == room.wRoomRows-1;
							break;
							case E:
								bExit = this->wX == room.wRoomCols-1;
							break;
							default: ASSERT(!"Invalid exit."); break;
						}
						if (bExit)
						{
							//Set this command to finished, then load new room.
							this->bMovingRelative = false;
							ASSERT(this->wCurrentCommandIndex < this->commands.size());
							++this->wCurrentCommandIndex;

							if (pGame->LoadNewRoomForExit(this->wExitingRoomO, CueEvents))
								return;

							//If the current room couldn't be exited in this direction,
							//then current room play may continue as if this
							//command completed this turn anyway.
						}
					}

					STOP_COMMAND;
				}

				//If monster type has a sword, then it must rotate slowly, and
				//it can't move on the same turn it is rotating.
				const bool bAllowTurning = !pw;
				if (bAllowTurning)
					if (bEntityHasSword(GetResolvedIdentity()) && HasSword())
					{
						const UINT wOldO = this->wO;
						if (MakeSlowTurn(nGetO(dx, dy))) //toward desired direction
						{
							this->wSwordMovement = CSwordsman::GetSwordMovement(
									this->wO == nNextCO(wOldO) ? CMD_C : CMD_CC, this->wO);
							if (ph)  //single step?
							{
								this->bMovingRelative = false;
								break;
							}
							STOP_DONECOMMAND;
						}
					}

				MoveCharacter(dx, dy, bAllowTurning, CueEvents);

				//Repeat command until arrived at destination.
				if (ph)  //single step?
				{
					this->bMovingRelative = false;
					break;
				}
				if (this->wX != this->wXRel || this->wY != this->wYRel)
					STOP_DONECOMMAND;

				//Arrived.
				this->bMovingRelative = false;
			}
			break;
			case CCharacterCommand::CC_FaceDirection:
			{
				//Turn to face indicated direction.
				if (bExecuteNoMoveCommands && this->bVisible)
				{
					//If the move is used as an If condition, back up to the If
					//so the check is performed for real next turn.
					if (this->wJumpLabel)
						--this->wCurrentCommandIndex;
					goto Finish;
				}

				const UINT wOldO = this->wO;
				getCommandX(command, px);
				switch (px)
				{
					case CMD_C: this->wO = nNextCO(this->wO);
						this->wSwordMovement = CSwordsman::GetSwordMovement(CMD_C, this->wO);
					break;
					case CMD_CC: this->wO = nNextCCO(this->wO);
						this->wSwordMovement = CSwordsman::GetSwordMovement(CMD_CC, this->wO);
					break;
					default:
						if (!IsValidOrientation(px) && px != NO_ORIENTATION)
							break; //not valid -- do nothing
						this->wO = px;
					break;
				}
				SetSwordSheathed();
				if (!this->bVisible || //turning doesn't take time when not in room
						wOldO == this->wO) //already facing this way
					bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_ActivateItemAt:
			{
				//Activate item at (x,y).  Works only for the following items.
				getCommandXY(command, px, py);
				if (!room.IsValidColRow(px, py))
					break;

				const UINT lightVal = room.tileLights.GetAt(px, py);
				if (bIsWallLightValue(lightVal))
				{
					//Toggle wall light.  Doesn't expend a turn.
					room.tileLights.Add(px, py, WALL_LIGHT + ((lightVal + LIGHT_OFF) % 256));
					CueEvents.Add(CID_LightToggled);
					bProcessNextCommand = true;
				}
				switch (room.GetTSquare(px, py))
				{
					case T_LIGHT:
						//Toggle a light.  Doesn't expend a turn.
						room.ToggleLight(px, py, CueEvents);
						bProcessNextCommand = true;
					break;
					case T_TOKEN:
						//Activate a token.  Doesn't expend a turn.
						pGame->ActivateTokenAt(px, py);
						bProcessNextCommand = true;
					break;

					case T_BOMB:
						if (pGame->wTurnNo > 0) //not on room entrance, since the player could die immediately
						{
							//Explode a bomb immediately.  Doesn't expend a turn.
							room.ExplodeBomb(CueEvents, px, py);
							if (IsAlive())
								bProcessNextCommand = true;
						} else {
							//Pause script until after first turn to explode the bomb.
							STOP_COMMAND;
						}
					break;
					case T_POWDER_KEG:
						if (pGame->wTurnNo > 0) //not on room entrance, since the player could die immediately
						{
							//Explode a keg immediately.  Doesn't expend a turn.
							room.ExplodePowderKeg(CueEvents, px, py);
							if (IsAlive())
								bProcessNextCommand = true;
						} else {
							//Pause script until after first turn to explode the keg.
							STOP_COMMAND;
						}
						break;
					case T_FUSE:
						//Light fuse.  Doesn't expend a turn.
						room.LightFuse(CueEvents, px, py,
								//don't cause waiting another turn when executed on room entrance
								pGame->wTurnNo > 0);
						bProcessNextCommand = true;
					break;

					case T_ORB:
						//Activate orb.
						if (bExecuteNoMoveCommands) return;
						room.ActivateOrb(px, py, CueEvents, OAT_ScriptOrb);
						bProcessNextCommand = true;
					break;

					default:
					{
						const UINT oTile = room.GetOSquare(px, py);
						switch (oTile)
						{
							case T_PRESSPLATE:
							{
								//Activate pressure plate.
								if (bExecuteNoMoveCommands) return;

								//Determine tile location of pressure plate data object.
								UINT wX = px, wY = py;
								COrbData *pData = room.GetPressurePlateAtCoords(wX, wY);
								if (pData)
								{
									//Activate the pressure plate from this tile.
									wX = pData->wX;
									wY = pData->wY;
								}
								room.ActivateOrb(wX, wY, CueEvents, OAT_ScriptPlate);
								bProcessNextCommand = true;
							}
							break;
							case T_DOOR_Y: case T_DOOR_B: case T_DOOR_G: case T_DOOR_R: case T_DOOR_C: case T_DOOR_MONEY:
							case T_DOOR_YO: case T_DOOR_BO: case T_DOOR_GO: case T_DOOR_RO: case T_DOOR_CO: case T_DOOR_MONEYO:
								//Toggle this door.
								room.ToggleDoor(px, py, CueEvents);
								bProcessNextCommand = true;
							break;
							default:
								//No item to active on this tile.  Just continue script.
								bProcessNextCommand = true;
							break;
						}
					}
					break;
				}
			}
			break;
			case CCharacterCommand::CC_AddRoomToMap:
			{
				if (!bRoomBeingDisplayedOnly)
				{
					//Add room at (x,y) to player's mapped rooms.
					const UINT roomID = pGame->pLevel->GetRoomIDAtCoords(
						command.x, pGame->pLevel->dwLevelID * 100 + command.y);
					if (roomID)
					{
						const bool bMarkExplored = command.w != 0;
						const MapState mapState = bMarkExplored ? MapState::Explored : MapState::NoDetail;
						pGame->AddRoomToMap(roomID, mapState);
						pGame->UpdateStoredMapState(roomID, mapState);
						CueEvents.Add(CID_LevelMap, new CAttachableWrapper<UINT>(
							bMarkExplored ? T_MAP_DETAIL : T_MAP));
					}
				}
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_SetMapIcon:
				SetMapIcon(command, pGame, CueEvents);
				bProcessNextCommand = true;
			break;
			case CCharacterCommand::CC_Autosave:
			{
				if (!bRoomBeingDisplayedOnly)
				{
					//Creat an autosave with identifier 'label' after room processing is done
					CDbMessageText* pAutosaveName = new CDbMessageText();
					*pAutosaveName = command.label.c_str();
					CueEvents.Add(CID_MakeAutosave, pAutosaveName, true);
				}
				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_Wait:
			{
				//Set to wait for X turns.
				getCommandX(command, px);
				if (px)
				{
					//If a move can't be made right now, then don't register
					//the delay until next turn to avoid an additional turn delay
					//in loops after it completes.
					if (bExecuteNoMoveCommands && !this->bGlobal)
						STOP_COMMAND;

					this->wTurnDelay = px;
					--this->wTurnDelay; //This turn counts as one of them.
				}
				//else: when a 0 wait is specified, stop executing commands until the next turn
			}
			break;
			case CCharacterCommand::CC_WaitForCueEvent:
			{
				//Wait for cue event X to fire.
				const CUEEVENT_ID cid = static_cast<CUEEVENT_ID>(command.x);
				if (!CueEvents.HasOccurred(cid))
				{
					//If NPC is waiting, try to catch event at end of game turn in CheckForCueEvent().
					//!!NOTE: This won't work for conditional "If <late cue event>".
					if (!this->wJumpLabel)
						this->bWaitingForCueEvent = true;
					STOP_COMMAND;
				}
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_WaitForDefeat:
			{
				//Wait until the NPC-monster is defeated in combat.
				if (!this->bDefeated)
					STOP_COMMAND;

				this->bDefeated = false; //reset this flag to allow another defeat if desired
				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_WaitForRect:
			{
				//Wait until a specified entity is in rect (x,y,w,h).
				//
				//Note that width and height are zero-indexed.
				if (!IsValidEntityWait(command, room))
					STOP_COMMAND;
				if (!IsEntityAt(command, room, player))
					STOP_COMMAND;

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_WaitForNotRect:
			{
				//Wait until NONE of the specified entities are in rect (x,y,w,h).
				//
				//Note that width and height are zero-indexed.
				if (!IsValidEntityWait(command, room))
					STOP_COMMAND;
				if (IsEntityAt(command, room, player))
					STOP_COMMAND;

				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_WaitForEntityType:
			{
				//Wait until a specified entity type is in rect (x,y,w,h).
				//Note that width and height are zero-indexed.
				if (!IsValidEntityWait(command, room))
					STOP_COMMAND;
				if (!IsEntityTypeAt(command, room, player))
					STOP_COMMAND;

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_WaitForNotEntityType:
			{
				//Wait until NO specified entity type is in rect (x,y,w,h).
				//Note that width and height are zero-indexed.
				if (!IsValidEntityWait(command, room))
					STOP_COMMAND;
				if (IsEntityTypeAt(command, room, player))
					STOP_COMMAND;

				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_WaitForDoorTo:
			{
				//Wait for door at (x,y) to (w=close/open).
				if (!IsDoorStateAt(command, room))
					STOP_COMMAND;

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_WaitForTurn:
			{
				//Wait until play reaches turn X.
				getCommandX(command, px);
				if (pGame->wSpawnCycleCount < px)
					STOP_COMMAND;
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_WaitForPlayerToFace:
			{
				//Wait until player faces orientation X.
				if (!IsPlayerFacing(command, player))
					STOP_COMMAND;

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_WaitForPlayerToMove:
			{
				//Wait until player moves in direction X.
				if (!DidPlayerMove(command, player, nLastCommand))
					STOP_COMMAND;

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_WaitForPlayerToTouchMe:
			{
				//Wait until player bumps into me (on this turn).
				if (player.wX == this->wX && player.wY == this->wY && !bRoomBeingDisplayedOnly)
					this->bPlayerTouchedMe = true; //standing on an invisible NPC counts

				if (!this->bPlayerTouchedMe)
					STOP_COMMAND;
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_WaitForOpenMove:
			{
				//Wait until NPC may take a step or turn toward orientation X.
				if (IsVisible())
				{
					bool bOpen = true;
					UINT wSX, wSY;
					getCommandX(command, px);
					switch (px)
					{
						case N: case S: case E: case W:
						case NW: case SW: case NE: case SE:
						{
							//Can I move in this direction?
							int dxFirst, dyFirst, dx, dy;
							UINT wMove = px;
							UINT wDestX = this->wX + nGetOX(wMove);
							UINT wDestY = this->wY + nGetOY(wMove);
							GetBeelineMovementDumb(wDestX, wDestY, dxFirst, dyFirst, dx, dy);
							if (!dx && !dy)
								bOpen = false;
							else
							{
								//Can I move here without stabbing something that would kill me?
								const UINT wOldX = this->wX, wOldY = this->wY;
								this->wX = wDestX; //temp change to perform these queries
								this->wY = wDestY;
								if (GetSwordCoords(wSX, wSY) && !DoesSquareRemoveSword(wDestX, wDestY))
									if (!IsSafeToStab(wSX, wSY))
										bOpen = false;
								this->wX = wOldX;
								this->wY = wOldY;
							}
						}
						break;
						case CMD_C:
						case CMD_CC:
						{
							const UINT wOldO = this->wO;
							this->wO = (px == CMD_C) ? nNextCO(this->wO) : nNextCCO(this->wO);
							if (GetSwordCoords(wSX, wSY))
							{
								if (!IsSafeToStab(wSX, wSY))
									bOpen = false;
							}
							this->wO = wOldO;
						}
						break;
						default: break;
					}
					if (!bOpen)
						STOP_COMMAND;
				}
				bProcessNextCommand = true;
			}

			case CCharacterCommand::CC_WaitForOpenTile:
			{
				//Wait for target tile to not contain an obstacle (not accounting for movement direction)
				if (!IsOpenTileAt(command, pGame))
					STOP_COMMAND;

				bProcessNextCommand = true;
			}

			case CCharacterCommand::CC_Label:
				//A comment or destination marker for a GoTo command.
				bProcessNextCommand = true;
			break;
			case CCharacterCommand::CC_GoSub:
			case CCharacterCommand::CC_GoTo:
			{
				//Continue executing script commands from marked jump point.
				//Will continue script if jump point is invalid.
				const int wNextIndex = GetIndexOfCommandWithLabel(command.x);
				this->bParseIfElseAsCondition = false;
				if (wNextIndex != NO_LABEL) {
					if (command.command == CCharacterCommand::CC_GoSub)
						this->jumpStack.push_back(this->wCurrentCommandIndex + 1);
					this->wCurrentCommandIndex = wNextIndex;
				} else {
					++this->wCurrentCommandIndex; //invalid jump -- just play next command
				}
				bProcessNextCommand = true;
			}
			continue;   //don't increment wCurrentCommandIndex again
			case CCharacterCommand::CC_Return:
				if (this->jumpStack.empty()) {
					this->wCurrentCommandIndex = this->commands.size(); //done with script execution
				} else {
					this->wCurrentCommandIndex = this->jumpStack.back();
					this->jumpStack.pop_back();
				}
				bProcessNextCommand = true;
			continue;   //don't increment wCurrentCommandIndex again

			case CCharacterCommand::CC_Speech:
			{
				//Deliver speech dialog.
				if (!command.pSpeech)
					break; //robustness check
				CFiredCharacterCommand *pSpeech = new CFiredCharacterCommand(this, &command,
					pGame->wTurnNo, this->dwScriptID, this->wCurrentCommandIndex);
				pSpeech->text = pGame->ExpandText(
						(const WCHAR*)command.pSpeech->MessageText, this);

				CueEvents.Add(CID_Speech, pSpeech);	//don't attach object to event
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_FlushSpeech:
			{
				//Remove queued speech commands (front end: either display immediately or discard).
				CFiredCharacterCommand *pFlushSpeech = new CFiredCharacterCommand(this, &command,
					pGame->wTurnNo, this->dwScriptID, this->wCurrentCommandIndex);
				pFlushSpeech->bFlush = true;
				pFlushSpeech->bPlaySound = command.x != 0;
				CueEvents.Add(CID_Speech, pFlushSpeech);	//don't attach -- it should be deleted by handler
				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_AnswerOption:
			{
				//Text answer option (speech text) for a Question command that jumps to Label (x).
				if (this->answerOptions.size() < MAX_ANSWERS)
					this->answerOptions += this->wCurrentCommandIndex;
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_Question:
			{
				//Ask a yes/no or multiple choice question (speech text).

				//Wait on questions if they're being asked when the player can't make moves.
				if (pGame->ExecutingNoMoveCommands() || pGame->InCombat())
				{
					//If the question follows an If condition, back up to the If
					//so the check is performed for real next turn.
					if (this->wJumpLabel)
						--this->wCurrentCommandIndex;
					return;
				}

				//Ignore set of answers if question is an If condition (i.e. follows an If command)
				this->bYesNoQuestion = this->answerOptions.empty() || this->bIfBlock;
				CDbSpeech *pSpeech = command.pSpeech;
				ASSERT(pSpeech);
				const WCHAR *pText = (const WCHAR*)pSpeech->MessageText;
				WSTRING wstr = pGame->ExpandText(pText, this);
				CMonsterMessage *pMessage = new CMonsterMessage(
						this->bYesNoQuestion ? MMT_YESNO : MMT_MENU, wstr.c_str(), this);
				CueEvents.Add(CID_MonsterSpoke, pMessage, true);

				//Stop processing until answer to question is received, then resume next turn.
				++this->wCurrentCommandIndex;
				goto Finish;
			}
			break;

			case CCharacterCommand::CC_SetMusic:
			{
				//Set music being played to X (custom dataID W/label).
				pGame->music.clear();

				if (!command.label.empty())
					pGame->music.songMood = command.label;
				else
				{
					pGame->music.musicEnum = command.x; //enumeration
					pGame->music.musicID = command.w;   //dataID
					pGame->music.bPlayMusicID = true;
				}
				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_Imperative:
			{
				//Flag NPC imperative.
				bProcessNextCommand = true;

				const ScriptFlag::Imperative eNewImperative = (ScriptFlag::Imperative)command.x;
				switch (eNewImperative)
				{
					case ScriptFlag::Killable:
						this->bVulnerable = true;
					break;
					case ScriptFlag::Unkillable:
						this->bVulnerable = false;
					break;
					case ScriptFlag::MissionCritical:
						this->bMissionCritical = true;
					break;
					case ScriptFlag::NotMissionCritical:
						this->bMissionCritical = false;
					break;
					case ScriptFlag::Die:
						//Stop script execution whether visible or not.
						bProcessNextCommand = false;
						if (pGame->wPlayerTurn == 0)
							return; //wait until first move to display death

						this->wCurrentCommandIndex = this->commands.size();
						if (this->bVisible)
						{
							//NPC dies.
							CueEvents.Add(CID_MonsterDiedFromStab, this);

							CCueEvents Ignored;
							SetKillInfo(NO_ORIENTATION); //center stab effect
							room.KillMonster(this, Ignored, true);
						}
					break;
					case ScriptFlag::Safe:
						this->bSafeToPlayer = true;
					break;
					case ScriptFlag::Deadly:
						this->bSafeToPlayer = this->bSwordSafeToPlayer = false;
					break;
					case ScriptFlag::SwordSafeToPlayer:
						this->bSwordSafeToPlayer = true;
					break;

					//Whether changes to player stats are displayed on screen.
					case ScriptFlag::HideStatChanges:
						this->bShowStatChanges = false;
					break;
					case ScriptFlag::ShowStatChanges:
						this->bShowStatChanges = true;
					break;

					//Whether a not-visible NPC (i.e. not occupying a room tile) is displayed on screen.
					case ScriptFlag::NoGhostDisplay:
						this->bGhostImage = false;
						if (this->bMinimapTreasure) {
							room.Plot(CCoordSet(this->wX, this->wY)); //map redraw if needed
						}
					break;
					case ScriptFlag::GhostDisplay:
						this->bGhostImage = true;
					break;

					//Whether script should be restarted each time room is (re)entered.
					case ScriptFlag::NoRestartScriptOnRoomEntrance:
						this->bRestartScriptOnRoomEntrance = false;
					break;
					case ScriptFlag::RestartScriptOnRoomEntrance:
						this->bRestartScriptOnRoomEntrance = true;
					break;

					//Script enters the hold's global script list.
					case ScriptFlag::MakeGlobal:
						this->bGlobal = true;
						this->bVisible = false; //no longer as an entity in the room
					break;

					//Whether to execute script commands on the turn when combat is initiated.
					case ScriptFlag::RunOnCombat:
						this->bExecuteScriptOnCombat = true;
					break;
					case ScriptFlag::PauseOnCombat:
						this->bExecuteScriptOnCombat = false;
					break;

					//Whether character name and description are shown when invisible and right-clicked.
					case ScriptFlag::InvisibleInspectable:
						this->bInvisibleInspectable = true;
					break;
					case ScriptFlag::NoInvisibleInspectable:
						this->bInvisibleInspectable = false;
					break;

					//Whether only custom description should be shown
					case ScriptFlag::HideDefaultDescriptions:
						this->bHideDefaultDescriptions = true;
					break;
					case ScriptFlag::ShowDefaultDescriptions:
						this->bHideDefaultDescriptions = false;
					break;

					default:
						ASSERT(!"Unknown imperative");
					break;
				}
			}
			break;

			case CCharacterCommand::CC_Behavior:
			{
				//Activate behavior pattern X.
				bProcessNextCommand = true;

				const ScriptFlag::Behavior eNewBehavior = (ScriptFlag::Behavior)command.x;
				switch (eNewBehavior)
				{
					case ScriptFlag::Standard:
						this->bAttackAdjacent =
						this->bAttackInFront =
						this->bAttackInFrontWhenBackIsTurned =
						this->bFaceAwayFromTarget =
						this->bFaceTarget =
						this->bHasRayGun = this->bHasRayBlocking =
						this->bSurprisedFromBehind =
						this->bGoblinWeakness = this->bSerpentWeakness =
						this->bMetal = this->bLuckyGR = this->bLuckyXP = this->bBriar = this->bNoEnemyDEF =
						this->bAttackFirst = this->bAttackLast = this->bRemovesSword =
						this->bDropTrapdoors = this->bMoveIntoSwords = this->bPushObjects = this->bSpawnEggs =
						this->bExplosiveSafe = this->bMinimapTreasure = this->bCutTarAnywhere = this->bWallMirrorSafe =
						this->bHotTileImmune = this->bFiretrapImmune = this->bMistImmune = this->bWallDwelling =
							false;
						this->movementIQ = SmartDiagonalOnly;
					break;
					case ScriptFlag::FaceAwayFromTarget:
						this->bFaceAwayFromTarget = true;
						this->bFaceTarget = false;
					break;
					case ScriptFlag::FaceTarget:
						this->bFaceTarget = true;
						this->bFaceAwayFromTarget = false;
					break;
					case ScriptFlag::AttackInFrontWithBackTurned:
						this->bAttackInFrontWhenBackIsTurned = true;
					break;
					case ScriptFlag::AttackInFront:
						this->bAttackInFront = true;
					break;
					case ScriptFlag::AttackAdjacent:
						this->bAttackAdjacent = true;
					break;
					case ScriptFlag::BeamAttack:
						this->bHasRayGun = true;
					break;
					case ScriptFlag::BeamBlock:
						this->bHasRayBlocking = true;
						break;
					case ScriptFlag::SurprisedFromBehind:
						this->bSurprisedFromBehind = true;
					break;
					case ScriptFlag::GoblinWeakness:
						this->bGoblinWeakness = true;
					break;
					case ScriptFlag::SerpentWeakness:
						this->bSerpentWeakness = true;
					break;
					case ScriptFlag::Metal:
						this->bMetal = true;
					break;
					case ScriptFlag::LuckyGR:
						this->bLuckyGR = true;
					break;
					case ScriptFlag::LuckyXP:
						this->bLuckyXP = true;
					break;
					case ScriptFlag::Briar:
						this->bBriar = true;
					break;
					case ScriptFlag::NoEnemyDefense:
						this->bNoEnemyDEF = true;
					break;
					case ScriptFlag::AttackFirst:
						this->bAttackFirst = true;
						this->bAttackLast = false;
					break;
					case ScriptFlag::AttackLast:
						this->bAttackLast = true;
						this->bAttackFirst = false;
					break;

					case ScriptFlag::DirectMovement:
						this->movementIQ = DirectOnly;
					break;
					case ScriptFlag::NormalMovement:
						this->movementIQ = SmartDiagonalOnly;
					break;
					case ScriptFlag::SmarterMovement:
						this->movementIQ = SmarterDiagonalOnly;
					break;
					case ScriptFlag::OmniMovement:
						this->movementIQ = SmartOmniDirection;
					break;

					case ScriptFlag::DropTrapdoors:
						this->bDropTrapdoors = true;
					break;
					case ScriptFlag::MoveIntoSwords:
						this->bMoveIntoSwords = true;
					break;
					case ScriptFlag::PushObjects:
						this->bPushObjects = true;
					break;
					case ScriptFlag::SpawnEggs:
						this->bSpawnEggs = true;
					break;
					case ScriptFlag::RemovesSword:
						this->bRemovesSword = true;
					break;
					case ScriptFlag::ExplosiveSafe:
						this->bExplosiveSafe = true;
					break;
					case ScriptFlag::WallMirrorSafe:
						this->bWallMirrorSafe = true;
					break;
					case ScriptFlag::CutTarAnywhere:
						this->bCutTarAnywhere = true;
					break;
					case ScriptFlag::MinimapTreasure:
						this->bMinimapTreasure = true;
					break;
					case ScriptFlag::HotTileImmune:
						this->bHotTileImmune = true;
					break;
					case ScriptFlag::FiretrapImmune:
						this->bFiretrapImmune = true;
					break;
					case ScriptFlag::MistImmune:
						this->bMistImmune = true;
					break;
					case ScriptFlag::WallDwelling:
						this->bWallDwelling = true;
					break;

					default:
						ASSERT(!"Unknown behavior");
					break;
				}
			}
			break;

			case CCharacterCommand::CC_SetMovementType:
			{
				//Set movement type X
				bProcessNextCommand = true;

				const MovementType eNewMovementType = (MovementType)command.x;
				this->eMovement = eNewMovementType;
				bMovementChanged = true;
			}
			break;

			case CCharacterCommand::CC_EachAttack:
				//Goto label X each time I attack (i.e. hit the player).
				this->eachAttackLabelIndex = GetIndexOfCommandWithLabel(command.x);
				bProcessNextCommand = true;
			break;
			case CCharacterCommand::CC_EachDefend:
				//Goto label X each time I defend (i.e. get hit).
				this->eachDefendLabelIndex = GetIndexOfCommandWithLabel(command.x);
				bProcessNextCommand = true;
			break;
			case CCharacterCommand::CC_EachUse:
				//Goto label X each time I use this item (for custom inventory items).
				this->eachUseLabelIndex = GetIndexOfCommandWithLabel(command.x);
				bProcessNextCommand = true;
			break;
			case CCharacterCommand::CC_EachVictory:
				//Goto label X each time combat victory occurs.
				this->eachVictoryLabelIndex = GetIndexOfCommandWithLabel(command.x);
				bProcessNextCommand = true;
			break;

			case CCharacterCommand::CC_Equipment:
			{
				//Give/take player equipment type X, defined by hold custom charID Y.
				bProcessNextCommand = true;

				ScriptFlag::TransactionType trans = (ScriptFlag::TransactionType)command.w;
				switch (trans)
				{
					default:
					case ScriptFlag::Trade:
					{
						//Swap this item into player's inventory.
						//Previous item is dropped.
						const UINT equipmentID = command.y;
						switch (command.x)
						{
							case ScriptFlag::Weapon: pGame->TradeWeapon(CueEvents, equipmentID, this->bShowStatChanges); break;
							case ScriptFlag::Armor: pGame->TradeArmor(CueEvents, equipmentID, this->bShowStatChanges); break;
							case ScriptFlag::Accessory: pGame->TradeAccessory(CueEvents, equipmentID, this->bShowStatChanges); break;
							case ScriptFlag::Command: pGame->changingInventory(CueEvents, command.x, equipmentID); break;
							default: break;
						}
					}
					break;
					case ScriptFlag::Destroy:
						pGame->DestroyInventory(CueEvents, command.x, this->bShowStatChanges);
					break;
					case ScriptFlag::Sell:
						pGame->SellInventory(CueEvents, command.x, this->bShowStatChanges);
					break;
					case ScriptFlag::Disable:
						pGame->DisableInventory(CueEvents, command.x, true);
					break;
					case ScriptFlag::Enable:
						pGame->EnableInventory(CueEvents, command.x);
					break;
					case ScriptFlag::QueryStatus:
						if (!pGame->QueryInventoryStatus(command.x))
							STOP_COMMAND;
					break;
					case ScriptFlag::Generate:
						ScriptFlag::EquipmentType type = (ScriptFlag::EquipmentType)command.x;
						if (CCharacterCommand::IsRealEquipmentType(type) &&
							room.GetTSquare(this->wX, this->wY) == T_EMPTY) {
							UINT slotTile = T_EMPTY;

							switch (type) {
								case ScriptFlag::Weapon: slotTile = T_SWORD; break;
								case ScriptFlag::Armor: slotTile = T_SHIELD; break;
								case ScriptFlag::Accessory: slotTile = T_ACCESSORY; break;
							}

							room.Plot(this->wX, this->wY, slotTile);
							room.SetTParam(this->wX, this->wY, command.y);
						}
					break;
				}
			}
			break;

			case CCharacterCommand::CC_GenerateEntity:
			{
				//Generates a new entity of type h in the room at (x,y) with orientation w.

				//Ensure square is available before appearing.
				//Custom NPCs may appear where another entity is in the room,
				//but they will not be allowed to appear in the room until the
				//tile is vacant.
				getCommandRect(command, px, py, pw, ph);
				const UINT identity = ph;
				if (room.IsValidColRow(px,py)) {
					if (identity < CUSTOM_CHARACTER_FIRST &&
						(room.GetMonsterAtSquare(px, py) != NULL ||
							pGame->IsPlayerAt(px, py)))
					STOP_COMMAND;

					//Place new entity on this tile.
					if (pw == CMD_C)
						pw = nNextCO(this->wO);
					else if (pw == CMD_CC)
						pw = nNextCCO(this->wO);

					pGame->AddNewEntity(CueEvents, identity, px, py, pw); 
				}

				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_SetMonsterVar:
				//Sets monster at (x,y) attribute(w) to value (h).
				//No effects accompany this command.
				//It's intended to operate invisibly.
				{
					getCommandRect(command, px, py, pw, ph);

					CMonster* pMonster = room.GetMonsterAtSquare(px, py);
					if (pMonster) {
						int nValue = int(ph); //expect an integer value by default
						if (!nValue && !command.label.empty())
						{
							//Operand is not just an integer, but a text expression.
							UINT index = 0;
							nValue = parseExpression(command.label.c_str(), index, pGame, this);
						}
						const UINT value = UINT(nValue > 0 ? nValue : 0); //support only non-negative values
						bool bRefreshCombat = false;

						switch (pw) {
							case ScriptFlag::HP: pMonster->ChangeHP(max(1U, value)); break; //cannot kill monster via this command
							case ScriptFlag::ATK:
								pMonster->ATK = value;
								bRefreshCombat = true;
							break;
							case ScriptFlag::DEF:
								pMonster->DEF = value;
								bRefreshCombat = true;
							break;
							case ScriptFlag::GOLD: pMonster->GOLD = value; break;
							case ScriptFlag::XP: pMonster->XP = value; break;
							case ScriptFlag::Color: pMonster->SetColor(value); break;
							case ScriptFlag::Hue: pMonster->SetHue(value); break;
							case ScriptFlag::Saturation: pMonster->SetSaturation(value); break;
							default: break; //do nothing
						}

						CCombat* pCombat = this->pCurrentGame->pCombat;
						if (bRefreshCombat && pCombat && pCombat->pMonster == pMonster &&
							!pCombat->bEndCombat)
							pCombat->InitMonsterStats(false);
					}
				}
				bProcessNextCommand = true;
			break;

			case CCharacterCommand::CC_SetMonsterName:
			{
				getCommandXY(command, px, py);
				CMonster* pMonster = room.GetMonsterAtSquare(px, py);
				if (pMonster) {
					pMonster->SetCustomName(pGame->ExpandText(command.label.c_str(), this));
				}
				
				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_AttackTile:
			{
				getCommandRect(command, px, py, pw, ph);
				int damage = 0;
				CMonster* pMonster = room.GetMonsterAtSquare(px, py);
				CMonster* pTarget = NULL;
				if (pMonster && pMonster->getHP() > 0) {
					//Attack monster
					pTarget = pMonster;
					int reduction = ph ? 0 : pMonster->getDEF();
					damage = pw - reduction;
					damage = max(0, damage);
					room.DamageMonster(pMonster, -damage, CueEvents); //-ve for flat damage
				} else if (pCurrentGame->IsPlayerAt(px, py)) {
					//Attack player
					pTarget = &player;
					int reduction = ph ? 0 : pCurrentGame->getPlayerDEF();
					damage = pw - reduction;
					damage = max(0, damage);
					player.Damage(CueEvents, -damage, CID_MonsterKilledPlayer); //-ve for flat damage
				}

				if (damage == 0 && pTarget) {
					CueEvents.Add(CID_EntityAffected, new CCombatEffect(pTarget, CET_NODAMAGE), true);
				}

				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_GameEffect:
			{
				//Cues the front end to generate a graphic+sound effect (w,h,flags) at (x,y).
				getCommandParams(command, px, py, pw, ph, pflags);
				if (room.IsValidColRow(px,py)) {
					UINT wO = pw;
					if (!IsValidOrientation(wO))
						wO = NO_ORIENTATION;
					VisualEffectInfo *pEffect = new VisualEffectInfo(px, py, wO, ph, pflags, this->wX, this->wY);
					CueEvents.Add(CID_VisualEffect, pEffect, true);
				}

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_RoomLocationText:
			{
				//Sets the room location text.
				CDbSpeech* pSpeech = command.pSpeech;
				ASSERT(pSpeech);
				pGame->customRoomLocationText = pGame->ExpandText((const WCHAR*)pSpeech->MessageText, this);
				CueEvents.Add(CID_RoomLocationTextUpdate);

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_FlashingText:
			{
				//Flashes a large message onscreen.  Use hex code RRGGBB color (x,y,w) when h is set.
				getCommandRect(command, px, py, pw, ph);

				CDbSpeech* pSpeech = command.pSpeech;
				ASSERT(pSpeech);
				const WSTRING text = pGame->ExpandText((const WCHAR*)pSpeech->MessageText, this);
				CDbMessageText* pText = new CDbMessageText();
				*pText = text.c_str();
				CColorText* pColorText = new CColorText(pText, px, py, pw, ph);
				CueEvents.Add(CID_FlashingMessage, pColorText, true);

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_ImageOverlay:
			{
				//Display image (w) with display strategy (label).
				const WSTRING text = pGame->ExpandText(command.label.c_str(), this);
				CueEvents.Add(CID_ImageOverlay, new CImageOverlay(text, command.w, pGame->GetNextImageOverlayID()), true);

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_ScoreCheckpoint:
			{
				if (!bRoomBeingDisplayedOnly)
				{
					//Defines a scoring point with identifier 'label'.
					const bool bNotFrozen = !this->pCurrentGame->Commands.IsFrozen();
					if (bNotFrozen ||  //when playing back commands, don't do this stuff
						this->pCurrentGame->IsValidatingPlayback()) //unless we're validating
					{
						PlayerStats stats = player.st;
						stats.ATK = pGame->getPlayerATK();
						stats.DEF = pGame->getPlayerDEF();
						ScoreCheckpointData* pScoreData = new ScoreCheckpointData(stats, command.label);
						CueEvents.Add(CID_ScoreCheckpoint, pScoreData, true);
						//Score save and local highscore data will be created at end of turn process
						//Creating a score during turn processing can cause problems with validation, as
						//we don't know if this turn will finish yet - it might have to be rewound due to
						//blocked or stalled combat. (or the player might die)
						//Logging doesn't have the same restriction
						pGame->GetLogger()->scoreCheckpoint(command.label, CCurrentGame::GetScore(stats));
					}
				}
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_TurnIntoMonster:
				//Replace with normal monster of specified type.
				TurnIntoMonster(CueEvents);
			break;
			case CCharacterCommand::CC_EndScript:
				//Remove character from any future play in the current game.
				this->bScriptDone = true;
				this->wCurrentCommandIndex = this->commands.size();
				if (this->bMinimapTreasure) {
					room.Plot(CCoordSet(this->wX, this->wY)); //map redraw if needed
				}
			goto Finish;
			case CCharacterCommand::CC_EndScriptOnExit:
				//Remove character from any future play in the current game once the room is exited.
				this->bScriptDone = true;
				bProcessNextCommand = true;
				if (this->bMinimapTreasure) {
					room.Plot(CCoordSet(this->wX, this->wY)); //map redraw if needed
				}
			break;

			case CCharacterCommand::CC_ReplaceWithDefault:
				if (bExecuteNoMoveCommands || !this->bProcessing)
					return; //only replace during actual monster processing

				ReplaceWithDefault(nLastCommand, CueEvents);
				bProcessNextCommand = !this->bReplaced; //no-op if not replaced
			break;

			case CCharacterCommand::CC_If:
			case CCharacterCommand::CC_IfNot:
				//Begin a conditional block if the next command is satisfied.
				//If it is not satisfied, the code block will be skipped.
				++this->wCurrentCommandIndex;
				this->wJumpLabel = this->wCurrentCommandIndex + 1;
				this->bIfBlock = true;
				this->bIfNot = command.isIfNotCommand();
				this->bParseIfElseAsCondition = false;
				bProcessNextCommand = true;
			continue;   //perform the jump check below next iteration
			case CCharacterCommand::CC_IfElse:
			case CCharacterCommand::CC_IfElseIf:
			case CCharacterCommand::CC_IfElseIfNot:
			{
				//Marks the beginning of a code block executed when an CC_If condition was not satisfied.
				//Note that reaching this command indicates an If (true) block has successfully
				//completed, thus the following Else code block should be skipped.
				//
				//If an Else command is encountered in the code (w/o any previous If)
				//then it will effective function as an If-false and skip the next block.
				this->bIfBlock = true; //this will skip the subsequent code block
				this->bIfNot = command.isIfNotCommand();
				bProcessNextCommand = true;

				// Are we supposed to parse this ElseIf as a condition 
				if (command.isElseIfCommand() && this->bParseIfElseAsCondition) {
					if (bExecuteNoMoveCommands)
					{
						goto Finish;
					}

					++this->wCurrentCommandIndex;
					this->wJumpLabel = this->wCurrentCommandIndex + 1;
					continue;
				}
			}
			break;
			case CCharacterCommand::CC_IfEnd:
				//Ends a conditional If or IfElse block.
				bProcessNextCommand = true;
				this->bParseIfElseAsCondition = false;
			break;

			case CCharacterCommand::CC_LevelEntrance:
				if (bRoomBeingDisplayedOnly)
					return;
				//Takes player to level entrance X.  If Y is set, skip level entrance display.
				if (!pGame->wTurnNo)
					return; //don't execute on the room entrance move -- execute next turn

				//When saving room data in GotoLevelEntrance,
				//this NPC should start at the next script command
				//next time the script is processed.
				++this->wCurrentCommandIndex;

				getCommandXY(command, px, py); //NOTE: only py is considered here
				if (!CueEvents.HasOccurred(CID_ExitLevelPending) &&
					!CueEvents.HasOccurred(CID_ExitToWorldMapPending)) //don't queue more than one level exit
					pGame->GotoLevelEntrance(CueEvents, command.x, py != 0);

				--this->wCurrentCommandIndex; //revert to current command so it increments correctly for global scripts
			break;

			case CCharacterCommand::CC_GoToWorldMap:
				if (bRoomBeingDisplayedOnly)
					return;
				//Takes player to world map X.
				if (!pGame->wTurnNo)
					return; //don't execute on the room entrance move -- execute next turn

				//When saving room data in GotoLevelEntrance,
				//this NPC should start at the next script command
				//next time the script is processed.
				++this->wCurrentCommandIndex;

				if (!CueEvents.HasOccurred(CID_ExitLevelPending) &&
					!CueEvents.HasOccurred(CID_ExitToWorldMapPending)) //don't queue more than one level exit
					pGame->GotoWorldMap(CueEvents, command.x);

				--this->wCurrentCommandIndex; //revert to current command so it increments correctly for global scripts
				break;

			case CCharacterCommand::CC_VarSet:
			{
				//Sets var X (operation Y) W, e.g. X += 5
				SetVariable(command, pGame, CueEvents);

				//When a var is set, this might get it out of an otherwise infinite loop.
				++wVarSets;
				wTurnCount = 0;

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_WaitForVar:
			{
				//Wait until var X (comparison Y) W, e.g. X >= 5
				if (!DoesVarSatisfy(command, pGame))
					STOP_COMMAND;

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_VarSetAt:
			{
				//Remotely set local variable w (with operation h) of NPC at (x,y)
				UINT wX, wY;
				bool success = false;
				getCommandXY(command, wX, wY);

				CMonster* pMonster = room.GetMonsterAtSquare(wX, wY);
				if (pMonster) {
					CCharacter* pCharacter = DYN_CAST(CCharacter*, CMonster*, pMonster);
					if (pCharacter) {
						// Transfer var set information to a temporary command.
						CCharacterCommand setCommand;
						setCommand.x = command.w;
						setCommand.y = command.h;
						setCommand.w = command.flags;
						setCommand.label = command.label;
						pCharacter->SetVariable(setCommand, pGame, CueEvents);
						success = true;

						//When a var is set, this might get it out of an otherwise infinite loop.
						++wVarSets;
						wTurnCount = 0;
					}
				}

				if (this->bIfBlock && !success) {
					//As an if condition, query if the command was able to invoke
					//remote variable set.
					STOP_COMMAND;
				}

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_WaitForExpression:
			{
				if (!IsExpressionSatisfied(command, pGame))
					STOP_COMMAND;

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_ArrayVarSet:
			{
				SetArrayVariable(command, pGame, CueEvents);

				//When a var is set, this might get it out of an otherwise infinite loop.
				++wVarSets;
				wTurnCount = 0;

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_ArrayVarSetAt:
			{
				//Remotely set local variable w (with operation h) of NPC at (x,y)
				UINT wX, wY;
				bool success = false;
				getCommandXY(command, wX, wY);

				CMonster* pMonster = room.GetMonsterAtSquare(wX, wY);
				if (pMonster) {
					CCharacter* pCharacter = DYN_CAST(CCharacter*, CMonster*, pMonster);
					if (pCharacter) {
						pCharacter->SetArrayVariable(command, pGame, CueEvents);
						success = true;

						//When a var is set, this might get it out of an otherwise infinite loop.
						++wVarSets;
						wTurnCount = 0;
					}
				}

				if (this->bIfBlock && !success) {
					//As an if condition, query if the command was able to invoke
					//remote variable set.
					STOP_COMMAND;
				}

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_ClearArrayVar:
			{
				UINT varId = command.x;
				ScriptArrayMap& scriptArrays = pGame->scriptArrays;

				const ScriptArrayMap::iterator& array = scriptArrays.find(varId);
				if (array != scriptArrays.end()) {
					//Only clear a script array that is initialized
					array->second.clear();
				}

				//When a var is set, this might get it out of an otherwise infinite loop.
				++wVarSets;
				wTurnCount = 0;
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_PushToArrayVar:
			{
				PushToArrayVar(command, pGame, CueEvents);

				//When a var is set, this might get it out of an otherwise infinite loop.
				++wVarSets;
				wTurnCount = 0;

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_PopFromArrayVar:
			{
				int value = PopFromArrayVar(command, pGame);
				pGame->ProcessCommandSetVar(CueEvents, ScriptVars::P_RETURN_X, value);
				//When a var is set, this might get it out of an otherwise infinite loop.
				++wVarSets;
				wTurnCount = 0;

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_WaitForArrayEntry:
			{
				if (!DoesArrayVarSatisfy(command, pGame))
					STOP_COMMAND;
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_CountArrayEntries:
			{
				int count = CountArrayVarEntries(command, pGame);
				pGame->ProcessCommandSetVar(CueEvents, ScriptVars::P_RETURN_X, count);
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_ArrayVarRange:
			{
				std::pair<int, int> range = GetArrayRange(command, pGame);
				pGame->ProcessCommandSetVar(CueEvents, ScriptVars::P_RETURN_X, range.first);
				pGame->ProcessCommandSetVar(CueEvents, ScriptVars::P_RETURN_Y, range.second);
				//When a var is set, this might get it out of an otherwise infinite loop.
				++wVarSets;
				wTurnCount = 0;

				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_SetPlayerAppearance:
			{
				if (this->bIfBlock)
				{
					//As an If condition, this acts as a query that is true when
					//the player is in this role.
					if (player.wIdentity != command.x)
						STOP_COMMAND;
				}
				else {
					if (!bRoomBeingDisplayedOnly)
					{
						//Sets player's identity to entity X.
						pGame->SetPlayerRole(command.x);
					}
				}
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_SetNPCAppearance:
			{
				//Sets this NPC to look like entity X.
				this->wIdentity = this->wLogicalIdentity = command.x;
				ResolveLogicalIdentity(pGame->pHold);
				SetDefaultMovementType();
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_CutScene:
				//Begin cut scene (if X is set), else ends cut scene.
				getCommandX(command, px);
				pGame->dwCutScene = px;
				bProcessNextCommand = true;
				//If ending a cut scene, then wait until next turn to make further moves.
				if (!px)
					bExecuteNoMoveCommands = true;
			break;

			case CCharacterCommand::CC_SetPlayerSword:
			{
				//If X is set, player is given a sword, else it is taken away.
				//(deprecated by Equipment)
				player.bSwordOff = !command.x;
				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_BuildTile:
			{
				//Build game element (flags) in rect (x,y,w,h).
				if (!BuildTiles(command, CueEvents))
					STOP_COMMAND;
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_WaitForItem:
				//Wait for game element (flags) to exist in rect (x,y,w,h).
				if (!IsTileAt(command, CueEvents))
					STOP_COMMAND;
				bProcessNextCommand = true;
			break;
			case CCharacterCommand::CC_WaitForItemGroup:
			{
				//Wait for element in group (flags) to exist in rect (x,y,w,h).
				if (!IsTileGroupAt(command))
					STOP_COMMAND;
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_WaitForNotItemGroup:
			{
				//Wait while element in group (flags) exist in rect (x,y,w,h).
				if (IsTileGroupAt(command))
					STOP_COMMAND;
				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_WaitForWeapon:
				//Wait for weapon to exist in rect (x,y,w,h).
				if (!IsWeaponAt(command, pGame))
					STOP_COMMAND;
				bProcessNextCommand = true;
			break;

			case CCharacterCommand::CC_AmbientSound:
				//Play sound with DataID w (0 stops ambient sounds).
				//If h is set, loop indefinitely.
				CueEvents.Add(CID_AmbientSound, new CMoveCoordEx(UINT(-1), UINT(-1), command.w, command.h), true);
				bProcessNextCommand = true;
			break;
			case CCharacterCommand::CC_AmbientSoundAt:
				//Play sound with DataID=w (0 stops ambient sounds) at (x,y).
				//If h is set, loop indefinitely.
				getCommandXY(command, px, py);
				CueEvents.Add(CID_AmbientSound, new CMoveCoordEx(px, py, command.w, command.h), true);
				bProcessNextCommand = true;
			break;
			case CCharacterCommand::CC_PlayVideo:
				//Play video at (x,y) with DataID=w.
				getCommandXY(command, px, py);
				CueEvents.Add(CID_PlayVideo, new CMoveCoord(px, py, command.w), true);
				bProcessNextCommand = true;
			break;

			case CCharacterCommand::CC_WorldMapSelect:
				//Sets the world map that other world map commands operate on to X.
				this->worldMapID = command.x;
				bProcessNextCommand = true;
				break;
			case CCharacterCommand::CC_WorldMapMusic:
				//Sets the music to be played on preselected world map.
				if (!command.label.empty())
					pGame->SetWorldMapMusic(this->worldMapID, command.label);
				else
					pGame->SetWorldMapMusic(this->worldMapID, command.x, command.y);
				bProcessNextCommand = true;
				break;
			case CCharacterCommand::CC_WorldMapIcon:
			{
				//Places an icon on the preselected world map at (x,y), to level entrance (w), displayed as custom NPC (h), of display type (flags).
				getCommandParams(command, px, py, pw, ph, pflags);
				UINT targetID;
				ExitType exitType;
				if (int(pw) < 0) {
					targetID = LevelExit::ConvertWorldMapID(pw);
					exitType = ExitType::ET_WorldMap;
				} else {
					targetID = pw;
					exitType = ExitType::ET_Entrance;
				}

				pGame->SetWorldMapIcon(this->worldMapID, px, py, targetID, exitType, ph, 0, pflags);
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_WorldMapImage:
			{
				//Places an icon on the preselected world map at (x,y), to level entrance (w), displayed as image (h), of display type (flags).
				getCommandParams(command, px, py, pw, ph, pflags);
				UINT targetID;
				ExitType exitType;
				if (int(pw) < 0) {
					targetID = LevelExit::ConvertWorldMapID(pw);
					exitType = ExitType::ET_WorldMap;
				}
				else {
					targetID = pw;
					exitType = ExitType::ET_Entrance;
				}

				pGame->SetWorldMapIcon(this->worldMapID, px, py, targetID, exitType, 0, ph, pflags);
				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_LogicalWaitAnd:
			{
				int wNextIndex = GetIndexOfNextLogicEnd(this->wCurrentCommandIndex + 1);
				//Malformed statement - just stop.
				if (wNextIndex == NO_LABEL)
					STOP_COMMAND;

				//Wait until all conditions are true.
				if (!EvaluateLogicalAnd(this->wCurrentCommandIndex, pGame, nLastCommand, CueEvents)) {
					if (!this->wJumpLabel &&
						IsCommandTypeIn(this->wCurrentCommandIndex + 1, wNextIndex - 1, CCharacterCommand::CC_WaitForCueEvent)) {
						//If NPC is waiting, try to catch event at end of game turn in CheckForCueEvent().
						//!!NOTE: This won't work for conditional "If <late cue event>".
						bWaitingForCueEvent = true;
					}

					STOP_COMMAND;
				}

				//Jump to position after logic end.
				this->wJumpLabel = wNextIndex + 1;
				this->bIfBlock = true;
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_LogicalWaitOr:
			{
				int wNextIndex = GetIndexOfNextLogicEnd(this->wCurrentCommandIndex + 1);
				//Malformed statement - just stop.
				if (wNextIndex == NO_LABEL)
					STOP_COMMAND;

				//Wait until at least one condition is true.
				if (!EvaluateLogicalOr(this->wCurrentCommandIndex, pGame, nLastCommand, CueEvents)) {
					if (!this->wJumpLabel &&
						IsCommandTypeIn(this->wCurrentCommandIndex + 1, wNextIndex - 1, CCharacterCommand::CC_WaitForCueEvent)) {
						//If NPC is waiting, try to catch event at end of game turn in CheckForCueEvent().
						//!!NOTE: This won't work for conditional "If <late cue event>".
						bWaitingForCueEvent = true;
					}

					STOP_COMMAND;
				}

				//Jump to position after logic end.
				this->wJumpLabel = wNextIndex + 1;
				this->bIfBlock = true;
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_LogicalWaitXOR:
			{
				int wNextIndex = GetIndexOfNextLogicEnd(this->wCurrentCommandIndex + 1);
				//Malformed statement - just stop.
				if (wNextIndex == NO_LABEL)
					STOP_COMMAND;

				//Wait until exactly one condition is true.
				if (!EvaluateLogicalXOR(this->wCurrentCommandIndex, pGame, nLastCommand, CueEvents)) {
					if (!this->wJumpLabel &&
						IsCommandTypeIn(this->wCurrentCommandIndex + 1, wNextIndex - 1, CCharacterCommand::CC_WaitForCueEvent)) {
						//If NPC is waiting, try to catch event at end of game turn in CheckForCueEvent().
						//!!NOTE: This won't work for conditional "If <late cue event>".
						bWaitingForCueEvent = true;
					}

					STOP_COMMAND;
				}

				//Jump to position after logic end.
				this->wJumpLabel = wNextIndex + 1;
				this->bIfBlock = true;
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_LogicalWaitNOR:
			{
				int wNextIndex = GetIndexOfNextLogicEnd(this->wCurrentCommandIndex + 1);
				//Malformed statement - just stop.
				if (wNextIndex == NO_LABEL)
					STOP_COMMAND;

				//Wait until all conditions are false.
				if (EvaluateLogicalOr(this->wCurrentCommandIndex, pGame, nLastCommand, CueEvents)) {
					if (!this->wJumpLabel &&
						IsCommandTypeIn(this->wCurrentCommandIndex + 1, wNextIndex - 1, CCharacterCommand::CC_WaitForCueEvent)) {
						//If NPC is waiting, try to catch event at end of game turn in CheckForCueEvent().
						//!!NOTE: This won't work for conditional "If <late cue event>".
						bWaitingForCueEvent = true;
					}

					STOP_COMMAND;
				}

				//Jump to position after logic end.
				this->wJumpLabel = wNextIndex + 1;
				this->bIfBlock = true;
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_LogicalWaitEnd:
				//Marks the end of a logical block. Has no other function.
				bProcessNextCommand = true;
			break;

			case CCharacterCommand::CC_CountEntityType:
			{
				int count = CountEntityType(command, room, player);
				pGame->ProcessCommandSetVar(CueEvents, ScriptVars::P_RETURN_X, count);
				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_CountItem:
			{
				int count = CountTile(command);
				pGame->ProcessCommandSetVar(CueEvents, ScriptVars::P_RETURN_X, count);
				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_CountItemGroup:
			{
				int count = CountTileGroup(command);
				pGame->ProcessCommandSetVar(CueEvents, ScriptVars::P_RETURN_X, count);
				bProcessNextCommand = true;
			}
			break;

			case CCharacterCommand::CC_SetDarkness:
			{
				getCommandParams(command, px, py, pw, ph, pflags);
				bool bCeilingLightChanged = false;

				//clamp pflag to lighting type range
				pflags = max(0U, min(pflags, UINT(NUM_DARK_TYPES)));

				if (pflags == 0) {
					//Remove tile lights
					for (UINT y = py; y <= py + ph && y < room.wRoomRows; ++y) {
						for (UINT x = px; x <= px + pw && x < room.wRoomCols; ++x) {
							bCeilingLightChanged |= bIsLightTileValue(room.tileLights.GetAt(x, y));
							room.tileLights.Remove(x, y);
							room.ForceTileRedraw(x, y, false);
						}
					}
				} else {
					for (UINT y = py; y <= py + ph && y < room.wRoomRows; ++y) {
						for (UINT x = px; x <= px + pw && x < room.wRoomCols; ++x) {
							bCeilingLightChanged |= bIsLightTileValue(room.tileLights.GetAt(x, y));
							room.tileLights.Add(x, y, LIGHT_OFF + pflags);
							room.ForceTileRedraw(x, y, false);
						}
					}
				}

				if (bCeilingLightChanged)
					CueEvents.Add(CID_LightTilesChanged);

				bProcessNextCommand = true;
			}
			break;
			case CCharacterCommand::CC_SetCeilingLight:
			{
				bProcessNextCommand = true;
				getCommandParams(command, px, py, pw, ph, pflags);

				if (!(bIsLightTileValue(pflags) || pflags == 0))
					break;

				if (pflags == 0) {
					//Remove tile lights
					for (UINT y = py; y <= py + ph && y < room.wRoomRows; ++y) {
						for (UINT x = px; x <= px + pw && x < room.wRoomCols; ++x) {
							room.tileLights.Remove(x, y);
							room.ForceTileRedraw(x, y, false);
						}
					}
				} else {
					for (UINT y = py; y <= py + ph && y < room.wRoomRows; ++y) {
						for (UINT x = px; x <= px + pw && x < room.wRoomCols; ++x) {
							room.tileLights.Add(x, y, pflags);
							room.ForceTileRedraw(x, y, false);
						}
					}
				}

				CueEvents.Add(CID_LightTilesChanged);
			}
			break;
			case CCharacterCommand::CC_SetWallLight: {
				bProcessNextCommand = true;
				getCommandParams(command, px, py, pw, ph, pflags);
				pw = max(0U, min(pw, UINT(MAX_LIGHT_DISTANCE)));

				if (!room.IsValidColRow(px, py) || !(bIsLightTileValue(pflags) || pflags == 0))
					break;

				if (bIsLightTileValue(room.tileLights.GetAt(px, py)))
					CueEvents.Add(CID_LightTilesChanged);

				if (pw == 0 || pflags == 0) {
					//Remove tile light
					room.tileLights.Remove(px, py);
					room.ForceTileRedraw(px, py, false);
				}
				else {
					UINT wLightParam = (pflags - 1);
					wLightParam += (pw - 1) * NUM_LIGHT_TYPES;
					room.tileLights.Add(px, py, WALL_LIGHT + wLightParam);
					room.ForceTileRedraw(px, py, false);
				}

				CueEvents.Add(CID_LightToggled);
			}
			break;

			case CCharacterCommand::CC_ResetOverrides: {
				bProcessNextCommand = true;
				paramX = paramY = paramW = paramH = paramF = NO_OVERRIDE;
			}
			break;

			//Deprecated commands
			case CCharacterCommand::CC_GotoIf:
			case CCharacterCommand::CC_WaitForCleanRoom:
			case CCharacterCommand::CC_WaitForHalph:
			case CCharacterCommand::CC_WaitForNotHalph:
			case CCharacterCommand::CC_WaitForMonster:
			case CCharacterCommand::CC_WaitForNotMonster:
			case CCharacterCommand::CC_WaitForCharacter:
			case CCharacterCommand::CC_WaitForNotCharacter:
			case CCharacterCommand::CC_WaitForNoBuilding:
				ASSERT(!"Deprecated script command");
			break;

			default: ASSERT(!"Bad CCharacter command"); break;
		}

		if (this->wCurrentCommandIndex < this->commands.size())
			++this->wCurrentCommandIndex;

		//If MoveRel command was used as an If condition, then reset the relative
		//movement destination for the next relative movement command.
		if (this->bIfBlock)
			this->bMovingRelative = false;

		//Determine what the jump label should be if we're evaluating an If condition
		if (this->bIfConditionFailed)
		{
			if (!this->bIfNot) {
				this->wJumpLabel = 0;
			}
		}
		else if (this->bIfBlock && this->bIfNot)
		{
			//If the condition passes for an If not, then that If not fails
			this->wJumpLabel = 0;
		}

		this->bIfConditionFailed = false;

		//Go to jump point if this command executed successfully.
		if (this->wJumpLabel)
		{
			const int wNextIndex = this->bIfBlock ? this->wJumpLabel :
					GetIndexOfCommandWithLabel(this->wJumpLabel);
			if (wNextIndex != NO_LABEL)
				this->wCurrentCommandIndex = wNextIndex;
			this->wJumpLabel = 0;
			this->bIfBlock = false;
			this->bIfNot = false;
		}
		else if (this->bIfBlock) //arriving here indicates If condition failed
			FailedIfCondition();

		//Stop script if more than a certain number of commands have played through
		//on this turn, indicating a probable infinite loop.
		static const UINT VARSET_LIMIT = 1000;
		if (++wTurnCount > this->commands.size() || wVarSets > VARSET_LIMIT)
		{
			this->wCurrentCommandIndex = this->commands.size();
			string str = "Character script is in an infinite loop.  ID = ";
			char temp[16];
			str += _itoa(this->dwScriptID, temp, 10);
			str += NEWLINE;
			CFiles f;
			f.AppendUserLog(str.c_str());
		}
	} while (bProcessNextCommand);
	}

Finish:
	if (this->bVisible)
	{
/*
		if (bIsBeethroDouble(GetResolvedIdentity()))
		{
			//Light any fuse stood on.
 			room.LightFuse(CueEvents, this->wX, this->wY, true);
		}
*/
		//Behavior patterns.
		if (!this->pCurrentGame->bHalfTurn) {
			if (this->bFaceTarget)
				FaceTarget();
			if (this->bFaceAwayFromTarget)
				FaceAwayFromTarget();

			if (this->bAttackAdjacent && !this->bAttacked)
			{
				this->bAttacked = true; //setting this prevents these methods from being called endlessly when EachAttack is set
				this->bAttacked = AttackPlayerWhenAdjacent(CueEvents);
				if (this->bAttacked)
					CueEvents.Add(CID_EnemySneakAttack);
			}
			if (this->bAttackInFront && !this->bAttacked)
			{
				this->bAttacked = true;
				bool bIsEye = false;
				if (this->pCustomChar) {
					bIsEye = (this->pCustomChar->wType == M_EYE || this->pCustomChar->wType == M_MADEYE);
				} else {
					bIsEye = (this->wIdentity == M_EYE || this->wIdentity == M_MADEYE);
				}

				if (this->bAttacked = AttackPlayerWhenInFront(CueEvents))
					if (bIsEye)
						CueEvents.Add(CID_EvilEyeWoke);
					else
						CueEvents.Add(CID_EnemySneakAttack);
			}

			if (this->bAttackInFrontWhenBackIsTurned && !this->bAttacked)
			{
				this->bAttacked = AttackPlayerInFrontWhenBackIsTurned(CueEvents);
				if (this->bAttacked)
					CueEvents.Add(CID_EnemySneakAttack);
			}
		}
	}

#undef STOP_COMMAND
#undef STOP_DONECOMMAND
}

//*****************************************************************************
void CCharacter::SetVariable(const CCharacterCommand& command, CCurrentGame* pGame, CCueEvents& CueEvents)
{
	const UINT varIndex = command.x;
	if (pGame->pHold && pGame->pHold->IsArrayVar(varIndex))
		return; //Don't set array var as normal var

	//Get variable.
	CDbPackedVars& stats = pGame->stats;
	char varID[10], varName[11] = "v";
	UNPACKEDVARTYPE vType = UVT_int;

	const bool bPredefinedVar = varIndex >= UINT(ScriptVars::FirstPredefinedVar);
	int predefinedVarVal = 0;
	WSTRING predefinedVarValStr;
	bool bValidInt = true;
	if (bPredefinedVar) {
		if (ScriptVars::IsStringVar(ScriptVars::Predefined(varIndex))) {
			predefinedVarValStr = getPredefinedVarString(varIndex);
		} else {
			predefinedVarVal = int(getPredefinedVarInt(varIndex));
		}
	} else {
		//Get local hold var.
		_itoa(varIndex, varID, 10);
		strcat(varName, varID);

		//Enforce basic type checking.
		vType = stats.GetVarType(varName);
		bValidInt = vType == UVT_int || vType == UVT_unknown;
	}

	const bool bSetNumber = !(command.y == ScriptVars::AssignText ||
		command.y == ScriptVars::AppendText);

	int operand = int(command.w); //expect an integer value by default
	if (!operand && !command.label.empty() && bSetNumber)
	{
		//Operand is not just an integer, but a text expression.
		UINT index = 0;
		operand = parseExpression(command.label.c_str(), index, pGame, this);
	}

	int x = 0;

	switch (command.y)
	{
	case ScriptVars::Assign:
		x = operand;
		break;
	case ScriptVars::Inc:
		if (bValidInt)
			x = bPredefinedVar ? predefinedVarVal : stats.GetVar(varName, (int)0);
		addWithClamp(x, operand);
		break;
	case ScriptVars::Dec:
		if (bValidInt)
			x = bPredefinedVar ? predefinedVarVal : stats.GetVar(varName, (int)0);
		addWithClamp(x, -operand);
		break;
	case ScriptVars::MultiplyBy:
		if (bValidInt)
			x = bPredefinedVar ? predefinedVarVal : stats.GetVar(varName, (int)0);
		multWithClamp(x, operand);
		break;
	case ScriptVars::DivideBy:
		if (bValidInt)
			x = bPredefinedVar ? predefinedVarVal : stats.GetVar(varName, (int)0);
		if (operand)
			x /= operand;
		break;
	case ScriptVars::Mod:
		if (bValidInt)
			x = bPredefinedVar ? predefinedVarVal : stats.GetVar(varName, (int)0);
		if (operand)
			x = x % operand;
		break;

	case ScriptVars::AssignText:
	{
		const WSTRING text = pGame->ExpandText(command.label.c_str(), this);
		if (bPredefinedVar)
			setPredefinedVarString(varIndex, text, CueEvents);
		else
			stats.SetVar(varName, text.c_str());
	}
	break;
	case ScriptVars::AppendText:
	{
		WSTRING text = bPredefinedVar ? getPredefinedVarString(varIndex) : stats.GetVar(varName, wszEmpty);
		text += pGame->ExpandText(command.label.c_str(), this);
		if (bPredefinedVar)
			setPredefinedVarString(varIndex, text, CueEvents);
		else
			stats.SetVar(varName, text.c_str());
	}
	break;
	default: break;
	}
	if (bSetNumber)
	{
		if (bPredefinedVar) {
			setPredefinedVarInt(command.x, x, CueEvents);
		} else {
			stats.SetVar(varName, x);
		}
	}
}

//*****************************************************************************
void CCharacter::SetArrayVariable(
	const CCharacterCommand& command,
	CCurrentGame* pGame,
	CCueEvents& CueEvents)
{
	const UINT varIndex = command.w;
	const bool bPredefinedVar = varIndex >= UINT(ScriptVars::FirstPredefinedArrayVar);

	if (!bPredefinedVar && pGame->pHold && !pGame->pHold->IsArrayVar(varIndex))
		return; //Don't set normal var as an array var

	int arrayIndex = (int)(this->paramF == NO_OVERRIDE ? command.flags : this->paramF);
	vector<WSTRING> expressions = WCSExplode(command.label, *wszSemicolon);

	if (bPredefinedVar) {
		ScriptVars::PredefinedArray arrayVar = ScriptVars::PredefinedArray(varIndex);
		map<int, int> array = getPredefinedArray(pGame, arrayVar);
		ChangeScriptArray(
			pGame, array, arrayIndex, expressions, ScriptVars::Op(command.h));
		setPredefinedArray(arrayVar, pGame, array, CueEvents);
	} else {
		map<int, int>& array = pGame->scriptArrays[varIndex];
		ChangeScriptArray(
			pGame, array, arrayIndex, expressions, ScriptVars::Op(command.h));
	}
}

//*****************************************************************************
//Alter a map corresponding to scripted array var
void CCharacter::ChangeScriptArray(
	CCurrentGame* pGame,  //[in] Game state for parsing expressions
	map<int, int>& array, //[in] Array to change
	int arrayIndex,       //[in] Index of first value to change
	const vector<WSTRING>& expressions, //[in] expressions to evaluate
	ScriptVars::Op operation //[in] Operation to apply
)
{
	for (vector<WSTRING>::const_iterator expression = expressions.begin();
		expression != expressions.end(); ++expression) {
		if (!ScriptVars::IsIndexInArrayRange(arrayIndex)) {
			++arrayIndex;
			continue; //Don't set value outside of allowed range. continue instead of break as negative values can end up in range
		}

		UINT index = 0;
		//Note: [] operator will initialize missing values. This gives a default of 0.
		int x = array[arrayIndex];
		int operand = parseExpression(expression->c_str(), index, pGame, this);

		switch (operation)
		{
			case ScriptVars::Assign:
				x = operand;
				break;
			case ScriptVars::Inc:
				addWithClamp(x, operand);
				break;
			case ScriptVars::Dec:
				addWithClamp(x, -operand);
				break;
			case ScriptVars::MultiplyBy:
				multWithClamp(x, operand);
				break;
			case ScriptVars::DivideBy:
				if (operand)
					x /= operand;
				break;
			case ScriptVars::Mod:
				if (operand)
					x = x % operand;
				break;
			default: break;
		}

		array[arrayIndex] = x;
		++arrayIndex;
	}
}

//*****************************************************************************
void CCharacter::PushToArrayVar(
	const CCharacterCommand& command, CCurrentGame* pGame, CCueEvents& CueEvents)
{
	int arrayIndex = 0;
	UINT varIndex = command.w;
	if (pGame->pHold && !pGame->pHold->IsArrayVar(varIndex))
		return; //Don't set normal var as an array var

	ScriptArrayMap& scriptArrays = pGame->scriptArrays;
	const ScriptArrayMap::iterator& finder = scriptArrays.find(varIndex);

	//Array vars are stored as ordered maps, so the value with the highest key
	//can always be found with the reverse iterator.
	if (finder != scriptArrays.end()) {
		map<int, int>& array = finder->second;
		if (!array.empty()) {
			int finalIndex = array.rbegin()->first;
			arrayIndex = finalIndex + 1;
		}
	}

	vector<WSTRING> expressions = WCSExplode(command.label, *wszSemicolon);
	for (vector<WSTRING>::const_iterator expression = expressions.begin();
		expression != expressions.end(); ++expression) {
		if (!ScriptVars::IsIndexInArrayRange(arrayIndex)) {
			break;
		}

		UINT index = 0;
		int operand = parseExpression(expression->c_str(), index, pGame, this);
		scriptArrays[varIndex][arrayIndex] = operand;
		++arrayIndex;
	}
}

//*****************************************************************************
int CCharacter::PopFromArrayVar(
	const CCharacterCommand& command, CCurrentGame* pGame)
{
	UINT varId = command.w;
	if (pGame->pHold && !pGame->pHold->IsArrayVar(varId))
		return 0;

	ScriptArrayMap& scriptArrays = pGame->scriptArrays;
	const ScriptArrayMap::iterator& finder = scriptArrays.find(varId);

	if (finder == scriptArrays.end()) {
		return 0;
	}

	map<int, int>& array = finder->second;
	if (array.empty()) {
		return 0;
	}

	//Array vars are stored as ordered maps, so the value with the highest key
	//can always be found with the reverse iterator.
	map<int, int>::const_reverse_iterator iter = array.rbegin();
	int value = iter->second;
	array.erase(iter->first);

	return value;
}

//*****************************************************************************
void CCharacter::SetMapIcon(
	const CCharacterCommand& command,
	CCurrentGame* pGame,
	CCueEvents& CueEvents)
{
	//Check icon is valid before expensive db calls
	ScriptVars::MapIcon icon = (ScriptVars::MapIcon)command.w;
	ScriptVars::MapIconState iconState = (ScriptVars::MapIconState)command.h;
	if (icon >= ScriptVars::MapIconCount) {
		return;
	}

	const UINT roomID = pGame->pLevel->GetRoomIDAtCoords(
		command.x, pGame->pLevel->dwLevelID * 100 + command.y);

	if (!roomID) {
		return;
	}

	ExploredRoom* pExpRoom = pGame->getExploredRoom(roomID);
	//Explore the room on the map so it can have icons, but don't make it revealed
	if (!pExpRoom) {
		pGame->AddRoomToMap(roomID, MapState::Invisible);
		pExpRoom = pGame->getExploredRoom(roomID);
		if (!pExpRoom) {
			return; //Can this happen?
		}
	} else if (!pExpRoom->bSave) {
		//When adding an icon, always need to save this room to preserve the icon
		if (icon != ScriptVars::MapIcon::MI_None) {
			pExpRoom->bSave = true;
		}
	}

	pExpRoom->mapIcon = icon;
	pExpRoom->mapIconState = iconState;

	if (CDbSavedGames::IsMoreDetailedMapState(pExpRoom->mapState, MapState::Invisible)) {
		CueEvents.Add(CID_MapIcon);
	}
}

//*****************************************************************************
bool CCharacter::BuildTiles(const CCharacterCommand& command, CCueEvents &CueEvents)
//Build the specified game element (flags) in rect (x,y,w,h).
{
	UINT px, py, pw, ph, pflags;  //command parameters
	getCommandParams(command, px, py, pw, ph, pflags);

	CDbRoom& room = *(this->pCurrentGame->pRoom);
	return BuildUtil::BuildTilesAt(room, pflags, px, py, pw, ph, false, CueEvents);
}

//*****************************************************************************
// Returns: if the command has a valid rect (x,y,w,h) and target entity (flags)
bool CCharacter::IsValidEntityWait(
	const CCharacterCommand& command,
	const CDbRoom& room
) const
{
	UINT px, py, pw, ph, pflags;  //command parameters
	getCommandParams(command, px, py, pw, ph, pflags);

	if (pflags == M_NONE)
		return false;
	if (!room.IsValidColRow(px, py) || !room.IsValidColRow(px + pw, py + ph))
		return false;

	return true;
}

//*****************************************************************************
//Returns: whether the specified game entity (flags) is in rect (x,y,w,h).
bool CCharacter::IsEntityAt(
	const CCharacterCommand& command,
	const CDbRoom& room,
	const CSwordsman& player
) const
{
	UINT px, py, pw, ph, pflags;  //command parameters
	getCommandParams(command, px, py, pw, ph, pflags);

	if (!pflags || (pflags & ScriptFlag::PLAYER) != 0)
	{
		//Check for player by default if no flags are selected.
		if (player.IsInRoom() &&
			player.wX >= px && player.wX <= px + pw &&
			player.wY >= py && player.wY <= py + ph &&
			!this->pCurrentGame->IsRoomBeingDisplayedOnly())
			return true;
	}
	if ((pflags & ScriptFlag::HALPH) != 0)
	{
		if ((player.wAppearance == M_HALPH) &&
			player.wX >= px && player.wX <= px + pw &&
			player.wY >= py && player.wY <= py + ph)
			return true;
		if (room.IsMonsterInRectOfType(px, py,
			px + pw, py + ph, M_HALPH, true))
			return true;
	}
	if ((pflags & ScriptFlag::MONSTER) != 0)
	{
		if (room.IsMonsterInRect(px, py,
			px + pw, py + ph))
			return true;
	}
	if ((pflags & ScriptFlag::NPC) != 0)
	{
		//visible characters only
		if (room.IsMonsterInRectOfType(px, py,
			px + pw, py + ph, M_CHARACTER))
			return true;
	}
	if ((pflags & ScriptFlag::PDOUBLE) != 0)
	{
		//All player double types
		if (bIsBeethroDouble(player.wAppearance) && !player.wAppearance != M_BEETHRO && //!!fix bad logic and correct for RPG
			player.wX >= px && player.wX <= px + pw &&
			player.wY >= py && player.wY <= py + ph)
			return true;
		if (room.IsMonsterInRectOfType(px, py,
			px + pw, py + ph, M_MIMIC))
			return true;
		if (room.IsMonsterInRectOfType(px, py,
			px + pw, py + ph, M_DECOY))
			return true;
		if (room.IsMonsterInRectOfType(px, py,
			px + pw, py + ph, M_CLONE))
			return true;
	}
	if ((pflags & ScriptFlag::SELF) != 0)
	{
		if (this->wX >= px && this->wX <= px + pw &&
			this->wY >= py && this->wY <= py + ph)
			return true;
	}
	if ((pflags & ScriptFlag::SLAYER) != 0)
	{
		if ((player.wAppearance == M_SLAYER) &&
			player.wX >= px && player.wX <= px + pw &&
			player.wY >= py && player.wY <= py + ph)
			return true;
		if (room.IsMonsterInRectOfType(px, py,
			px + pw, py + ph, M_SLAYER, true))
			return true;
	}
	if ((pflags & ScriptFlag::BEETHRO) != 0)
	{
		//Check for Beethro (can detect NPC Beethros).
		if (player.wAppearance == M_BEETHRO)
		{
			if (player.wX >= px && player.wX <= px + pw &&
				player.wY >= py && player.wY <= py + ph)
				return true;
		}
		CMonster* pNPCBeethro = room.GetNPCBeethro();
		if (pNPCBeethro)
		{
			const UINT wSX = pNPCBeethro->wX;
			const UINT wSY = pNPCBeethro->wY;
			if (wSX >= px && wSX <= px + pw &&
				wSY >= py && wSY <= py + ph)
				return true;
		}
	}
	if ((pflags & ScriptFlag::STALWART) != 0)
	{
		if (player.wAppearance == M_STALWART &&
			player.wX >= px && player.wX <= px + pw &&
			player.wY >= py && player.wY <= py + ph)
			return true;
		if (room.IsMonsterInRectOfType(px, py,
			px + pw, py + ph, M_STALWART, true))
			return true;
	}

	return false;
}

//*****************************************************************************
//Returns: whether the specified game entity type (flags) is in rect (x,y,w,h).
bool CCharacter::IsEntityTypeAt(
	const CCharacterCommand& command,
	const CDbRoom& room,
	const CSwordsman& player
) const
{
	UINT px, py, pw, ph, pflags;  //command parameters
	getCommandParams(command, px, py, pw, ph, pflags);

	if (player.wIdentity == pflags)
	{
		if (player.wX >= px && player.wX <= px + pw &&
			player.wY >= py && player.wY <= py + ph)
			return true;
	}
	if (room.IsMonsterInRectOfType(px, py, px + pw, py + ph, pflags, true))
		return true;

	return false;
}

//*****************************************************************************
int CCharacter::CountEntityType(
	const CCharacterCommand& command,
	const CDbRoom& room,
	const CSwordsman& player) const
{
	UINT px, py, pw, ph, pflags;  //command parameters
	getCommandParams(command, px, py, pw, ph, pflags);
	int count = 0;

	if (player.wIdentity == pflags)
	{
		if (player.wX >= px && player.wX <= px + pw &&
			player.wY >= py && player.wY <= py + ph)
			++count;
	}

	//To avoid counting multi-tile monsters more than once, track which ones we've seen
	std::set<const CMonster*> seenHeads;

	for (UINT y = py; y <= py + ph; ++y) {
		for (UINT x = px; x <= px + pw; ++x) {
			const CMonster* pMonster = room.GetMonsterAtSquare(x, y);
			if (!pMonster) {
				continue;
			}

			if (pMonster->wType == pflags) {
				if (pMonster->IsPiece() || pMonster->IsLongMonster()) {
					pMonster = pMonster->GetOwningMonsterConst();
					if (seenHeads.count(pMonster)) {
						continue;
					}

					seenHeads.insert(pMonster);
				}

				++count;
				continue;
			}

			if (pMonster->wType == M_CHARACTER)
			{
				const CCharacter* pCharacter = DYN_CAST(const CCharacter*, const CMonster*, pMonster);
				if (pCharacter->wLogicalIdentity == pflags) {
					++count;
					continue;
				}
			}
		}
	}

	return count;
}

//*****************************************************************************
// Returns: if the tile at (x,y) has the given door state (w)
bool CCharacter::IsDoorStateAt(
	const CCharacterCommand& command, const CDbRoom& room
) const
{
	UINT px, py;  //command parameters
	getCommandXY(command, px, py);
	if (!room.IsValidColRow(px, py))
		return false;

	const UINT wTile = room.GetOSquare(px, py);
	if (command.w == (UINT)OA_CLOSE && !bIsDoor(wTile))
		return false;  //door hasn't closed yet
	if (command.w == (UINT)OA_OPEN && bIsDoor(wTile))
		return false;  //door hasn't opened yet

	return true;
}

//*****************************************************************************
bool CCharacter::IsTileAt(const CCharacterCommand& command, CCueEvents &CueEvents) const
//Returns: whether the specified game element (flags) is in rect (x,y,w,h).
{
	UINT px, py, pw, ph, pflags;  //command parameters
	getCommandParams(command, px, py, pw, ph, pflags);

	CDbRoom& room = *(this->pCurrentGame->pRoom);

	//Crop check to valid room region
	UINT endX = px + pw;
	UINT endY = py + ph;
	if (!room.CropRegion(px, py, endX, endY))
		return false;

	const UINT tile = pflags;

	if (tile == TV_EXPLOSION)
	{
		//TODO doesn't currently work before processing room turn
		if (CueEvents.HasOccurred(CID_Explosion))
		{
			for (const CAttachableObject *pObj = CueEvents.GetFirstPrivateData(CID_Explosion);
				pObj != NULL; pObj = CueEvents.GetNextPrivateData())
			{
				const CCoord *pCoord = DYN_CAST(const CCoord*, const CAttachableObject*, pObj);
				if (px <= pCoord->wX && pCoord->wX <= endX &&
						py <= pCoord->wY && pCoord->wY <= endY)
					return true;
			}
		}
		return false;
	}

	const bool bRealTile = IsValidTileNo(tile);
	for (UINT y=py; y <= endY; ++y)
	{
		for (UINT x=px; x <= endX; ++x)
		{
			if (room.DoesSquareContainTile(x, y, tile))
				return true;
		}
	}

	return false;
}

//*****************************************************************************
TileCheckFunc getItemGroupFunction(ScriptFlag::ItemGroup group)
{
	ASSERT(group < ScriptFlag::ItemGroupCount);

	switch (group) {
	case ScriptFlag::IG_PlainFloor: return bIsPlainFloor;
	case ScriptFlag::IG_Wall: return bIsWall;
	case ScriptFlag::IG_BreakableWall: return bIsCrumblyWall;
	case ScriptFlag::IG_AnyWall: return bIsAnyWall;
	case ScriptFlag::IG_Pit: return bIsPit;
	case ScriptFlag::IG_Stairs: return bIsStairs;
	case ScriptFlag::IG_Bridge: return bIsBridge;
	case ScriptFlag::IG_Trapdoor: return bIsTrapdoor;
	case ScriptFlag::IG_FallingTile: return bIsFallingTile;
	case ScriptFlag::IG_Tunnel: return bIsTunnel;
	case ScriptFlag::IG_Firetrap: return bIsFiretrap;
	case ScriptFlag::IG_Platform: return bIsPlatform;
	case ScriptFlag::IG_OpenDoor: return bIsOpenDoor;
	case ScriptFlag::IG_ClosedDoor: return bIsDoor;
	case ScriptFlag::IG_YellowDoor: return bIsYellowDoor;
	case ScriptFlag::IG_GreenDoor: return bIsGreenDoor;
	case ScriptFlag::IG_BlueDoor: return bIsBlueDoor;
	case ScriptFlag::IG_RedDoor: return bIsRedDoor;
	case ScriptFlag::IG_BlackDoor: return bIsBlackDoor;
	case ScriptFlag::IG_MoneyDoor: return bIsMoneyDoor;
	case ScriptFlag::IG_DirtBlock: return bIsDiggableBlock;
	case ScriptFlag::IG_SoldOTile: return bIsSolidOTile;
	case ScriptFlag::IG_ActiveArrow: return bIsArrow;
	case ScriptFlag::IG_DisabledArrow: return bIsDisabledArrow;
	case ScriptFlag::IG_AnyArrow: return bIsAnyArrow;
	case ScriptFlag::IG_Tarstuff: return bIsTar;
	case ScriptFlag::IG_Briar: return bIsBriar;
	case ScriptFlag::IG_Explosive: return bIsExplodingItem;
	case ScriptFlag::IG_Pushable: return bIsTLayerCoveringItem;
	case ScriptFlag::IG_Health: return bIsHealth;
	case ScriptFlag::IG_AttackUp: return bIsATKUp;
	case ScriptFlag::IG_DefenseUp: return bIsDEFUp;
	case ScriptFlag::IG_Powerup: return bIsPowerUp;
	case ScriptFlag::IG_Shovels: return bIsShovel;
	case ScriptFlag::IG_Map: return bIsMap;
	case ScriptFlag::IG_Equipment: return bIsEquipment;
	case ScriptFlag::IG_Keys: return bIsKey;
	case ScriptFlag::IG_Collectable: return bIsCollectable;
	case ScriptFlag::IG_AnyToken: return [](UINT t) { return t == T_TOKEN; };
	case ScriptFlag::IG_AnyTTile: return [](UINT t) { return t != 0; };
	case ScriptFlag::IG_PressurePlate: return [](UINT t) { return t == T_PRESSPLATE; };
	default: return bIsPlainFloor;
	}
}

//*****************************************************************************
UINT getItemGroupLayer(ScriptFlag::ItemGroup group)
{
	ASSERT(group < ScriptFlag::ItemGroupCount);

	switch (group) {
	case ScriptFlag::IG_PlainFloor: return LAYER_OPAQUE;
	case ScriptFlag::IG_Wall: return LAYER_OPAQUE;
	case ScriptFlag::IG_BreakableWall: return LAYER_OPAQUE;
	case ScriptFlag::IG_AnyWall: return LAYER_OPAQUE;
	case ScriptFlag::IG_Pit: return LAYER_OPAQUE;
	case ScriptFlag::IG_Stairs: return LAYER_OPAQUE;
	case ScriptFlag::IG_Bridge: return LAYER_OPAQUE;
	case ScriptFlag::IG_Trapdoor: return LAYER_OPAQUE;
	case ScriptFlag::IG_FallingTile: return LAYER_OPAQUE;
	case ScriptFlag::IG_Tunnel: return LAYER_OPAQUE;
	case ScriptFlag::IG_Firetrap: return LAYER_OPAQUE;
	case ScriptFlag::IG_Platform: return LAYER_OPAQUE;
	case ScriptFlag::IG_OpenDoor: return LAYER_OPAQUE;
	case ScriptFlag::IG_ClosedDoor: return LAYER_OPAQUE;
	case ScriptFlag::IG_YellowDoor: return LAYER_OPAQUE;
	case ScriptFlag::IG_GreenDoor: return LAYER_OPAQUE;
	case ScriptFlag::IG_BlueDoor: return LAYER_OPAQUE;
	case ScriptFlag::IG_RedDoor: return LAYER_OPAQUE;
	case ScriptFlag::IG_BlackDoor: return LAYER_OPAQUE;
	case ScriptFlag::IG_MoneyDoor: return LAYER_OPAQUE;
	case ScriptFlag::IG_DirtBlock: return LAYER_OPAQUE;
	case ScriptFlag::IG_SoldOTile: return LAYER_OPAQUE;
	case ScriptFlag::IG_ActiveArrow: return LAYER_FLOOR;
	case ScriptFlag::IG_DisabledArrow: return LAYER_FLOOR;
	case ScriptFlag::IG_AnyArrow: return LAYER_FLOOR;
	case ScriptFlag::IG_Tarstuff: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_Briar: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_Explosive: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_Pushable: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_Health: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_AttackUp: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_DefenseUp: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_Powerup: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_Shovels: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_Map: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_Equipment: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_Keys: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_Collectable: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_AnyToken: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_AnyTTile: return LAYER_TRANSPARENT;
	case ScriptFlag::IG_PressurePlate: return LAYER_OPAQUE;
	default: return LAYER_OPAQUE;
	}
}

//*****************************************************************************
//Returns: whether a game element from the specified group (flags) is in rect (x,y,w,h).
//Element groups correspond to functions in TileConstants.h that check for two or more elements
bool CCharacter::IsTileGroupAt(const CCharacterCommand& command) const
{
	UINT px, py, pw, ph; //command parameters
	getCommandRect(command, px, py, pw, ph);
	UINT pflags = command.flags;

	if (pflags >= ScriptFlag::ItemGroupCount) {
		return false;
	}

	CDbRoom& room = *(this->pCurrentGame->pRoom);
	if (px >= room.wRoomCols)
		return false;
	if (py >= room.wRoomRows)
		return false;

	UINT endX = px + pw;
	UINT endY = py + ph;
	if (endX >= room.wRoomCols)
		endX = room.wRoomCols - 1;
	if (endY >= room.wRoomRows)
		endY = room.wRoomRows - 1;

	TileCheckFunc tileCheck = getItemGroupFunction((ScriptFlag::ItemGroup)pflags);
	UINT layer = getItemGroupLayer((ScriptFlag::ItemGroup)pflags);

	for (UINT y = py; y <= endY; ++y)
	{
		for (UINT x = px; x <= endX; ++x) {
			if (!room.IsValidColRow(x, y))
				continue;

			switch (layer) {
			case LAYER_OPAQUE: {
				if (tileCheck(room.GetOSquare(x, y))) {
					return true;
				}
			}
			break;
			case LAYER_FLOOR: {
				if (tileCheck(room.GetFSquare(x, y))) {
					return true;
				}
			}
			break;
			case LAYER_TRANSPARENT: {
				if (tileCheck(room.GetTSquare(x, y)) || tileCheck(room.GetCoveredTSquare(x, y))) {
					return true;
				}
			}
			break;
			default: return false;
			}
		}
	}

	return false;
}

//*****************************************************************************
int CCharacter::CountTile(const CCharacterCommand& command) const
//Returns: how many of the specified game element (flags) are in rect (x,y,w,h)
{
	UINT px, py, pw, ph, pflags;  //command parameters
	getCommandParams(command, px, py, pw, ph, pflags);

	CDbRoom& room = *(this->pCurrentGame->pRoom);

	if (px >= room.wRoomCols)
		return 0;
	if (py >= room.wRoomRows)
		return 0;

	int count = 0;
	UINT endX = px + pw;
	UINT endY = py + ph;
	if (endX >= room.wRoomCols)
		endX = room.wRoomCols - 1;
	if (endY >= room.wRoomRows)
		endY = room.wRoomRows - 1;

	for (UINT y = py; y <= endY; ++y)
	{
		for (UINT x = px; x <= endX; ++x) {
			if (room.DoesSquareContainTile(x, y, pflags)) {
				++count;
			}
		}
	}

	return count;
}

//*****************************************************************************
int CCharacter::CountTileGroup(const CCharacterCommand& command) const
{
	int count = 0;
	UINT px, py, pw, ph; //command parameters
	getCommandRect(command, px, py, pw, ph);
	UINT pflags = command.flags;

	if (pflags >= ScriptFlag::ItemGroupCount) {
		return false;
	}

	CDbRoom& room = *(this->pCurrentGame->pRoom);
	if (px >= room.wRoomCols)
		return false;
	if (py >= room.wRoomRows)
		return false;

	UINT endX = px + pw;
	UINT endY = py + ph;
	if (endX >= room.wRoomCols)
		endX = room.wRoomCols - 1;
	if (endY >= room.wRoomRows)
		endY = room.wRoomRows - 1;

	TileCheckFunc tileCheck = getItemGroupFunction((ScriptFlag::ItemGroup)pflags);
	UINT layer = getItemGroupLayer((ScriptFlag::ItemGroup)pflags);

	for (UINT y = py; y <= endY; ++y)
	{
		for (UINT x = px; x <= endX; ++x) {
			if (!room.IsValidColRow(x, y))
				continue;

			switch (layer) {
			case LAYER_OPAQUE: {
				if (tileCheck(room.GetOSquare(x, y))) {
					++count;
				}
			}
			break;
			case LAYER_FLOOR: {
				if (tileCheck(room.GetFSquare(x, y))) {
					++count;
				}
			}
			break;
			case LAYER_TRANSPARENT: {
				if (tileCheck(room.GetTSquare(x, y)) || tileCheck(room.GetCoveredTSquare(x, y))) {
					++count;
				}
			}
			break;
			default: break;
			}
		}
	}

	return count;
}

//*****************************************************************************
//Returns: if the tile at (x,y) is open for the specified movement type (w)
// Weapons (h) and entity types (flags) can be ignored.
bool CCharacter::IsOpenTileAt(
	const CCharacterCommand& command,
	const CCurrentGame* pGame
)
{
	UINT px, py, pw, ph, pflags;  //command parameters
	getCommandParams(command, px, py, pw, ph, pflags);
	CDbRoom& room = *(pGame->pRoom);

	// For practical purposes, an invalid tile isn't open
	if (!room.IsValidColRow(px, py))
		return false;

	MovementType eOldMovement = eMovement;
	eMovement = (MovementType)pw;

	bool bBlocked = CMonster::IsTileObstacle(room.GetOSquare(px, py));
	bBlocked |= CMonster::IsTileObstacle(room.GetFSquare(px, py));
	bBlocked |= CMonster::IsTileObstacle(room.GetTSquare(px, py));

	eMovement = eOldMovement;

	// Blocked by room tile
	if (bBlocked)
		return false;

	const CSwordsman* player = pGame->pPlayer;

	// Check if weapon blocks tile unless ignoring weapons
	// NPC will not be blocked by its own weapon
	if (!ph && (player->IsWeaponAt(px, py) || room.IsMonsterSwordAt(px, py, this)))
		return false;

	// Check if player blocks tile
	if ((pflags & ScriptFlag::PLAYER) == 0 && player->IsInRoom() &&
		player->wX == px && player->wY == py)
		return false;

	// Monster can block tile
	// These checks are skipped if already blocked
	CMonster* pMonster = room.GetMonsterAtSquare(px, py);
	if (pMonster && !(pMonster == this && (pflags & ScriptFlag::NPC) != 0)) {
		// If a type if flagged to be ignored, it will not be considered as blocking the tile
		UINT wMonsterType = pMonster->wType;
		switch (wMonsterType) {
		case M_CHARACTER:
			return ((pflags & ScriptFlag::NPC) == 0);
		case M_STALWART:
			return ((pflags & ScriptFlag::STALWART) == 0);
		default:
			return ((pflags & ScriptFlag::MONSTER) == 0);
		}
	}

	return true;
}

//*****************************************************************************
// Returns: is player facing the specified direction (x)
bool CCharacter::IsPlayerFacing(
	const CCharacterCommand& command,
	const CSwordsman& player
) const
{
	if (!player.IsInRoom() || this->pCurrentGame->IsRoomBeingDisplayedOnly())
		return false;

	UINT px;  //command parameter
	getCommandX(command, px);

	ASSERT(this->wLastSO != NO_ORIENTATION);
	ASSERT(this->wSO != NO_ORIENTATION);

	switch (px)
	{
	case CMD_C:
		return (wSO == nNextCO(wLastSO));
	case CMD_CC:
		return (wSO == nNextCCO(wLastSO));
	default:
		return (wSO == px);
	}
}

//*****************************************************************************
// Returns: did the player move in the specified direction (x)
bool CCharacter::DidPlayerMove(
	const CCharacterCommand& command,
	const CSwordsman& player,
	const int nLastCommand
) const
{
	if (!player.IsInRoom() || this->pCurrentGame->IsRoomBeingDisplayedOnly())
		return false;

	const bool bPlayerMoved = player.wX != player.wPrevX ||
		player.wY != player.wPrevY;

	UINT px;  //command parameter
	getCommandX(command, px);

	ASSERT(this->wLastSO != NO_ORIENTATION);
	ASSERT(this->wSO != NO_ORIENTATION);

	switch (px)
	{
	case CMD_C:
		return (wSO == nNextCO(wLastSO));
	case CMD_CC:
		return (wSO == nNextCCO(wLastSO));
	default:
		return (bPlayerMoved && CSwordsman::GetSwordMovement( //conversion routine
			nLastCommand, NO_ORIENTATION) == px);
	}
}

//*****************************************************************************
// Returns: is there a weapon at the given region (x,y,w,h)
bool CCharacter::IsWeaponAt(
	const CCharacterCommand& command,
	const CCurrentGame* pGame)
	const
{
	UINT px, py, pw, ph;  //command parameters
	getCommandRect(command, px, py, pw, ph);

	CDbRoom& room = *(pGame->pRoom);
	const CSwordsman* player = pGame->pPlayer;

	if (!room.IsValidColRow(px, py) || !room.IsValidColRow(px + pw, py + ph))
		return false;

	UINT endX = px + pw;
	UINT endY = py + ph;
	if (endX >= room.wRoomCols)
		endX = room.wRoomCols - 1;
	if (endY >= room.wRoomRows)
		endY = room.wRoomRows - 1;

	for (UINT y = py; y <= endY; ++y)
	{
		for (UINT x = px; x <= endX; ++x)
		{
			if (player->IsWeaponAt(x, y) || room.IsMonsterSwordAt(x, y, this))
			{
				return true;
			}
		}
	}

	return false;
}

//******************************************************************************************
bool CCharacter::DoesVarSatisfy(const CCharacterCommand& command, CCurrentGame* pGame)
{
	const UINT varIndex = command.x;

	//Get variable.
	CDbPackedVars& stats = pGame->stats;
	char varID[10], varName[11] = "v";
	UNPACKEDVARTYPE vType = UVT_int;

	const bool bPredefinedVar = varIndex >= UINT(ScriptVars::FirstPredefinedVar);
	bool bValidInt = true;
	if (!bPredefinedVar)
	{
		//Get local hold var.
		_itoa(varIndex, varID, 10);
		strcat(varName, varID);

		//Enforce basic type checking.
		vType = stats.GetVarType(varName);
		bValidInt = vType == UVT_int || vType == UVT_unknown;
	}

	int operand = int(command.w); //expect an integer value by default
	if (!operand && !command.label.empty() && command.y != ScriptVars::EqualsText)
	{
		//Operand is not just an integer, but a text expression.
		UINT index = 0;
		operand = parseExpression(command.label.c_str(), index, pGame, this);
	}

	int x = 0;
	const bool bNumber = bValidInt && command.y != ScriptVars::EqualsText;
	if (bNumber) {
		if (bPredefinedVar) {
			x = int(getPredefinedVarInt(varIndex));
		} else {
			x = stats.GetVar(varName, (int)0);
		}
	}

	switch (command.y)
	{
		case ScriptVars::Equals: return x == operand;
		case ScriptVars::Greater: return x > operand;
		case ScriptVars::GreaterThanOrEqual: return x >= operand;
		case ScriptVars::Less: return x < operand;
		case ScriptVars::LessThanOrEqual: return x <= operand;
		case ScriptVars::Inequal: return x != operand;
		case ScriptVars::EqualsText:
		{
			WSTRING wStr;
			if (vType == UVT_wchar_string)
				wStr = stats.GetVar(varName, wszEmpty);
			const WSTRING operand = pGame->ExpandText(command.label.c_str(), this);
			return wStr == operand;
		}
		break;
		default: break;
	}
	ASSERT(!"Unrecognized var operator");
	return false;
}

//*****************************************************************************
bool CCharacter::DoesArrayVarSatisfy(const CCharacterCommand& command, CCurrentGame* pGame)
{
	const UINT varId = command.x;
	if (varId >= UINT(ScriptVars::FirstPredefinedArrayVar)) {
		return DoesPredefinedArraySatisfy(command, varId, pGame);
	}

	if (pGame->pHold && !pGame->pHold->IsArrayVar(varId))
		return false; //Only for array vars

	ScriptArrayMap& scriptArrays = pGame->scriptArrays;
	ScriptArrayMap::const_iterator finder = scriptArrays.find(varId);

	if (finder == scriptArrays.end()) {
		return false; //Array hasn't been initialized yet, so it can't contain the target value
	}

	const map<int, int>& array = finder->second;

	int operand = int(command.w); //expect an integer value by default
	if (!operand && !command.label.empty())
	{
		//Operand is not just an integer, but a text expression.
		UINT index = 0;
		operand = parseExpression(command.label.c_str(), index, pGame, this);
	}

	std::function<bool(int, int)> comparator = getComparator((ScriptVars::Comp)command.y);
	for (map<int, int>::const_iterator it = array.cbegin(); it != array.cend(); ++it) {
		if (comparator(it->second, operand)) {
			return true;
		}
	}

	return false;
}

//*****************************************************************************
bool CCharacter::DoesPredefinedArraySatisfy(
	const CCharacterCommand& command, const UINT varId, CCurrentGame* pGame)
{
	int operand = int(command.w); //expect an integer value by default
	if (!operand && !command.label.empty())
	{
		//Operand is not just an integer, but a text expression.
		UINT index = 0;
		operand = parseExpression(command.label.c_str(), index, pGame, this);
	}

	const map<int, int>& array =
		getPredefinedArray(pGame, ScriptVars::PredefinedArray(varId));
	std::function<bool(int, int)> comparator = getComparator((ScriptVars::Comp)command.y);
	for (map<int, int>::const_iterator it = array.cbegin(); it != array.cend(); ++it) {
		if (comparator(it->second, operand)) {
			return true;
		}
	}

	return false;
}

//*****************************************************************************
int CCharacter::CountArrayVarEntries(const CCharacterCommand& command, CCurrentGame* pGame)
{
	const UINT varId = command.x;
	if (varId >= UINT(ScriptVars::FirstPredefinedArrayVar)) {
		return CountPredefinedArray(command, varId, pGame);
	}

	if (pGame->pHold && !pGame->pHold->IsArrayVar(varId))
		return 0; //Only for array vars

	ScriptArrayMap& scriptArrays = pGame->scriptArrays;
	ScriptArrayMap::const_iterator finder = scriptArrays.find(varId);

	if (finder == scriptArrays.end()) {
		return 0; //Array hasn't been initialized yet, so must have zero of anything
	}

	const map<int, int>& array = finder->second;

	int operand = int(command.w); //expect an integer value by default
	if (!operand && !command.label.empty())
	{
		//Operand is not just an integer, but a text expression.
		UINT index = 0;
		operand = parseExpression(command.label.c_str(), index, pGame, this);
	}

	std::function<bool(int, int)> comparator = getComparator((ScriptVars::Comp)command.y);
	int count = 0;

	for (map<int, int>::const_iterator it = array.cbegin(); it != array.cend(); ++it) {
		if (comparator(it->second, operand)) {
			count++;
		}
	}

	return count;
}

//*****************************************************************************
int CCharacter::CountPredefinedArray(
	const CCharacterCommand& command, const UINT varId, CCurrentGame* pGame)
{
	int operand = int(command.w); //expect an integer value by default
	if (!operand && !command.label.empty())
	{
		//Operand is not just an integer, but a text expression.
		UINT index = 0;
		operand = parseExpression(command.label.c_str(), index, pGame, this);
	}

	const map<int, int>& array =
		getPredefinedArray(pGame, ScriptVars::PredefinedArray(varId));
	std::function<bool(int, int)> comparator = getComparator((ScriptVars::Comp)command.y);
	int count = 0;

	for (map<int, int>::const_iterator it = array.cbegin(); it != array.cend(); ++it) {
		if (comparator(it->second, operand)) {
			count++;
		}
	}

	return count;
}

//*****************************************************************************
//Returns: highest and lower indices in an array var. If the array is empty or
//not initialized, return otherwise impossible (1, -1) pair.
std::pair<int, int> CCharacter::GetArrayRange(
	const CCharacterCommand& command, CCurrentGame* pGame) const
{
	const UINT varId = command.w;
	if (varId >= UINT(ScriptVars::FirstPredefinedArrayVar)) {
		return ScriptVars::getPredefinedArrayRange(ScriptVars::PredefinedArray(varId));
	}

	std::pair<int, int> range = std::make_pair<int, int>(1, -1);
	if (pGame->pHold && !pGame->pHold->IsArrayVar(varId))
		return range; //Not for non-arrays, but we have to return something

	ScriptArrayMap& scriptArrays = pGame->scriptArrays;
	ScriptArrayMap::const_iterator finder = scriptArrays.find(varId);
	if (finder == scriptArrays.end()) {
		return range;
	}

	const map<int, int>& array = finder->second;
	if (array.empty()) {
		return range;
	}

	//As array vars are stored as ordered maps, we can use iterator and reverse
	//iterator to end the first and last indices.
	range.first = array.begin()->first;
	range.second = array.rbegin()->first;

	return range;
}

//*****************************************************************************
//
bool CCharacter::EvaluateConditionalCommand(
	const CCharacterCommand& command,
	CCurrentGame* pGame,
	const int nLastCommand,
	CCueEvents& CueEvents
)
{
	CDbRoom& room = *(pGame->pRoom);

	switch (command.command) {
		case CCharacterCommand::CC_WaitForCueEvent:
		{
			const CUEEVENT_ID cid = static_cast<CUEEVENT_ID>(command.x);
			return CueEvents.HasOccurred(cid);
		}
		case CCharacterCommand::CC_WaitForRect:
		{
			return (IsValidEntityWait(command, room)
				&& IsEntityAt(command, room, *pGame->pPlayer));
		}
		case CCharacterCommand::CC_WaitForNotRect:
		{
			return (IsValidEntityWait(command, room)
				&& !IsEntityAt(command, room, *pGame->pPlayer));
		}
		case CCharacterCommand::CC_WaitForDoorTo:
		{
			return IsDoorStateAt(command, room);
		}
		case CCharacterCommand::CC_WaitForTurn:
		{
			UINT px;
			getCommandX(command, px);
			return pGame->wSpawnCycleCount >= px;
		}
		case CCharacterCommand::CC_WaitForPlayerToFace:
		{
			return IsPlayerFacing(command, *pGame->pPlayer);
		}
		case CCharacterCommand::CC_WaitForVar:
		{
			return DoesVarSatisfy(command, pGame);
		}
		case CCharacterCommand::CC_SetPlayerAppearance:
		{
			//As a condition, this acts as a query that is true when
			//the player is in this role.
			return pGame->pPlayer->wIdentity == command.x;
		}
		case CCharacterCommand::CC_WaitForPlayerToMove:
		{
			return DidPlayerMove(command, *pGame->pPlayer, nLastCommand);
		}
		case CCharacterCommand::CC_WaitForPlayerToTouchMe:
		{
			if (pGame->pPlayer->wX == this->wX && pGame->pPlayer->wY == this->wY && !pGame->IsRoomBeingDisplayedOnly())
				this->bPlayerTouchedMe = true; //standing on an invisible NPC counts

			return this->bPlayerTouchedMe;
		}
		case CCharacterCommand::CC_WaitForDefeat:
		{
			return this->bDefeated;
		}
		case CCharacterCommand::CC_WaitForItem:
		{
			return IsTileAt(command, CueEvents);
		}
		case CCharacterCommand::CC_WaitForOpenMove:
		{
			UINT px;
			getCommandX(command, px);
			return this->IsOpenMove(nGetOX(px), nGetOY(px));
		}
		case CCharacterCommand::CC_SetMovementType:
		{
			//As a condition, check if movement type equals X
			return (this->eMovement != (MovementType)command.x);
		}
		case CCharacterCommand::CC_WaitForExpression:
		{
			return IsExpressionSatisfied(command, pGame);
		}
		case CCharacterCommand::CC_WaitForWeapon:
		{
			return IsWeaponAt(command, pGame);
		}
		case CCharacterCommand::CC_WaitForOpenTile:
		{
			return IsOpenTileAt(command, pGame);
		}
		case CCharacterCommand::CC_WaitForItemGroup:
		{
			return IsTileGroupAt(command);
		}
		case CCharacterCommand::CC_WaitForNotItemGroup:
		{
			return !IsTileGroupAt(command);
		}
		case CCharacterCommand::CC_WaitForArrayEntry:
		{
			return DoesArrayVarSatisfy(command, pGame);
		}
		break;
		case CCharacterCommand::CC_WaitForEntityType:
		{
			return (IsValidEntityWait(command, room)
				&& IsEntityTypeAt(command, room, *pGame->pPlayer));
		}
		case CCharacterCommand::CC_WaitForNotEntityType:
		{
			return (IsValidEntityWait(command, room)
				&& !IsEntityTypeAt(command, room, *pGame->pPlayer));
		}
		default:
		{
			ASSERT(!"Bad Conditional Command");
			return false;
		}
	}
}

//*****************************************************************************
// Evaluates all conditional commands between the given command and the next
// logic end command. If any evaluate to false, returns false. Otherwise,
// returns true.
bool CCharacter::EvaluateLogicalAnd(
	UINT wCommandIndex, CCurrentGame* pGame, const int nLastCommand, CCueEvents& CueEvents
)
{
	ASSERT(this->commands[wCommandIndex].command == CCharacterCommand::CC_LogicalWaitAnd);

	++wCommandIndex;
	while (wCommandIndex < this->commands.size()) {
		CCharacterCommand command = this->commands[wCommandIndex];

		if (command.command == CCharacterCommand::CC_LogicalWaitEnd) {
			// End of the logic block.
			break;
		}
		else if (command.IsLogicalWaitCommand()) {
			switch (command.command) {
				case CCharacterCommand::CC_LogicalWaitAnd:
				{
					if (!EvaluateLogicalAnd(wCommandIndex, pGame, nLastCommand, CueEvents))
						return false;
				}
				break;
				case CCharacterCommand::CC_LogicalWaitOr:
				{
					if (!EvaluateLogicalOr(wCommandIndex, pGame, nLastCommand, CueEvents))
						return false;
				}
				break;
				case CCharacterCommand::CC_LogicalWaitXOR:
				{
					if (!EvaluateLogicalXOR(wCommandIndex, pGame, nLastCommand, CueEvents))
						return false;
				}
				break;
				case CCharacterCommand::CC_LogicalWaitNOR:
				{
					if (EvaluateLogicalOr(wCommandIndex, pGame, nLastCommand, CueEvents))
						return false;
				}
				break;
			}

			// Find the end of the nested logic block and jump ahead.
			UINT wNextIndex = GetIndexOfNextLogicEnd(wCommandIndex + 1);
			if (wNextIndex == NO_LABEL) {
				// Malformed statement - just return false
				return false;
			}

			wCommandIndex = wNextIndex;
		}
		else if (command.IsLogicalWaitCondition()) {
			if (!EvaluateConditionalCommand(command, pGame, nLastCommand, CueEvents))
				return false;
		}

		++wCommandIndex;
	}

	// If we got this far, all included commands evaluated to true.
	return true;
}

//*****************************************************************************
// Evaluates all conditional commands between the given command and the next
// logic end command. If any evaluate to true, returns true. Otherwise,
// returns false.
bool CCharacter::EvaluateLogicalOr(
	UINT wCommandIndex, CCurrentGame* pGame, const int nLastCommand, CCueEvents& CueEvents
)
{
	ASSERT(this->commands[wCommandIndex].command == CCharacterCommand::CC_LogicalWaitOr);

	++wCommandIndex;
	while (wCommandIndex < this->commands.size()) {
		CCharacterCommand command = this->commands[wCommandIndex];

		if (command.command == CCharacterCommand::CC_LogicalWaitEnd) {
			// End of the logic block.
			break;
		}
		else if (command.IsLogicalWaitCommand()) {
			switch (command.command) {
				case CCharacterCommand::CC_LogicalWaitAnd:
				{
					if (EvaluateLogicalAnd(wCommandIndex, pGame, nLastCommand, CueEvents))
						return true;
				}
				break;
				case CCharacterCommand::CC_LogicalWaitOr:
				{
					if (EvaluateLogicalOr(wCommandIndex, pGame, nLastCommand, CueEvents))
						return true;
				}
				break;
				case CCharacterCommand::CC_LogicalWaitXOR:
				{
					if (EvaluateLogicalXOR(wCommandIndex, pGame, nLastCommand, CueEvents))
						return true;
				}
				break;
				case CCharacterCommand::CC_LogicalWaitNOR:
				{
					if (!EvaluateLogicalOr(wCommandIndex, pGame, nLastCommand, CueEvents))
						return true;
				}
				break;
			}

			// Find the end of the nested logic block and jump ahead.
			UINT wNextIndex = GetIndexOfNextLogicEnd(wCommandIndex + 1);
			if (wNextIndex == NO_LABEL) {
				// Malformed statement - just return false
				return false;
			}

			wCommandIndex = wNextIndex;
		}
		else if (command.IsLogicalWaitCondition()) {
			if (EvaluateConditionalCommand(command, pGame, nLastCommand, CueEvents))
				return true;
		}

		++wCommandIndex;
	}

	// If we got this far, all included commands evaluated to false.
	return false;
}

//*****************************************************************************
// Evaluates all conditional commands between the given command and the next
// logic end command. If exactly one evaluates to true, return true, otherwise
// returns false.
bool CCharacter::EvaluateLogicalXOR(
	UINT wCommandIndex, CCurrentGame* pGame, const int nLastCommand, CCueEvents& CueEvents
)
{
	ASSERT(this->commands[wCommandIndex].command == CCharacterCommand::CC_LogicalWaitXOR);

	bool bFound = false;

	++wCommandIndex;
	while (wCommandIndex < this->commands.size()) {
		CCharacterCommand command = this->commands[wCommandIndex];
		bool bLocalFound = false;

		if (command.command == CCharacterCommand::CC_LogicalWaitEnd) {
			// End of the logic block.
			break;
		}
		else if (command.IsLogicalWaitCommand()) {
			switch (command.command) {
				case CCharacterCommand::CC_LogicalWaitAnd:
					bLocalFound =
						EvaluateLogicalAnd(wCommandIndex, pGame, nLastCommand, CueEvents);
				break;
				case CCharacterCommand::CC_LogicalWaitOr:
				{
					bLocalFound =
						EvaluateLogicalOr(wCommandIndex, pGame, nLastCommand, CueEvents);
				}
				break;
				case CCharacterCommand::CC_LogicalWaitXOR:
				{
					bLocalFound =
						EvaluateLogicalXOR(wCommandIndex, pGame, nLastCommand, CueEvents);
				}
				break;
				case CCharacterCommand::CC_LogicalWaitNOR:
				{
					bLocalFound =
						!EvaluateLogicalOr(wCommandIndex, pGame, nLastCommand, CueEvents);
				}
				break;
			}

			// Find the end of the nested logic block and jump ahead.
			UINT wNextIndex = GetIndexOfNextLogicEnd(wCommandIndex + 1);
			if (wNextIndex == NO_LABEL) {
				// Malformed statement - just return false
				return false;
			}

			wCommandIndex = wNextIndex;
		}
		else if (command.IsLogicalWaitCondition()) {
			bLocalFound =
				EvaluateConditionalCommand(command, pGame, nLastCommand, CueEvents);
		}

		if (bLocalFound) {
			if (bFound) {
				// More than one condition is true, so return false
				return false;
			}

			bFound = true;
		}

		++wCommandIndex;
	}

	return bFound;
}

//*****************************************************************************
bool CCharacter::IsExpressionSatisfied(const CCharacterCommand& command, CCurrentGame* pGame)
{
	int constant = (int)command.x;
	//operand is an expression
	UINT index = 0;
	int operand = parseExpression(command.label.c_str(), index, pGame, this);

	switch (command.y)
	{
		case ScriptVars::Equals: return operand == constant;
		case ScriptVars::Greater: return operand > constant;
		case ScriptVars::GreaterThanOrEqual: return operand >= constant;
		case ScriptVars::Less: return operand < constant;
		case ScriptVars::LessThanOrEqual: return operand <= constant;
		case ScriptVars::Inequal: return operand != constant;
		case ScriptVars::EqualsText:
		{
			ASSERT(!"Unsupported var operator for expression");
			return false;
		}
	}
	ASSERT(!"Unrecognized var operator");
	return false;
}

//*****************************************************************************
void CCharacter::CheckForCueEvent(CCueEvents &CueEvents) //(in)
//Called once all cue events have been gathered.
//If the current command is waiting for a cue event, satisfying this
//will continue to the next command on the following turn.
{
	if (!this->bWaitingForCueEvent)
		return;
	ASSERT(this->wCurrentCommandIndex < this->commands.size());
	CCharacterCommand& command = this->commands[this->wCurrentCommandIndex];
	ASSERT(command.command == CCharacterCommand::CC_WaitForCueEvent ||
		command.IsLogicalWaitCommand());

	if (command.IsLogicalWaitCommand()) {
		//Reprocess logical block
		CCurrentGame* pGame = const_cast<CCurrentGame*>(this->pCurrentGame);
		UINT nLastCommand = pGame->lastProcessedCommand;
		bool passed;
		switch (command.command) {
			case CCharacterCommand::CC_LogicalWaitAnd:
				passed = EvaluateLogicalAnd(this->wCurrentCommandIndex, pGame, nLastCommand, CueEvents);
			break;
			case CCharacterCommand::CC_LogicalWaitOr:
				passed = EvaluateLogicalOr(this->wCurrentCommandIndex, pGame, nLastCommand, CueEvents);
			break;
			case CCharacterCommand::CC_LogicalWaitXOR:
				passed = EvaluateLogicalXOR(this->wCurrentCommandIndex, pGame, nLastCommand, CueEvents);
			break;
			default: passed = false; break;
		}

		if (passed) {
			int wNextIndex = GetIndexOfNextLogicEnd(this->wCurrentCommandIndex + 1);
			ASSERT(wNextIndex != NO_LABEL);
			this->wCurrentCommandIndex = wNextIndex + 1;
			this->bWaitingForCueEvent = false; //no longer waiting for the event
		}
	} else {
		//Wait for cue event X to fire.
		const CUEEVENT_ID cid = static_cast<CUEEVENT_ID>(command.x);
		if (CueEvents.HasOccurred(cid))
		{
			++this->wCurrentCommandIndex;
			this->bWaitingForCueEvent = false; //no longer waiting for the event
		}
	}
}

//*****************************************************************************
bool CCharacter::CheckForDamage(CCueEvents& CueEvents)
//Returns: whether monster was killed by room-inflicted damage
{
	if (!IsVisible())
		return false;  //NPC not in room

	bool bRes = CMonster::CheckForDamage(CueEvents);
	if (bRes && !this->bVulnerable)
	{
		//Unkillable NPC is defeated.
		Defeat();
		return false;
	}

	//Check for Metal on oremites.
	if (!IsFlying()) //airborne monsters are not damaged by oremites
	{
		//Damage to metal monster on oremites is the same as on hot tiles.
		if (IsMetal() && this->pCurrentGame->pRoom->GetOSquare(this->wX, this->wY) == T_GOO &&
			this->pCurrentGame->pRoom->GetTSquare(this->wX, this->wY) != T_CRATE)
		{
			if (IsDamageableAt(this->wX, this->wY))
			{
				CueEvents.Add(CID_MonsterBurned, this);
				return Damage(CueEvents, int(this->pCurrentGame->pPlayer->st.hotTileVal));
			}
		}
	}

	return bRes;
}

//*****************************************************************************
bool CCharacter::ProcessAfterAttack(CCueEvents &CueEvents)
//Each time I attack, go to the specified label and execute a script turn.
//This routine may be executed either by an NPC attacking the player
//(this may happen outside of combat), or by the player's custom weapon.
//
//Returns: whether combat should continue
{
	if (this->eachAttackLabelIndex != NO_LABEL)
	{
		const bool bCombat = this->pCurrentGame->pCombat != NULL;
/*
		if (bCombat)
		{
			//Update my HP based on this attack round.
			const int newHP = this->pCurrentGame->pCombat->monHP;
			this->pCurrentGame->pCombat->pMonster->HP = newHP > 0 ? newHP : 0; //avoid negative values
		}
*/

		//Allow these script commands to run, even if normal script execution
		//is disabled during combat.
		const bool bExecuteScriptOnCombat_temp = this->bExecuteScriptOnCombat;
		this->bExecuteScriptOnCombat = true;

		//Goto this label and process special commands.
		this->wCurrentCommandIndex = this->eachAttackLabelIndex+1; //start past label
		const CCoord oldPos(*this);
		Process(CMD_ADVANCE_COMBAT, CueEvents);

		this->bExecuteScriptOnCombat = bExecuteScriptOnCombat_temp; //revert

		//Synch combat stats with any changes due to script execution.
		if (bCombat)
			this->pCurrentGame->pCombat->InitMonsterStats(false);

		//If monster is no longer visible or has moved, then interrupt combat.
		return IsVisible() && oldPos.wX == this->wX && oldPos.wY == this->wY;
	}

	return true;
}

//*****************************************************************************
void CCharacter::ProcessAfterDefeat(CCueEvents &CueEvents)
//When the NPC is defeated, but not killed, this is invoked to execute commands
//dealing only with the NPC's defeat immediately.
{
	if (this->wCurrentCommandIndex >= this->commands.size())
		return; //nothing to execute
	CCharacterCommand& command = this->commands[this->wCurrentCommandIndex];
	if (command.command == CCharacterCommand::CC_WaitForDefeat)
		Process(CMD_ADVANCE_COMBAT, CueEvents);
}

//*****************************************************************************
bool CCharacter::ProcessAfterDefend(CCueEvents &CueEvents)
//Each time I defend, go to the specified label and execute a script turn.
//This may happen either each time the player hits me once during combat,
//or also when functioning as the player's custom armor when a monster hits the player.
//
//Returns: whether combat should continue (not considering whether the monster is dead)
{
	if (this->eachDefendLabelIndex != NO_LABEL)
	{
		const bool bCombat = this->pCurrentGame->pCombat != NULL;
/*
		if (bCombat)
		{
			//Update my HP based on this attack round.
			const int newHP = this->pCurrentGame->pCombat->monHP;
			this->pCurrentGame->pCombat->pMonster->HP = newHP > 0 ? newHP : 0; //avoid negative values
		}
*/

		//Allow these script commands to run, even if normal script execution
		//is disabled during combat.
		const bool bExecuteScriptOnCombat_temp = this->bExecuteScriptOnCombat;
		this->bExecuteScriptOnCombat = true;

		//Goto this label and process special commands.
		this->wCurrentCommandIndex = this->eachDefendLabelIndex+1; //start past label
		const CCoord oldPos(*this);
		Process(CMD_ADVANCE_COMBAT, CueEvents);

		this->bExecuteScriptOnCombat = bExecuteScriptOnCombat_temp; //revert

		//Synch combat stats with any changes due to script execution.
		if (bCombat)
			this->pCurrentGame->pCombat->InitMonsterStats(false);

		//If monster is no longer visible or has moved, then interrupt combat.
		return IsVisible() && oldPos.wX == this->wX && oldPos.wY == this->wY;
	}

	return true;
}

//*****************************************************************************
bool CCharacter::ProcessAfterUse(CCueEvents &CueEvents)
//Each time I am used (i.e. the player activates me) as an inventory item,
//go to the specified label and execute a script turn.
//
//Returns: true
{
	if (this->eachUseLabelIndex != NO_LABEL)
	{
		//Goto this label and process commands.
		this->wCurrentCommandIndex = this->eachUseLabelIndex+1; //start past label
		Process(CMD_WAIT, CueEvents);
	}

	return true;
}

//*****************************************************************************
void CCharacter::ProcessAfterVictory(CCueEvents& CueEvents)
//Go to the specified label and execute a script turn.
{
	if (this->eachVictoryLabelIndex != NO_LABEL)
	{
		//Goto this label and process commands.
		this->wCurrentCommandIndex = this->eachVictoryLabelIndex + 1; //start past label
		Process(CMD_WAIT, CueEvents);
	}
}

//*****************************************************************************
void CCharacter::FailedIfCondition()
//An if condition failed.  Move command execution pointer past the if block. 
{
	ASSERT(this->bIfBlock);

	this->bIfBlock = false;
	this->bIfNot = false;
	this->bParseIfElseAsCondition = false;

	//Scan until the end of the If block is encountered.
	//This could be indicated by either an IfElse or IfEnd command.
	UINT wNestingDepth = 0;
	const bool wSkipToIfEnd = this->wCurrentCommandIndex > 0 ? this->commands[this->wCurrentCommandIndex - 1].isElseIfCommand() : false;
	bool bScanning = true;
	do
	{
		if (this->wCurrentCommandIndex >= this->commands.size())
			return; //block continued to the end of the script

		CCharacterCommand& command = this->commands[this->wCurrentCommandIndex];
		switch (command.command)
		{
			case CCharacterCommand::CC_If:
			case CCharacterCommand::CC_IfNot:
				++wNestingDepth;  //entering a nested If block
			break;
			case CCharacterCommand::CC_IfElse:
				if (!wSkipToIfEnd && wNestingDepth == 0)
					bScanning = false;  //found the If command's matching Else block
			break;
			case CCharacterCommand::CC_IfElseIf:
			case CCharacterCommand::CC_IfElseIfNot:
				if (!wSkipToIfEnd && wNestingDepth == 0) {
					bScanning = false;
					this->bIfBlock = true;
					this->wJumpLabel = this->wCurrentCommandIndex + 2;
				}
				break;
			case CCharacterCommand::CC_IfEnd:
				if (wNestingDepth-- == 0)	//exiting an If block
					bScanning = false;  //found the end of the If block (no Else was found in between)
			break;
			default: break;
		}
		++this->wCurrentCommandIndex;
	} while (bScanning);
}

//*****************************************************************************
UINT CCharacter::GetResolvedIdentity() const
//Returns: what identity the NPC should take.
//  Call this method instead of GetIdentity to fully resolve what an NPC should look like.
{
	UINT wIdentity = GetIdentity();
	return wIdentity;
}

//*****************************************************************************
//Returns: custom tooltips for the NPC, divided into a vector
vector<WSTRING> CCharacter::GetCustomDescriptions() const
{
	return WCSExplode(this->customDescription, *wszSemicolon);
}

//*****************************************************************************
//Returns: custom weaknesses for the NPC, divided into a set
set<WSTRING> CCharacter::GetCustomWeaknesses() const
{
	return WCSExplodeSet(this->customWeakness, *wszSemicolon);
}

UINT CCharacter::GetSpawnType(UINT defaultMonsterID) const
{
	if (this->wSpawnType >= 0) {
		return this->wSpawnType;
	}

	return CMonster::GetSpawnType(defaultMonsterID);
}

//*****************************************************************************
float CCharacter::GetStatModifier(ScriptVars::StatModifiers statType) const
//Returns: the NPC's local modifier value for the given type
{
	// When calculating, treat values that can be negative as signed int
	switch (statType) {
		case ScriptVars::StatModifiers::MonsterHP:
			return this->monsterHPmult / 100.0f;
		case ScriptVars::StatModifiers::MonsterATK:
			return this->monsterATKmult / 100.0f;
		case ScriptVars::StatModifiers::MonsterDEF:
			return this->monsterDEFmult / 100.0f;
		case ScriptVars::StatModifiers::MonsterGR:
			return int(this->monsterGRmult) / 100.0f;
		case ScriptVars::StatModifiers::MonsterXP:
			return int(this->monsterXPmult) / 100.0f;
		case ScriptVars::StatModifiers::ItemAll:
			return int(this->itemMult) / 100.0f;
		case ScriptVars::StatModifiers::ItemHP:
			return int(this->itemHPmult) / 100.0f;
		case ScriptVars::StatModifiers::ItemATK:
			return int(this->itemATKmult) / 100.0f;
		case ScriptVars::StatModifiers::ItemDEF:
			return int(this->itemDEFmult) / 100.0f;
		case ScriptVars::StatModifiers::ItemGR:
			return int(this->itemGRmult) / 100.0f;
		case ScriptVars::StatModifiers::ItemShovels:
			return int(this->itemShovelMult) / 100.0f;
		default:
			return 1.0f;
	}

	return 1.0f;
}

//*****************************************************************************
bool CCharacter::IsDamageableAt(const UINT /*wX*/, const UINT /*wY*/) const
//Returns: whether player may attack this character
{
	return IsCombatable();
}

//*****************************************************************************
bool CCharacter::IsFriendly() const
//Returns: whether character is friendly to the player
{
//	const UINT identity = GetResolvedIdentity();
	return //identity == M_HALPH || identity == M_STALWART ||
			this->bSafeToPlayer;
}

//*****************************************************************************
bool CCharacter::OnAnswer(
//Overridable method for responding to an answer given by player to a question
//asked by the monster.
//
//Params:
	int nCommand,        //(in)   CMD_YES or CMD_NO, or line # of selected AnswerOption.
	CCueEvents &/*CueEvents*/)  //(out)  Add cue events if appropriate.
//
//Returns:
//True if any cue events were added, false if not.
{
	if (this->bYesNoQuestion)
	{
		//Primitive yes/no answer given.
		if (this->bIfBlock)
		{
			if (nCommand != CMD_YES && !this->bIfNot) {
				FailedIfCondition(); //skip if block
				// If we are entering else if, make sure we set proper variables for it to be handled correctly
				if (this->wCurrentCommandIndex > 0 ? this->commands[this->wCurrentCommandIndex - 1].isElseIfCommand() : false)
				{
					--this->wCurrentCommandIndex;
					this->bIfBlock = false;
					this->bIfNot = false;
					this->wJumpLabel = 0;
					this->bParseIfElseAsCondition = true;
				}
			}
			else
			{
				//Enter if block.
				if (this->wJumpLabel)
				{
					const int wNextIndex = this->bIfBlock ? this->wJumpLabel :
							GetIndexOfCommandWithLabel(this->wJumpLabel);
					if (wNextIndex != NO_LABEL)
						this->wCurrentCommandIndex = wNextIndex;
					this->wJumpLabel = 0;
					this->bIfNot = false;
				}
			}
		}
		//else the question was not asked as a conditional
	} else {
		//Answer selected from a set.
		ASSERT(!this->bIfBlock);
		ASSERT(nCommand >= 0);
		ASSERT((UINT)nCommand < this->commands.size());
		const int wNextIndex = GetIndexOfCommandWithLabel(nCommand);
		if (wNextIndex != NO_LABEL)
			this->wCurrentCommandIndex = wNextIndex;

		this->answerOptions.clear(); //reset answer set for next question
	}

	return false;
}

//*****************************************************************************
#define STARTVPTAG(vpType,pType) "<"; str += ViewpropTypeStr(vpType); str += " "; str += PropTypeStr(pType); str += "='"
#define PROPTAG(pType) "' "; str += PropTypeStr(pType); str += "='"
#define ENDVPTAG(vpType) "</"; str += ViewpropTypeStr(vpType); str += ">" NEWLINE
#define CLOSESTARTTAG "'>" NEWLINE
#define INT32TOSTR(val) writeInt32(dummy, sizeof(dummy), (val))

//*****************************************************************************
void CCharacter::ExportText(CDbRefs &dbRefs, CStretchyBuffer& str)
//No texts to export here, but owned speech texts are exported.
{
	bool bContainsSpeechText = false;
	
	//Export speech texts.
	char dummy[32];
	const UINT wNumCommands = this->commands.size();
	for (UINT wIndex=0; wIndex<wNumCommands; ++wIndex)
	{
		CCharacterCommand& command = this->commands[wIndex];
		if (command.pSpeech)
		{
			if (!bContainsSpeechText)
			{
				//Output character ID first time relevant data are encountered.
				bContainsSpeechText = true;

				str += STARTVPTAG(VP_Monsters, P_X);
				str += INT32TOSTR(this->wX);
				str += PROPTAG(P_Y);
				str += INT32TOSTR(this->wY);
				str += CLOSESTARTTAG;
			}

			const UINT dwSpeechID = command.pSpeech->dwSpeechID;
			g_pTheDB->Speech.ExportText(dwSpeechID, dbRefs, str);
		}
	}

	if (bContainsSpeechText)
	{
		str += ENDVPTAG(VP_Monsters);
	}
}
#undef STARTVPTAG
#undef PROPTAG
#undef ENDVPTAG
#undef CLOSESTARTTAG
#undef INT32TOSTR

//*****************************************************************************
string CCharacter::ExportXMLSpeech(
//Returns: string containing XML text describing character with this ID
//
//Params:
	CDbRefs &dbRefs,       //(in/out)
	const COMMAND_VECTOR& commands, //(in)
	const bool bRef) //Only export GUID references [default=false]
{
	string str;

	const UINT wNumCommands = commands.size();
	for (UINT wIndex=0; wIndex<wNumCommands; ++wIndex)
	{
		const CCharacterCommand& command = commands[wIndex];

		//Export character-owned speech records.
		if (command.pSpeech && command.pSpeech->dwSpeechID)
			g_pTheDB->Speech.ExportXML(command.pSpeech->dwSpeechID, dbRefs, str, bRef);

		//Export character-owned sound effects.
		if (bCommandHasData(command.command) && command.w && g_pTheDB->Data.Exists(command.w))
			g_pTheDB->Data.ExportXML(command.w, dbRefs, str, bRef);
	}

	return str;
}

//*****************************************************************************
WSTRING CCharacter::GetName() const
{
	WSTRING wstr;

	bool bCharacterName = false;
	if (HasCustomName()) {
		bCharacterName = true;
		wstr += GetCustomName();
	} else if (this->wLogicalIdentity >= CUSTOM_CHARACTER_FIRST) {
		//Show custom character name.
		ASSERT(this->pCurrentGame->pHold);
		HoldCharacter* pCustomChar = this->pCurrentGame->pHold->GetCharacter(this->wLogicalIdentity);
		if (pCustomChar) {
			bCharacterName = true;
			wstr += pCustomChar->charNameText;
		} else {
			//custom character type was deleted, and this NPC's type left dangling
			wstr += wszQuestionMark;
		}
	} else if (this->wIdentity >= CHARACTER_FIRST) {
		bCharacterName = true;
		UINT eMID = MID_UNKNOWN;
		switch (this->wIdentity)
		{
			case M_NEGOTIATOR: eMID = MID_Negotiator; break;
			case M_CITIZEN1: eMID = MID_Citizen1; break;
			case M_CITIZEN2: eMID = MID_Citizen2; break;
			case M_INSTRUCTOR: eMID = MID_Instructor; break;
			case M_MUDCOORDINATOR: eMID = MID_MudCoordinator; break;
			case M_TARTECHNICIAN: eMID = MID_TarTechnician; break;
			case M_BEETHRO: eMID = MID_Beethro; break;
			case M_CITIZEN3: eMID = MID_Citizen3; break;
			case M_CITIZEN4: eMID = MID_Citizen4; break;
			case M_STALWART: eMID = MID_Stalwart; break;
			case M_ARCHIVIST: eMID = MID_Archivist; break;
			case M_ARCHITECT: eMID = MID_Architect; break;
			case M_PATRON: eMID = MID_Patron; break;
			case M_ROACHIE: eMID = MID_Roachie; break;
			default: ASSERT(!"Unrecognized character"); break;
		}
		wstr += eMID == MID_UNKNOWN ? wszQuestionMark : g_pTheDB->GetMessageText(eMID);
	}

	if (!bCharacterName) {
		if (IsValidMonsterType(this->wLogicalIdentity))
			wstr += g_pTheDB->GetMessageText(TILE_MID[this->wLogicalIdentity + M_OFFSET]);
	}

	return wstr;
}

//*****************************************************************************
UINT CCharacter::GetNextSpeechID()
//Returns: speechID of next speech record referenced in character script,
//or 0 if there are no more
{
	while (this->wLastSpeechLineNumber < this->commands.size())
	{
		CCharacterCommand& command = this->commands[this->wLastSpeechLineNumber++];
		if (command.pSpeech)
			return command.pSpeech->dwSpeechID;
	}

	return 0; //no more
}

//*****************************************************************************
MESSAGE_ID CCharacter::ImportSpeech(
//Updates speech and data IDs in script commands.
//
//Params:
	CImportInfo &info)   //(in/out) Import data
{
	// Set member vars to use in repopulating ExtraVars from scratch below
	setBaseMembers(this->ExtraVars);

	// Import color settings
	this->color = this->ExtraVars.GetVar(ColorStr, this->color);
	this->hue = this->ExtraVars.GetVar(HueStr, this->hue);
	this->saturation = this->ExtraVars.GetVar(SaturationStr, this->saturation);

	this->dwScriptID = this->ExtraVars.GetVar(scriptIDstr, UINT(0));

	UINT dwSpeechID, dwDataID, eCommand;
	const UINT wNumCommands = this->ExtraVars.GetVar(numCommandsStr, UINT(0));
	PrimaryKeyMap::iterator localID;

	BYTE *commandBuffer = (BYTE*)this->ExtraVars.GetVar(commandStr, (const void*)(NULL));
	if (commandBuffer)
	{
		this->commands.reserve(wNumCommands);

		this->wCurrentCommandIndex = this->ExtraVars.GetVar(startLineStr, UINT(0));
		ASSERT(this->wCurrentCommandIndex <= wNumCommands);

		//Current script data format.
		const UINT bufferSize = this->ExtraVars.GetVarValueSize(commandStr);

		UINT index = 0;
		while (index < bufferSize)
		{
			CCharacterCommand command;

			eCommand = readBpUINT(commandBuffer, index);
			command.command = CCharacterCommand::CharCommand(eCommand);
			command.x = readBpUINT(commandBuffer, index);
			command.y = readBpUINT(commandBuffer, index);
			dwDataID = readBpUINT(commandBuffer, index); // set this later
			command.h = readBpUINT(commandBuffer, index);
			command.flags = readBpUINT(commandBuffer, index);
			dwSpeechID = readBpUINT(commandBuffer, index); // set this later

			const UINT labelSize = readBpUINT(commandBuffer, index);
			if (labelSize)
			{
				const UINT wchars = labelSize/sizeof(WCHAR);
#if (GAME_BYTEORDER == GAME_BYTEORDER_BIG)
				WCHAR *pwzBuf = new WCHAR[wchars+1];
				memcpy((void*)pwzBuf, (const void*)(commandBuffer + index), labelSize);
				LittleToBig(pwzBuf, wchars);
				command.label.assign(pwzBuf, wchars);
				delete[] pwzBuf;
#else
				command.label.assign((const WCHAR*)(commandBuffer + index), wchars);
#endif
				index += labelSize;
			}

			if (bCommandHasData(eCommand))
			{
				if (dwDataID)
				{
					//If data is not present, simply reset this field.
					localID = info.DataIDMap.find(dwDataID);
					dwDataID = localID != info.DataIDMap.end() ? localID->second : 0;
				}
			}
			command.w = dwDataID;

			if (dwSpeechID)
			{
				localID = info.SpeechIDMap.find(dwSpeechID);
				if (localID == info.SpeechIDMap.end())
				{
					//looks like a dangling pointer, but don't fail import because of it
					dwSpeechID = 0;
				} else {
					dwSpeechID = localID->second;
					command.pSpeech = g_pTheDB->Speech.GetByID(dwSpeechID);
					ASSERT(command.pSpeech);
				}
			}

			this->commands.push_back(command);
		}
		ASSERT(index == bufferSize);
		ASSERT(this->commands.size() == wNumCommands);
	}

	//Reset ExtraVars to repopulate from scratch with re-mapped script commands
	SetExtraVarsFromMembersWithoutScript(this->ExtraVars);

	//Repopulate color values
	if (this->color)
		this->ExtraVars.SetVar(ColorStr, this->color);
	if (this->hue)
		this->ExtraVars.SetVar(HueStr, this->hue);
	if (this->saturation)
		this->ExtraVars.SetVar(SaturationStr, this->saturation);

	//Save command sequence (script) into packed vars member.
	SaveCommands(this->ExtraVars, this->commands);

	return MID_ImportSuccessful;
}

//******************************************************************************************
bool CCharacter::DoesSquareContainObstacle(
//Override for characters.  Parts copied from CMimic::DoesSquareContainObstacle.
//
//Params:
	const UINT wCol, const UINT wRow) //(in) Coords of square to evaluate.
const
{
	//Can't move onto player if "safe" flag is set.
	if (this->bSafeToPlayer && this->pCurrentGame->IsPlayerAt(wCol, wRow))
		return true;
	
	CDbRoom& room = *(this->pCurrentGame->pRoom);
	if (!room.IsValidColRow(wCol,wRow))
		return true;

	//Routine is not written to check the square on which this monster is 
	//standing.
	ASSERT(wCol != this->wX || wRow != this->wY);

	UINT wLookTileNo;

	//Check o-layer for obstacle.
	wLookTileNo = room.GetOSquare(wCol, wRow);
	if (IsTileObstacle(wLookTileNo))
	{
		//There is something at the destination that is normally an obstacle,
		//but some of them are handled specially.  Check for special handling first.
		switch (wLookTileNo)
		{
			//If standing on a platform, check whether it can move.
			case T_PIT: case T_PIT_IMAGE:
				if (room.GetOSquare(this->wX, this->wY) == T_PLATFORM_P && this->bPushObjects)
				{
					const int nFirstO = nGetO((int)wCol - (int)this->wX, (int)wRow - (int)this->wY);
					if (room.CanMovePlatform(this->wX, this->wY, nFirstO))
						break;
				}
			return true;
			case T_WATER:
				if (room.GetOSquare(this->wX, this->wY) == T_PLATFORM_W && this->bPushObjects)
				{
					const int nFirstO = nGetO((int)wCol - (int)this->wX, (int)wRow - (int)this->wY);
					if (room.CanMovePlatform(this->wX, this->wY, nFirstO))
						break;
				}
			return true;
			default:	return true;
		}
	}

	//Check t-layer for obstacle.
	wLookTileNo = room.GetTSquare(wCol, wRow);
	if (IsTileObstacle(wLookTileNo))
	{
		//There is something at the destination that is normally an obstacle,
		//but some of them are handled specially.  Check for special handling first.
		switch (wLookTileNo)
		{
			case T_MIRROR:
			case T_CRATE:
			case T_POWDER_KEG:
				if (this->bPushObjects)
				{
					const int dx = (int)wCol - (int)this->wX;
					const int dy = (int)wRow - (int)this->wY;
					if (room.CanPushTo(wCol, wRow, wCol + dx, wRow + dy))
						break; //not an obstacle
				}
			//NO BREAK
			default: return true;
		}
	}

	if (IsTileObstacle(room.GetFSquare(wCol, wRow)))
		return true;

	//Check for monster at square.
	CMonster *pMonster = room.GetMonsterAtSquare(wCol, wRow);
	if (pMonster)
		return true;

	if (!this->bMoveIntoSwords)
	{
		//Check for player's sword at square.
		if (this->pCurrentGame->IsPlayerSwordAt(wCol, wRow))
			return true;

		//Check for monster sword at square.
		if (room.IsMonsterSwordAt(wCol, wRow, this))
			return true;
	}

	//No obstacle.
	return false;
}

//*****************************************************************************
UINT CCharacter::getATK() const
//Return: monster's ATK
//
//NOTE: we allow returning a negative value for equipment modifiers
{
	if (this->equipType == ScriptFlag::NotEquipment)
		return CPlayerDouble::getATK(); //the usual calculation

	//Equipment: monster ATK/DEF multipliers do not affect equipment stats
	return this->ATK;
}

//*****************************************************************************
UINT CCharacter::getDEF() const
//Return: monster's DEF
//
//NOTE: we allow returning a negative value for equipment modifiers
{
	if (this->equipType == ScriptFlag::NotEquipment)
		return CPlayerDouble::getDEF(); //the usual calculation

	//Equipment: monster ATK/DEF multipliers do not affect equipment stats
	return this->DEF;
}

//*****************************************************************************
UINT CCharacter::getSword() const
//Return: monster's custom weapon type
{
	if (this->sword)
		return this->sword;

	return CPlayerDouble::getSword();
}

//*****************************************************************************
void CCharacter::getCommandParams(
//Outputs: the parameter values for this command
	const CCharacterCommand& command,
	UINT& x, UINT& y, UINT& w, UINT& h, UINT& f)
const
{
	x = (this->paramX == NO_OVERRIDE ? command.x : this->paramX);
	y = (this->paramY == NO_OVERRIDE ? command.y : this->paramY);
	w = (this->paramW == NO_OVERRIDE ? command.w : this->paramW);
	h = (this->paramH == NO_OVERRIDE ? command.h : this->paramH);
	f = (this->paramF == NO_OVERRIDE ? command.flags : this->paramF);
}

//*****************************************************************************
void CCharacter::getCommandRect(
//Outputs: the parameter values for this command rect
	const CCharacterCommand& command,
	UINT& x, UINT& y, UINT& w, UINT& h)
const
{
	x = (this->paramX == NO_OVERRIDE ? command.x : this->paramX);
	y = (this->paramY == NO_OVERRIDE ? command.y : this->paramY);
	w = (this->paramW == NO_OVERRIDE ? command.w : this->paramW);
	h = (this->paramH == NO_OVERRIDE ? command.h : this->paramH);
}

//*****************************************************************************
void CCharacter::getCommandX(
//Outputs: the X value for this command
	const CCharacterCommand& command, UINT& x)
const
{
	x = (this->paramX == NO_OVERRIDE ? command.x : this->paramX);
}

//*****************************************************************************
void CCharacter::getCommandXY(
//Outputs: the XY values for this command
	const CCharacterCommand& command, UINT& x, UINT& y)
const
{
	x = (this->paramX == NO_OVERRIDE ? command.x : this->paramX);
	y = (this->paramY == NO_OVERRIDE ? command.y : this->paramY);
}

//*****************************************************************************
bool CCharacter::IsCombatable() const
//Returns: whether the player may fight this monster
{
	if (!IsVisible())
		return false; //can't fight NPC if it has left the room (during combat, say)

	if (IsSafeToPlayer())
		return false; //can't fight safe (friendly) NPCs

	//If this NPC has HP, then the player may fight it.
	//It is not necessary to have non-zero ATK, DEF, or GOLD in this case.
	//
	//Any "defeated" NPC should have 0 HP.
	//To make a defeated NPC combatable again, its HP stat must be set again.
	ASSERT(!this->bDefeated || !getHP());
	return getHP() > 0;
}

//*****************************************************************************
bool CCharacter::IsMinimapTreasure() const
//Returns: whether this character should allow the room to be marked as having
//a collectable item. It only counts if the character can be seen by the player
{
	return bMinimapTreasure && !bScriptDone && (bVisible || bGhostImage);
}

//*****************************************************************************
bool CCharacter::IsOnMistTile() const
{
	// If immune to mist, always act as if not on mist
	if (bMistImmune)
		return false;

	return CMonster::IsOnMistTile();
}

//*****************************************************************************
bool CCharacter::IsTileObstacle(
//Override for NPCs.
//
//Params:
	const UINT wTileNo) //(in)   Tile to evaluate.  Note each tile# will always be
						//    found on the same layer of squares.
//
//Returns:
//True if tile is an obstacle, false if not.
const
{
	//All the things characters can step on
	bool bIsObstacle = !(wTileNo == T_EMPTY ||
		bIsFloor(wTileNo) ||
		bIsOpenDoor(wTileNo) ||
		bIsAnyArrow(wTileNo) ||
		bIsPlatform(wTileNo) ||
		wTileNo == T_NODIAGONAL ||
		wTileNo == T_SCROLL ||
		wTileNo == T_FUSE ||
		wTileNo == T_TOKEN ||
		wTileNo == T_KEY ||
		wTileNo == T_MIST ||
		bIsPowerUp(wTileNo) ||
		bIsMap(wTileNo) ||
		bIsShovel(wTileNo) ||
		bIsEquipment(wTileNo) ||
		bIsStairs(wTileNo) ||
		bIsTunnel(wTileNo)
	);

	switch (eMovement)
	{
		//These types can move through wall.
		//NOTE: For greater scripting flexibility, these types will also be allowed
		//to perform normal movement.
		case MovementType::WALL:
		{
			return bIsObstacle &&
				!(bIsWall(wTileNo) || bIsCrumblyWall(wTileNo) || bIsDoor(wTileNo));
			//i.e. tile is considered an obstacle only when it blocks both movement types
		}

		//Flying types may also move over pits.
		case MovementType::AIR:
			return bIsObstacle &&
					!bIsWater(wTileNo) && !bIsPit(wTileNo);

		case MovementType::WATER:
			return bIsObstacle && !bIsWater(wTileNo);

		default:	return CMonster::IsTileObstacle(wTileNo);
	}
}

//*****************************************************************************
const CCharacterCommand* CCharacter::GetCommandWithLabel(const UINT label) const
//Returns: pointer to command with specified label, or NULL if none
{
	ASSERT(label);
	for (UINT wIndex=this->commands.size(); wIndex--; )
	{
		const CCharacterCommand& command = this->commands[wIndex];
		if (command.command == CCharacterCommand::CC_Label &&
				label == command.x)
			return &command;
	}
	return NULL;
}

//*****************************************************************************
void CCharacter::LoadCommands(const CDbPackedVars& ExtraVars, COMMAND_VECTOR& commands)
{
	commands.clear();
	const UINT wNumCommands = ExtraVars.GetVar(numCommandsStr, UINT(0));
	if (!wNumCommands)
		return;

	commands.reserve(wNumCommands);

	BYTE *commandBuffer = (BYTE*)ExtraVars.GetVar(commandStr, (const void*)(NULL));
	if (commandBuffer)
	{
		const UINT bufferSize = ExtraVars.GetVarValueSize(commandStr);
		DeserializeCommands(commandBuffer, bufferSize, commands);
		ASSERT(commands.size() == wNumCommands);
	} else {
		//Pre-3.1 script data encapsulation format:
		ASSERT(!"Should be obsolete and not encountered anywhere");
	}
}

//*****************************************************************************
void CCharacter::LoadCommands(const CDbPackedVars& ExtraVars, COMMANDPTR_VECTOR& commands)
//Overloaded method with vector of pointers to commands.
{
	//Delete commands pointed to.
	COMMANDPTR_VECTOR::iterator command;
	for (command = commands.begin(); command != commands.end(); ++command)
		delete *command;
	commands.clear();

	const UINT wNumCommands = ExtraVars.GetVar(numCommandsStr, UINT(0));
	if (!wNumCommands)
		return;

	commands.reserve(wNumCommands);

	BYTE *commandBuffer = (BYTE*)ExtraVars.GetVar(commandStr, (const void*)(NULL));
	if (commandBuffer)
	{
		const UINT bufferSize = ExtraVars.GetVarValueSize(commandStr);
		DeserializeCommands(commandBuffer, bufferSize, commands);
		ASSERT(commands.size() == wNumCommands);
	} else {
		//Pre-3.1 script data encapsulation format:
		ASSERT(!"Should be obsolete and not encountered anywhere");
	}
}

//*****************************************************************************
void CCharacter::ResolveLogicalIdentity(CDbHold *pHold)
//Determines semantic identity from logical identity ID.
{
	if (this->wLogicalIdentity >= CHARACTER_TYPES)
	{
		if (this->wLogicalIdentity >= CUSTOM_CHARACTER_FIRST && this->wLogicalIdentity != M_NONE && pHold)
		{
			//Keep reference to custom info.
			this->pCustomChar = pHold->GetCharacter(this->wLogicalIdentity);

			//Show character with designated identity.
			if (this->pCustomChar)
			{
				this->wIdentity = this->pCustomChar->wType;

				if (this->commands.empty()) {
					this->wProcessSequence = this->pCustomChar->ExtraVars.GetVar(ParamProcessSequenceStr, this->wProcessSequence);
					this->color = this->pCustomChar->ExtraVars.GetVar(ColorStr, this->color);
					this->hue = this->pCustomChar->ExtraVars.GetVar(HueStr, this->hue);
					this->saturation = this->pCustomChar->ExtraVars.GetVar(SaturationStr, this->saturation);
					this->customSpeechColor = this->pCustomChar->ExtraVars.GetVar(ParamSpeechColorStr, this->customSpeechColor);
					this->bGhostImage = this->pCustomChar->ExtraVars.GetVar(GhostImageStr, this->bGhostImage);
					this->bMinimapTreasure = this->pCustomChar->ExtraVars.GetVar(MinimapTreasureStr, this->bMinimapTreasure);
				}
			}
			else
				//When character has a dangling reference to a custom character definition
				//then default the character's appearance to a citizen.
				//(This could happen if the character was copied to a different hold.)
				this->wIdentity = M_CITIZEN1;
		}

		//Override visibility for non-graphic IDs.
		if (this->wIdentity >= CHARACTER_TYPES && IsVisible())
		{
			if (this->pCurrentGame)
				Disappear();
			else
				this->bVisible = false;
		}
	}
}

//*****************************************************************************
void CCharacter::RestartScript()
//Restart the executing script from the first command.
//Reset the vars that involve currently executing script commands.
{
	//These vars are all reset to their values on object construction.
	this->wCurrentCommandIndex = 0;

	this->wTurnDelay = 0;
	this->wXRel = this->wYRel = 0;
	this->bMovingRelative = false;
	this->wExitingRoomO = NO_ORIENTATION;

	this->eachAttackLabelIndex = this->eachDefendLabelIndex = this->eachUseLabelIndex = NO_LABEL;
	this->eachVictoryLabelIndex = NO_LABEL;

	this->bVulnerable = true;
	this->bMissionCritical = false;
	this->bSafeToPlayer = false;
	this->bSwordSafeToPlayer = false;
	this->bDefeated = false;
	this->bShowStatChanges = true;
	this->bGhostImage = false;
	this->bInvisibleInspectable = false;
	this->bRestartScriptOnRoomEntrance = false;
//	this->bGlobal = false; //this flag doesn't get reset -- once a script's in the global list, it stays there
	this->bExecuteScriptOnCombat = true;

	this->bAttackAdjacent =
	this->bAttackInFront =
	this->bAttackInFrontWhenBackIsTurned =
	this->bFaceTarget =
	this->bHasRayGun =
	this->bHasRayBlocking =
	this->bSurprisedFromBehind = false;
	this->movementIQ = SmartDiagonalOnly;

	this->HP = 0;
	this->ATK = 0;
	this->DEF = 0;
	this->GOLD = 0;
	this->XP = 0;
	this->sword = NPC_DEFAULT_SWORD;

	//These values are reloaded as they were on setup.
	this->wLogicalIdentity = this->ExtraVars.GetVar(idStr, this->wLogicalIdentity);
	this->bVisible = this->ExtraVars.GetVar(visibleStr, this->bVisible);
	this->color = this->ExtraVars.GetVar(ColorStr, this->color);
	this->hue = this->ExtraVars.GetVar(HueStr, this->hue);
	this->saturation = this->ExtraVars.GetVar(SaturationStr, this->saturation);
}

//*****************************************************************************
void CCharacter::SetCurrentGame(
//Sets current game pointer for monster.
//This is necessary for many methods of the monster class to work.
//
//Params:
	const CCurrentGame *pSetCurrentGame) //(in)
{
	ASSERT(pSetCurrentGame);
	if (this->pCurrentGame != pSetCurrentGame)
	{
		ASSERT(!this->pCurrentGame);
		this->pCurrentGame = pSetCurrentGame;
	}

	//CCharacter should not have its base stats set by a call to CMonster::SetCurrentGame,
	//as these values all default to zero.

	//Check for a custom character.
	ResolveLogicalIdentity(this->pCurrentGame ? this->pCurrentGame->pHold : NULL);

	//Set the movement type
	if(!bMovementChanged)
		SetDefaultMovementType();

	//If this NPC is a custom character with no script,
	//then use the default script for this custom character type.
	if (this->pCustomChar && this->commands.empty())
	{
		if (this->wInitialIdentity == M_NONE) {
			LoadCommands(this->pCustomChar->ExtraVars, this->commands);
		}
		else
		{
			const HoldCharacter* initalCharacter = this->pCurrentGame->pHold->GetCharacter(this->wInitialIdentity);
			LoadCommands(initalCharacter->ExtraVars, commands);
		}

		this->bIsDefaultScript = true;
	}
}

//*****************************************************************************
void CCharacter::SetDefaultMovementType()
//Sets the character's eMovement to the appropriate type for its identity
{
	switch (GetResolvedIdentity())
	{
		//These types can move through wall.
		case M_SEEP:
			eMovement = MovementType::WALL;
		break;

		//Flying types may also move over pits.
		case M_WWING: case M_FEGUNDO: case M_FLUFFBABY:
			eMovement = MovementType::AIR;
		break;

		case M_WATERSKIPPER:
		case M_SKIPPERNEST:
			eMovement = MovementType::WATER;
		break;

		default:
			eMovement = MovementType::GROUND;
		break;
	}

	bMovementChanged = false;
}

//*****************************************************************************
void CCharacter::SaveCommands(CDbPackedVars& ExtraVars, const COMMAND_VECTOR& commands)
{
	//First, save speech records owned by script commands to DB.
	SaveSpeech(commands);

	const UINT wNumCommands = commands.size();
	ExtraVars.SetVar(numCommandsStr, wNumCommands);

	//Serialize commands into a single buffer.
	string buffer;
	SerializeCommands(buffer, commands);
	if (!buffer.empty()) {
		ExtraVars.SetVar(commandStr, (void*)(buffer.c_str()), buffer.size(), UVT_byte_buffer);
	} else {
		ExtraVars.Unset(commandStr);
	}
}

//*****************************************************************************
void CCharacter::SaveCommands(CDbPackedVars& ExtraVars, const COMMANDPTR_VECTOR& commands)
{
	//First, save speech records owned by script commands to DB.
	SaveSpeech(commands);

	const UINT wNumCommands = commands.size();
	ExtraVars.SetVar(numCommandsStr, wNumCommands);

	//Serialize commands into a single buffer.
	string buffer;
	SerializeCommands(buffer, commands);
	if (!buffer.empty()) {
		ExtraVars.SetVar(commandStr, (void*)(buffer.c_str()), buffer.size(), UVT_byte_buffer);
	} else {
		ExtraVars.Unset(commandStr);
	}
}

//********************* Current serialization ********************************/

//*****************************************************************************
UINT CCharacter::readBpUINT(const BYTE* buffer, UINT& index)
//Deserialize 1..5 bytes --> UINT
{
	return CDbSavedGame::readBpUINT(buffer, index);
}

//*****************************************************************************
void CCharacter::writeBpUINT(string& buffer, UINT n)
//Serialize UINT --> 1..5 bytes
{
	CDbSavedGame::writeBpUINT(buffer, n);
}

//*****************************************************************************
void CCharacter::DeserializeCommand(BYTE* buffer, UINT& index, CCharacterCommand& command)
//Extracts commands serialized in 'buffer' into a command.
{
	command.command = CCharacterCommand::CharCommand(readBpUINT(buffer, index));
	command.x = readBpUINT(buffer, index);
	command.y = readBpUINT(buffer, index);
	command.w = readBpUINT(buffer, index);
	command.h = readBpUINT(buffer, index);
	command.flags = readBpUINT(buffer, index);
	const UINT speechID = readBpUINT(buffer, index);
	if (speechID)
	{
		command.pSpeech = g_pTheDB->Speech.GetByID(speechID);
		//ASSERT(command.pSpeech); //commented out -- script ID recorded in saved game may still exist in the current version of the room, or it may not
	}

	const UINT labelSize = readBpUINT(buffer, index);
	if (labelSize)
	{
		const UINT wchars = labelSize/sizeof(WCHAR);
#if (GAME_BYTEORDER == GAME_BYTEORDER_BIG)
		WCHAR *pwzBuf = new WCHAR[wchars+1];
		memcpy((void*)pwzBuf, (const void*)(buffer + index), labelSize);
		LittleToBig(pwzBuf, wchars);
		command.label.assign(pwzBuf, wchars);
		delete[] pwzBuf;
#else
		command.label.assign((const WCHAR*)(buffer + index), wchars);
#endif
		index += labelSize;
	}

//		Upgrade2_0CommandTo3_0(command);
}

//*****************************************************************************
void CCharacter::DeserializeCommands(BYTE* buffer, const UINT bufferSize, COMMAND_VECTOR& commands)
//Extracts commands serialized in 'buffer' into 'commands'.
{
	UINT index=0;
	while (index < bufferSize)
	{
		CCharacterCommand command;
		DeserializeCommand(buffer, index, command);
		commands.push_back(command);
	}
	ASSERT(index == bufferSize);
}

//*****************************************************************************
void CCharacter::DeserializeCommands(BYTE* buffer, const UINT bufferSize, COMMANDPTR_VECTOR& commands)
//Overloaded method with a vector of pointers to commands.
{
	UINT index=0;
	while (index < bufferSize)
	{
		CCharacterCommand *pCommand = new CCharacterCommand();
		DeserializeCommand(buffer, index, *pCommand);
		commands.push_back(pCommand);
	}
	ASSERT(index == bufferSize);
}

//*****************************************************************************
void CCharacter::SerializeCommand(string& buffer, const CCharacterCommand& command)
//Outputs text containing the given command in serialized form.
{
	ASSERT(command.command < CCharacterCommand::CC_Count);

	writeBpUINT(buffer, command.command);
	writeBpUINT(buffer, command.x);
	writeBpUINT(buffer, command.y);
	writeBpUINT(buffer, command.w);
	writeBpUINT(buffer, command.h);
	writeBpUINT(buffer, command.flags);
	writeBpUINT(buffer, command.pSpeech ? command.pSpeech->dwSpeechID : 0);

	const UINT length = command.label.size() * sizeof(WCHAR);
	writeBpUINT(buffer, length);
#if (GAME_BYTEORDER == GAME_BYTEORDER_BIG)
	WCHAR *pBytes = new WCHAR[command.label.size()];
	memcpy(pBytes, command.label.c_str(), length);
	LittleToBig(pBytes, command.label.size());
	const string label(reinterpret_cast<const char*>(pBytes), length);
	buffer += label;
	delete[] pBytes;
#else
	const string label(reinterpret_cast<const char*>(command.label.c_str()), length);
	buffer += label;
#endif
}

//*****************************************************************************
void CCharacter::SerializeCommands(string& buffer, const COMMAND_VECTOR& commands)
//Returns: allocated byte array containing 'commands' in serialized form
{
	const UINT wNumCommands = commands.size();

	buffer.resize(0);
	buffer.reserve(wNumCommands * 10 * sizeof(UINT)); //heuristic

	//Pack each command in sequence.
	for (UINT wIndex=0; wIndex<wNumCommands; ++wIndex)
	{
		const CCharacterCommand& command = commands[wIndex];
		SerializeCommand(buffer, command);
	}
}

//*****************************************************************************
void CCharacter::SerializeCommands(string& buffer, const COMMANDPTR_VECTOR& commands)
//Overloaded method with a vector of pointers to commands.
{
	const UINT wNumCommands = commands.size();

	buffer.resize(0);
	buffer.reserve(wNumCommands * 10 * sizeof(UINT)); //heuristic

	//Pack each command in sequence.
	for (UINT wIndex=0; wIndex<wNumCommands; ++wIndex)
	{
		const CCharacterCommand *pCommand = commands[wIndex];
		SerializeCommand(buffer, *pCommand);
	}
}

//*****************************************************************************
void CCharacter::setBaseMembers(const CDbPackedVars& vars)
//Use default values if these packed vars do not exist.
//Otherwise, override them.
{
	this->wLogicalIdentity = vars.GetVar(idStr, this->wLogicalIdentity);

	this->wIdentity = this->wLogicalIdentity; //by default, these are the same

	this->wInitialIdentity = vars.GetVar(initialIdStr, this->wLogicalIdentity); // Note the default is wLogicalIdentity

	this->bScriptDone = vars.GetVar(scriptDoneStr, false);

	this->bVisible = vars.GetVar(visibleStr, this->bVisible);
	if (!this->bVisible)
		this->bSwordSheathed = true;

	this->equipType = (ScriptFlag::EquipmentType)vars.GetVar(equipTypeStr, (int)this->equipType);

	//Various properties.
	this->wTurnDelay = vars.GetVar(TurnDelayStr, this->wTurnDelay);
	this->wXRel = vars.GetVar(XRelStr, this->wXRel);
	this->wYRel = vars.GetVar(YRelStr, this->wYRel);
	this->bMovingRelative = vars.GetVar(MovingRelativeStr, this->bMovingRelative);
	this->wExitingRoomO = vars.GetVar(ExitRoomOStr, this->wExitingRoomO);

	this->eachAttackLabelIndex = vars.GetVar(EachAttackStr, this->eachAttackLabelIndex);
	this->eachDefendLabelIndex = vars.GetVar(EachDefendStr, this->eachDefendLabelIndex);
	this->eachUseLabelIndex = vars.GetVar(EachUseStr, this->eachUseLabelIndex);
	this->eachVictoryLabelIndex = vars.GetVar(EachVictoryStr, this->eachVictoryLabelIndex);

	//Imperatives.
	this->bVulnerable = vars.GetVar(VulnerableStr, this->bVulnerable);
	this->bMissionCritical = vars.GetVar(MissionCriticalStr, this->bMissionCritical);
	this->bSafeToPlayer = vars.GetVar(SafeToPlayerStr, this->bSafeToPlayer);
	this->bSwordSafeToPlayer = vars.GetVar(SwordSafeToPlayerStr, this->bSwordSafeToPlayer);
	this->bDefeated = vars.GetVar(DefeatedStr, this->bDefeated);
	this->bShowStatChanges = vars.GetVar(ShowStatChangesStr, this->bShowStatChanges);
	this->bGhostImage = vars.GetVar(GhostImageStr, this->bGhostImage);
	this->bInvisibleInspectable = vars.GetVar(InvisibleInspectableStr, this->bInvisibleInspectable);
	this->bRestartScriptOnRoomEntrance = vars.GetVar(RestartScriptOnEntranceStr, this->bRestartScriptOnRoomEntrance);
	this->bGlobal = vars.GetVar(GlobalStr, this->bGlobal);
	this->bExecuteScriptOnCombat = vars.GetVar(ExecuteScriptOnCombatStr, this->bExecuteScriptOnCombat);

	//Behaviors.
	this->bAttackAdjacent = vars.GetVar(AttackAdjacentStr, this->bAttackAdjacent);
	this->bAttackInFront = vars.GetVar(AttackInFrontStr, this->bAttackInFront);
	this->bAttackInFrontWhenBackIsTurned = vars.GetVar(AttackInFrontWhenBackIsTurnedStr, this->bAttackInFrontWhenBackIsTurned);
	this->bFaceAwayFromTarget = vars.GetVar(FaceAwayFromTargetStr, this->bFaceAwayFromTarget);
	this->bFaceTarget = vars.GetVar(FaceTargetStr, this->bFaceTarget);
	this->bHasRayGun = vars.GetVar(RayGunStr, this->bHasRayGun);
	this->bHasRayBlocking = vars.GetVar(RayBlockingStr, this->bHasRayBlocking);
	this->bSurprisedFromBehind = vars.GetVar(SurprisedFromBehindStr, this->bSurprisedFromBehind);
	this->bGoblinWeakness = vars.GetVar(GoblinWeaknessStr, this->bGoblinWeakness);
	this->bSerpentWeakness = vars.GetVar(SerpentWeaknessStr, this->bSerpentWeakness);
	this->bMetal = vars.GetVar(MetalStr, this->bMetal);
	this->bLuckyGR = vars.GetVar(LuckyGRStr, this->bLuckyGR);
	this->bLuckyXP = vars.GetVar(LuckyXPStr, this->bLuckyXP);
	this->bBriar = vars.GetVar(BriarStr, this->bBriar);
	this->bNoEnemyDEF = vars.GetVar(NoEnemyDefenseStr, this->bNoEnemyDEF);
	this->bAttackFirst = vars.GetVar(AttackFirstStr, this->bAttackFirst);
	this->bAttackLast = vars.GetVar(AttackLastStr, this->bAttackLast);
	this->movementIQ = (MovementIQ)vars.GetVar(MovementIQStr, this->movementIQ);
	this->bDropTrapdoors = vars.GetVar(DropTrapdoorsStr, this->bDropTrapdoors);
	this->bMoveIntoSwords = vars.GetVar(MoveIntoSwordsStr, this->bMoveIntoSwords);
	this->bPushObjects = vars.GetVar(PushObjectsStr, this->bPushObjects);
	this->bSpawnEggs = vars.GetVar(SpawnEggsStr, this->bSpawnEggs);
	this->bRemovesSword = vars.GetVar(RemovesSwordStr, this->bRemovesSword);
	this->bExplosiveSafe = vars.GetVar(ExplosiveKegSafeStr, this->bExplosiveSafe);
	this->bMinimapTreasure = vars.GetVar(MinimapTreasureStr, this->bMinimapTreasure);
	this->bCutTarAnywhere = vars.GetVar(CutTarAnywhereStr, this->bCutTarAnywhere);
	this->bWallMirrorSafe = vars.GetVar(WallMirrorSafeStr, this->bWallMirrorSafe);
	this->bHotTileImmune = vars.GetVar(HotTileImmuneStr, this->bHotTileImmune);
	this->bFiretrapImmune = vars.GetVar(FiretrapImmuneStr, this->bFiretrapImmune);
	this->bMistImmune = vars.GetVar(MistImmuneStr, this->bMistImmune);
	this->bWallDwelling = vars.GetVar(WallDwellingStr, this->bWallDwelling);

	if (vars.DoesVarExist(MovementTypeStr)) {
		this->eMovement = (MovementType)vars.GetVar(MovementTypeStr, this->eMovement);
		bMovementChanged = true;
	} else {
		SetDefaultMovementType();
	}

	//Stats.
	this->sword = vars.GetVar(SwordStr, this->sword);
	this->paramX = vars.GetVar(ParamXStr, this->paramX);
	this->paramY = vars.GetVar(ParamYStr, this->paramY);
	this->paramW = vars.GetVar(ParamWStr, this->paramW);
	this->paramH = vars.GetVar(ParamHStr, this->paramH);
	this->paramF = vars.GetVar(ParamFStr, this->paramF);
	this->wProcessSequence = vars.GetVar(ParamProcessSequenceStr, this->wProcessSequence);
	this->customSpeechColor = vars.GetVar(ParamSpeechColorStr, this->customSpeechColor);

	//Modifiers
	this->monsterHPmult = vars.GetVar(MonsterHPMultStr, this->monsterHPmult);
	this->monsterATKmult = vars.GetVar(MonsterATKMultStr, this->monsterATKmult);
	this->monsterDEFmult = vars.GetVar(MonsterDEFMultStr, this->monsterDEFmult);
	this->monsterGRmult = vars.GetVar(MonsterGRMultStr, this->monsterGRmult);
	this->monsterXPmult = vars.GetVar(MonsterXPMultStr, this->monsterXPmult);

	this->itemMult = vars.GetVar(ItemMultStr, this->itemMult);
	this->itemHPmult = vars.GetVar(ItemHPMultStr, this->itemHPmult);
	this->itemATKmult = vars.GetVar(ItemATKMultStr, this->itemATKmult);
	this->itemDEFmult = vars.GetVar(ItemDEFMultStr, this->itemDEFmult);
	this->itemGRmult = vars.GetVar(ItemGRMultStr, this->itemGRmult);
	this->itemShovelMult = vars.GetVar(ItemShovelMultStr, this->itemShovelMult);

	//Spawn type
	this->wSpawnType = vars.GetVar(SpawnTypeStr, this->wSpawnType);

	//Custom weakness
	this->customWeakness = vars.GetVar(WeaknessStr, this->customWeakness.c_str());

	//Custom tooltip
	this->customDescription = vars.GetVar(TooltipStr, this->customDescription.c_str());

	//Jump stack
	if (vars.DoesVarExist(jumpStackStr)) {
		BYTE* buffer = (BYTE*)vars.GetVar(jumpStackStr, (const void*)(NULL));
		ASSERT(buffer);

		UINT index = 0;
		UINT size = readBpUINT(buffer, index);
		while (size) {
			UINT line = readBpUINT(buffer, index);
			this->jumpStack.push_back(line);
			--size;
		}
	}
}

//*****************************************************************************
void CCharacter::SetExtraVarsFromMembersWithoutScript(CDbPackedVars& vars) //(out)
const
//Packs NPC state info.
{
	//Only save info currently in NPC object's data structures.
	vars.Clear();

	vars.SetVar(idStr, this->wLogicalIdentity);
	vars.SetVar(initialIdStr, this->wInitialIdentity);
	vars.SetVar(visibleStr, this->bVisible);
	vars.SetVar(equipTypeStr, (int)this->equipType);

	//Various properties.
	//Only set if not the default value to save space.
	if (this->wTurnDelay)
		vars.SetVar(TurnDelayStr, this->wTurnDelay);
	if (this->wXRel)
		vars.SetVar(XRelStr, this->wXRel);
	if (this->wYRel)
		vars.SetVar(YRelStr, this->wYRel);
	if (this->bMovingRelative)
		vars.SetVar(MovingRelativeStr, this->bMovingRelative);
	if (this->wExitingRoomO != NO_ORIENTATION)
		vars.SetVar(ExitRoomOStr, this->wExitingRoomO);

	if (this->eachAttackLabelIndex != NO_LABEL)
		vars.SetVar(EachAttackStr, this->eachAttackLabelIndex);
	if (this->eachDefendLabelIndex != NO_LABEL)
		vars.SetVar(EachDefendStr, this->eachDefendLabelIndex);
	if (this->eachUseLabelIndex != NO_LABEL)
		vars.SetVar(EachUseStr, this->eachUseLabelIndex);
	if (this->eachVictoryLabelIndex != NO_LABEL)
		vars.SetVar(EachVictoryStr, this->eachVictoryLabelIndex);

	//Imperatives.
	if (!this->bVulnerable)
		vars.SetVar(VulnerableStr, this->bVulnerable);
	if (this->bMissionCritical)
		vars.SetVar(MissionCriticalStr, this->bMissionCritical);
	if (this->bSafeToPlayer)
		vars.SetVar(SafeToPlayerStr, this->bSafeToPlayer);
	if (this->bSwordSafeToPlayer)
		vars.SetVar(SwordSafeToPlayerStr, this->bSwordSafeToPlayer);
	if (this->bDefeated)
		vars.SetVar(DefeatedStr, this->bDefeated);
	if (!this->bShowStatChanges)
		vars.SetVar(ShowStatChangesStr, this->bShowStatChanges);
	if (this->bGhostImage)
		vars.SetVar(GhostImageStr, this->bGhostImage);
	if (this->bInvisibleInspectable)
		vars.SetVar(InvisibleInspectableStr, this->bInvisibleInspectable);
	if (this->bRestartScriptOnRoomEntrance)
		vars.SetVar(RestartScriptOnEntranceStr, this->bRestartScriptOnRoomEntrance);
	if (this->bGlobal)
		vars.SetVar(GlobalStr, this->bGlobal);
	if (this->bExecuteScriptOnCombat)
		vars.SetVar(ExecuteScriptOnCombatStr, this->bExecuteScriptOnCombat);

	//Behaviors.
	if (this->bAttackAdjacent)
		vars.SetVar(AttackAdjacentStr, this->bAttackAdjacent);
	if (this->bAttackInFront)
		vars.SetVar(AttackInFrontStr, this->bAttackInFront);
	if (this->bAttackInFrontWhenBackIsTurned)
		vars.SetVar(AttackInFrontWhenBackIsTurnedStr, this->bAttackInFrontWhenBackIsTurned);
	if (this->bFaceAwayFromTarget)
		vars.SetVar(FaceAwayFromTargetStr, this->bFaceAwayFromTarget);
	if (this->bFaceTarget)
		vars.SetVar(FaceTargetStr, this->bFaceTarget);
	if (this->bHasRayGun)
		vars.SetVar(RayGunStr, this->bHasRayGun);
	if (this->bHasRayBlocking)
		vars.SetVar(RayBlockingStr, this->bHasRayBlocking);
	if (this->bSurprisedFromBehind)
		vars.SetVar(SurprisedFromBehindStr, this->bSurprisedFromBehind);
	if (this->bGoblinWeakness)
		vars.SetVar(GoblinWeaknessStr, this->bGoblinWeakness);
	if (this->bSerpentWeakness)
		vars.SetVar(SerpentWeaknessStr, this->bSerpentWeakness);
	if (this->bMetal)
		vars.SetVar(MetalStr, this->bMetal);
	if (this->bLuckyGR)
		vars.SetVar(LuckyGRStr, this->bLuckyGR);
	if (this->bLuckyXP)
		vars.SetVar(LuckyXPStr, this->bLuckyXP);
	if (this->bBriar)
		vars.SetVar(BriarStr, this->bBriar);
	if (this->bNoEnemyDEF)
		vars.SetVar(NoEnemyDefenseStr, this->bNoEnemyDEF);
	if (this->bAttackFirst)
		vars.SetVar(AttackFirstStr, this->bAttackFirst);
	if (this->bAttackLast)
		vars.SetVar(AttackLastStr, this->bAttackLast);
	if (this->movementIQ)
		vars.SetVar(MovementIQStr, this->movementIQ);
	if (this->bDropTrapdoors)
		vars.SetVar(DropTrapdoorsStr, this->bDropTrapdoors);
	if (this->bMoveIntoSwords)
		vars.SetVar(MoveIntoSwordsStr, this->bMoveIntoSwords);
	if (this->bPushObjects)
		vars.SetVar(PushObjectsStr, this->bPushObjects);
	if (this->bSpawnEggs)
		vars.SetVar(SpawnEggsStr, this->bSpawnEggs);
	if (this->bRemovesSword)
		vars.SetVar(RemovesSwordStr, this->bRemovesSword);
	if (this->bExplosiveSafe)
		vars.SetVar(ExplosiveKegSafeStr, this->bExplosiveSafe);
	if (this->bMinimapTreasure)
		vars.SetVar(MinimapTreasureStr, this->bMinimapTreasure);
	if (this->bCutTarAnywhere)
		vars.SetVar(CutTarAnywhereStr, this->bCutTarAnywhere);
	if (this->bWallMirrorSafe)
		vars.SetVar(WallMirrorSafeStr, this->bWallMirrorSafe);
	if (this->bHotTileImmune)
		vars.SetVar(HotTileImmuneStr, this->bHotTileImmune);
	if (this->bFiretrapImmune)
		vars.SetVar(FiretrapImmuneStr, this->bFiretrapImmune);
	if (this->bMistImmune)
		vars.SetVar(MistImmuneStr, this->bMistImmune);
	if (this->bWallDwelling)
		vars.SetVar(WallDwellingStr, this->bWallDwelling);
	if (this->bMovementChanged)
		vars.SetVar(MovementTypeStr, this->eMovement);

	//Stats.
	if (this->sword != NPC_DEFAULT_SWORD)
		vars.SetVar(SwordStr, this->sword);
	if (this->paramX != NO_OVERRIDE)
		vars.SetVar(ParamXStr, this->paramX);
	if (this->paramY != NO_OVERRIDE)
		vars.SetVar(ParamYStr, this->paramY);
	if (this->paramW != NO_OVERRIDE)
		vars.SetVar(ParamWStr, this->paramW);
	if (this->paramH != NO_OVERRIDE)
		vars.SetVar(ParamHStr, this->paramH);
	if (this->paramF != NO_OVERRIDE)
		vars.SetVar(ParamFStr, this->paramF);
	if (this->wProcessSequence != 9999)
		vars.SetVar(ParamProcessSequenceStr, this->wProcessSequence);
	if (this->customSpeechColor)
		vars.SetVar(ParamSpeechColorStr, this->customSpeechColor);

	// Modifiers
	if (this->monsterHPmult != 100)
		vars.SetVar(MonsterHPMultStr, this->monsterHPmult);
	if (this->monsterATKmult != 100)
		vars.SetVar(MonsterATKMultStr, this->monsterATKmult);
	if (this->monsterDEFmult != 100)
		vars.SetVar(MonsterDEFMultStr, this->monsterDEFmult);
	if (this->monsterGRmult != 100)
		vars.SetVar(MonsterGRMultStr, this->monsterGRmult);
	if (this->monsterXPmult != 100)
		vars.SetVar(MonsterXPMultStr, this->monsterXPmult);

	if (this->itemMult != 100)
		vars.SetVar(ItemMultStr, this->itemMult);
	if (this->itemHPmult != 100)
		vars.SetVar(ItemHPMultStr, this->itemHPmult);
	if (this->itemATKmult != 100)
		vars.SetVar(ItemATKMultStr, this->itemATKmult);
	if (this->itemDEFmult != 100)
		vars.SetVar(ItemDEFMultStr, this->itemDEFmult);
	if (this->itemGRmult != 100)
		vars.SetVar(ItemGRMultStr, this->itemGRmult);
	if (this->itemShovelMult != 100)
		vars.SetVar(ItemShovelMultStr, this->itemShovelMult);

	// Spawn type
	if (this->wSpawnType != -1)
		vars.SetVar(SpawnTypeStr, this->wSpawnType);

	//Custom weakness
	if (!this->customWeakness.empty())
		vars.SetVar(WeaknessStr, this->customWeakness.c_str());

	//Custom tooltip
	if (!this->customDescription.empty())
		vars.SetVar(TooltipStr, this->customDescription.c_str());

	vars.SetVar(scriptIDstr, this->dwScriptID);
	if (this->bScriptDone)
		vars.SetVar(scriptDoneStr, this->bScriptDone);

	vars.SetVar(startLineStr, this->wCurrentCommandIndex);

	//Jump stack
	if (!this->jumpStack.empty()) {
		string buffer;
		CDbSavedGame::writeBpUINT(buffer, this->jumpStack.size());
		for (vector<UINT>::const_iterator it = this->jumpStack.cbegin();
			it != this->jumpStack.cend(); ++it) {
			CDbSavedGame::writeBpUINT(buffer, *it);
		}

		vars.SetVar(jumpStackStr, buffer.c_str());
	}
}

//*****************************************************************************
void CCharacter::SetMembers(const CDbPackedVars& vars)
//Reads vars from ExtraVars to reconstruct the character's ID and command sequence.
{
	setBaseMembers(vars);

	LoadCommands(vars, this->commands);

	this->dwScriptID = vars.GetVar(scriptIDstr, UINT(0));

	this->wCurrentCommandIndex = vars.GetVar(startLineStr, UINT(0));
//	ASSERT(this->wCurrentCommandIndex <= this->commands.size()); //not valid when scripts are not loaded

	CMonster::SetMembers(vars);
}

//*****************************************************************************
void CCharacter::Delete()
//Deletes speech records (exclusively) owned by character from DB.
{
	SetMembers(this->ExtraVars);
	for (UINT wIndex=this->commands.size(); wIndex--; )
	{
		if (this->commands[wIndex].pSpeech)
			g_pTheDB->Speech.Delete(this->commands[wIndex].pSpeech->dwSpeechID);
	}
}

//*****************************************************************************
void CCharacter::PackExtraVars(
	const bool bSaveScript) //whether to save the NPC script in packed vars
{
	SetExtraVarsFromMembersWithoutScript(this->ExtraVars);
	if (bSaveScript) {
		SaveCommands(this->ExtraVars, this->commands);
	}
}

//*****************************************************************************
void CCharacter::Save(
//Places monster object member vars into database view.
//
//Params:
	const c4_RowRef &MonsterRowRef,     //(in/out) Open view to fill.
	const bool bSaveScript) //whether to save the NPC script in packed vars [default=true]
{
	PackExtraVars(bSaveScript);

	CMonster::Save(MonsterRowRef);
}

//*****************************************************************************
void CCharacter::SaveSpeech(const COMMAND_VECTOR& commands)
//Save speech objects owned by script commands to the DB.
{
	//Save out any new speech records to DB.
	for (UINT wIndex=0; wIndex<commands.size(); ++wIndex)
	{
		const CCharacterCommand& command = commands[wIndex];
		if (command.pSpeech)
			command.pSpeech->Update();
	}
}

//*****************************************************************************
void CCharacter::SaveSpeech(const COMMANDPTR_VECTOR& commands)
//Save speech objects owned by script commands to the DB.
{
	//Save out any new speech records to DB.
	for (UINT wIndex=0; wIndex<commands.size(); ++wIndex)
	{
		const CCharacterCommand *pCommand = commands[wIndex];
		ASSERT(pCommand);
		if (pCommand->pSpeech)
			pCommand->pSpeech->Update();
	}
}

//
// Private methods
//

//*****************************************************************************
void CCharacter::Disappear()
//Removes the NPC from the room, but not the monster list.
{
	ASSERT(this->bVisible);
	this->bVisible = false;
	this->bSwordSheathed = true;

	ASSERT(this->pCurrentGame);
	if (this->pCurrentGame->pRoom)
	{
		CDbRoom& room = *(this->pCurrentGame->pRoom);
		ASSERT(room.pMonsterSquares[room.ARRAYINDEX(this->wX,this->wY)] == this);
		room.pMonsterSquares[room.ARRAYINDEX(this->wX,this->wY)] = NULL;
		room.Plot(CCoordSet(this->wX, this->wY)); //map redraw if needed
	}
}

//*****************************************************************************
int CCharacter::GetIndexOfCommandWithLabel(const int label) const
//Returns: index of command with specified label, or NO_LABEL if none
{
	if (label > 0) {
		for (UINT wIndex = this->commands.size(); wIndex--; )
		{
			const CCharacterCommand& command = this->commands[wIndex];
			if (command.command == CCharacterCommand::CC_Label &&
				label == command.x)
				return wIndex;
		}
	} else if (label < 0) {
		const ScriptFlag::GotoSmartType eGotoType = (ScriptFlag::GotoSmartType) label;
		switch (eGotoType) {
			case ScriptFlag::GotoSmartType::PreviousIf:
				return GetIndexOfPreviousIf(true);
			case ScriptFlag::GotoSmartType::NextElseOrElseIfSkipCondition:
			{
				int wIndex = GetIndexOfNextElse(false);
				if (wIndex != NO_LABEL) {
					if (this->commands[wIndex].command == CCharacterCommand::CC_IfElseIf)
						return wIndex + 2;

					return wIndex + 1;
				}
			}
			break;
			default:
				return NO_LABEL;
		}
	}
	return NO_LABEL;
}

//*****************************************************************************
//Return: Index of the if or else if command at the beginning of the block or
// NO_LABEL if not in a block
int CCharacter::GetIndexOfPreviousIf(const bool bIgnoreElseIf) const
{
	UINT wCommandIndex = this->wCurrentCommandIndex;
	UINT wNestingDepth = 0;

	while (wCommandIndex > 0) {
		--wCommandIndex;

		CCharacterCommand command = this->commands[wCommandIndex];
		switch (command.command) {
		case CCharacterCommand::CC_If:
		case CCharacterCommand::CC_IfNot:
			if (wNestingDepth-- == 0)
				return wCommandIndex; // Found start of if block
			break;
		case CCharacterCommand::CC_IfElseIf:
		case CCharacterCommand::CC_IfElseIfNot:
			if (wNestingDepth == 0 && !bIgnoreElseIf)
				return wCommandIndex; // Found start of else-if block
			break;
		case CCharacterCommand::CC_IfEnd:
			wNestingDepth++; // entering a nested if-block
			break;
		}
	}

	return NO_LABEL;
}

//*****************************************************************************
// Return: Index of the else or else if command at the end of the block or
// NO_LABEL if not in a block
int CCharacter::GetIndexOfNextElse(const bool bIgnoreElseIf) const
{
	UINT wCommandIndex = this->wCurrentCommandIndex;
	UINT wNestingDepth = 0;

	while (wCommandIndex < this->commands.size()) {
		CCharacterCommand command = this->commands[wCommandIndex];
		switch (command.command) {
		case CCharacterCommand::CC_If:
			wNestingDepth++; // entering a nested if-block
			break;
		case CCharacterCommand::CC_IfElse:
			if (wNestingDepth == 0)
				return wCommandIndex; // Found start of else block
			break;
		case CCharacterCommand::CC_IfElseIf:
			if (wNestingDepth == 0 && !bIgnoreElseIf)
				return wCommandIndex; // Found start of else-if block
			break;
		case CCharacterCommand::CC_IfEnd:
			if (wNestingDepth > 0)
				wNestingDepth--; // exiting a nested if-block
			break;
		}

		++wCommandIndex;
	}

	return NO_LABEL;
}

//*****************************************************************************
// Return: Index of the Logic end command at the end of the block or NO_LABEL
// if not in a block.
int CCharacter::GetIndexOfNextLogicEnd(const UINT wStartIndex) const
{
	UINT wCommandIndex = wStartIndex;
	UINT wNestingDepth = 0;

	while (wCommandIndex < this->commands.size()) {
		CCharacterCommand command = this->commands[wCommandIndex];
		switch (command.command) {
			case CCharacterCommand::CC_LogicalWaitAnd:
			case CCharacterCommand::CC_LogicalWaitOr:
			case CCharacterCommand::CC_LogicalWaitXOR:
			case CCharacterCommand::CC_LogicalWaitNOR:
				wNestingDepth++; // entering a nested logic block
			break;
			case CCharacterCommand::CC_LogicalWaitEnd:
				if (wNestingDepth == 0) {
					return wCommandIndex; // Found end of logic block
				}
				else {
					wNestingDepth--; // exiting a nested logic block
				}
			break;
		}

		++wCommandIndex;
	}

	return NO_LABEL;
}

//*****************************************************************************
void CCharacter::MoveCharacter(
//Handle an open move and incidental consequences.
//
//Params:
	const int dx, const int dy, //movement delta
	const bool bFaceDirection,
	CCueEvents& CueEvents)      //(in/out)
{
	//If player was bumped into, attempt to initiate combat.
	if (this->pCurrentGame->IsPlayerAt(this->wX + dx, this->wY + dy))
	{
		if (IsCombatable())
			((CCurrentGame*)this->pCurrentGame)->MonsterInitiatesCombat(CueEvents, this);
		return;
	}

	//Before he moves, remember important square contents.
	CDbRoom& room = *(this->pCurrentGame->pRoom);
	const UINT wOTile = room.GetOSquare(this->wX, this->wY);
	const bool bWasOnTrapdoor = bIsTrapdoor(wOTile);
	const bool bWasOnPlatform = bIsPlatform(wOTile);

	Move(this->wX + dx, this->wY + dy, &CueEvents);
	this->wSwordMovement = nGetO(dx,dy);
	if (bFaceDirection)	//allow turning?
		SetOrientation(dx, dy);	//character faces the direction it actually moves
	SetSwordSheathed();

	//Special actions.
	if (bWasOnTrapdoor && this->bDropTrapdoors)
		room.DestroyTrapdoor(this->wX - dx, this->wY - dy, CueEvents);

	if (this->bPushObjects)
	{
		if (bWasOnPlatform)
		{
			const UINT wOTile = room.GetOSquare(this->wX, this->wY);
			if (bIsPit(wOTile) || wOTile == T_WATER)
				room.MovePlatform(this->wX - dx, this->wY - dy, nGetO(dx,dy));
		}

		//Process any and all of these item interactions.
		UINT tTile = room.GetTSquare(this->wX, this->wY);
		if (tTile==T_MIRROR || tTile==T_CRATE || tTile==T_POWDER_KEG)
		{
			room.PushObject(this->wX, this->wY, this->wX + dx, this->wY + dy, CueEvents);
			tTile = room.GetTSquare(this->wX, this->wY); //also check what was under the object
		}
		if (tTile==T_TOKEN)
			room.ActivateToken(CueEvents, this->wX, this->wY);
	}
}

//*****************************************************************************
void CCharacter::TeleportCharacter(
	const UINT wDestX, const UINT wDestY, //(in) Destination square
	CCueEvents& CueEvents)      //(in/out)
//Moves a Character from one square to an entirely different one.
//Disappear/AppearAt logic is used for this, since it is not a standard move.
//Target square must be already clear to use: check before using this routine
{
	ASSERT(this->pCurrentGame);
	ASSERT(this->pCurrentGame->pRoom);
	CDbRoom& room = *(this->pCurrentGame->pRoom);

	if (this->bVisible)
	{
		ASSERT(room.pMonsterSquares[room.ARRAYINDEX(this->wX,this->wY)] == this);
		room.pMonsterSquares[room.ARRAYINDEX(this->wX,this->wY)] = NULL;
	}

	CCoordSet coords(this->wX, this->wY);
	coords.insert(wDestX, wDestY);
	//Since this method is called for setting either X or Y alone,
	//the caller must handle setting of wPrevX/Y as applicable
	this->wX = wDestX;
	this->wY = wDestY;

	if (this->bVisible)
	{
		ASSERT(!room.pMonsterSquares[room.ARRAYINDEX(this->wX,this->wY)]);
		room.pMonsterSquares[room.ARRAYINDEX(this->wX,this->wY)] = this;
		SetSwordSheathed();

		//Check for stepping on pressure plate.
		if (room.GetOSquare(this->wX, this->wY) == T_PRESSPLATE && !IsFlying())
			room.ActivateOrb(this->wX, this->wY, CueEvents, OAT_PressurePlate);
	}

	room.Plot(coords); //update room
}

//*****************************************************************************
void CCharacter::TurnIntoMonster(
//Replace with normal monster of specified type.
//
//Params:
	CCueEvents& CueEvents, //(in/out)
	const bool /*bSpecial*/)  //special transformation behavior [default=false]
{
	UINT identity = this->wLogicalIdentity;
	if (!IsValidMonsterType(identity))
	{
		//This is a pseudo-monster type.  Just stop executing script.
		this->wCurrentCommandIndex = this->commands.size();

		//Special option: when the player is not in the room,
		//replace this character with the player at this location.
		if (this->pCurrentGame->pPlayer->wIdentity == M_NONE &&
				identity >= CHARACTER_FIRST) //non-monster only
		{
			Disappear();
			CCurrentGame *pCurrentGame = (CCurrentGame*)this->pCurrentGame;
			CSwordsman& player = *(pCurrentGame->pPlayer);
			player.Move(this->wX, this->wY);
			player.Move(this->wX, this->wY); //removes prev coords
			player.SetOrientation(this->wO);
			pCurrentGame->SetPlayerRole(identity);
		}
		return;
	}

	CCueEvents Ignored;
	this->pCurrentGame->pRoom->KillMonster(this, Ignored, true);

	if (!this->bVisible)
		return; //not in room -- don't change to real monster type

	const_cast<CCurrentGame*>(this->pCurrentGame)->AddNewEntity(CueEvents,
			identity, this->wX, this->wY, this->wO);

	this->bReplaced = true;
//	CueEvents.Add(CID_NPCTypeChange);
}

//*****************************************************************************
//Replaces the character with one running the default script for the character's
//indentity.
//Precondition: the character is currently processing its turn.
void CCharacter::ReplaceWithDefault(
	const UINT nLastCommand, CCueEvents& CueEvents)
{
	ASSERT(this->bProcessing);
	//Don't do anything if this isn't a custom character, or if it's already
	//running a default script
	if (!this->pCustomChar || this->bIsDefaultScript) {
		return;
	}

	CMonster* pNew = this->Clone();
	ASSERT(pNew);
	CCharacter* pNewCharacter = dynamic_cast<CCharacter*>(pNew);
	ASSERT(pNewCharacter);

	//Clear command vector and processing information
	pNewCharacter->commands.clear();
	pNewCharacter->wCurrentCommandIndex = 0;
	pNewCharacter->wJumpLabel = 0;
	pNewCharacter->bIfBlock = false;
	pNewCharacter->bParseIfElseAsCondition = false;
	pNewCharacter->jumpStack.clear();
	LoadCommands(pNewCharacter->pCustomChar->ExtraVars, pNewCharacter->commands);

	//New character neeeds to be flagged and given a new id
	pNewCharacter->bIsFirstTurn = true;
	pNewCharacter->bIsDefaultScript = true;
	pNewCharacter->dwScriptID = this->pCurrentGame->pHold->GetNewScriptID();

	//Deal with room monster list
	CDbRoom* pRoom = this->pCurrentGame->pRoom;
	pRoom->ReplaceCharacter(this, pNewCharacter);

	//Immediately process the new character
	pNewCharacter->bProcessing = true;
	pNewCharacter->Process(nLastCommand, CueEvents);
	pNewCharacter->bProcessing = false;

	//CueEvents.Add(CID_NPCTypeChange);
}
