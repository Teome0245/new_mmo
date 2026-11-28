// LbgZoneBridgeInject.h — ZB-2 injection move validé (gateway → ZoneServer)
// Spec : packages/cortex/docs/core3_zone_bridge_spec.md §4 + zb2_inject_move_plan.md

#ifndef LBG_ZONE_BRIDGE_INJECT_H_
#define LBG_ZONE_BRIDGE_INJECT_H_

#include <cstdint>
#include <string>

namespace lbg {
namespace zonebridge {

struct MoveCommand {
	std::string player_name;
	std::string zone_name;
	float x = 0.f;
	float y = 0.f;
	float z = 0.f;
	int cell_id = 0;
	float heading = 0.f;
	uint64_t seq = 0;
};

// Retourne true si le move a été accepté / appliqué (joueur trouvé, coords valides).
bool injectValidatedMove(const MoveCommand& cmd);

// Consomme une ligne pending.jsonl format gateway / ia_bridge (7 champs) :
//   move_to|Player|zone|x|y|z|note
bool injectMoveFromPendingLine(const std::string& line);

// Lit la première ligne move_to de pending.jsonl, la retire, et injecte.
// Retourne true si au moins une commande a été appliquée.
bool pollPendingInjectMoves();

}  // namespace zonebridge
}  // namespace lbg

#endif  // LBG_ZONE_BRIDGE_INJECT_H_
