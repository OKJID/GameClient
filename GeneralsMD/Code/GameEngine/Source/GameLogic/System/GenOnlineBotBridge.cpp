/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "PreRTS.h"	// must be first in GameEngine source files

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <vector>

#include "GameLogic/GenOnlineBotBridge.h"

#include "Common/BuildAssistant.h"
#include "Common/GlobalData.h"
#include "Common/MessageStream.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "GameLogic/AI.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/Weapon.h"	// NO_MAX_SHOTS_LIMIT
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Module/ProductionUpdate.h"

namespace
{
// Exports once a second.
const UnsignedInt EXPORT_EVERY_FRAMES = LOGICFRAMES_PER_SECOND;

// The folder name is the wire format of the KT bot.
const char *BRIDGE_DIR    = "ClaudeBridge";
const char *STATE_TMP     = "ClaudeBridge\\state.tmp";
const char *STATE_FILE    = "ClaudeBridge\\state.json";
const char *CMD_FILE      = "ClaudeBridge\\commands.txt";
const char *CMD_WORKING   = "ClaudeBridge\\commands.working";
const char *RESULT_FILE   = "ClaudeBridge\\results.log";

// ---------------------------------------------------------------- helpers

Bool bridgeEnabled()
{
	static Bool created = FALSE;
	if (TheGlobalData == NULL || !TheGlobalData->m_botRunner)
		return FALSE;
	if (!created)
	{
		CreateDirectoryA(BRIDGE_DIR, NULL);
		created = TRUE;
	}
	return TRUE;
}

void logResult(const char *fmt, const char *line, const char *why)
{
	FILE *f = fopen(RESULT_FILE, "a");
	if (!f) return;
	fprintf(f, "[frame %u] ", TheGameLogic->getFrame());
	fprintf(f, fmt, line, why);
	fprintf(f, "\n");
	fclose(f);
}

const char *relationTo(Player *me, Object *obj)
{
	Player *owner = obj->getControllingPlayer();
	if (owner == me) return "own";
	if (owner == NULL || obj->getTeam() == NULL) return "neutral";
	switch (me->getRelationship(obj->getTeam()))
	{
		case ENEMIES: return "enemy";
		case ALLIES:  return "ally";
		default:      return "neutral";
	}
}

// Fair play: only report what the bot's player could see on screen.
Bool visibleTo(Player *me, Object *obj)
{
	if (obj->getControllingPlayer() == me)
		return TRUE;
	// zhbot 0008: objects inside a container (garrison, tunnel, transport) have no partition data and report CLEAR;
	// do not leak enemy passengers. The container itself stays visible by its own check.
	if (obj->getContainedBy() != NULL)
		return FALSE;
	if (obj->getShroudedStatus(me->getPlayerIndex()) > OBJECTSHROUD_PARTIAL_CLEAR)
		return FALSE;
	if (obj->testStatus(OBJECT_STATUS_STEALTHED) && !obj->testStatus(OBJECT_STATUS_DETECTED))
		return FALSE;
	return TRUE;
}

Object *ownObject(Player *me, ObjectID id)
{
	Object *obj = TheGameLogic->findObjectByID(id);
	if (obj == NULL || obj->isEffectivelyDead() || obj->getControllingPlayer() != me)
		return NULL;
	return obj;
}

Coord3D groundPoint(Real x, Real y)
{
	Coord3D pos;
	pos.x = x;
	pos.y = y;
	pos.z = TheTerrainLogic->getGroundHeight(x, y);
	return pos;
}

const char *buildCodeName(LegalBuildCode c)
{
	switch (c)
	{
		case LBC_OK:                   return "ok";
		case LBC_RESTRICTED_TERRAIN:   return "restricted terrain";
		case LBC_NOT_FLAT_ENOUGH:      return "not flat enough";
		case LBC_OBJECTS_IN_THE_WAY:   return "objects in the way";
		case LBC_NO_CLEAR_PATH:        return "no clear path";
		case LBC_SHROUD:               return "not explored (shroud)";
		case LBC_TOO_CLOSE_TO_SUPPLIES:return "too close to supplies";
		default:                       return "not legal";
	}
}

/// Same test the worker runs when the order arrives (WorkerAIUpdate::construct). If it fails there the
/// order is silently dropped, so check here first.
LegalBuildCode buildCode(const ThingTemplate *what, Real x, Real y, Real angle, Object *builder, Player *me)
{
	Coord3D pos = groundPoint(x, y);
	return TheBuildAssistant->isLocationLegalToBuild(&pos, what, angle,
		BuildAssistant::TERRAIN_RESTRICTIONS | BuildAssistant::CLEAR_PATH |
		BuildAssistant::NO_OBJECT_OVERLAP | BuildAssistant::SHROUD_REVEALED,
		builder, me);
}

/// The asked-for spot if legal, else the nearest legal one on circles 25 units apart, out to 450 units
/// (a map cell is 10 units). Returns the first failure reason when nothing is legal.
Bool findBuildSpot(const ThingTemplate *what, Real &x, Real &y, Real angle, Object *builder, Player *me,
	LegalBuildCode &firstFail, Real &moved)
{
	const Real STEP = 25.0f, MAX_R = 450.0f, TWO_PI_BRIDGE = 6.2831853f;
	firstFail = buildCode(what, x, y, angle, builder, me);
	moved = 0.0f;
	if (firstFail == LBC_OK)
		return TRUE;
	for (Real r = STEP; r <= MAX_R; r += STEP)
	{
		Int n = (Int)(TWO_PI_BRIDGE * r / STEP);
		if (n < 8) n = 8;
		for (Int k = 0; k < n; ++k)
		{
			Real a = TWO_PI_BRIDGE * k / n;
			Real cx = x + r * cosf(a), cy = y + r * sinf(a);
			if (buildCode(what, cx, cy, angle, builder, me) == LBC_OK)
			{
				x = cx; y = cy; moved = r;
				return TRUE;
			}
		}
	}
	return FALSE;
}

// "12,34,56" -> {12, 34, 56}
std::vector<ObjectID> parseIds(const char *text)
{
	std::vector<ObjectID> ids;
	const char *p = text;
	while (*p)
	{
		char *end = NULL;
		unsigned long v = strtoul(p, &end, 10);
		if (end == p) break;
		ids.push_back((ObjectID)v);
		p = (*end == ',') ? end + 1 : end;
	}
	return ids;
}

// Selection + production/build go through the same message path as mouse clicks,
// so the engine itself checks cost, prerequisites and placement.
void selectOnly(ObjectID id)
{
	GameMessage *sel = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
	sel->appendBooleanArgument(TRUE);	// create a new group
	sel->appendObjectIDArgument(id);
}

// Select the listed own units as ONE group (first message starts the group, the rest join it), like a drag-select.
// Returns FALSE if none of the ids is one of our units. Orders are then sent as a single network message that acts on
// the current selection, so they are part of the lockstep / replay stream (no direct AI calls from the bridge).
Bool selectGroup(Player *me, const std::vector<ObjectID> &ids)
{
	Bool any = FALSE;
	for (size_t i = 0; i < ids.size(); ++i)
	{
		if (ownObject(me, ids[i]) == NULL) continue;
		GameMessage *sel = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
		sel->appendBooleanArgument(!any);
		sel->appendObjectIDArgument(ids[i]);
		any = TRUE;
	}
	return any;
}

// ---------------------------------------------------------------- export

void exportState(Player *me)
{
	FILE *f = fopen(STATE_TMP, "w");
	if (!f) return;

	fprintf(f, "{\"frame\":%u,\"money\":%u,\"rank\":%d,\"sciencePoints\":%d,\"objects\":[",
		TheGameLogic->getFrame(),
		(unsigned)me->getMoney()->countMoney(),
		me->getRankLevel(),
		me->getSciencePurchasePoints());

	Bool first = TRUE;
	for (Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject())
	{
		if (obj->isEffectivelyDead())
			continue;

		AIUpdateInterface *ai = obj->getAIUpdateInterface();
		Bool isStructure = obj->isKindOf(KINDOF_STRUCTURE);
		Bool isSupply = obj->isKindOf(KINDOF_SUPPLY_SOURCE);
		if (!isStructure && !isSupply && ai == NULL)
			continue;	// skip trees, props, projectiles

		const char *rel = relationTo(me, obj);
		Bool neutralMapFeature = (strcmp(rel, "neutral") == 0) && (isStructure || isSupply);
		if (!neutralMapFeature && !visibleTo(me, obj))
			continue;

		const Coord3D *p = obj->getPosition();
		BodyModuleInterface *body = obj->getBodyModule();
		ProductionUpdateInterface *prod = obj->getProductionUpdateInterface();

		const char *kind =
			obj->isKindOf(KINDOF_STRUCTURE) ? "structure" :
			obj->isKindOf(KINDOF_AIRCRAFT)  ? "aircraft"  :
			obj->isKindOf(KINDOF_INFANTRY)  ? "infantry"  :
			obj->isKindOf(KINDOF_VEHICLE)   ? "vehicle"   :
			isSupply                        ? "supply"    : "other";

		fprintf(f, "%s{\"id\":%u,\"type\":\"%s\",\"kind\":\"%s\",\"owner\":\"%s\",\"x\":%.0f,\"y\":%.0f,"
			"\"hp\":%.0f,\"maxHp\":%.0f,\"idle\":%s,\"stealthed\":%s,\"building\":%s,\"queue\":%d",
			first ? "" : ",",
			(unsigned)obj->getID(),
			obj->getTemplate()->getName().str(),
			kind,
			rel,
			p->x, p->y,
			body ? body->getHealth() : 0.0f,
			body ? body->getMaxHealth() : 0.0f,
			(ai && ai->isIdle()) ? "true" : "false",
			obj->testStatus(OBJECT_STATUS_STEALTHED) ? "true" : "false",
			obj->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) ? "true" : "false",
			prod ? prod->getProductionCount() : 0);
		if (obj->getControllingPlayer() == me)
		{
			// upgrades being researched here: "up":[{"t":name,"p":percent done}]
			if (prod)
			{
				Bool firstUp = TRUE;
				for (const ProductionEntry *pe = prod->firstProduction(); pe; pe = prod->nextProduction(pe))
				{
					if (pe->getProductionType() != PRODUCTION_UPGRADE || pe->getProductionUpgrade() == NULL)
						continue;
					fprintf(f, "%s{\"t\":\"%s\",\"p\":%.1f}", firstUp ? ",\"up\":[" : ",",
						pe->getProductionUpgrade()->getUpgradeName().str(), pe->getPercentComplete());
					firstUp = FALSE;
				}
				if (!firstUp)
					fprintf(f, "]");
			}
			// containers: cap / cn / ct (contained ids; GLA tunnels share one list); passengers: in
			ContainModuleInterface *contain = obj->getContain();
			if (contain && contain->getContainMax() > 0)
			{
				fprintf(f, ",\"cap\":%d,\"cn\":%u", (int)contain->getContainMax(), (unsigned)contain->getContainCount());
				const ContainedItemsList *items = contain->getContainedItemsList();
				if (items && !items->empty())
				{
					fprintf(f, ",\"ct\":[");
					for (ContainedItemsList::const_iterator it = items->begin(); it != items->end(); ++it)
						fprintf(f, "%s%u", it == items->begin() ? "" : ",", (unsigned)(*it)->getID());
					fprintf(f, "]");
				}
			}
			if (obj->getContainedBy())
				fprintf(f, ",\"in\":%u", (unsigned)obj->getContainedBy()->getID());
		}
		fprintf(f, "}");
		first = FALSE;
	}
	fprintf(f, "]");

	// garrisonable structures we can see (CELLSHROUD_CLEAR) that are not ours: neutral civilian buildings or enemy-held
	// ones. neutral = true if nobody owns it; cap / cn = capacity / occupants.
	fprintf(f, ",\"garrison\":[");
	first = TRUE;
	for (Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject())
	{
		if (obj->isEffectivelyDead() || obj->getControllingPlayer() == me || !obj->isKindOf(KINDOF_STRUCTURE))
			continue;
		ContainModuleInterface *gc = obj->getContain();
		if (gc == NULL || !gc->isGarrisonable() || obj->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
			continue;
		if (ThePartitionManager->getShroudStatusForPlayer(me->getPlayerIndex(), obj->getPosition()) != CELLSHROUD_CLEAR)
			continue;
		const Player *owner = obj->getControllingPlayer();
		const Coord3D *gp = obj->getPosition();
		fprintf(f, "%s{\"id\":%u,\"type\":\"%s\",\"x\":%.0f,\"y\":%.0f,\"owner\":%d,\"neutral\":%s,\"cap\":%d,\"cn\":%u}",
			first ? "" : ",", (unsigned)obj->getID(), obj->getTemplate()->getName().str(), gp->x, gp->y,
			owner ? owner->getPlayerIndex() : -1,
			me->getRelationship(obj->getTeam()) == NEUTRAL ? "true" : "false",
			(int)gc->getContainMax(), (unsigned)gc->getContainCount());
		first = FALSE;
	}
	fprintf(f, "]");

	// completed player upgrades (names)
	fprintf(f, ",\"upgrades\":[");
	first = TRUE;
	for (UpgradeTemplate *u = TheUpgradeCenter->firstUpgradeTemplate(); u; u = u->friend_getNext())
		if (me->hasUpgradeComplete(u)) { fprintf(f, "%s\"%s\"", first ? "" : ",", u->getUpgradeName().str()); first = FALSE; }
	fprintf(f, "]}\n");
	fclose(f);

	// Atomic swap so the bot never reads a half-written file.
	MoveFileExA(STATE_TMP, STATE_FILE, MOVEFILE_REPLACE_EXISTING);
}

// ---------------------------------------------------------------- commands
//
// One command per line:
//   MOVE        <ids>  <x> <y>
//   ATTACKMOVE  <ids>  <x> <y>
//   ATTACK      <ids>  <targetId>
//   ENTER       <ids>  <targetId>      (enemy vehicle: Hijacker steals it; own/neutral container, tunnel or
//                                       garrisonable building: units walk there and go in, MSG_ENTER)
//   EXIT        <containerId> [<ids>]  (own container: no ids = evacuate all, MSG_EVACUATE; ids = those units, MSG_EXIT)
//   UPGRADE     <buildingId> <UpgradeTemplateName>  (queue research, MSG_QUEUE_UPGRADE)
//   SELL        <buildingId>  (own finished structure, MSG_SELL)
//   CANCEL      <buildingId>  (own unfinished structure, MSG_DOZER_CANCEL_CONSTRUCT: full refund)
//   STOP        <ids>
//   TRAIN      <producerId> <TemplateName>
//   BUILD       <workerId>   <TemplateName> <x> <y> <angle>
//   GATHER      <ids>  <supplyDockId>
//   RESUME      <ids>  <unfinishedBuildingId>
// <ids> = comma-separated object ids with no spaces, e.g. 12,34,56

void runCommand(Player *me, const char *line)
{
	char verb[32] = {0}, a[512] = {0}, b[128] = {0};
	float x = 0, y = 0, angle = 0;

	if (sscanf(line, "%31s", verb) != 1 || verb[0] == '#')
		return;

	if (strcmp(verb, "MOVE") == 0 || strcmp(verb, "ATTACKMOVE") == 0)
	{
		if (sscanf(line, "%*s %511s %f %f", a, &x, &y) != 3) { logResult("BAD %s (%s)", line, "args"); return; }
		Coord3D pos = groundPoint(x, y);
		Bool attack = (verb[0] == 'A');
		std::vector<ObjectID> ids = parseIds(a);
		if (!selectGroup(me, ids)) { logResult("SKIP %s (%s)", line, "no such own units"); return; }
		GameMessage *msg = TheMessageStream->appendMessage(attack ? GameMessage::MSG_DO_ATTACKMOVETO : GameMessage::MSG_DO_MOVETO);
		msg->appendLocationArgument(pos);
	}
	else if (strcmp(verb, "ATTACK") == 0)
	{
		unsigned target = 0;
		if (sscanf(line, "%*s %511s %u", a, &target) != 2) { logResult("BAD %s (%s)", line, "args"); return; }
		Object *victim = TheGameLogic->findObjectByID((ObjectID)target);
		if (!victim || victim->isEffectivelyDead() || !visibleTo(me, victim)) { logResult("SKIP %s (%s)", line, "target gone or hidden"); return; }
		std::vector<ObjectID> ids = parseIds(a);
		if (!selectGroup(me, ids)) { logResult("SKIP %s (%s)", line, "no such own units"); return; }
		GameMessage *msg = TheMessageStream->appendMessage(GameMessage::MSG_DO_ATTACK_OBJECT);
		msg->appendObjectIDArgument(victim->getID());
	}
	else if (strcmp(verb, "ENTER") == 0)
	{
		// MSG_ENTER is what a right-click on a container or an enemy vehicle (Hijacker) sends: groupEnter -> aiEnter per unit.
		unsigned target = 0;
		if (sscanf(line, "%*s %511s %u", a, &target) != 2) { logResult("BAD %s (%s)", line, "args"); return; }
		Object *vehicle = TheGameLogic->findObjectByID((ObjectID)target);
		if (!vehicle || vehicle->isEffectivelyDead() || !visibleTo(me, vehicle)) { logResult("SKIP %s (%s)", line, "target gone or hidden"); return; }
		std::vector<ObjectID> ids = parseIds(a);
		if (!selectGroup(me, ids)) { logResult("SKIP %s (%s)", line, "no such own units"); return; }
		GameMessage *msg = TheMessageStream->appendMessage(GameMessage::MSG_ENTER);
		msg->appendObjectIDArgument(INVALID_ID);	// INVALID_ID = the current selection
		msg->appendObjectIDArgument(vehicle->getID());
	}
	else if (strcmp(verb, "EXIT") == 0)
	{
		// EXIT <containerId>: evacuate everything (a tunnel network empties through that tunnel).
		// EXIT <containerId> <ids>: tell just those units to leave. Own containers only.
		unsigned boxId = 0;
		const int n = sscanf(line, "%*s %u %511s", &boxId, a);
		if (n < 1) { logResult("BAD %s (%s)", line, "args"); return; }
		Object *box = ownObject(me, (ObjectID)boxId);
		if (!box || box->getContain() == NULL) { logResult("SKIP %s (%s)", line, "not one of our containers"); return; }
		if (n == 1)
		{
			selectOnly(box->getID());
			TheMessageStream->appendMessage(GameMessage::MSG_EVACUATE);
		}
		else
		{
			std::vector<ObjectID> ids = parseIds(a);
			Bool any = FALSE;
			for (size_t i = 0; i < ids.size(); ++i)
			{
				if (ownObject(me, ids[i]) == NULL) continue;
				selectOnly(box->getID());
				GameMessage *msg = TheMessageStream->appendMessage(GameMessage::MSG_EXIT);
				msg->appendObjectIDArgument(ids[i]);
				any = TRUE;
			}
			if (!any) { logResult("SKIP %s (%s)", line, "no such own units"); return; }
		}
	}
	else if (strcmp(verb, "UPGRADE") == 0)
	{
		// Same checks as the upgrade button: building ours and finished, offers the upgrade, affordable, not already
		// owned / queued / in production elsewhere, queue not full.
		unsigned buildingId = 0;
		if (sscanf(line, "%*s %u %127s", &buildingId, b) != 2) { logResult("BAD %s (%s)", line, "args"); return; }
		Object *building = ownObject(me, (ObjectID)buildingId);
		if (!building || building->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION)) { logResult("SKIP %s (%s)", line, "no such finished building"); return; }
		ProductionUpdateInterface *pu = building->getProductionUpdateInterface();
		if (!pu || building->getCommandSetString().isEmpty()) { logResult("SKIP %s (%s)", line, "building has no production queue"); return; }
		const UpgradeTemplate *upg = TheUpgradeCenter->findUpgrade(AsciiString(b));
		if (!upg) { logResult("SKIP %s (%s)", line, "unknown upgrade"); return; }
		if (!building->canProduceUpgrade(upg)) { logResult("SKIP %s (%s)", line, "building does not offer that upgrade"); return; }
		if (!TheUpgradeCenter->canAffordUpgrade(me, upg, FALSE)) { logResult("SKIP %s (%s)", line, "not enough money"); return; }
		if (pu->isUpgradeInQueue(upg)) { logResult("SKIP %s (%s)", line, "already in this queue"); return; }
		if (pu->canQueueUpgrade(upg) == CANMAKE_QUEUE_FULL) { logResult("SKIP %s (%s)", line, "queue full"); return; }
		if (upg->getUpgradeType() == UPGRADE_TYPE_PLAYER)
		{
			if (me->hasUpgradeComplete(upg)) { logResult("SKIP %s (%s)", line, "already researched"); return; }
			if (me->hasUpgradeInProduction(upg)) { logResult("SKIP %s (%s)", line, "already in production"); return; }
		}
		else if (building->hasUpgrade(upg) || !building->affectedByUpgrade(upg)) { logResult("SKIP %s (%s)", line, "already on / not applicable"); return; }

		selectOnly(building->getID());
		GameMessage *msg = TheMessageStream->appendMessage(GameMessage::MSG_QUEUE_UPGRADE);
		msg->appendObjectIDArgument(building->getID());
		msg->appendIntegerArgument(upg->getUpgradeNameKey());
	}
	else if (strcmp(verb, "SELL") == 0)
	{
		// Same MSG_SELL the sell button sends (normal refund and sell animation).
		unsigned buildingId = 0;
		if (sscanf(line, "%*s %u", &buildingId) != 1) { logResult("BAD %s (%s)", line, "args"); return; }
		Object *building = ownObject(me, (ObjectID)buildingId);
		if (!building || !building->isKindOf(KINDOF_STRUCTURE)) { logResult("SKIP %s (%s)", line, "not one of our structures"); return; }
		if (building->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION)) { logResult("SKIP %s (%s)", line, "not finished"); return; }
		if (building->testStatus(OBJECT_STATUS_SOLD)) { logResult("SKIP %s (%s)", line, "already being sold"); return; }
		if (building->testScriptStatusBit(OBJECT_STATUS_SCRIPT_UNSELLABLE)) { logResult("SKIP %s (%s)", line, "not sellable"); return; }
		selectOnly(building->getID());
		TheMessageStream->appendMessage(GameMessage::MSG_SELL);
	}
	else if (strcmp(verb, "CANCEL") == 0)
	{
		// Same MSG_DOZER_CANCEL_CONSTRUCT the cancel button of a foundation sends (full refund, builder freed).
		unsigned buildingId = 0;
		if (sscanf(line, "%*s %u", &buildingId) != 1) { logResult("BAD %s (%s)", line, "args"); return; }
		Object *building = ownObject(me, (ObjectID)buildingId);
		if (!building || !building->isKindOf(KINDOF_STRUCTURE)) { logResult("SKIP %s (%s)", line, "not one of our structures"); return; }
		if (!building->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION)) { logResult("SKIP %s (%s)", line, "not under construction"); return; }
		selectOnly(building->getID());
		TheMessageStream->appendMessage(GameMessage::MSG_DOZER_CANCEL_CONSTRUCT);
	}
	else if (strcmp(verb, "GATHER") == 0 || strcmp(verb, "RESUME") == 0)
	{
		// GATHER <ids> <supplyDockId>: what a right-click on a Supply Dock sends (MSG_DOCK): workers then shuttle between
		// it and the nearest Stash on their own. RESUME <ids> <siteId>: send workers back to one of our unfinished
		// buildings (MSG_RESUME_CONSTRUCTION). Both go through the message stream like a mouse click.
		unsigned target = 0;
		if (sscanf(line, "%*s %511s %u", a, &target) != 2) { logResult("BAD %s (%s)", line, "args"); return; }
		const Bool gather = (verb[0] == 'G');
		Object *thing = TheGameLogic->findObjectByID((ObjectID)target);
		if (!thing || thing->isEffectivelyDead()) { logResult("SKIP %s (%s)", line, "target gone"); return; }
		if (!gather && (thing->getControllingPlayer() != me || !thing->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION)))
			{ logResult("SKIP %s (%s)", line, "not one of our unfinished buildings"); return; }
		std::vector<ObjectID> ids = parseIds(a);
		Bool any = FALSE;
		for (size_t i = 0; i < ids.size(); ++i)
		{
			if (ownObject(me, ids[i]) == NULL) continue;
			GameMessage *sel = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
			sel->appendBooleanArgument(!any);	// the first unit starts a new group, the rest join it
			sel->appendObjectIDArgument(ids[i]);
			any = TRUE;
		}
		if (!any) { logResult("SKIP %s (%s)", line, "no such own units"); return; }
		GameMessage *msg = TheMessageStream->appendMessage(gather ? GameMessage::MSG_DOCK : GameMessage::MSG_RESUME_CONSTRUCTION);
		msg->appendObjectIDArgument(thing->getID());
	}
	else if (strcmp(verb, "STOP") == 0)
	{
		if (sscanf(line, "%*s %511s", a) != 1) { logResult("BAD %s (%s)", line, "args"); return; }
		std::vector<ObjectID> ids = parseIds(a);
		if (!selectGroup(me, ids)) { logResult("SKIP %s (%s)", line, "no such own units"); return; }
		TheMessageStream->appendMessage(GameMessage::MSG_DO_STOP);
	}
	else if (strcmp(verb, "TRAIN") == 0)
	{
		unsigned producerId = 0;
		if (sscanf(line, "%*s %u %127s", &producerId, b) != 2) { logResult("BAD %s (%s)", line, "args"); return; }
		Object *producer = ownObject(me, (ObjectID)producerId);
		ProductionUpdateInterface *prod = producer ? producer->getProductionUpdateInterface() : NULL;
		const ThingTemplate *what = TheThingFactory->findTemplate(AsciiString(b));
		if (!prod || !what) { logResult("SKIP %s (%s)", line, "no producer or unknown template"); return; }

		selectOnly(producer->getID());
		GameMessage *msg = TheMessageStream->appendMessage(GameMessage::MSG_QUEUE_UNIT_CREATE);
		msg->appendIntegerArgument(what->getTemplateID());
		msg->appendIntegerArgument(prod->requestUniqueUnitID());
	}
	else if (strcmp(verb, "BUILD") == 0)
	{
		unsigned workerId = 0;
		if (sscanf(line, "%*s %u %127s %f %f %f", &workerId, b, &x, &y, &angle) != 5) { logResult("BAD %s (%s)", line, "args"); return; }
		Object *worker = ownObject(me, (ObjectID)workerId);
		const ThingTemplate *what = TheThingFactory->findTemplate(AsciiString(b));
		if (!worker || !what) { logResult("SKIP %s (%s)", line, "no worker or unknown template"); return; }
		CanMakeType can = TheBuildAssistant->canMakeUnit(worker, what);
		if (can != CANMAKE_OK)
		{
			logResult("SKIP %s (%s)", line, can == CANMAKE_NO_MONEY ? "not enough money" :
				can == CANMAKE_NO_PREREQ ? "missing prerequisite" : "can't build that now");
			return;
		}
		LegalBuildCode fail;
		Real moved;
		if (!findBuildSpot(what, x, y, angle, worker, me, fail, moved))
		{
			logResult("SKIP %s (%s; no legal spot within 450)", line, buildCodeName(fail));
			return;
		}

		selectOnly(worker->getID());
		Coord3D pos = groundPoint(x, y);
		GameMessage *msg = TheMessageStream->appendMessage(GameMessage::MSG_DOZER_CONSTRUCT);
		msg->appendIntegerArgument(what->getTemplateID());
		msg->appendLocationArgument(pos);
		msg->appendRealArgument(angle);
		if (moved > 0.0f)
		{
			char why[160];
			_snprintf(why, sizeof(why), " -> placed at %.0f %.0f (%s there, moved %.0f)", x, y, buildCodeName(fail), moved);
			why[sizeof(why) - 1] = 0;
			logResult("OK  %s%s", line, why);
			return;
		}
	}
	else
	{
		logResult("BAD %s (%s)", line, "unknown verb");
		return;
	}
	logResult("OK  %s%s", line, "");
}

void readCommands(Player *me)
{
	// Claim the file first so the bot can start writing the next batch.
	if (!MoveFileExA(CMD_FILE, CMD_WORKING, MOVEFILE_REPLACE_EXISTING))
		return;	// nothing waiting

	FILE *f = fopen(CMD_WORKING, "r");
	if (f)
	{
		char line[1024];
		while (fgets(line, sizeof(line), f))
		{
			size_t n = strlen(line);
			while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
			if (n) runCommand(me, line);
		}
		fclose(f);
	}
	DeleteFileA(CMD_WORKING);
}
} // namespace

// ---------------------------------------------------------------- entry point

void GenOnlineBotBridge::update()
{
	if (!bridgeEnabled() || TheGameLogic == NULL || ThePlayerList == NULL)
		return;
	if (!TheGameLogic->isInGame() || TheGameLogic->isInShellGame())
		return;
	if (TheGameLogic->getFrame() % EXPORT_EVERY_FRAMES != 0)
		return;

	Player *me = ThePlayerList->getLocalPlayer();
	if (me == NULL)
		return;

	readCommands(me);
	exportState(me);
}
