// LbgZoneBridgeInject.cpp — ZB-2 injection move (gateway pending.jsonl → ZoneServer)

#include "server/lbg/LbgZoneBridgeInject.h"

#include "server/ServerCore.h"
#include "server/zone/Zone.h"
#include "server/zone/ZoneServer.h"
#include "server/zone/managers/player/PlayerManager.h"
#include "server/zone/objects/creature/CreatureObject.h"
#include "system/lang/String.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace lbg {
namespace zonebridge {

namespace {

bool injectEnabledFromEnv() {
	const char* raw = std::getenv("LBG_ZONE_BRIDGE_INJECT_MOVE");
	if (raw == nullptr) {
		return true;
	}
	return raw[0] == '1' || raw[0] == 'y' || raw[0] == 'Y';
}

std::string pendingPathFromEnv() {
	const char* raw = std::getenv("LBG_ZONE_BRIDGE_PENDING_FILE");
	if (raw != nullptr && raw[0] != '\0') {
		return std::string(raw);
	}
	return "ia_bridge/pending.jsonl";
}

std::string trimCr(std::string line) {
	if (!line.empty() && line.back() == '\r') {
		line.pop_back();
	}
	return line;
}

std::vector<std::string> splitPipe(const std::string& line) {
	std::vector<std::string> parts;
	std::stringstream ss(line);
	std::string part;
	while (std::getline(ss, part, '|')) {
		parts.push_back(part);
	}
	return parts;
}

bool isFiniteCoord(float v) {
	return std::isfinite(v);
}

bool validateCoords(float x, float y, float z) {
	return isFiniteCoord(x) && isFiniteCoord(y) && isFiniteCoord(z);
}

bool zoneBoundsOk(Zone* zone, float x, float y) {
	if (zone == nullptr) {
		return true;
	}
	const float minX = zone->getMinX();
	const float maxX = zone->getMaxX();
	const float minY = zone->getMinY();
	const float maxY = zone->getMaxY();
	if (x < minX - 64.f || x > maxX + 64.f) {
		return false;
	}
	if (y < minY - 64.f || y > maxY + 64.f) {
		return false;
	}
	return true;
}

bool applyTeleport(CreatureObject* player, const MoveCommand& cmd) {
	if (player == nullptr) {
		return false;
	}

	Zone* zone = player->getZone();
	if (zone == nullptr) {
		return false;
	}

	const float curHeight = player->getPositionZ();
	float targetHeight = cmd.z;
	if (targetHeight == 0.f) {
		targetHeight = curHeight;
	}

	if (!validateCoords(cmd.x, cmd.y, targetHeight)) {
		return false;
	}

	if (!zoneBoundsOk(zone, cmd.x, cmd.y)) {
		return false;
	}

	const uint64 parentId = player->getParentID();
	const String currentZone = zone->getZoneName();

	if (!cmd.zone_name.empty()) {
		String targetZone(cmd.zone_name.c_str());
		if (targetZone != currentZone) {
			player->switchZone(targetZone, cmd.x, targetHeight, cmd.y, 0);
			return true;
		}
	}

	if (parentId != 0) {
		// Intérieur : pas de téléport longue distance (aligné ia_bridge_screenplay).
		return false;
	}

	player->teleport(cmd.x, targetHeight, cmd.y, parentId);
	return true;
}

}  // namespace

bool injectValidatedMove(const MoveCommand& cmd) {
	if (!injectEnabledFromEnv()) {
		return false;
	}
	if (cmd.player_name.empty()) {
		return false;
	}

	ZoneServer* zoneServer = ServerCore::getZoneServer();
	if (zoneServer == nullptr) {
		return false;
	}

	PlayerManager* playerManager = zoneServer->getPlayerManager();
	if (playerManager == nullptr) {
		return false;
	}

	Reference<CreatureObject*> playerRef = playerManager->getPlayer(String(cmd.player_name.c_str()));
	CreatureObject* player = playerRef.get();
	if (player == nullptr) {
		return false;
	}

	return applyTeleport(player, cmd);
}

bool injectMoveFromPendingLine(const std::string& line) {
	const std::vector<std::string> parts = splitPipe(trimCr(line));
	if (parts.size() < 6 || parts[0] != "move_to") {
		return false;
	}

	MoveCommand cmd;
	cmd.player_name = parts[1];
	if (parts.size() >= 7) {
		cmd.zone_name = parts[2];
		try {
			cmd.x = std::stof(parts[3]);
			cmd.y = std::stof(parts[4]);
			cmd.z = std::stof(parts[5]);
		} catch (...) {
			return false;
		}
	} else {
		// Format bot_move legacy : move_to|name|x|y|z|stopM
		try {
			cmd.x = std::stof(parts[2]);
			cmd.y = std::stof(parts[3]);
			cmd.z = std::stof(parts[4]);
		} catch (...) {
			return false;
		}
	}

	return injectValidatedMove(cmd);
}

bool pollPendingInjectMoves() {
	if (!injectEnabledFromEnv()) {
		return false;
	}

	const std::string queuePath = pendingPathFromEnv();
	std::ifstream in(queuePath);
	if (!in.is_open()) {
		return false;
	}

	std::vector<std::string> lines;
	std::string line;
	while (std::getline(in, line)) {
		line = trimCr(line);
		if (!line.empty()) {
			lines.push_back(line);
		}
	}
	in.close();

	if (lines.empty()) {
		return false;
	}

	bool applied = false;
	size_t firstKept = 0;

	for (size_t i = 0; i < lines.size(); ++i) {
		const std::vector<std::string> parts = splitPipe(lines[i]);
		if (parts.empty() || parts[0] != "move_to") {
			continue;
		}
		if (injectMoveFromPendingLine(lines[i])) {
			applied = true;
			firstKept = i + 1;
			break;
		}
	}

	if (firstKept == 0 && !applied) {
		return false;
	}

	std::ofstream out(queuePath, std::ios::trunc);
	if (out.is_open()) {
		for (size_t i = firstKept; i < lines.size(); ++i) {
			out << lines[i] << '\n';
		}
	}

	return applied;
}

}  // namespace zonebridge
}  // namespace lbg
